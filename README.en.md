# SecureShardStorage (SSStorage)

[简体中文](README.md) | [English](README.en.md)

[![Version](https://img.shields.io/badge/version-v0.2.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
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
  - **Installer (`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`)**: Installs to `C:\Program Files\SecureShardStorage` (`Program Files (x86)` on 32-bit), registers the global HKLM cascading right-click menu, and includes a standard Windows uninstaller
  - **Portable (`SSStorage-x64.exe` / `SSStorage-x86.exe`)**: Single-file standalone binaries with architecture-tagged filenames and context-menu registration disabled
- **Minimalist Flat GUI & Full CLI**: Clean monochrome Win32 interface (2:3 portrait layout, drag-and-drop support) alongside `split`, `restore`, `verify`, `keygen`, and `key-restore` CLI subcommands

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
├── README.en.md              # English documentation
├── .gitignore                # Git ignore rules
├── src/
│   ├── main.cpp              # Entry point (GUI / CLI / elevated installer hook)
│   ├── core/                 # Core engine (compress, crypto, gf256, shard, format, pipeline)
│   ├── gui/                  # Flat monochrome Win32 UI (app, dialogs, theme)
│   ├── cli/                  # CLI subcommands (split, restore, verify, keygen, key-restore)
│   ├── shell/                # Global HKLM Explorer context menu (installer edition only)
│   ├── setup/                # Self-extracting installer & uninstaller (setup, uninstall)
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
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`: Self-extracting installers (install to `C:\Program Files\SecureShardStorage`; supports `/S` silent mode and `/D=<path>` custom directory)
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
```

---

## Usage Notes

- **Large Shard Size (> 4 GB)**: Individual shards larger than 4 GB cannot be stored on FAT32 drives and increase peak RAM usage during reconstruction. For very large files, consider reducing $K$ or adjusting your $K/N$ ratio.
- **Backward Compatibility**: `v0.2.1` keeps binary format version `kFormatVersion = 1` and is fully compatible with `*.sss` and `*.ssskey` files created in `v0.1.0` and `v0.2.0`.

---

## License & Disclaimer

This project is free software licensed under the **GNU General Public License v3.0 (GPLv3)**. See [LICENSE](LICENSE) for the full legal text.

- **Permitted**: Free use, copying, modification, and redistribution, including commercial use.
- **Required**: Conveying original or modified/derivative works requires retaining the copyright notice and GPLv3 license text, making the complete corresponding source code available, and licensing derivative works under **GPLv3** as well (copyleft).

**Disclaimer**: This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. Always verify reconstruction on copies before relying on sharded archives for critical data. The author assumes no liability for data loss, lost keys, or hardware failures.
