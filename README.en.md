# SecureShardStorage (SSStorage)

[简体中文](README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Português](README.pt.md) | [Русский](README.ru.md) | [Español](README.es.md)

[![Version](https://img.shields.io/badge/version-0.5.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%2F%20x86-lightgrey.svg)](#)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C.svg)](#)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

**SecureShardStorage (SSStorage)** is a minimalist Windows utility for file sharding, compression, optional encryption, and Reed-Solomon fault-tolerant reconstruction. Built with native C++17 and Win32 APIs as a statically linked standalone executable with zero external runtime dependencies, it provides a clean flat monochrome GUI, a 7-Zip-style global Windows context menu (installer edition), and a scriptable CLI.

---

## Key Features

- **End-to-End Security Pipeline**: `Files/Folders -> TAR Packing -> Compression -> Optional Encryption -> CSX-AONT All-Or-Nothing Transform -> GF(2^8) Cauchy Reed-Solomon K-of-N Sharding`
- **Native Compression (Zero External Libraries)**: Uses Windows built-in `cabinet.dll` supporting **Standard (MSZIP / DEFLATE)**, **Fast (XPRESS-Huffman)**, **Max (LZMS)**, and **Store (TAR only)**
- **Flexible Encryption Modes**:
  - **None**: CSX-AONT + Reed-Solomon sharding only
  - **Password Encryption**: Pure C++17 **Argon2id** (verified against **RFC 9106** official test vectors) with three presets (Fast / Standard / High) + hardware-accelerated **AES-256-GCM** via Windows CNG, with archive metadata bound as AAD
  - **Single Key File (`*.ssskey`)**: Random 256-bit AES key bound to a 128-bit Key Set UUID
  - **Sharded Key Files (`*.ssskey.001` .. `*.ssskey.064`, 2–64 shares)**: **Shamir's Secret Sharing** over an independent $GF(2^8)$ field (`0x11B`) with independent $K_k$-of-$N_k$ threshold/total configuration, standalone key restoration, and directory integrity verification
- **Single-Shard 4 GB Guard**: Automatically checks the exact output shard size before writing to disk; if any single shard exceeds 4 GB, prompts the user to confirm before continuing (interactive prompt or `-y / --yes` in CLI)
- **Smart Discovery & Fault-Tolerant Restore**:
  - Automatically groups sibling `*.sss` shards by their 128-bit Archive UUID, supports multiple coexisting archive sets and cross-folder selection, skips corrupted shards, and verifies SHA-256 integrity
  - Strict Zip-Slip path-traversal protection during TAR extraction plus authenticated inner TAR SHA-256 verification
- **Dual Distribution (Native x64 & x86 Static Builds)**:
  - **Installer (`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`)**: Installs by default to `C:\Program Files\bg2foa-tools\SecureShardStorage` (32-bit: `Program Files (x86)\bg2foa-tools\SecureShardStorage`; browsing for a custom folder automatically appends `\bg2foa-tools\SecureShardStorage` whereas typing directly into the path box installs to the exact path entered), features a 10-language localized installer and uninstaller that automatically follow the Windows system UI language with no manual language-switch button, exits automatically when installation completes, registers the Windows cascading right-click menu **`SecureShardStorage`** (files, folders & folder backgrounds provide **Create Shards**, **Start Restoring Files**, and **Start Restoring Key** shortcuts that open the corresponding tab, import the selected path into Step 1, and auto-scan the folder; `.sss`, `.ssskey`, and `.ssskey.*` additionally support double-click open and verify/restore actions), **silently syncs all 10 right-click menu languages via `HKCU\Software\Classes\...` without UAC prompts** when switching UI language in the installed app (and refreshes Explorer automatically), and includes a standard Windows uninstaller with localized prompts that cleans HKLM/HKCU registry entries and shortcuts
  - **Portable (`SSStorage-x64.exe` / `SSStorage-x86.exe`)**: Single-file standalone binaries with architecture-tagged filenames and context-menu registration disabled
- **Minimalist Flat GUI, 10 Languages & Full CLI**: Clean monochrome Win32 interface (2:3 portrait layout, drag-and-drop support, live switching across 10 languages: Follow System, Simplified Chinese, Traditional Chinese, English, French, German, Japanese, Korean, Portuguese, Russian, and Spanish) alongside `split`, `restore`, `verify`, `keygen`, and `key-restore` CLI subcommands

---

## How It Works & Security Model

Rather than merely slicing files into raw chunks, SSStorage chains **safe archiving, compression, optional encryption, an All-Or-Nothing Transform (AONT), and erasure-coded sharding** into one end-to-end pipeline:

```text
Files / Folders
  --> 1. Safe TAR Packing --> 2. Native Compression --> 3. Optional Encryption
  --> 4. CSX-AONT Transform --> 5. Cauchy Reed-Solomon (K-of-N) Sharding
```

### 1. Pack First, Compress Second (TAR + `cabinet.dll`)
- **Single-stream efficiency**: Single files and nested folders are packed into one deterministic TAR byte stream before compression, preserving full compression context across the archive instead of resetting at shard boundaries.
- **Tamper & Zip-Slip protection**: Before extraction, SSStorage verifies an authenticated inner SHA-256 digest of the TAR stream and rejects absolute paths or `..` traversal entries (Zip-Slip protection).

### 2. Encryption & Key Protection Modes
- **Password mode (Argon2id + AES-256-GCM)**: Passwords are never used directly as raw keys. Instead, **Argon2id** (verified against RFC 9106; presets: Fast `16 MB, t=2, p=2`, Standard `64 MB, t=3, p=2`, High `256 MB, t=4, p=2`) derives a 256-bit key to resist GPU/ASIC brute-force attacks, followed by hardware-accelerated Windows CNG **AES-256-GCM** with archive header metadata bound as **AAD** (Additional Authenticated Data) so any tampering is rejected immediately.
- **Single Key File (`*.ssskey`)**: Generates a 256-bit AES key directly from the OS CSPRNG and binds it to a 128-bit Key Set UUID — ideal for storing the key separately from data shards.
- **Sharded Key Files (`*.ssskey.001` .. `.064`, Shamir's Secret Sharing over $K_k$-of-$N_k$)**: Splits the 256-bit key across an independent $GF(2^8)$ field (`0x11B`) into up to 64 key shares. Any $\ge K_k$ shares reconstruct the exact key via Lagrange interpolation, while fewer than $K_k$ shares reveal zero information about the key in the information-theoretic sense.

### 3. Why CSX-AONT (All-Or-Nothing Transform) Before Sharding?
- Plain Reed-Solomon sharding alone leaves fragments of the original bytes inside individual shards; an attacker holding a subset of shards could still inspect headers or partial plaintext structure.
- **CSX-AONT** applies a reversible chained mixing transform with an authenticated SHA-256 trailer over $GF(2^8)$. Because each step depends on prior blocks, **recovering fewer than $K$ valid shards (even $K-1$) cascades errors across the entire inverse transform**, making it impossible to extract any usable piece of the original archive below the threshold.

### 4. Cauchy Reed-Solomon $K$-of-$N$ Sharding & Fault Tolerance
- The CSX-AONT output is divided into $K$ equal-sized blocks, and an $GF(2^8)$ (`0x11D`) $K \times N$ **Cauchy matrix** generates $N$ output shards (the first $K$ are systematic data shards; the remaining $N-K$ are linear parity shards).
- **Any $K$ valid shards recover everything**: As long as at least $K$ intact shards survive, solving the linear system reconstructs the full payload losslessly — tolerating up to $N-K$ missing or corrupted shards.
- **Automatic corruption skipping**: Every shard carries an independent 32-byte SHA-256 trailer. During restore, damaged shards fail SHA-256 verification and are skipped automatically as long as at least $K$ valid shards remain.
- **Space & shard-size trade-off**: If the compressed/encrypted payload is $S$ bytes:
  - Total storage is roughly $\frac{N}{K} \cdot S$ (e.g., `3 / 5` uses ~1.67× storage and survives 2 lost shards; `4 / 7` uses ~1.75× storage and survives 3 lost shards).
  - Each shard is roughly $\frac{S}{K} + \text{header/trailer overhead}$ — **increasing $K$ makes individual shards smaller**, while decreasing $K$ increases per-shard size and peak restore memory.

### 5. Dual Thresholds ($K$ for Data, $K_k$ for Keys)
When Sharded Key Files are enabled, data shards and key shards have independent thresholds:
- **Two-factor separation**: Possessing $K$ data shards is useless without $K_k$ key shards, and holding $K_k$ key shards alone exposes no user data.
- **Flexible restore paths**: Reconstruct a standalone `.ssskey` first in the **Restore Key** tab (reusable across multiple archives), or pass `.ssskey.*` shards directly in the **Restore Files** tab for one-step decryption (SSStorage also saves the reconstructed `.ssskey` into the output folder automatically).

---

## File Format Overview

| Artifact | Extension | Description |
| :--- | :--- | :--- |
| Data Shards | `<name>.sss.001` .. `<name>.sss.255` | 128-byte fixed header (format version, 128-bit Archive UUID, $K/N$, nonce, KDF params, UTF-8 archive name) + RS payload + 32-byte SHA-256 trailer |
| Single Key File | `<name>.ssskey` | 64-byte fixed header (Key Set UUID, label) + 32-byte AES key + SHA-256 checksum |
| Key Shards | `<name>.ssskey.001` .. `<name>.ssskey.064` | 64-byte fixed header (Key Set UUID, $K_k/N_k$ (`2 ~ 64`), share index `share_x`) + 32-byte Shamir share + SHA-256 checksum |

> **Note**: Data sharding uses SSStorage's private $GF(2^8)$ Cauchy Reed-Solomon format (`0x11D`), while CSX-AONT and Shamir key sharing use the AES irreducible polynomial (`0x11B`). Shards are not cross-compatible with third-party sharding tools. To restore an archive encrypted with sharded keys, you must satisfy both data shard threshold $K$ and key shard threshold $K_k$.

---

## Project Structure

```text
SecureShardStorage/
├── build.ps1                 # One-command test + x64/x86 build & installer script
├── LICENSE                   # License (GPL-3.0)
├── README.md                 # Simplified Chinese documentation (default)
├── README.zh-TW.md           # Traditional Chinese documentation
├── README.en.md              # English documentation
├── README.fr.md              # French documentation
├── README.de.md              # German documentation
├── README.ja.md              # Japanese documentation
├── README.ko.md              # Korean documentation
├── README.pt.md              # Portuguese documentation
├── README.ru.md              # Russian documentation
├── README.es.md              # Spanish documentation
├── .gitignore                # Git ignore rules
├── src/
│   ├── main.cpp              # Entry point (GUI / CLI / elevated installer hook)
│   ├── core/                 # Core engine (compress, crypto, gf256, shard, format, pipeline)
│   ├── gui/                  # Flat monochrome Win32 UI (app, dialogs, i18n, theme)
│   ├── cli/                  # CLI subcommands (split, restore, verify, keygen, key-restore)
│   ├── shell/                # HKLM/HKCU context menu registration & 10-language sync (installer edition only)
│   ├── setup/                # Self-extracting installer, uninstaller & 10-language strings (setup, setup_i18n, uninstall)
│   ├── tools/                # LZMS package builder helper (pack_payload)
│   └── res/                  # Icon, manifests, and Windows resource scripts
├── tests/
│   └── test_core.cpp         # Crypto, compression, TAR, sharding, and E2E test suite
└── build/
    ├── x64/                  # 64-bit outputs (SSStorage-x64.exe / SSStorage-Setup-x64.exe)
    └── x86/                  # 32-bit outputs (SSStorage-x86.exe / SSStorage-Setup-x86.exe)
```

---

## Building & Testing

### Prerequisites

- Windows 10 / Windows 11
- **LLVM-MinGW (UCRT)** toolchain (`x86_64-w64-mingw32-clang++.exe` and `i686-w64-mingw32-clang++.exe`, along with `windres` and `llvm-readobj`)
  - Install `MartinStorsjo.LLVM-MinGW.UCRT` via WinGet, or set `LLVM_MINGW_BIN` to the toolchain's `bin` directory

### Build Commands

Run in PowerShell:

```powershell
# Build and run full unit + end-to-end tests, then build x64/x86 portable & installer artifacts
.\build.ps1

# Rebuild all binaries without running tests
.\build.ps1 -SkipTests
```

Outputs are placed in `build/x64/` and `build/x86/`:
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`: Self-extracting installers (install to `C:\Program Files\bg2foa-tools\SecureShardStorage` by default; installer and uninstaller are localized in 10 languages and automatically follow the Windows system UI language; supports `/S` silent mode and `/D=<path>` custom directory)
- `SSStorage-x64.exe` / `SSStorage-x86.exe`: Portable standalone executables with architecture-tagged filenames (no context-menu registration)

---

## CLI Usage

```powershell
# Show help
SSStorage.exe --help

# 1. Split a file with password encryption (Argon2id + AES-256-GCM)
SSStorage.exe split "D:\secret.pdf" -o "D:\out" -k 3 -n 5 --compress mszip --enc password --pass "YourStrongPass"

# Split a folder with sharded key files (independent 2-of-3 key shares)
SSStorage.exe split "D:\folder" -o "D:\out" -k 4 -n 7 --compress lzms --enc keyshards --kk 2 --nk 3

# When a single shard exceeds 4 GB, CLI prompts interactively; pass -y / --yes for unattended scripts
SSStorage.exe split "D:\huge.bin" -o "D:\out" -k 2 -n 3 --compress store -y

# 2. Restore by scanning a directory automatically
SSStorage.exe restore "D:\out" -o "D:\restored" --pass "YourStrongPass"

# One-step restore using raw key shards (.ssskey.*)
SSStorage.exe restore "D:\out" -o "D:\restored" --keys "D:\keys\folder.ssskey.001" "D:\keys\folder.ssskey.002"

# 3. Verify shard integrity and list discovered archive groups
SSStorage.exe verify "D:\out"

# 4. Standalone key generation and key shard reconstruction
SSStorage.exe keygen --shards-dir "D:\keys" --label backup --kk 3 --nk 5
SSStorage.exe key-restore "D:\keys" -o "D:\keys\backup.ssskey"

# 5. Context menu management & language sync (installer edition; --user targets HKCU without admin)
SSStorage.exe shell status
SSStorage.exe shell sync --lang ja-JP
SSStorage.exe shell install --user --lang en-US
SSStorage.exe shell uninstall --user
```

---

## Usage Notes

- **Choosing $K / N$ Presets**:
  - Everyday multi-drive / USB backups: `3 / 5` (survives 2 lost shards, ~1.67× size) or `4 / 7` (survives 3 lost shards, ~1.75× size).
  - Physical separation of data and keys: Use Sharded Key Files (e.g., `4 / 7` data shards + `2 / 3` key shards) stored across separate locations.
  - Very large files (> 4 GB): Prefer higher-$K$ presets such as `10 / 16` or `20 / 64` to keep each individual shard under FAT32's 4 GiB single-file limit and reduce peak restore RAM.
- **Restore Prerequisite**: The selected output folder must already exist before restoring files or keys (SSStorage will not auto-create missing output directories). Corrupted shards are skipped automatically as long as at least $K$ intact shards remain.
- **Backward Compatibility**: `0.5.1` keeps binary format version `kFormatVersion = 1` and is fully compatible with `*.sss` and `*.ssskey` files created in `v0.1.0`, `v0.2.0`, `v0.2.1`, `v0.2.2`, `0.3.0`, `0.3.1`, `0.3.2`, `0.4.0`, `0.4.1`, and `0.5.0`.

---

## License & Disclaimer

This project is free software licensed under the **GNU General Public License v3.0 (GPLv3)**. See [LICENSE](LICENSE) for the full legal text.

- **Permitted**: Free use, copying, modification, and redistribution, including commercial use.
- **Required**: Conveying original or modified/derivative works requires retaining the copyright notice and GPLv3 license text, making the complete corresponding source code available, and licensing derivative works under **GPLv3** as well (copyleft).

**Disclaimer**: This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. Always verify reconstruction on copies before relying on sharded archives for critical data. The author assumes no liability for data loss, lost keys, or hardware failures.
