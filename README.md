# SecureShardStorage (SSStorage)

[简体中文](README.md) | [English](README.en.md)

[![Version](https://img.shields.io/badge/version-v0.2.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%2F%20x86-lightgrey.svg)](#)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C.svg)](#)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

**SecureShardStorage（简称 SSStorage）** 是一款面向 Windows 平台的极简黑白扁平化文件分片、压缩、可选加密与 Reed-Solomon 容错重建工具。基于原生 C++17 与 Win32 API 静态编译，单文件无外部运行库依赖，同时提供图形界面（GUI）、类似 7-Zip 的全局 Windows 右键菜单以及可扩展命令行（CLI）。

---

## 核心特性

- **完整安全分片管线**：`文件/文件夹 → TAR 打包 → 压缩 → 可选加密 → CSX-AONT 全有或全无变换 → GF(2^8) Cauchy Reed-Solomon K-of-N 分片`
- **原生高压缩**：直接调用 Windows 内置 `cabinet.dll`，零第三方库依赖，支持 **标准（MSZIP / DEFLATE）**、**快速（XPRESS-Huffman）**、**高压缩率（LZMS）** 与 **不压缩（仅 TAR 打包）**
- **多模式可选加密**：
  - **不加密**：仅执行 CSX-AONT 与 Reed-Solomon 分片
  - **传统密码加密**：纯 C++17 实现并通过 **RFC 9106** 官方测试向量验证的 **Argon2id**（支持快速 / 标准 / 高强度三档参数）+ Windows CNG 硬件加速 **AES-256-GCM**，AAD 绑定归档元数据防篡改
  - **单一密钥文件（`*.ssskey`）**：随机 256-bit AES 密钥绑定 Key Set UUID
  - **分片密钥文件（`*.ssskey.001` ~，2 ~ 64 片）**：基于独立有限域 $GF(2^8)$（多项式 `0x11B`）的 **Shamir 秘密共享**，支持与主数据独立配置阈值与总数，并支持单独重建密钥及目录完整性校验
- **单分片超 4 GB 保护**：分片写入磁盘前自动校验单分片文件大小，当单片超过 4 GB 时弹出提示交由用户决定是否继续（CLI 支持交互确认或 `-y / --yes`）
- **智能检索与容错重建**：
  - 右键任意 `*.sss` 分片或扫描目录时，按文件头内 128-bit Archive UUID 自动归组，支持多组共存、跨目录聚合、自动跳过损坏分片与完整性校验
  - 严格拦截 Zip-Slip 路径穿越与 TAR 载荷 SHA-256 校验
- **双发行形态（x64 / x86 原生静态编译）**：
  - **安装版（`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`）**：默认安装至 `C:\Program Files\SecureShardStorage`（32 位为 `Program Files (x86)`），提供 7-Zip 风格全局 HKLM 级联右键菜单及标准系统卸载程序
  - **免安装独立版（`SSStorage-x64.exe` / `SSStorage-x86.exe`）**：单文件便携运行，不含右键菜单注册逻辑
- **极简扁平化 GUI 与完整 CLI**：黑白为主、少量蓝/红点缀的扁平化界面（宽 2: 长 3 竖屏比例，支持直接拖拽文件/文件夹到窗口），并内置 `split` / `restore` / `verify` / `keygen` / `key-restore` 命令行接口

---

## 文件格式说明

| 文件类型 | 扩展名规范 | 说明 |
| :--- | :--- | :--- |
| 数据分片 | `<名称>.sss.001` ~ `<名称>.sss.255` | 128B 固定文件头（含版本号、128-bit Archive UUID、K/N、Nonce、KDF 参数、归档名 UTF-8）+ RS 载荷 + 32B SHA-256 尾部校验 |
| 单一密钥文件 | `<名称>.ssskey` | 64B 固定文件头（含 Key Set UUID、标签）+ 32B 密钥载荷 + SHA-256 校验 |
| 密钥分片文件 | `<名称>.ssskey.001` ~ `<名称>.ssskey.064` | 64B 固定文件头（含 Key Set UUID、$K_k / N_k$（`2 ~ 64`）、分片序号 `share_x`）+ 32B Shamir 份额 + SHA-256 校验 |

> **说明**：$GF(2^8)$ Reed-Solomon 分片采用本工具私有格式（多项式 `0x11D`），CSX-AONT 与 Shamir 密钥共享采用独立 AES 域多项式 `0x11B`，不与其他第三方分片工具格式互通。分片前后请确保同时满足数据分片阈值 $K$ 与密钥分片阈值 $K_k$（若启用密钥分片加密）。

---

## 目录结构

```text
SecureShardStorage/
├── build.ps1                 # 一键单元测试 + x64/x86 编译打包脚本
├── LICENSE                   # 许可证（GPL-3.0）
├── README.md                 # 中文说明文档（默认）
├── README.en.md              # 英文说明文档
├── .gitignore                # Git 忽略规则
├── src/
│   ├── main.cpp              # 程序入口（GUI / CLI / 静默安装回调）
│   ├── core/                 # 核心算法与格式库（compress / crypto / gf256 / shard / format / pipeline）
│   ├── gui/                  # 极简扁平化 Win32 界面（app / dialogs / theme）
│   ├── cli/                  # 命令行模块（split / restore / verify / keygen / key-restore）
│   ├── shell/                # 全局 HKLM 右键菜单注册（仅安装版编译）
│   ├── setup/                # 自解压安装包与卸载程序（setup / uninstall）
│   ├── tools/                # 安装包载荷压缩工具（pack_payload）
│   └── res/                  # 图标、清单（Manifest）与版本资源（.rc）
├── tests/
│   └── test_core.cpp         # 密码学、压缩、TAR、分片与端到端集成测试套件
└── build/
    ├── x64/                  # 64 位产物（SSStorage-x64.exe / SSStorage-Setup-x64.exe）
    └── x86/                  # 32 位产物（SSStorage-x86.exe / SSStorage-Setup-x86.exe）
```

---

## 编译与测试

### 环境要求

- Windows 10 / Windows 11
- **LLVM-MinGW (UCRT)** 工具链（`x86_64-w64-mingw32-clang++.exe` 与 `i686-w64-mingw32-clang++.exe`，以及对应的 `windres` 和 `llvm-readobj`）
  - 可通过 WinGet 安装 `MartinStorsjo.LLVM-MinGW.UCRT`，或手动设置环境变量 `LLVM_MINGW_BIN` 指向其 `bin` 目录

### 构建命令

在 PowerShell 中执行：

```powershell
# 完整运行单元测试与端到端集成测试，并构建 x64 / x86 免安装版与安装包
.\build.ps1

# 跳过测试，仅快速重编全部产物
.\build.ps1 -SkipTests
```

编译完成后在 `build/x64/` 与 `build/x86/` 下生成：
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`：自解压安装包（默认安装至 `C:\Program Files\SecureShardStorage`，支持静默参数 `/S` 及自定义目录 `/D=<路径>`）
- `SSStorage-x64.exe` / `SSStorage-x86.exe`：免安装便携版（文件名含架构标识，不含右键菜单注册能力）

---

## 命令行用法（CLI）

`SSStorage.exe` 保留完整的命令行子命令，便于脚本化与自动化调用：

```powershell
# 查看帮助
SSStorage.exe --help

# 1. 分片打包（支持 -k / -n、压缩方式、可选加密）
SSStorage.exe split "D:\secret.pdf" -o "D:\out" -k 3 -n 5 --compress mszip --enc password --pass "YourStrongPass"

# 分片密钥文件加密（独立 2-of-3 密钥分片）
SSStorage.exe split "D:\folder" -o "D:\out" -k 4 -n 7 --compress lzms --enc keyshards --kk 2 --nk 3

# 若单片超过 4 GB，命令行会交互询问是否继续；自动化脚本可加 -y / --yes 跳过确认
SSStorage.exe split "D:\huge.bin" -o "D:\out" -k 2 -n 3 --compress store -y

# 2. 自动扫描目录或指定分片文件重建
SSStorage.exe restore "D:\out" -o "D:\restored" --pass "YourStrongPass"

# 使用分片密钥一步重建
SSStorage.exe restore "D:\out" -o "D:\restored" --keys "D:\keys\folder.ssskey.001" "D:\keys\folder.ssskey.002"

# 3. 校验目录分片完整性并列出归档分组
SSStorage.exe verify "D:\out"

# 4. 独立生成密钥 / 重建分片密钥
SSStorage.exe keygen --shards-dir "D:\keys" --label backup --kk 3 --nk 5
SSStorage.exe key-restore "D:\keys" -o "D:\keys\backup.ssskey"
```

---

## 使用提示

- **单分片大小**：单分片超过 4 GB 会影响 FAT32 U 盘/移动硬盘存储并增加内存峰值；面对超大文件建议增大总分片数或适当调小最小恢复数 $K$。
- **版本兼容**：`v0.2.1` 沿用 `kFormatVersion = 1` 分片文件格式，与 `v0.1.0` / `v0.2.0` 生成的 `.sss` / `.ssskey` 文件完全兼容。

---

## 许可证与免责声明

本项目采用 **GNU General Public License v3.0（GPLv3）** 开源发布，详见 [LICENSE](LICENSE)：

- **允许**：自由使用、复制、修改、分发，包括商业用途。
- **要求**：分发原版或修改后的衍生版本时，必须保留原版权声明与 GPLv3 许可文本，提供对应的完整源代码，且衍生作品同样采用 **GPLv3** 协议开源。

**免责声明**：本软件按“现状（AS-IS）”提供，不附带任何明示或默示的担保（包括但不限于适销性或特定用途适用性担保）。请在正式用于重要数据分片与加密前自行在副本数据上完成恢复验证，作者不对任何数据丢失、密钥遗失或硬件故障造成的损失承担责任。
