# SecureShardStorage (SSStorage)

[简体中文](README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [日本語](README.ja.md) | [한국어](README.ko.md) | [Português](README.pt.md) | [Русский](README.ru.md) | [Español](README.es.md)

[![Version](https://img.shields.io/badge/version-0.5.1-blue.svg)](https://github.com/bg2foa/SecureShardStorage/releases)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%2F%20x86-lightgrey.svg)](#)
[![Language](https://img.shields.io/badge/language-C%2B%2B17-00599C.svg)](#)
[![License](https://img.shields.io/badge/license-GPL--3.0-blue.svg)](LICENSE)

**SecureShardStorage（SSStorage）** は、Windows 向けのミニマルでフラットなファイル分割・圧縮・任意暗号化・Reed-Solomon 誤り訂正復元ツールです。ネイティブ C++17 と Win32 API による静的リンクで単一実行ファイルとして動作し、外部ランタイム依存はありません。10 言語（简体中文・繁體中文・English・Français・Deutsch・日本語・한국어・Português・Русский・Español）をリアルタイムに切り替えられるモノクロフラット GUI、7-Zip 風のグローバル Windows 右クリックメニュー（インストーラー版）、およびスクリプト対応の CLI を備えています。

---

## 主な特徴

- **一貫したセキュア分割パイプライン**：`ファイル / フォルダー → TAR アーカイブ → 圧縮 → 任意の暗号化 → CSX-AONT（オール・オア・ナッシング）変換 → GF(2^8) Cauchy Reed-Solomon K-of-N 分割`
- **外部ライブラリ不要のネイティブ高圧縮**：Windows 内蔵の `cabinet.dll` を直接利用し、**標準（MSZIP / DEFLATE）**、**高速（XPRESS-Huffman）**、**高圧縮（LZMS）**、**無圧縮（TAR のみ）** に対応
- **柔軟な暗号化モード**：
  - **暗号化なし**：CSX-AONT + Reed-Solomon 分割のみ実行
  - **パスワード暗号化**：**RFC 9106** 公式テストベクター検証済みの純 C++17 製 **Argon2id**（高速 / 標準 / 高強度の 3 プロファイル）+ Windows CNG ハードウェアアクセラレーション **AES-256-GCM**（アーカイブメタデータを AAD として紐付け）
  - **単一鍵ファイル（`*.ssskey`）**：システム CSPRNG 生成の 256-bit AES 鍵を 128-bit Key Set UUID に紐付け
  - **分散鍵ファイル（`*.ssskey.001` ～ `*.ssskey.064`、2 ～ 64 片）**：独立した有限体 $GF(2^8)$（多項式 `0x11B`）上の **Shamir 秘密分散法**。主データとは独立して閾値 $K_k$-of-$N_k$ を設定でき、鍵の単体復元やフォルダー整合性検証にも対応
- **単一シャード 4 GB 超の保護**：ディスク書き込み前に単一シャードのサイズを自動検査し、4 GB を超える場合は確認ダイアログを表示（CLI では対話確認または `-y / --yes`）
- **自動検出と耐障害復元**：
  - 同一フォルダー内の `*.sss` シャードを 128-bit Archive UUID で自動グループ化し、複数グループの共存・フォルダー横断選択・破損シャードの自動スキップ・SHA-256 整合性検証に対応
  - TAR 展開時の Zip-Slip パストラバーサル防止と、認証付き内部 SHA-256 検証を標準搭載
- **2 つの配布形態（ネイティブ静的ビルド x64 / x86）**：
  - **インストーラー版（`SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`）**：既定で `C:\Program Files\bg2foa-tools\SecureShardStorage`（32 ビット版は `Program Files (x86)\bg2foa-tools\SecureShardStorage`。参照ボタンでフォルダーを選択した場合は自動的に `\bg2foa-tools\SecureShardStorage` を付加し、入力欄へ直接入力した場合はそのパスのまま変更なしでインストール）にインストールし、インストーラーとアンインストーラーは 10 言語に対応し既定で Windows システム表示言語に自動追従（手動の言語切替ボタンなし）。完了後に自動終了し、Windows 階層型右クリックメニュー **`SecureShardStorage`** を登録（ファイル・フォルダー・フォルダー背景のサブメニューに「シャードを作成」「ファイルの復元を開始」「鍵の復元を開始」を備え、選択したパスをステップ 1 に取り込んで同フォルダーを自動検索します。`.sss` / `.ssskey` / `.ssskey.*` はダブルクリックおよび検証・復元操作にも対応）し、**インストール版の表示言語切替時に `HKCU\Software\Classes\...` 経由で UAC 昇格なしに右クリックメニュー 10 言語を自動同期してエクスプローラーを即時更新**します。標準アンインストーラーの確認・完了表示もシステム言語にローカライズされ、HKLM・HKCU のレジストリとショートカットを同時にクリーンアップします
  - **ポータブル版（`SSStorage-x64.exe` / `SSStorage-x86.exe`）**：アーキテクチャ名付きの単一ファイル版（右クリックメニュー登録なし）
- **ミニマルフラット GUI・10 言語・完全な CLI**：白黒基調に少量の青/赤を添えた 2:3 縦長 Win32 画面（ドラッグ＆ドロップ対応、システム設定および 10 言語の即時切替）に加え、`split` / `restore` / `verify` / `keygen` / `key-restore` サブコマンドを内蔵

---

## 仕組みとセキュリティモデル

単純にファイルを細切れにするのではなく、SSStorage は **安全なアーカイブ化・圧縮・任意暗号化・オール・オア・ナッシング変換（AONT）・消失訂正符号** を 1 つのパイプラインに統合しています。

```text
ファイル / フォルダー
  ──► 1. 安全な TAR パック ──► 2. ネイティブ圧縮 ──► 3. 任意の暗号化
  ──► 4. CSX-AONT 変換 ──► 5. Cauchy Reed-Solomon (K-of-N) 分割
```

### 1. 先にパックしてから圧縮（TAR + `cabinet.dll`）
- **単一ストリームで高効率**：単一ファイルも多階層フォルダーもまず 1 つの決定的な TAR ストリームにまとめてから全体を圧縮するため、分割境界で圧縮コンテキストが分断されません。
- **改ざん・Zip-Slip 対策**：展開前に TAR ストリームの内部 SHA-256 ダイジェストを検証し、絶対パスや `..` によるパストラバーサルを厳密に遮断します。

### 2. 3 つの暗号化モードによる保護
- **パスワード（Argon2id + AES-256-GCM）**：パスワードをそのまま鍵にはせず、RFC 9106 準拠の **Argon2id**（高速 `16 MB, t=2, p=2`、標準 `64 MB, t=3, p=2`、高強度 `256 MB, t=4, p=2`）で 256-bit 鍵を導出し、Windows CNG の **AES-256-GCM** でヘッダーメタデータを **AAD** として結合して暗号化します。
- **単一鍵ファイル（`*.ssskey`）**：OS の CSPRNG から直接 256-bit AES 鍵を生成し、128-bit Key Set UUID に紐付けます。データシャードと別の媒体に保管する運用に適しています。
- **分散鍵ファイル（Shamir 秘密分散法、$K_k$-of-$N_k$）**：マスター鍵を独立した有限体 $GF(2^8)$（`0x11B`）上で最大 64 片に分割します。任意の $\ge K_k$ 片から元の鍵を完全復元でき、$K_k$ 片未満では情報理論上まったく手がかりが得られません。

### 3. なぜ分割前に CSX-AONT（オール・オア・ナッシング）が必要か
- 通常の Reed-Solomon 分割だけでは各シャードに平文の断片が残るため、一部のシャードを入手した攻撃者にヘッダーや一部内容を閲覧される恐れがあります。
- **CSX-AONT** は $GF(2^8)$ 上で連鎖的な可逆混合変換と SHA-256 末尾ブロックを適用します。各ブロックが前のブロックに依存するため、**有効シャードが 1 枚でも不足（$K-1$ 枚）すると逆変換全体が連鎖破綻し、有効な断片を一切取り出せなくなります**。

### 4. Cauchy Reed-Solomon $K$-of-$N$ 分割と耐障害性
- CSX-AONT 後のデータを $K$ 個の等長ブロックに分け、$GF(2^8)$（`0x11D`）上の $K \times N$ **Cauchy 行列** で $N$ 個のシャード（`.sss.001` ～ `.sss.NNN`）を生成します（前半 $K$ 個が系統データ、後半 $N-K$ 個が線形パリティ）。
- **任意の $K$ 枚で完全復元**：正常なシャードが $K$ 枚以上残っていれば連立方程式を解いて完全復元でき、最大 $N-K$ 枚の紛失・破損に耐えられます。
- **破損シャードの自動スキップ**：各シャード末尾に独立した 32 バイトの SHA-256 検証値を持ち、検証失敗した破損シャードを自動で除外して復元します。
- **容量とシャードサイズの目安**：圧縮・暗号化後のサイズを $S$ とすると：
  - 総容量は約 $\frac{N}{K} \cdot S$（例：`3 / 5` は約 1.67× で 2 枚紛失まで許容、`4 / 7` は約 1.75× で 3 枚紛失まで許容）。
  - 1 シャードのサイズは約 $\frac{S}{K} + \text{ヘッダー/トレーラー}$ — **$K$ を大きくすると 1 シャードが小さくなり**、逆に $K$ を小さくすると 1 シャードと復元時メモリー使用量が増えます。

### 5. データ $K$ と鍵 $K_k$ の二重閾値
分散鍵ファイル有効時はデータと鍵に独立した閾値を設定できます。
- **安全な分離**：データシャードを $K$ 枚揃えても鍵シャードが $K_k$ 枚なければ復号できず、鍵シャード単体にもユーザーデータは含まれません。
- **2 つの復元手順**：
  1. **鍵を単体で復元**：**鍵復元** タブで `.ssskey.*` から完全な `.ssskey` を復元（複数アーカイブに再利用可能）。
  2. **ワンステップでファイル復元**：**ファイル復元** タブで `.ssskey.*` のフォルダーを指定すると、メモリー上で鍵を復元してそのまま復号し、復元した `.ssskey` も出力フォルダーへ自動保存します。

---

## ファイル形式

| ファイル種別 | 拡張子 | 説明 |
| :--- | :--- | :--- |
| データシャード | `<名前>.sss.001` ～ `<名前>.sss.255` | 128B 固定ヘッダー（形式バージョン、128-bit Archive UUID、$K/N$、Nonce、KDF パラメーター、UTF-8 名）+ RS ペイロード + 32B SHA-256 トレーラー |
| 単一鍵ファイル | `<名前>.ssskey` | 64B 固定ヘッダー（Key Set UUID、ラベル）+ 32B AES 鍵 + SHA-256 検証値 |
| 鍵シャード | `<名前>.ssskey.001` ～ `<名前>.ssskey.064` | 64B 固定ヘッダー（Key Set UUID、$K_k / N_k$（`2 ~ 64`）、番号 `share_x`）+ 32B Shamir シェア + SHA-256 検証値 |

> **注意**：データ分割は本ツール独自の $GF(2^8)$ Cauchy Reed-Solomon 形式（`0x11D`）、CSX-AONT と Shamir 秘密分散法は AES 既約多項式（`0x11B`）を使用します。他社製分割ツールとは互換性がありません。分散鍵で暗号化したアーカイブの復元には、データ閾値 $K$ と鍵閾値 $K_k$ の両方を満たす必要があります。

---

## プロジェクト構成

```text
SecureShardStorage/
├── build.ps1                 # テストおよび x64/x86 ビルドスクリプト
├── LICENSE                   # ライセンス（GPL-3.0）
├── README.md                 # 簡体字中国語ドキュメント（デフォルト）
├── README.zh-TW.md           # 繁体字中国語ドキュメント
├── README.en.md              # 英語ドキュメント
├── README.fr.md              # フランス語ドキュメント
├── README.de.md              # ドイツ語ドキュメント
├── README.ja.md              # 日本語ドキュメント
├── README.ko.md              # 韓国語ドキュメント
├── README.pt.md              # ポルトガル語ドキュメント
├── README.ru.md              # ロシア語ドキュメント
├── README.es.md              # スペイン語ドキュメント
├── .gitignore                # Git 除外設定
├── src/
│   ├── main.cpp              # エントリーポイント（GUI / CLI / インストール処理）
│   ├── core/                 # コアエンジン（compress / crypto / gf256 / shard / format / pipeline）
│   ├── gui/                  # フラット Win32 UI（app / dialogs / i18n / theme）
│   ├── cli/                  # CLI サブコマンド（split / restore / verify / keygen / key-restore）
│   ├── shell/                # HKLM/HKCU 右クリックメニュー登録と 10 言語自動同期（インストーラー版のみ）
│   ├── setup/                # 自己解凍インストーラー・アンインストーラー・10 言語リソース（setup / setup_i18n / uninstall）
│   ├── tools/                # インストーラーパッケージ圧縮ツール（pack_payload）
│   └── res/                  # アイコン・マニフェスト・バージョンリソース（.rc）
├── tests/
│   └── test_core.cpp         # 単体テストおよび E2E テストスイート
└── build/
    ├── x64/                  # 64 ビット版（SSStorage-x64.exe / SSStorage-Setup-x64.exe）
    └── x86/                  # 32 ビット版（SSStorage-x86.exe / SSStorage-Setup-x86.exe）
```

---

## ビルドとテスト

### 動作環境

- Windows 10 / Windows 11
- **LLVM-MinGW (UCRT)** ツールチェイン（`x86_64-w64-mingw32-clang++.exe`、`i686-w64-mingw32-clang++.exe`、`windres`、`llvm-readobj`）
  - WinGet で `MartinStorsjo.LLVM-MinGW.UCRT` をインストールするか、環境変数 `LLVM_MINGW_BIN` に `bin` ディレクトリを指定してください

### ビルドコマンド

PowerShell で実行します：

```powershell
# 単体テスト・E2E テストを実行し、x64 / x86 ポータブル版とインストーラーをビルド
.\build.ps1

# テストをスキップして再ビルド
.\build.ps1 -SkipTests
```

生成物は `build/x64/` と `build/x86/` に出力されます：
- `SSStorage-Setup-x64.exe` / `SSStorage-Setup-x86.exe`：自己解凍インストーラー（既定で `C:\Program Files\bg2foa-tools\SecureShardStorage` へインストール、インストーラーとアンインストーラーは 10 言語対応で Windows システム言語に自動追従、`/S` サイレントおよび `/D=<パス>` に対応）
- `SSStorage-x64.exe` / `SSStorage-x86.exe`：右クリックメニュー登録なしのポータブル版

---

## CLI の使い方

```powershell
# ヘルプを表示
SSStorage.exe --help

# 1. パスワード暗号化して分割（Argon2id + AES-256-GCM）
SSStorage.exe split "D:\secret.pdf" -o "D:\out" -k 3 -n 5 --compress mszip --enc password --pass "YourStrongPass"

# 分散鍵（独立 2-of-3）でフォルダーを分割
SSStorage.exe split "D:\folder" -o "D:\out" -k 4 -n 7 --compress lzms --enc keyshards --kk 2 --nk 3

# 単一シャードが 4 GB を超える場合は確認表示。自動実行時は -y / --yes を指定
SSStorage.exe split "D:\huge.bin" -o "D:\out" -k 2 -n 3 --compress store -y

# 2. ディレクトリを自動スキャンして復元
SSStorage.exe restore "D:\out" -o "D:\restored" --pass "YourStrongPass"

# 鍵シャード（.ssskey.*）からワンステップ復元
SSStorage.exe restore "D:\out" -o "D:\restored" --keys "D:\keys\folder.ssskey.001" "D:\keys\folder.ssskey.002"

# 3. シャード整合性を検証し、アーカイブグループ一覧を表示
SSStorage.exe verify "D:\out"

# 4. 鍵の単体生成および鍵シャードからの復元
SSStorage.exe keygen --shards-dir "D:\keys" --label backup --kk 3 --nk 5
SSStorage.exe key-restore "D:\keys" -o "D:\keys\backup.ssskey"

# 5. 右クリックメニューの管理と言語同期（インストーラー版、--user は管理者権限不要の HKCU 操作）
SSStorage.exe shell status
SSStorage.exe shell sync --lang ja-JP
SSStorage.exe shell install --user --lang en-US
SSStorage.exe shell uninstall --user
```

---

## 利用上のヒント

- **$K / N$ プリセットの選び方**：
  - 日常的な複数 USB メモリーへのバックアップ：`3 / 5`（2 枚紛失まで許容、約 1.67×）または `4 / 7`（3 枚紛失まで許容、約 1.75×）。
  - データと鍵の物理分離：分散鍵ファイル（例：データ `4 / 7` + 鍵 `2 / 3`）を使い、別々の場所に保管してください。
  - 4 GB 級の大容量ファイル：`10 / 16` や `20 / 64` など大きめの $K$ を選び、FAT32 の 4 GiB 上限超過と復元時メモリー増加を防ぐことを推奨します。
- **復元の前提条件**：出力先フォルダーは事前に存在している必要があります（自動作成は行いません）。破損シャードは有効シャードが $K$ 枚以上ある限り自動スキップされます。
- **バージョン互換性**：`0.5.1` はバイナリ形式 `kFormatVersion = 1` を維持しており、`v0.1.0` / `v0.2.0` / `v0.2.1` / `v0.2.2` / `0.3.0` / `0.3.1` / `0.3.2` / `0.4.0` / `0.4.1` / `0.5.0` で作成された `.sss` および `.ssskey` と完全互換です。

---

## ライセンスと免責事項

本プロジェクトは **GNU General Public License v3.0（GPLv3）** のもとで公開されているフリーソフトウェアです。全文は [LICENSE](LICENSE) を参照してください。

- **許可**：商用利用を含む自由な使用・複製・改変・再配布。
- **義務**：オリジナルまたは改変版を配布する際は、著作権表示と GPLv3 ライセンスを保持し、対応する完全なソースコードを提供し、派生物も **GPLv3** で公開する必要があります。

**免責事項**：本ソフトウェアは「現状有姿（AS-IS）」で提供され、明示・黙示を問わずいかなる保証もありません。重要データの運用前に必ずコピー上で復元テストを行ってください。作者はデータ損失・鍵紛失・ハードウェア障害による損害について責任を負いません。
