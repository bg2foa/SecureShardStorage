# SecureShardStorage (SSStorage)

[简体中文](README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Português](README.pt.md) | [Русский](README.ru.md) | [Español](README.es.md)

[![Version](https://img.shields.io/badge/version-0.5.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%2F%20x86-lightgrey.svg)](#)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C.svg)](#)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

**SecureShardStorage（簡稱 SSStorage）** 是一款面向 Windows 平台的極簡黑白扁平化檔案分片、壓縮、可選加密與 Reed-Solomon 容錯重建工具。以原生 C++17 與 Win32 API 靜態編譯，單一執行檔無外部執行庫相依，同時提供圖形介面（GUI，支援跟隨系統與简体中文、繁體中文、English、Français、Deutsch、日本語、한국어、Português、Русский、Español 共 10 種語言即時切換）、類似 7-Zip 的全域 Windows 右鍵選單以及可擴展命令列（CLI）。

---

## 核心特性

- **完整安全分片管線**：`檔案 / 資料夾 → TAR 封裝 → 壓縮 → 可選加密 → CSX-AONT 全有或全無轉換 → GF(2^8) Cauchy Reed-Solomon K-of-N 分片`
- **原生高壓縮**：直接呼叫 Windows 內建的 `cabinet.dll`，零第三方程式庫相依，支援 **標準（MSZIP / DEFLATE）**、**快速（XPRESS-Huffman）**、**高壓縮率（LZMS）** 與 **不壓縮（僅 TAR 打包）**
- **多模式可選加密**：
  - **不加密**：僅執行 CSX-AONT 與 Reed-Solomon 分片
  - **傳統密碼加密**：純 C++17 實作並通過 **RFC 9106** 官方測試向量驗證的 **Argon2id**（支援快速 / 標準 / 高強度三檔參數）+ Windows CNG 硬體加速 **AES-256-GCM**，AAD 繫結歸檔中繼資料防篡改
  - **單一金鑰檔案（`*.ssskey`）**：隨機 256 位元 AES 金鑰繫結 Key Set UUID
  - **分片金鑰檔案（`*.ssskey.001` ~，2 ~ 64 片）**：基於獨立有限體 $GF(2^8)$（多項式 `0x11B`）的 **Shamir 秘密共享**，支援與主資料獨立設定門檻與總數，並支援單獨重建金鑰及目錄完整性驗證
- **單片超過 4 GB 保護**：分片寫入磁碟前自動檢查單個分片檔案大小，當單片超過 4 GB 時彈出提示交由使用者決定是否繼續（CLI 支援互動確認或 `-y / --yes`）
- **智慧搜尋與容錯重建**：
  - 右鍵任意 `*.sss` 分片或掃描目錄時，依檔案標頭內 128 位元 Archive UUID 自動分組，支援多組共存、跨目錄彙整、自動跳過損壞分片與完整性驗證
  - 嚴格攔截 Zip-Slip 路徑穿越與 TAR 酬載 SHA-256 檢查碼驗證
- **雙發行形態（x64 / x86 原生靜態編譯）**：
  - **安裝版（`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`）**：預設安裝至 `C:\Program Files\bg2foa-tools\SecureShardStorage`（32 位元為 `Program Files (x86)\bg2foa-tools\SecureShardStorage`；透過瀏覽資料夾選擇自訂目錄時自動定位至 `自訂目錄\bg2foa-tools\SecureShardStorage`，手動於輸入框修改路徑時依輸入路徑原樣安裝），安裝程式與解除安裝程式內建 10 國語言在地化並預設跟隨 Windows 系統介面語言自動顯示（無手動切換語言按鈕），安裝完成後自動結束，內建 Windows 階層右鍵選單「SecureShardStorage」（任意檔案、資料夾及資料夾空白背景的子選單均提供「建立分片」「開始重建檔案」「開始重建金鑰」三個快捷入口，點選重建入口可直接開啟對應頁籤、匯入所選路徑並自動搜尋同目錄分片；`.sss` / `.ssskey` / `.ssskey.*` 另支援按兩下開啟與對應驗證/重建項目），並支援於介面切換語言時透過目前使用者登錄檔（`HKCU\Software\Classes\...`）**無 UAC 提權靜默同步**右鍵選單 10 國語言文案並即時重新整理檔案總管，以及標準系統解除安裝程式（解除安裝提示同步跟隨系統語言在地化，並同步清除 HKLM 與 HKCU 登錄項目及捷徑）
  - **免安裝獨立版（`SSStorage-x64.exe` / `SSStorage-x86.exe`）**：單檔案可攜執行，不含右鍵選單註冊邏輯
- **極簡扁平化多語系 GUI 與完整 CLI**：黑白為主、少量藍/紅點綴的扁平化介面（寬 2: 長 3 直式比例，支援直接拖曳檔案/資料夾至視窗，支援跟隨系統與简体中文、繁體中文、English、Français、Deutsch、日本語、한국어、Português、Русский、Español 共 10 種語言即時切換），並內建 `split` / `restore` / `verify` / `keygen` / `key-restore` 命令列介面

---

## 運作原理與安全模型

SSStorage 並不是單純地把檔案「切成幾塊」，而是將**安全歸檔、可選加密、全有或全無轉換（AONT）與糾刪碼分片**串接為一條完整的資料處理管線：

```text
檔案 / 資料夾
  ──► 1. 安全 TAR 打包 ──► 2. 原生壓縮 ──► 3. 可選加密
  ──► 4. CSX-AONT 轉換 ──► 5. Cauchy Reed-Solomon (K-of-N) 分片
```

各核心環節的原理如下：

### 1. 先打包再壓縮（TAR + `cabinet.dll`）
- **統一資料流**：無論輸入是單一大檔案還是包含多層子目錄的資料夾，先打包成單一確定性 TAR 位元組流再整體壓縮。如此不會因分片切分邊界破壞壓縮上下文，進而獲得更高的壓縮率。
- **防路徑穿越與完整性認證**：還原前先驗證解密/解壓後的內層 SHA-256 摘要，並在解包時嚴格攔截絕對路徑與 `..` 路徑穿越（Zip-Slip 防護），避免惡意或損壞的歸檔覆寫輸出目錄之外的檔案。

### 2. 三種加密模式如何保護金鑰與資料
- **傳統密碼加密（Argon2id + AES-256-GCM）**：密碼不會直接作為金鑰使用，而是通過 RFC 9106 測試向量驗證的 **Argon2id** 記憶體硬函式（預設 `64 MB, t=3, p=2`；高強度 `256 MB, t=4, p=2`）衍生出 256 位元金鑰，大幅提高 GPU/ASIC 離線暴力破解成本；接著以 Windows CNG 硬體加速的 **AES-256-GCM** 加密，並將歸檔標頭關鍵中繼資料繫結為 **AAD（附加驗證資料）**，任何對檔案標頭或密文的篡改都會在解密時立即被偵測並拒絕。
- **單一金鑰檔案（`*.ssskey`）**：由系統密碼學隨機數產生器（CSPRNG）直接生成 256 位元 AES 金鑰，無需記憶密碼片語，適合將 `.ssskey` 單獨存放於安全儲存媒體中。
- **分片金鑰檔案（Shamir 秘密共享，$K_k$-of-$N_k$）**：將 256 位元主金鑰在獨立有限體 $GF(2^8)$（多項式 `0x11B`）上拆分為 $N_k$ 個金鑰分片（最多 64 片）。
  - 任意收集到 $\ge K_k$ 個金鑰分片，即可透過拉格朗日插值無損還原出完全相同的 256 位元金鑰；
  - 持有的金鑰分片少於 $K_k$ 個時，在**資訊理論意義上**無法獲得關於原始金鑰的任何有效資訊。

### 3. 為什麼在分片前必須執行 CSX-AONT（全有或全無轉換）？
- 如果直接將一般明文或未混淆資料送入 Reed-Solomon 分片，每個分片中仍保留原始資料的局部片段——攻擊者只要拿到部分分片，就可能拼湊出檔案標頭、文字片段或部分明文結構。
- **CSX-AONT** 在 $GF(2^8)$ 上對每個資料區塊執行具鏈式回饋與 SHA-256 尾區塊的可逆混合轉換。其核心特性為**「全有或全無（All-Or-Nothing）」**：只有當絕大多數資料區塊（即至少湊齊門檻 $K$ 個有效分片）都存在時，反轉換才能正確推進；**只要缺少哪怕 1 個有效分片（僅取得 $K-1$ 片），反轉換就會連鎖失效，無法還原出原始資料的任何可用片段**。

### 4. Cauchy Reed-Solomon $K$-of-$N$ 分片與容錯計算
- 完成 CSX-AONT 後，資料被切分為 $K$ 個等長區塊，並在有限體 $GF(2^8)$（多項式 `0x11D`）上透過 $K \times N$ 的 **Cauchy 矩陣** 計算產生 $N$ 個分片（`.sss.001` ~ `.sss.NNN`）。
- **任意 $K$ 片即可重建**：前 $K$ 個分片是原始資料區塊，後 $N-K$ 個分片是線性冗餘校驗區塊；只要剩餘完好分片數 $\ge K$，就能透過解線性方程組無損重建全部資料，最多容忍 $N-K$ 個分片同時遺失或損壞。
- **自動跳過損壞分片**：每個分片檔尾皆附有獨立的 32 位元組 SHA-256 檢查碼。重建時程式會逐片驗證並自動跳過驗證失敗的損壞分片，只要完好分片仍不少於 $K$ 片即可正常恢復。
- **空間與單片大小直覺**：設壓縮/加密後的淨酬載大小為 $S$，則：
  - 總儲存空間約為 $\frac{N}{K} \cdot S$（例如 `3 / 5` 約佔用 1.67 倍空間，容忍遺失 2 片；`4 / 7` 約佔用 1.75 倍空間，容忍遺失 3 片）；
  - 單個分片大小約為 $\frac{S}{K} + \text{標頭與驗證開銷}$——**增大 $K$ 會顯著縮小單片體積**，反之減小 $K$ 會增加單片體積與重建記憶體佔用。

### 5. 雙門檻分離（資料 $K$ 與金鑰 $K_k$）與典型部署
啟用「分片金鑰檔案」模式時，資料分片與金鑰分片擁有完全獨立的兩個門檻：
- **安全隔離**：即使攻擊者同時取得多份儲存媒體並湊齊了 $K$ 個資料分片，若未取得至少 $K_k$ 個金鑰分片，依然無法解密；反之，單獨保管於異地或離線媒體上的金鑰分片本身不包含任何使用者資料。
- **兩種復原路徑**：
  1. **獨立重建金鑰**：先湊齊 $K_k$ 個 `.ssskey.*` 分片，在「重建金鑰」頁籤中還原出完整 `.ssskey` 檔案（可重複用於多份歸檔）；
  2. **一步重建檔案**：在「重建檔案」頁籤直接提供 `.ssskey.*` 分片目錄，程式在記憶體中完成金鑰重建並直接解密歸檔，同時自動在輸出目錄儲存重建好的 `.ssskey` 檔案備用。

---

## 檔案格式說明

| 檔案類型 | 副檔名規範 | 說明 |
| :--- | :--- | :--- |
| 資料分片 | `<名稱>.sss.001` ~ `<名稱>.sss.255` | 128B 固定檔案標頭（含格式版本、128 位元 Archive UUID、K/N、Nonce、KDF 參數、歸檔名稱 UTF-8）+ RS 酬載 + 32B SHA-256 尾部檢查碼 |
| 單一金鑰檔案 | `<名稱>.ssskey` | 64B 固定檔案標頭（含 Key Set UUID、標籤）+ 32B 金鑰酬載 + SHA-256 檢查碼 |
| 金鑰分片檔案 | `<名稱>.ssskey.001` ~ `<名稱>.ssskey.064` | 64B 固定檔案標頭（含 Key Set UUID、$K_k / N_k$（`2 ~ 64`）、分片序號 `share_x`）+ 32B Shamir 份額 + SHA-256 檢查碼 |

> **說明**：$GF(2^8)$ Reed-Solomon 分片採用本工具私有格式（多項式 `0x11D`），CSX-AONT 與 Shamir 金鑰共享採用獨立 AES 域多項式 `0x11B`，不與其他第三方分片工具格式互通。分片前後請確保同時滿足資料分片門檻 $K$ 與金鑰分片門檻 $K_k$（若啟用金鑰分片加密）。

---

## 目錄結構

```text
SecureShardStorage/
├── build.ps1                 # 一鍵單元測試 + x64/x86 編譯打包腳本
├── LICENSE                   # 授權條款（GPL-3.0）
├── README.md                 # 簡體中文說明文件（預設）
├── README.zh-TW.md           # 繁體中文說明文件
├── README.en.md              # 英文說明文件
├── README.fr.md              # 法文說明文件
├── README.de.md              # 德文說明文件
├── README.ja.md              # 日文說明文件
├── README.ko.md              # 韓文說明文件
├── README.pt.md              # 葡萄牙文說明文件
├── README.ru.md              # 俄文說明文件
├── README.es.md              # 西班牙文說明文件
├── .gitignore                # Git 忽略規則
├── src/
│   ├── main.cpp              # 程式進入點（GUI / CLI / 靜默安裝回呼）
│   ├── core/                 # 核心演算法與格式程式庫（compress / crypto / gf256 / shard / format / pipeline）
│   ├── gui/                  # 極簡扁平化 Win32 介面（app / dialogs / i18n / theme）
│   ├── cli/                  # 命令列模組（split / restore / verify / keygen / key-restore）
│   ├── shell/                # HKLM/HKCU 右鍵選單註冊與 10 語言靜默同步（僅安裝版編譯）
│   ├── setup/                # 自解壓安裝程式、解除安裝程式與 10 國語言詞條（setup / setup_i18n / uninstall）
│   ├── tools/                # 安裝套件酬載壓縮工具（pack_payload）
│   └── res/                  # 圖示、資訊清單（Manifest）與版本資源（.rc）
├── tests/
│   └── test_core.cpp         # 密碼學、壓縮、TAR、分片與端對端整合測試套件
└── build/
    ├── x64/                  # 64 位元產物（SSStorage-x64.exe / SSStorage-Setup-x64.exe）
    └── x86/                  # 32 位元產物（SSStorage-x86.exe / SSStorage-Setup-x86.exe）
```

---

## 編譯與測試

### 環境需求

- Windows 10 / Windows 11
- **LLVM-MinGW (UCRT)** 工具鏈（`x86_64-w64-mingw32-clang++.exe` 與 `i686-w64-mingw32-clang++.exe`，以及對應的 `windres` 和 `llvm-readobj`）
  - 可透過 WinGet 安裝 `MartinStorsjo.LLVM-MinGW.UCRT`，或手動設定環境變數 `LLVM_MINGW_BIN` 指向其 `bin` 目錄

### 建置指令

在 PowerShell 中執行：

```powershell
# 完整執行單元測試與端對端整合測試，並建置 x64 / x86 免安裝版與安裝程式
.\build.ps1

# 略過測試，僅快速重新編譯全部產物
.\build.ps1 -SkipTests
```

編譯完成後於 `build/x64/` 與 `build/x86/` 下產生：
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`：自解壓安裝程式（預設安裝至 `C:\Program Files\bg2foa-tools\SecureShardStorage`，安裝與解除安裝程式支援 10 國語言並預設跟隨 Windows 系統介面語言自動顯示，支援靜默參數 `/S` 及自訂目錄 `/D=<路徑>`）
- `SSStorage-x64.exe` / `SSStorage-x86.exe`：免安裝可攜版（檔名含架構標識，不含右鍵選單註冊能力）

---

## 命令列用法（CLI）

`SSStorage.exe` 保留完整的命令列子命令，便於指令碼與自動化呼叫：

```powershell
# 檢視說明
SSStorage.exe --help

# 1. 分片打包（支援 -k / -n、壓縮方式、可選加密）
SSStorage.exe split "D:\secret.pdf" -o "D:\out" -k 3 -n 5 --compress mszip --enc password --pass "YourStrongPass"

# 分片金鑰檔案加密（獨立 2-of-3 金鑰分片）
SSStorage.exe split "D:\folder" -o "D:\out" -k 4 -n 7 --compress lzms --enc keyshards --kk 2 --nk 3

# 若單片超過 4 GB，命令列會互動詢問是否繼續；自動化指令碼可加 -y / --yes 略過確認
SSStorage.exe split "D:\huge.bin" -o "D:\out" -k 2 -n 3 --compress store -y

# 2. 自動掃描目錄或指定分片檔案重建
SSStorage.exe restore "D:\out" -o "D:\restored" --pass "YourStrongPass"

# 使用分片金鑰一步重建
SSStorage.exe restore "D:\out" -o "D:\restored" --keys "D:\keys\folder.ssskey.001" "D:\keys\folder.ssskey.002"

# 3. 驗證目錄分片完整性並列出歸檔分組
SSStorage.exe verify "D:\out"

# 4. 獨立產生金鑰 / 重建分片金鑰
SSStorage.exe keygen --shards-dir "D:\keys" --label backup --kk 3 --nk 5
SSStorage.exe key-restore "D:\keys" -o "D:\keys\backup.ssskey"

# 5. 右鍵選單管理與語言同步（僅安裝版，--user 表示僅操作目前使用者 HKCU，無需系統管理員權限）
SSStorage.exe shell status
SSStorage.exe shell sync --lang ja-JP
SSStorage.exe shell install --user --lang en-US
SSStorage.exe shell uninstall --user
```

---

## 使用提示

- **門檻方案選型**：
  - 日常本機/多隨身碟備份：推薦 `3 / 5`（允許遺失 2 份，總空間約 1.67×）或 `4 / 7`（允許遺失 3 份，總空間約 1.75×）。
  - 金鑰與資料實體分離：推薦啟用「分片金鑰檔案」（如資料 `4 / 7` + 金鑰 `2 / 3`），將資料分片與金鑰分片分散存放於不同地點。
  - 超大檔案分片（接近或超過 4 GB）：優先選擇 `10 / 16` 或 `20 / 64` 等高 $K$ 方案以縮小單片體積，避免單分片超過 FAT32 檔案系統的 4 GiB 單檔上限並降低重建記憶體峰值。
- **復原前提**：重建檔案與重建金鑰時，所選輸出目錄必須已存在（程式不會自動建立不存在的輸出目錄），重建過程會自動跳過損壞分片並驗證內層資料完整性。
- **版本相容**：`0.5.1` 沿用 `kFormatVersion = 1` 分片檔案格式，與 `v0.1.0` / `v0.2.0` / `v0.2.1` / `v0.2.2` / `0.3.0` / `0.3.1` / `0.3.2` / `0.4.0` / `0.4.1` / `0.5.0` 產生的 `.sss` / `.ssskey` 檔案完全相容。

---

## 授權條款與免責聲明

本專案採用 **GNU General Public License v3.0（GPLv3）** 開源發布，詳見 [LICENSE](LICENSE)：

- **允許**：自由使用、複製、修改、散布，包括商業用途。
- **要求**：散布原版或修改後的衍生版本時，必須保留原著作權聲明與 GPLv3 授權條款，提供對應的完整原始碼，且衍生作品同樣以 **GPLv3** 協定開源。

**免責聲明**：本軟體依「現狀（AS-IS）」提供，不附帶任何明示或默示的擔保（包括但不限於適銷性或特定用途適用性擔保）。請於正式用於重要資料分片與加密前自行於副本資料上完成復原驗證，作者不對任何資料遺失、金鑰遺失或硬體故障造成的損失承擔責任。
