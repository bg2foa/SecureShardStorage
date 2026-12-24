param(
    [switch]$SkipTests
)

$ErrorActionPreference = "Stop"

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

# Locate LLVM-MinGW (UCRT) toolchain (supports both x86_64 and i686)
$LlvmBin = $env:LLVM_MINGW_BIN
if (-not $LlvmBin -or -not (Test-Path "$LlvmBin\x86_64-w64-mingw32-clang++.exe")) {
    $found = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Recurse -Filter "x86_64-w64-mingw32-clang++.exe" -ErrorAction SilentlyContinue |
        Select-Object -First 1 -ExpandProperty DirectoryName
    if ($found) { $LlvmBin = $found }
}
if (-not $LlvmBin -or -not (Test-Path "$LlvmBin\x86_64-w64-mingw32-clang++.exe")) {
    throw "LLVM-MinGW toolchain not found. Set LLVM_MINGW_BIN or install MartinStorsjo.LLVM-MinGW.UCRT."
}

$ClangX64 = "$LlvmBin\x86_64-w64-mingw32-clang++.exe"
$WindresX64 = "$LlvmBin\x86_64-w64-mingw32-windres.exe"
$ClangX86 = "$LlvmBin\i686-w64-mingw32-clang++.exe"
$WindresX86 = "$LlvmBin\i686-w64-mingw32-windres.exe"
$LlvmReadobj = "$LlvmBin\llvm-readobj.exe"

New-Item -ItemType Directory -Force -Path "build\x64","build\x86" | Out-Null

$CoreSrcs = @(
    "src\core\crypto.cpp",
    "src\core\gf256.cpp",
    "src\core\compress.cpp",
    "src\core\shard.cpp",
    "src\core\format.cpp",
    "src\core\pipeline.cpp"
)
$AppSrcsPortable = @("src\main.cpp") + $CoreSrcs + @(
    "src\cli\cli.cpp",
    "src\gui\dialogs.cpp",
    "src\gui\i18n.cpp",
    "src\gui\app.cpp"
)
$AppSrcsInstalled = @("src\main.cpp") + $CoreSrcs + @(
    "src\cli\cli.cpp",
    "src\shell\context_menu.cpp",
    "src\gui\dialogs.cpp",
    "src\gui\i18n.cpp",
    "src\gui\app.cpp"
)

$CommonDefs = @("-DUNICODE", "-D_UNICODE", "-DWIN32_LEAN_AND_MEAN", "-DNOMINMAX", "-D_WIN32_WINNT=0x0A00")
$CommonFlags = @("-std=c++17", "-O2", "-flto", "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra")

# 1. Build & run unit + end-to-end tests (x64)
if (-not $SkipTests) {
    Write-Host "[1/4] Building & running core unit + E2E test suite..." -ForegroundColor Cyan
    & $ClangX64 -std=c++17 -O2 -Wall -Wextra @CommonDefs -Isrc tests\test_core.cpp @CoreSrcs -o build\test_core.exe -static -lbcrypt
    if ($LASTEXITCODE -ne 0) { throw "Test build failed." }
    & ".\build\test_core.exe"
    if ($LASTEXITCODE -ne 0) { throw "Unit tests failed." }
}

# 2. Build LZMS package packer tool
Write-Host "[2/4] Building native package compressor tool..." -ForegroundColor Cyan
& $ClangX64 -std=c++17 -O2 src\tools\pack_payload.cpp -o build\pack_payload.exe -static
if ($LASTEXITCODE -ne 0) { throw "pack_payload build failed." }

# 3. Build x64 & x86 binaries + self-extracting installers
function Build-Arch {
    param(
        [string]$Arch,
        [string]$Cxx,
        [string]$Windres
    )

    $OutDir = "build\$Arch"
    $PortableExe = "SSStorage-$Arch.exe"
    $ArchDef = if ($Arch -eq "x64") { "-DSSS_ARCH_X64" } else { "-DSSS_ARCH_X86" }
    Write-Host "[3/4] Building $Arch $PortableExe, Uninstall.exe and SSStorage-Setup-$Arch.exe..." -ForegroundColor Cyan

    # Compile portable app icon + version resource + asInvoker manifest
    & $Windres -I src\res -DSSS_PORTABLE $ArchDef src\res\ssstorage.rc -O coff -o "$OutDir\ssstorage_portable_res.o"
    if ($LASTEXITCODE -ne 0) { throw "$Arch portable ssstorage.rc failed." }

    # 1. Portable standalone executable: SSStorage-<arch>.exe (no context-menu registration)
    & $Cxx @CommonFlags @CommonDefs -DSSS_PORTABLE -Isrc @AppSrcsPortable "$OutDir\ssstorage_portable_res.o" `
        -o "$OutDir\$PortableExe" -municode -mwindows -static -s "-Wl,--gc-sections" `
        -lbcrypt -lshell32 -lole32 -luuid -lcomctl32 -luxtheme
    if ($LASTEXITCODE -ne 0) { throw "$Arch portable $PortableExe build failed." }

    # Compile installed app icon + version resource + asInvoker manifest
    & $Windres -I src\res src\res\ssstorage.rc -O coff -o "$OutDir\ssstorage_res.o"
    if ($LASTEXITCODE -ne 0) { throw "$Arch ssstorage.rc failed." }

    # 2. Installed executable embedded in Setup installer: supports HKLM shell registration
    & $Cxx @CommonFlags @CommonDefs -Isrc @AppSrcsInstalled "$OutDir\ssstorage_res.o" `
        -o "$OutDir\SSStorage_inst.exe" -municode -mwindows -static -s "-Wl,--gc-sections" `
        -lbcrypt -lshell32 -lole32 -luuid -lcomctl32 -luxtheme
    if ($LASTEXITCODE -ne 0) { throw "$Arch installed SSStorage.exe build failed." }

    # Uninstaller executable: Uninstall.exe (with requireAdministrator manifest)
    & $Windres -I src\res -DSSS_SETUP_MANIFEST_ONLY src\res\ssstorage.rc -O coff -o "$OutDir\uninstall_res.o"
    if ($LASTEXITCODE -ne 0) { throw "$Arch uninstall resource failed." }

    & $Cxx @CommonFlags @CommonDefs -Isrc src\setup\uninstall.cpp src\gui\i18n.cpp "$OutDir\uninstall_res.o" `
        -o "$OutDir\Uninstall.exe" -municode -mwindows -static -s "-Wl,--gc-sections" `
        -lshell32 -lole32 -luuid -lgdi32 -ladvapi32
    if ($LASTEXITCODE -ne 0) { throw "$Arch Uninstall.exe build failed." }

    # Compress installed SSStorage_inst.exe + Uninstall.exe into single LZMS package resource
    & ".\build\pack_payload.exe" "$OutDir\setup_payload.pkg" `
        "SSStorage.exe" "$OutDir\SSStorage_inst.exe" `
        "Uninstall.exe" "$OutDir\Uninstall.exe"
    if ($LASTEXITCODE -ne 0) { throw "$Arch payload pack failed." }

    # Compile Setup resource (icon + compressed payload + requireAdministrator manifest + version info)
    Push-Location $OutDir
    try {
        & $Windres -I "..\..\src\res" "..\..\src\res\setup.rc" -O coff -o "setup_res.o"
        if ($LASTEXITCODE -ne 0) { throw "$Arch setup.rc failed." }
    } finally {
        Pop-Location
    }

    # Final single-file installer: SSStorage-Setup-<arch>.exe
    & $Cxx @CommonFlags @CommonDefs -Isrc src\setup\setup.cpp src\core\compress.cpp src\gui\i18n.cpp src\shell\context_menu.cpp `
        "$OutDir\setup_res.o" `
        -o "$OutDir\SSStorage-Setup-$Arch.exe" -municode -mwindows -static -s "-Wl,--gc-sections" `
        -lshell32 -lole32 -luuid -lcomctl32 -luxtheme -lgdi32 -ladvapi32
    if ($LASTEXITCODE -ne 0) { throw "$Arch SSStorage-Setup-$Arch.exe build failed." }

    Remove-Item -Force -ErrorAction SilentlyContinue `
        "$OutDir\SSStorage_inst.exe", "$OutDir\Uninstall.exe", `
        "$OutDir\ssstorage_portable_res.o", "$OutDir\ssstorage_res.o", `
        "$OutDir\uninstall_res.o", "$OutDir\setup_res.o", "$OutDir\setup_payload.pkg"
}

Build-Arch -Arch "x64" -Cxx $ClangX64 -Windres $WindresX64
Build-Arch -Arch "x86" -Cxx $ClangX86 -Windres $WindresX86
Remove-Item -Force -ErrorAction SilentlyContinue "build\pack_payload.exe", "build\test_core.exe"

Write-Host "[4/4] Build artifacts summary:" -ForegroundColor Green
$Artifacts = @(
    "build\x64\SSStorage-x64.exe",
    "build\x64\SSStorage-Setup-x64.exe",
    "build\x86\SSStorage-x86.exe",
    "build\x86\SSStorage-Setup-x86.exe"
)
foreach ($f in $Artifacts) {
    $item = Get-Item $f
    $kb = [math]::Round($item.Length / 1KB, 1)
    Write-Host ("  {0,-42} {1,8} KB" -f $f, $kb)
}

Write-Host "`nPE Machine Verification:" -ForegroundColor Cyan
foreach ($f in @("build\x64\SSStorage-Setup-x64.exe", "build\x86\SSStorage-Setup-x86.exe")) {
    $hdr = & $LlvmReadobj --file-headers $f | Select-String "Machine:"
    Write-Host "  $f -> $($hdr.Line.Trim())"
}
