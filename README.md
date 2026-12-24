# SecureShardStorage (SSStorage)

[简体中文](README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Português](README.pt.md) | [Русский](README.ru.md) | [Español](README.es.md)

[![Version](https://img.shields.io/badge/version-0.5.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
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
  - **安装版（`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`）**：默认安装至 `C:\Program Files\bg2foa-tools\SecureShardStorage`（32 位为 `Program Files (x86)\bg2foa-tools\SecureShardStorage`；通过浏览文件夹选择自定义目录时自动定位至 `自定义目录\bg2foa-tools\SecureShardStorage`，手动在输入框修改路径时按输入路径原样安装），安装程序与卸载程序内置 10 种语言本地化并默认跟随 Windows 系统界面语言自动显示（无手动切换语言按钮），安装完成后自动退出，内置 Windows 级联右键菜单「SecureShardStorage」（任意文件、文件夹及文件夹空白背景二级菜单均提供「开始创建分片」「开始重建文件」「开始重建密钥」三项快捷入口，点击重建入口可直接打开对应页签、导入所选路径并自动检索同目录分片；`.sss` / `.ssskey` / `.ssskey.*` 另支持双击打开与对应校验/重建菜单项），支持界面切换语言时通过当前用户注册表（`HKCU\Software\Classes\...`）**无 UAC 提权静默同步**右键菜单 10 语言文案并即时刷新资源管理器，以及标准系统卸载程序（卸载提示同步跟随系统语言本地化，并同步清理 HKLM 与 HKCU 注册表项及快捷方式）
  - **免安装独立版（`SSStorage-x64.exe` / `SSStorage-x86.exe`）**：单文件便携运行，不含右键菜单注册逻辑
- **极简扁平化 GUI、多语言与完整 CLI**：黑白为主、少量蓝/红点缀的扁平化界面（宽 2: 长 3 竖屏比例，支持直接拖拽文件/文件夹到窗口，支持跟随系统及简体中文、繁體中文、English、Français、Deutsch、日本語、한국어、Português、Русский、Español 共 10 种语言实时切换），并内置 `split` / `restore` / `verify` / `keygen` / `key-restore` 命令行接口

---

## 工作原理与安全模型

SSStorage 并不是简单地把文件“切成几块”，而是将**安全归档、可选加密、全有或全无变换（AONT）与纠删码分片**串接为一条完整的数据处理管线：

```text
文件 / 文件夹
  ──► 1. 安全 TAR 打包 ──► 2. 原生压缩 ──► 3. 可选加密
  ──► 4. CSX-AONT 变换 ──► 5. Cauchy Reed-Solomon (K-of-N) 分片
```

各核心环节的原理如下：

### 1. 先打包再压缩（TAR + `cabinet.dll`）
- **统一数据流**：无论输入是单个大文件还是包含多层子目录的文件夹，先打包成单一确定的 TAR 字节流再整体压缩。这样不会因为分片切分边界破坏压缩上下文，从而获得更高的压缩率。
- **防路径穿越与完整性认证**：还原前先校验解密/解压后的内层 SHA-256 摘要，并在解包时严格拦截绝对路径和 `..` 路径穿越（Zip-Slip 防护），避免恶意或损坏归档覆盖输出目录之外的文件。

### 2. 三种加密模式如何保护密钥与数据
- **传统密码加密（Argon2id + AES-256-GCM）**：密码不会直接用作密钥，而是通过通过 RFC 9106 测试向量验证的 **Argon2id** 内存硬函数（默认 `64 MB, t=3, p=2`；高强度 `256 MB, t=4, p=2`）派生出 256-bit 密钥，大幅提高 GPU/ASIC 离线爆破成本；随后使用 Windows CNG 硬件加速的 **AES-256-GCM** 加密，并将归档头关键元数据绑定为 **AAD（附加认证数据）**，任何对文件头或密文的篡改都会在解密时立即被检测并拒绝。
- **单一密钥文件（`*.ssskey`）**：由系统密码学随机数生成器（CSPRNG）直接生成 256-bit AES 密钥，无需记忆口令，适合将 `.ssskey` 单独存放在安全介质中。
- **分片密钥文件（Shamir 秘密共享，$K_k$-of-$N_k$）**：将 256-bit 主密钥在独立有限域 $GF(2^8)$（多项式 `0x11B`）上拆分为 $N_k$ 个密钥分片（最多 64 片）。
  - 任意收集到 $\ge K_k$ 个密钥分片，即可通过拉格朗日插值无损还原出完全相同的 256-bit 密钥；
  - 持有的密钥分片少于 $K_k$ 个时，在**信息论意义上**无法获得关于原始密钥的任何有效信息。

### 3. 为什么在分片前必须做 CSX-AONT（全有或全无变换）？
- 如果直接把普通明文或未混淆数据送入 Reed-Solomon 分片，每个分片中仍然保留原始数据的局部片段——攻击者只要拿到部分分片，就可能拼凑出文件头、文本片段或部分明文结构。
- **CSX-AONT** 在 $GF(2^8)$ 上对每个数据块执行带链式反馈与 SHA-256 尾块的可逆混合变换。它的核心特性是**“全有或全无（All-Or-Nothing）”**：只有当绝大部分数据块（即至少凑齐阈值 $K$ 个有效分片）都存在时，反变换才能正确推进；**只要缺少哪怕 1 个有效分片（仅拿到 $K-1$ 片），反变换就会连锁失效，无法还原出原始数据的任何可用片段**。

### 4. Cauchy Reed-Solomon $K$-of-$N$ 分片与容错计算
- 完成 CSX-AONT 后，数据被切分为 $K$ 个等长块，并在有限域 $GF(2^8)$（多项式 `0x11D`）上通过 $K \times N$ 的 **Cauchy 矩阵** 计算生成 $N$ 个分片（`.sss.001` ~ `.sss.NNN`）。
- **任意 $K$ 片即可重建**：前 $K$ 个分片是原始数据块，后 $N-K$ 个分片是线性冗余校验块；只要剩余完好分片数 $\ge K$，就能通过解线性方程组无损重建全部数据，最多容忍 $N-K$ 个分片同时丢失或损坏。
- **自动跳过损坏分片**：每个分片文件尾部都附带独立的 32 字节 SHA-256 校验值。重建时程序会逐片验签并自动跳过校验失败的损坏分片，只要完好分片仍不少于 $K$ 片即可正常恢复。
- **空间与单片大小直觉**：设压缩/加密后的净载荷大小为 $S$，则：
  - 总存储空间约为 $\frac{N}{K} \cdot S$（例如 `3 / 5` 约占用 1.67 倍空间，容忍丢 2 片；`4 / 7` 约占用 1.75 倍空间，容忍丢 3 片）；
  - 单个分片大小约为 $\frac{S}{K} + \text{头部与校验开销}$——**增大 $K$ 会显著减小单片体积**，反之减小 $K$ 会增大单片体积与重建内存占用。

### 5. 双阈值分离（数据 $K$ 与密钥 $K_k$）与典型部署
启用「分片密钥文件」模式时，数据分片与密钥分片拥有完全独立的两个阈值：
- **安全隔离**：即使攻击者同时拿到多份存储介质并凑齐了 $K$ 个数据分片，若未拿到至少 $K_k$ 个密钥分片，依然无法解密；反之，单独保管在异地或离线介质上的密钥分片本身不包含任何用户数据。
- **两种恢复路径**：
  1. **独立重建密钥**：先凑齐 $K_k$ 个 `.ssskey.*` 分片，在「重建密钥」页签中还原出完整 `.ssskey` 文件（可复用于多份归档）；
  2. **一步重建文件**：在「重建文件」页签直接提供 `.ssskey.*` 分片目录，程序在内存中完成密钥重建并直接解密归档，同时自动在输出目录保存重建好的 `.ssskey` 文件备用。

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
├── README.md                 # 简体中文说明文档（默认）
├── README.zh-TW.md           # 繁體中文说明文档
├── README.en.md              # 英文说明文档
├── README.fr.md              # 法文说明文档
├── README.de.md              # 德文说明文档
├── README.ja.md              # 日文说明文档
├── README.ko.md              # 韩文说明文档
├── README.pt.md              # 葡萄牙文说明文档
├── README.ru.md              # 俄文说明文档
├── README.es.md              # 西班牙文说明文档
├── .gitignore                # Git 忽略规则
├── src/
│   ├── main.cpp              # 程序入口（GUI / CLI / 静默安装回调）
│   ├── core/                 # 核心算法与格式库（compress / crypto / gf256 / shard / format / pipeline）
│   ├── gui/                  # 极简扁平化 Win32 界面（app / dialogs / i18n / theme）
│   ├── cli/                  # 命令行模块（split / restore / verify / keygen / key-restore）
│   ├── shell/                # HKLM/HKCU 右键菜单注册与 10 语言静默同步（仅安装版编译）
│   ├── setup/                # 自解压安装包、卸载程序及 10 语言词条（setup / setup_i18n / uninstall）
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
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`：自解压安装包（默认安装至 `C:\Program Files\bg2foa-tools\SecureShardStorage`，安装程序与卸载程序支持 10 语言并默认跟随 Windows 系统界面语言自动显示，支持静默参数 `/S` 及自定义目录 `/D=<路径>`）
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

# 5. 右键菜单管理与语言同步（仅安装版，--user 表示仅操作当前用户 HKCU，无需管理员权限）
SSStorage.exe shell status
SSStorage.exe shell sync --lang ja-JP
SSStorage.exe shell install --user --lang en-US
SSStorage.exe shell uninstall --user
```

---

## 使用提示

- **阈值方案选型**：
  - 日常本地/多 U 盘备份：推荐 `3 / 5`（允许丢失 2 份，总空间约 1.67×）或 `4 / 7`（允许丢失 3 份，总空间约 1.75×）。
  - 密钥与数据物理分离：推荐启用「分片密钥文件」（如数据 `4 / 7` + 密钥 `2 / 3`），将数据分片与密钥分片分散存放在不同地点。
  - 超大文件分片（接近或超过 4 GB）：优先选择 `10 / 16` 或 `20 / 64` 等高 $K$ 方案以压缩单片体积，避免单分片超过 FAT32 文件系统的 4 GiB 单文件上限并降低重建内存峰值。
- **恢复前提**：重建文件与重建密钥时，所选输出目录必须已存在（程序不会自动创建不存在的输出目录），重建过程会自动跳过损坏分片并校验内层数据完整性。
- **版本兼容**：`0.5.1` 沿用 `kFormatVersion = 1` 分片文件格式，与 `v0.1.0` / `v0.2.0` / `v0.2.1` / `v0.2.2` / `0.3.0` / `0.3.1` / `0.3.2` / `0.4.0` / `0.4.1` / `0.5.0` 生成的 `.sss` / `.ssskey` 文件完全兼容。

---

## 许可证与免责声明

本项目采用 **GNU General Public License v3.0（GPLv3）** 开源发布，详见 [LICENSE](LICENSE)：

- **允许**：自由使用、复制、修改、分发，包括商业用途。
- **要求**：分发原版或修改后的衍生版本时，必须保留原版权声明与 GPLv3 许可文本，提供对应的完整源代码，且衍生作品同样采用 **GPLv3** 协议开源。

**免责声明**：本软件按“现状（AS-IS）”提供，不附带任何明示或默示的担保（包括但不限于适销性或特定用途适用性担保）。请在正式用于重要数据分片与加密前自行在副本数据上完成恢复验证，作者不对任何数据丢失、密钥遗失或硬件故障造成的损失承担责任。
