#include "i18n.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cwchar>

namespace sss::gui {

namespace {

constexpr const wchar_t* kLangMenuZhCN = L"简体中文, [Chinese (Simplified)]";
constexpr const wchar_t* kLangMenuZhTW = L"繁體中文, [Chinese (Traditional)]";
constexpr const wchar_t* kLangMenuEnUS = L"English, [English]";
constexpr const wchar_t* kLangMenuFrFR = L"Français, [French]";
constexpr const wchar_t* kLangMenuDeDE = L"Deutsch, [German]";
constexpr const wchar_t* kLangMenuJaJP = L"日本語, [Japanese]";
constexpr const wchar_t* kLangMenuKoKR = L"한국어, [Korean]";
constexpr const wchar_t* kLangMenuPtBR = L"Português, [Portuguese]";
constexpr const wchar_t* kLangMenuRuRU = L"Русский, [Russian]";
constexpr const wchar_t* kLangMenuEsES = L"Español, [Spanish]";

constexpr LangStrings kZhStrings = {
    ActiveLang::ZhCN,

    // Header
    L"关于",
    L"语言",
    L"跟随系统",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"关于 SSStorage",
    L"版本：",
    L"架构：",
    L"作者：@bg2foa",
    L"GitHub仓库：",
    L"确定",

    // Tabs
    L"分片打包",
    L"重建文件",
    L"重建密钥",

    // Common
    L"输出目录",
    L"浏览...",
    L"清空",
    L"就绪。可拖拽文件/文件夹到窗口，或点击添加按钮。",

    // Split tab
    L"1. 待分片文件 / 文件夹 (支持直接拖拽到窗口)",
    L"添加文件...",
    L"添加文件夹...",
    L"移除",
    L"2. 分片方案与压缩设置 (2 ~ 255 片)",
    L"预设方案",
    {
        L"3 / 5 (推荐 · 容忍丢失 2 片)",
        L"2 / 3 (双备份 · 容忍丢失 1 片)",
        L"4 / 7 (均衡容错)",
        L"5 / 9 (高容错)",
        L"10 / 16 (大容量推荐)",
        L"20 / 64 (分布式冷存储)",
        L"自定义",
    },
    L"最小恢复数 K",
    L"文件分片数 N",
    L"压缩方式",
    {
        L"标准压缩 (MSZIP / DEFLATE)",
        L"快速压缩 (XPRESS-Huffman)",
        L"高压缩率 (LZMS)",
        L"不压缩 (仅 TAR 打包)",
    },
    L"3. 加密与密钥形式（可选）",
    L"加密方式",
    {
        L"不加密 (仅 AONT 变换 + Reed-Solomon 分片)",
        L"传统密码加密 (Argon2id + AES-256-GCM)",
        L"单一密钥文件 (*.ssskey)",
        L"分片密钥文件 (*.ssskey.001 ... 2 ~ 64 片)",
    },
    L"输入密码",
    L"确认密码",
    L"密码强度",
    {
        L"标准 (64 MB, t=3, p=2)",
        L"高强度 (256 MB, t=4, p=2)",
        L"快速 (16 MB, t=2, p=2)",
    },
    L"密钥路径",
    L"选择位置...",
    L"密钥目录",
    L"密钥恢复数 Kₖ",
    L"密钥分片数 Nₖ",
    L"同时保留一份完整 .ssskey 备份",
    L"开始分片打包",

    // Restore files tab
    L"1. 选择目录或分片文件 (自动检索同目录下 *.sss 分片)",
    L"扫描目录",
    L"添加分片...",
    L"校验本目录完整性",
    L"2. 检索到的分片组 (按 Archive UUID 自动归组)",
    L"3. 重建文件设置",
    L"解压密码",
    L"密钥文件",
    L"选 .ssskey",
    L"密钥分片",
    L"选 .ssskey.*",
    L"立即重建文件",
    L"尚未扫描到分片文件。",
    L"未检索到有效的 SSStorage (*.sss) 分片文件。",
    L"未选择分片归档。",
    L"所选路径不存在。",

    // Key restore tab
    L"1. 选择目录或密钥分片文件 (自动检索同目录下 *.ssskey.* 分片)",
    L"2. 检索到的密钥分片组 (按 Key Set UUID 自动归组)",
    L"3. 重建密钥设置 (.ssskey)",
    L"独立重建密钥 (.ssskey)",
    L"尚未扫描到密钥分片 (.ssskey.001 ...)。",
    L"未检索到有效的密钥分片 (*.ssskey.001 ...)。",
    L"所选路径不存在。",

    // Encryption & compression short labels
    L"不加密 (仅 AONT + 分片)",
    L"密码加密 (Argon2id + AES-256-GCM)",
    L"单一密钥文件 (.ssskey)",
    L"分片密钥文件 (.ssskey.001...)",
    {
        L"不压缩 (极速)",
        L"快速压缩 (XPRESS)",
        L"标准压缩 (MSZIP)",
        L"高压缩率 (LZMS)",
        L"未知",
    },

    // Dialog titles
    L"选择要分片打包的文件",
    L"选择要分片打包的文件夹",
    L"选择单一密钥文件 (.ssskey) 的保存路径",
    L"选择密钥分片输出目录",
    L"选择包含 *.sss 分片的文件夹",
    L"添加 .sss 分片文件",
    L"选择 .ssskey 密钥文件",
    L"选择 .ssskey.* 密钥分片所在目录",
    L"选择重建输出目录",
    L"选择包含 *.ssskey.* 密钥分片的目录",
    L"选择一个 .ssskey.* 密钥分片以自动检索同目录分片",
    L"保存重建后的密钥文件",

    // File dialog filters
    L"SSStorage 分片 (*.sss*)",
    L"SSStorage 密钥文件 (*.ssskey)",
    L"SSStorage 密钥文件 (*.ssskey;*.ssskey.*)",
    L"SSStorage 密钥分片 (*.ssskey.*)",
    L"所有文件 (*.*)",

    // Status & validation messages
    L"分片数量仅允许输入数字。",
    L"密码仅允许英文字母、数字及常用特殊符号。",
    L"文件分片数必须在 2 ~ 255 之间。",
    L"最小恢复数必须在 2 ~ 255 之间。",
    L"最小恢复数必须小于等于文件分片数。",
    L"密钥分片数必须在 2 ~ 64 之间。",
    L"密钥恢复数必须在 2 ~ 64 之间。",
    L"密钥恢复数必须小于等于密钥分片数。",
    L"请先添加需要分片打包的文件或文件夹。",
    L"请指定输出目录。",
    L"请输入加密密码。",
    L"两次输入的密码不一致。",
    L"请指定单一密钥文件 (.ssskey) 的保存路径。",
    L"请先扫描并选择一个分片组。",
    L"当前分片组的有效分片数量不足，无法恢复。",
    L"请选择重建后的 .ssskey 文件，或选择 .ssskey.* 密钥分片所在目录。",
    L"所选密钥文件 (.ssskey) 不存在。",
    L"所选密钥分片目录不存在。",
    L"未在所选目录中检索到密钥分片文件。",
    L"未在所选路径中检索到有效的密钥分片文件。",
    L"有效密钥分片数量不足，无法满足密钥恢复阈值。",
    L"所选密钥分片与当前分片组不匹配。",
    L"请先选择目录或分片文件再校验。",
    L"请先选择目录或密钥分片文件再校验。",
    L"请先扫描并选择一组密钥分片。",
    L"请指定重建后的 .ssskey 保存路径。",
    L"输出路径不能是已存在的目录，请指定 .ssskey 文件路径。",
    L"选择的输出目录不存在。",
    L"所选路径不存在。",
    L"未在所选目录中检索到分片文件。",
    L"未在所选路径中检索到有效的分片文件。",
    L"未在所选文件中检索到有效的分片文件。",
    L"未更改右键菜单（可能取消了管理员授权）。",
    L"操作失败，请检查文件与设置。",
    L"输入参数无效，请检查所填内容。",
    L"未找到所需文件或目录。",
    L"文件读写失败，请检查路径权限或磁盘空间。",
    L"有效分片数量不足，无法完成重建。",
    L"检测到分片文件损坏或校验和不匹配。",
    L"所选分片不属于同一归档或密钥组。",
    L"密码或密钥无效，或与当前分片组不匹配。",
    L"密码或密钥错误，或分片数据已损坏，解密验证失败。",
    L"归档数据解压失败，数据可能已损坏。",
    L"AONT 完整性校验失败，分片可能混入了不一致的数据。",
    L"Reed-Solomon 纠错重建失败，请检查分片完整性与一致性。",
    L"操作已取消。",
    L"检测到不安全的归档路径，已阻止操作。",
    L"加解密运算失败，请检查输入参数。",
    L"文件格式无效或已损坏，无法解析。",
    L"目标文件已存在。",
    L"内部处理错误，请重试。",

    // Progress & completion messages
    L"正在处理，请稍候...",
    L"单片超过 4 GB，等待用户确认...",
    L"分片打包完成！已生成 ",
    L" 个分片文件 (每片约 ",
    L")。",
    L" 密钥文件：",
    L" 已生成 ",
    L" 个密钥分片。",
    L"重建成功！已恢复「",
    L"」到 ",
    L" (使用 ",
    L" 片)。",
    L"密钥独立重建成功 (",
    L"-of-",
    L")！已保存至：",
    L"已自动重建密钥文件至：",
    L"右键快速分片模式（默认 3/5 不加密），准备开始分片打包...",
    L"已成功为所有用户注册 Windows 右键菜单 (HKLM)。",
    L"已成功卸载全局 Windows 右键菜单。",

    // Verification messages
    L"校验完成：归档「",
    L"」共 ",
    L" 片 SHA-256 校验通过",
    L"，无损坏分片。",
    L"，检测到 ",
    L" 片损坏！",
    L"未在所选路径中检索到可校验的分片文件。",

    L"校验完成：目录中共发现 ",
    L" 个密钥分片，SHA-256 校验通过 ",
    L" 个",
    L"，无损坏分片。",
    L"，检测到 ",
    L" 个损坏分片！",
    L"未在所选路径中检索到可校验的密钥分片文件。",

    // Scan results
    L"扫描完成：共检索到 ",
    L" 组归档分片。",
    L"扫描完成：共检索到 ",
    L" 组密钥分片。",
    L"已从右键菜单添加 ",
    L" 个文件/文件夹至待分片列表。",

    // Group listbox formatting fragments
    L"有效 ",
    L"/",
    L" [可恢复]",
    L" [分片不足]",
    L"Key Set ID: ",
    L"   阈值: ",
    L"   有效分片: ",
    L"   → 可独立重建密钥",
    L"   → 密钥分片不足",
    L"归档 ID: ",
    L"   压缩: ",
    L"   单片大小: ",
    L"有效分片: ",
    L"   缺失: ",
    L" 片",
    L"   [损坏已跳过: ",
    L"   → 满足恢复条件",
    L"   → 有效分片不足，无法恢复",
    L"archive",
};

constexpr LangStrings kZhTwStrings = {
    ActiveLang::ZhTW,

    // Header
    L"關於",
    L"語言",
    L"跟隨系統",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"關於 SSStorage",
    L"版本：",
    L"架構：",
    L"作者：@bg2foa",
    L"GitHub 倉庫：",
    L"確定",

    // Tabs
    L"分片打包",
    L"重建檔案",
    L"重建金鑰",

    // Common
    L"輸出目錄",
    L"瀏覽...",
    L"清空",
    L"就緒。可將檔案或資料夾拖曳至視窗，或點擊新增按鈕。",

    // Split tab
    L"1. 待分片檔案 / 資料夾 (支援直接拖曳至視窗)",
    L"新增檔案...",
    L"新增資料夾...",
    L"移除",
    L"2. 分片方案與壓縮設定 (2 ~ 255 片)",
    L"預設方案",
    {
        L"3 / 5 (推薦 · 容忍遺失 2 片)",
        L"2 / 3 (雙備份 · 容忍遺失 1 片)",
        L"4 / 7 (均衡容錯)",
        L"5 / 9 (高容錯)",
        L"10 / 16 (大檔案推薦)",
        L"20 / 64 (分散式冷儲存)",
        L"自訂",
    },
    L"最小恢復數 K",
    L"檔案分片數 N",
    L"壓縮方式",
    {
        L"標準壓縮 (MSZIP / DEFLATE)",
        L"快速壓縮 (XPRESS-Huffman)",
        L"高壓縮率 (LZMS)",
        L"不壓縮 (僅 TAR 打包)",
    },
    L"3. 加密與金鑰形式（可選）",
    L"加密方式",
    {
        L"不加密 (僅 AONT 轉換 + Reed-Solomon 分片)",
        L"傳統密碼加密 (Argon2id + AES-256-GCM)",
        L"單一金鑰檔案 (*.ssskey)",
        L"分片金鑰檔案 (*.ssskey.001 ... 2 ~ 64 片)",
    },
    L"輸入密碼",
    L"確認密碼",
    L"密碼強度",
    {
        L"標準 (64 MB, t=3, p=2)",
        L"高強度 (256 MB, t=4, p=2)",
        L"快速 (16 MB, t=2, p=2)",
    },
    L"金鑰路徑",
    L"選擇位置...",
    L"金鑰目錄",
    L"金鑰恢復數 Kₖ",
    L"金鑰分片數 Nₖ",
    L"同時保留一份完整 .ssskey 備份",
    L"開始分片打包",

    // Restore files tab
    L"1. 選擇目錄或分片檔案 (自動搜尋同目錄下的 *.sss 分片)",
    L"掃描目錄",
    L"新增分片...",
    L"驗證本目錄完整性",
    L"2. 找到的分片組 (依 Archive UUID 自動分組)",
    L"3. 重建檔案設定",
    L"解壓密碼",
    L"金鑰檔案",
    L"選 .ssskey",
    L"金鑰分片",
    L"選 .ssskey.*",
    L"立即重建檔案",
    L"尚未掃描到分片檔案。",
    L"未找到有效的 SSStorage (*.sss) 分片檔案。",
    L"未選擇分片歸檔。",
    L"所選路徑不存在。",

    // Key restore tab
    L"1. 選擇目錄或金鑰分片檔案 (自動搜尋同目錄下的 *.ssskey.* 分片)",
    L"2. 找到的金鑰分片組 (依 Key Set UUID 自動分組)",
    L"3. 重建金鑰設定 (.ssskey)",
    L"獨立重建金鑰 (.ssskey)",
    L"尚未掃描到金鑰分片 (.ssskey.001 ...)。",
    L"未找到有效的金鑰分片 (*.ssskey.001 ...)。",
    L"所選路徑不存在。",

    // Encryption & compression short labels
    L"不加密 (僅 AONT + 分片)",
    L"密碼加密 (Argon2id + AES-256-GCM)",
    L"單一金鑰檔案 (.ssskey)",
    L"分片金鑰檔案 (.ssskey.001...)",
    {
        L"不壓縮",
        L"快速 (XPRESS)",
        L"標準 (MSZIP)",
        L"高壓縮 (LZMS)",
        L"未知",
    },

    // Dialog titles
    L"選擇要分片打包的檔案",
    L"選擇要分片打包的資料夾",
    L"選擇單一金鑰檔案 (.ssskey) 的儲存路徑",
    L"選擇金鑰分片輸出目錄",
    L"選擇包含 *.sss 分片的資料夾",
    L"新增 .sss 分片檔案",
    L"選擇 .ssskey 金鑰檔案",
    L"選擇 .ssskey.* 金鑰分片所在目錄",
    L"選擇重建輸出目錄",
    L"選擇包含 *.ssskey.* 金鑰分片的目錄",
    L"選擇一個 .ssskey.* 金鑰分片以自動搜尋同目錄分片",
    L"儲存重建後的金鑰檔案",

    // File dialog filters
    L"SSStorage 分片 (*.sss*)",
    L"SSStorage 金鑰檔案 (*.ssskey)",
    L"SSStorage 金鑰檔案 (*.ssskey;*.ssskey.*)",
    L"SSStorage 金鑰分片 (*.ssskey.*)",
    L"所有檔案 (*.*)",

    // Status & validation messages
    L"分片數量僅允許輸入數字。",
    L"密碼僅允許英文字母、數字及常用特殊符號。",
    L"檔案分片數必須在 2 ~ 255 之間。",
    L"最小恢復數必須在 2 ~ 255 之間。",
    L"最小恢復數必須小於等於檔案分片數。",
    L"金鑰分片數必須在 2 ~ 64 之間。",
    L"金鑰恢復數必須在 2 ~ 64 之間。",
    L"金鑰恢復數必須小於等於金鑰分片數。",
    L"請先新增需要分片打包的檔案或資料夾。",
    L"請指定輸出目錄。",
    L"請輸入加密密碼。",
    L"兩次輸入的密碼不一致。",
    L"請指定單一金鑰檔案 (.ssskey) 的儲存路徑。",
    L"請先掃描並選擇一個分片組。",
    L"目前分片組的有效分片數量不足，無法恢復。",
    L"請選擇重建後的 .ssskey 檔案，或選擇 .ssskey.* 金鑰分片所在目錄。",
    L"所選金鑰檔案 (.ssskey) 不存在。",
    L"所選金鑰分片目錄不存在。",
    L"未在所選目錄中找到金鑰分片檔案。",
    L"未在所選路徑中找到有效的金鑰分片檔案。",
    L"有效金鑰分片數量不足，無法滿足金鑰恢復門檻。",
    L"所選金鑰分片與目前分片組不相符。",
    L"請先選擇目錄或分片檔案再驗證。",
    L"請先選擇目錄或金鑰分片檔案再驗證。",
    L"請先掃描並選擇一組金鑰分片。",
    L"請指定重建後的 .ssskey 儲存路徑。",
    L"輸出路徑不能是已存在的目錄，請指定 .ssskey 檔案路徑。",
    L"選擇的輸出目錄不存在。",
    L"所選路徑不存在。",
    L"未在所選目錄中找到分片檔案。",
    L"未在所選路徑中找到有效的分片檔案。",
    L"未在所選檔案中找到有效的分片檔案。",
    L"未變更右鍵選單（可能已取消系統管理員權限確認）。",
    L"操作失敗，請檢查檔案與設定。",
    L"輸入參數無效，請檢查填寫內容。",
    L"找不到所需檔案或目錄。",
    L"檔案讀寫失敗，請檢查路徑權限或磁碟空間。",
    L"有效分片數量不足，無法完成重建。",
    L"偵測到分片檔案損壞或檢查碼不符。",
    L"所選分片不屬於同一歸檔或金鑰組。",
    L"密碼或金鑰無效，或與目前分片組不相符。",
    L"密碼或金鑰錯誤，或分片資料已損壞，解密驗證失敗。",
    L"歸檔資料解壓失敗，資料可能已損壞。",
    L"AONT 完整性驗證失敗，分片可能混入了不一致的資料。",
    L"Reed-Solomon 糾錯重建失敗，請檢查分片完整性與一致性。",
    L"操作已取消。",
    L"偵測到不安全的歸檔路徑，已阻止操作。",
    L"加解密運算失敗，請檢查輸入參數。",
    L"檔案格式無效或已損壞，無法解析。",
    L"目標檔案已存在。",
    L"內部處理錯誤，請重試。",

    // Progress & completion messages
    L"正在處理，請稍候...",
    L"單片超過 4 GB，等待使用者確認...",
    L"分片打包完成！已產生 ",
    L" 個分片檔案 (每片約 ",
    L")。",
    L" 金鑰檔案：",
    L" 已產生 ",
    L" 個金鑰分片。",
    L"重建成功！已恢復「",
    L"」至 ",
    L" (使用 ",
    L" 片)。",
    L"金鑰獨立重建成功 (",
    L"-of-",
    L")！已儲存至：",
    L"已自動重建金鑰檔案至：",
    L"右鍵快速分片模式（預設 3/5 不加密），準備開始分片打包...",
    L"已成功為所有使用者註冊 Windows 右鍵選單 (HKLM)。",
    L"已成功解除安裝全域 Windows 右鍵選單。",

    // Verification messages
    L"驗證完成：歸檔「",
    L"」共 ",
    L" 片 SHA-256 驗證通過",
    L"，無損壞分片。",
    L"，偵測到 ",
    L" 片損壞！",
    L"未在所選路徑中找到可驗證的分片檔案。",

    L"驗證完成：目錄中共發現 ",
    L" 個金鑰分片，SHA-256 驗證通過 ",
    L" 個",
    L"，無損壞分片。",
    L"，偵測到 ",
    L" 個損壞分片！",
    L"未在所選路徑中找到可驗證的金鑰分片檔案。",

    // Scan results
    L"掃描完成：共找到 ",
    L" 組歸檔分片。",
    L"掃描完成：共找到 ",
    L" 組金鑰分片。",
    L"已從右鍵選單加入 ",
    L" 個檔案/資料夾至待分片清單。",

    // Group listbox formatting fragments
    L"有效 ",
    L"/",
    L" [可恢復]",
    L" [分片不足]",
    L"Key Set ID: ",
    L"   門檻: ",
    L"   有效分片: ",
    L"   → 可獨立重建金鑰",
    L"   → 金鑰分片不足",
    L"歸檔 ID: ",
    L"   壓縮: ",
    L"   單片大小: ",
    L"有效分片: ",
    L"   缺失: ",
    L" 片",
    L"   [損壞已跳過: ",
    L"   → 符合恢復條件",
    L"   → 有效分片不足，無法恢復",
    L"archive",
};

constexpr LangStrings kEnStrings = {
    ActiveLang::EnUS,

    // Header
    L"About",
    L"Language",
    L"Follow System",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"About SSStorage",
    L"Version: ",
    L"Arch: ",
    L"Author: @bg2foa",
    L"GitHub Repository: ",
    L"OK",

    // Tabs
    L"Shard",
    L"Restore Files",
    L"Restore Key",

    // Common
    L"Output Folder",
    L"Browse...",
    L"Clear",
    L"Ready. Drag and drop files/folders into the window, or click Add.",

    // Split tab
    L"1. Files / Folders to Split (Drag and Drop Supported)",
    L"Add Files...",
    L"Add Folder...",
    L"Remove",
    L"2. Sharding and Compression (2 – 255 Shards)",
    L"Preset",
    {
        L"3 / 5 (Recommended · Tolerates 2 Lost)",
        L"2 / 3 (Dual Backup · Tolerates 1 Lost)",
        L"4 / 7 (Balanced Fault Tolerance)",
        L"5 / 9 (High Fault Tolerance)",
        L"10 / 16 (Large Files Recommended)",
        L"20 / 64 (Distributed Cold Storage)",
        L"Custom",
    },
    L"Min (K)",
    L"Total (N)",
    L"Compression",
    {
        L"Standard (MSZIP / DEFLATE)",
        L"Fast (XPRESS-Huffman)",
        L"Max (LZMS)",
        L"Store (TAR only)",
    },
    L"3. Encryption and Key Mode (Optional)",
    L"Encryption",
    {
        L"None (AONT + Reed-Solomon Sharding)",
        L"Password (Argon2id + AES-256-GCM)",
        L"Single Key File (*.ssskey)",
        L"Sharded Key Files (*.ssskey.001 ... 2–64 Shares)",
    },
    L"Password",
    L"Confirm",
    L"KDF Preset",
    {
        L"Standard (64 MB, t=3, p=2)",
        L"High (256 MB, t=4, p=2)",
        L"Fast (16 MB, t=2, p=2)",
    },
    L"Key File",
    L"Choose...",
    L"Key Folder",
    L"Key Min",
    L"Key Total",
    L"Also save a standalone .ssskey backup",
    L"Start Splitting",

    // Restore files tab
    L"1. Select Folder or Shard File (Auto-discover *.sss)",
    L"Scan Folder",
    L"Add Shards...",
    L"Verify Integrity",
    L"2. Discovered Shard Groups (Grouped by Archive UUID)",
    L"3. Restore Settings",
    L"Password",
    L"Key File",
    L"Select .ssskey",
    L"Key Shards",
    L"Select .ssskey.*",
    L"Restore Files",
    L"No shard files scanned yet.",
    L"No valid SSStorage (*.sss) shard files found.",
    L"No shard group selected.",
    L"The selected path does not exist.",

    // Key restore tab
    L"1. Select Folder or Key Shard (Auto-discover *.ssskey.*)",
    L"2. Discovered Key Shard Groups (Grouped by Key Set UUID)",
    L"3. Key Restore Settings (.ssskey)",
    L"Restore Key (.ssskey)",
    L"No key shards scanned yet (.ssskey.001 ...).",
    L"No valid key shards found (*.ssskey.001 ...).",
    L"The selected path does not exist.",

    // Encryption & compression short labels
    L"None (AONT + Sharding)",
    L"Password (Argon2id + AES-256-GCM)",
    L"Single Key File (.ssskey)",
    L"Sharded Key Files (.ssskey.001...)",
    {
        L"Store (None)",
        L"Fast (XPRESS)",
        L"Standard (MSZIP)",
        L"Max (LZMS)",
        L"Unknown",
    },

    // Dialog titles
    L"Select Files to Split",
    L"Select Folder to Split",
    L"Choose Save Location for Single Key File (.ssskey)",
    L"Choose Output Folder for Key Shards",
    L"Select Folder Containing *.sss Shards",
    L"Add .sss Shard Files",
    L"Select .ssskey Key File",
    L"Select Folder Containing .ssskey.* Key Shards",
    L"Select Restore Output Folder",
    L"Select Folder Containing *.ssskey.* Key Shards",
    L"Select a .ssskey.* Key Shard to Auto-Discover Folder",
    L"Save Reconstructed Key File",

    // File dialog filters
    L"SSStorage Shards (*.sss*)",
    L"SSStorage Key File (*.ssskey)",
    L"SSStorage Key Files (*.ssskey;*.ssskey.*)",
    L"SSStorage Key Shards (*.ssskey.*)",
    L"All Files (*.*)",

    // Status & validation messages
    L"Shard counts allow digits (0-9) only.",
    L"Password allows ASCII letters, digits, and common symbols only.",
    L"Total shards (N) must be between 2 and 255.",
    L"Minimum shards (K) must be between 2 and 255.",
    L"Minimum shards (K) must be <= total shards (N).",
    L"Key total must be between 2 and 64.",
    L"Key threshold must be between 2 and 64.",
    L"Key threshold must be <= key total.",
    L"Please add at least one file or folder to split.",
    L"Please specify an output folder.",
    L"Please enter an encryption password.",
    L"Passwords do not match.",
    L"Please specify a save path for the .ssskey file.",
    L"Please scan and select a shard group first.",
    L"Not enough valid shards in the selected group to restore.",
    L"Please select a restored .ssskey file or a folder containing .ssskey.* shards.",
    L"The selected key file (.ssskey) does not exist.",
    L"The selected key shards folder does not exist.",
    L"No key shard files found in the selected folder.",
    L"No valid key shard files found in the selected path.",
    L"Not enough valid key shards to meet the key threshold.",
    L"The selected key shards do not match this shard group.",
    L"Please select a folder or shard file to verify first.",
    L"Please select a folder or key shard file to verify first.",
    L"Please scan and select a key shard group first.",
    L"Please specify the output .ssskey file path.",
    L"Output path cannot be an existing folder; please specify a .ssskey file path.",
    L"The selected output folder does not exist.",
    L"The selected path does not exist.",
    L"No shard files found in the selected folder.",
    L"No valid shard files found in the selected path.",
    L"No valid shard files found in the selected files.",
    L"Context menu was not changed (administrator prompt may have been cancelled).",
    L"Operation failed. Please check your files and settings.",
    L"Invalid input parameters. Please check your entries.",
    L"Required file or folder not found.",
    L"File I/O failed. Please check folder permissions or disk space.",
    L"Not enough valid shards to complete restoration.",
    L"Corrupted shard detected or SHA-256 checksum mismatch.",
    L"Selected shards do not belong to the same archive or key group.",
    L"Invalid password or key, or mismatch with this shard group.",
    L"Wrong password/key or corrupted data (authentication failed).",
    L"Archive decompression failed; data may be corrupted.",
    L"AONT integrity check failed; shards may be mismatched or corrupted.",
    L"Reed-Solomon decoding failed. Please check shard integrity and consistency.",
    L"Operation cancelled.",
    L"Unsafe archive path detected; extraction blocked.",
    L"Cryptographic operation failed. Please check input parameters.",
    L"Invalid or corrupted file format.",
    L"Target file already exists.",
    L"Internal error. Please try again.",

    // Progress & completion messages
    L"Processing, please wait...",
    L"Single shard exceeds 4 GB, awaiting confirmation...",
    L"Split complete! Created ",
    L" shard files (each ~",
    L").",
    L" Key file: ",
    L" Generated ",
    L" key shards.",
    L"Restore succeeded! Restored \"",
    L"\" to ",
    L" (using ",
    L" shards).",
    L"Standalone key restore succeeded (",
    L"-of-",
    L")! Saved to: ",
    L"Auto-restored key saved to: ",
    L"Quick split mode (default 3/5, unencrypted), starting...",
    L"Registered global Windows right-click menu (HKLM).",
    L"Removed global Windows right-click menu.",

    // Verification messages
    L"Verified archive \"",
    L"\": ",
    L" shards passed SHA-256",
    L", no corrupted shards.",
    L", detected ",
    L" corrupted!",
    L"No verifiable shard files found in the selected path.",

    L"Verified key shards in folder: found ",
    L" key shards, ",
    L" passed SHA-256",
    L", no corrupted shards.",
    L", detected ",
    L" corrupted!",
    L"No verifiable key shard files found in the selected path.",

    // Scan results
    L"Scan complete: found ",
    L" archive shard group(s).",
    L"Scan complete: found ",
    L" key shard group(s).",
    L"Added ",
    L" item(s) from right-click menu to the input list.",

    // Group listbox formatting fragments
    L"Valid ",
    L"/",
    L" [Restorable]",
    L" [Insufficient]",
    L"Key Set ID: ",
    L"   Threshold: ",
    L"   Valid Shares: ",
    L"   → Ready to restore key",
    L"   → Insufficient key shares",
    L"Archive ID: ",
    L"   Compression: ",
    L"   Shard Size: ",
    L"Valid Shards: ",
    L"   Missing: ",
    L"",
    L"   [Corrupted skipped: ",
    L"   → Ready to restore",
    L"   → Insufficient valid shards",
    L"archive",
};

constexpr LangStrings kRuStrings = {
    ActiveLang::RuRU,

    // Header
    L"О программе",
    L"Язык",
    L"Как в системе",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"О программе SSStorage",
    L"Версия: ",
    L"Архитектура: ",
    L"Автор: @bg2foa",
    L"Репозиторий GitHub: ",
    L"OK",

    // Tabs
    L"Разделение",
    L"Восст. файлы",
    L"Восст. ключ",

    // Common
    L"Папка вывода",
    L"Обзор...",
    L"Очистить",
    L"Готово. Перетащите файлы или папки в окно либо нажмите кнопку добавления.",

    // Split tab
    L"1. Файлы и папки для разделения (поддержка перетаскивания)",
    L"Добавить...",
    L"Папка...",
    L"Удалить",
    L"2. Разделение и сжатие (2 – 255 частей)",
    L"Пресет",
    {
        L"3 / 5 (Рекомендуется · потеря до 2 частей)",
        L"2 / 3 (Двойная копия · потеря до 1 части)",
        L"4 / 7 (Сбалансированная отказоустойчивость)",
        L"5 / 9 (Высокая отказоустойчивость)",
        L"10 / 16 (Рекомендуется для больших файлов)",
        L"20 / 64 (Распределённое холодное хранение)",
        L"Свой вариант",
    },
    L"Мин. (K)",
    L"Всего (N)",
    L"Сжатие",
    {
        L"Стандартное (MSZIP / DEFLATE)",
        L"Быстрое (XPRESS-Huffman)",
        L"Максимальное (LZMS)",
        L"Без сжатия (только TAR)",
    },
    L"3. Шифрование и режим ключа (необязательно)",
    L"Шифрование",
    {
        L"Без шифрования (только AONT + Reed-Solomon)",
        L"Пароль (Argon2id + AES-256-GCM)",
        L"Единый файл ключа (*.ssskey)",
        L"Осколки ключа (*.ssskey.001 ... 2–64 части)",
    },
    L"Пароль",
    L"Повтор",
    L"Профиль KDF",
    {
        L"Стандартный (64 МБ, t=3, p=2)",
        L"Высокий (256 МБ, t=4, p=2)",
        L"Быстрый (16 МБ, t=2, p=2)",
    },
    L"Файл ключа",
    L"Выбрать...",
    L"Папка ключей",
    L"Ключ Kₖ",
    L"Ключ Nₖ",
    L"Также сохранить отдельную копию .ssskey",
    L"Начать разделение",

    // Restore files tab
    L"1. Выберите папку или осколок (автопоиск *.sss)",
    L"Сканировать",
    L"Добавить...",
    L"Проверить",
    L"2. Найденные группы осколков (по Archive UUID)",
    L"3. Параметры восстановления",
    L"Пароль",
    L"Файл ключа",
    L"Выбрать .ssskey",
    L"Осколки ключа",
    L"Выбрать .ssskey.*",
    L"Восстановить файлы",
    L"Осколки ещё не отсканированы.",
    L"Действительные осколки SSStorage (*.sss) не найдены.",
    L"Группа осколков не выбрана.",
    L"Указанный путь не существует.",

    // Key restore tab
    L"1. Выберите папку или осколок ключа (автопоиск *.ssskey.*)",
    L"2. Найденные группы осколков ключа (по Key Set UUID)",
    L"3. Параметры восстановления ключа (.ssskey)",
    L"Восстановить ключ (.ssskey)",
    L"Осколки ключа ещё не отсканированы (.ssskey.001 ...).",
    L"Действительные осколки ключа (*.ssskey.001 ...) не найдены.",
    L"Указанный путь не существует.",

    // Encryption & compression short labels
    L"Без шифрования (AONT + осколки)",
    L"Пароль (Argon2id + AES-256-GCM)",
    L"Единый ключ (.ssskey)",
    L"Осколки ключа (.ssskey.001...)",
    {
        L"Без сжатия",
        L"Быстрое (XPRESS)",
        L"Стандартное (MSZIP)",
        L"Максимальное (LZMS)",
        L"Неизвестно",
    },

    // Dialog titles
    L"Выберите файлы для разделения",
    L"Выберите папку для разделения",
    L"Выберите путь сохранения файла ключа (.ssskey)",
    L"Выберите папку вывода осколков ключа",
    L"Выберите папку с осколками *.sss",
    L"Выберите файлы осколков .sss",
    L"Выберите файл ключа .ssskey",
    L"Выберите папку с осколками ключа .ssskey.*",
    L"Выберите папку для восстановления",
    L"Выберите папку с осколками ключа *.ssskey.*",
    L"Выберите осколок .ssskey.* для автопоиска папки",
    L"Сохранить восстановленный файл ключа",

    // File dialog filters
    L"Осколки SSStorage (*.sss*)",
    L"Файл ключа SSStorage (*.ssskey)",
    L"Файлы ключа SSStorage (*.ssskey;*.ssskey.*)",
    L"Осколки ключа SSStorage (*.ssskey.*)",
    L"Все файлы (*.*)",

    // Status & validation messages
    L"Количество частей может содержать только цифры (0-9).",
    L"Пароль может содержать только латинские буквы, цифры и распространённые символы.",
    L"Общее число частей (N) должно быть от 2 до 255.",
    L"Минимум частей (K) должен быть от 2 до 255.",
    L"Минимум частей (K) не может превышать общее число (N).",
    L"Число осколков ключа (Nk) должно быть от 2 до 64.",
    L"Порог ключа (Kk) должен быть от 2 до 64.",
    L"Порог ключа (Kk) не может превышать число осколков ключа (Nk).",
    L"Сначала добавьте хотя бы один файл или папку для разделения.",
    L"Укажите папку вывода.",
    L"Введите пароль шифрования.",
    L"Введённые пароли не совпадают.",
    L"Укажите путь сохранения файла ключа (.ssskey).",
    L"Сначала выполните сканирование и выберите группу осколков.",
    L"Недостаточно действительных осколков в выбранной группе.",
    L"Выберите файл .ssskey или папку с осколками ключа .ssskey.*.",
    L"Выбранный файл ключа (.ssskey) не существует.",
    L"Выбранная папка осколков ключа не существует.",
    L"В выбранной папке не найдено осколков ключа.",
    L"По указанному пути не найдено действительных осколков ключа.",
    L"Недостаточно действительных осколков ключа для заданного порога.",
    L"Выбранные осколки ключа не соответствуют этой группе.",
    L"Сначала выберите папку или файл осколка для проверки.",
    L"Сначала выберите папку или файл осколка ключа для проверки.",
    L"Сначала выполните сканирование и выберите группу осколков ключа.",
    L"Укажите путь сохранения восстановленного файла .ssskey.",
    L"Путь вывода не может быть существующей папкой; укажите путь к файлу .ssskey.",
    L"Выбранная папка вывода не существует.",
    L"Указанный путь не существует.",
    L"В выбранной папке не найдено осколков.",
    L"По указанному пути не найдено действительных осколков.",
    L"В выбранных файлах не найдено действительных осколков.",
    L"Контекстное меню не изменено (возможно, отменён запрос прав администратора).",
    L"Операция не выполнена. Проверьте файлы и параметры.",
    L"Недопустимые входные параметры. Проверьте введённые данные.",
    L"Требуемый файл или папка не найдены.",
    L"Ошибка ввода-вывода. Проверьте права доступа и место на диске.",
    L"Недостаточно действительных осколков для восстановления.",
    L"Обнаружен повреждённый осколок или несовпадение контрольной суммы SHA-256.",
    L"Выбранные осколки не принадлежат одному архиву или группе ключей.",
    L"Неверный пароль или ключ, либо они не соответствуют этой группе осколков.",
    L"Неверный пароль/ключ либо данные повреждены (ошибка аутентификации).",
    L"Ошибка распаковки архива; данные могут быть повреждены.",
    L"Ошибка проверки целостности AONT; осколки несовместимы или повреждены.",
    L"Ошибка восстановления Reed-Solomon. Проверьте целостность осколков.",
    L"Операция отменена.",
    L"Обнаружен небезопасный путь в архиве; распаковка заблокирована.",
    L"Ошибка криптографической операции. Проверьте параметры.",
    L"Недопустимый или повреждённый формат файла.",
    L"Целевой файл уже существует.",
    L"Внутренняя ошибка. Повторите попытку.",

    // Progress & completion messages
    L"Обработка, пожалуйста, подождите...",
    L"Размер одного осколка превышает 4 ГБ, ожидание подтверждения...",
    L"Разделение завершено! Создано ",
    L" осколков (каждый ~",
    L").",
    L" Файл ключа: ",
    L" Создано ",
    L" осколков ключа.",
    L"Восстановление выполнено! «",
    L"» восстановлен в ",
    L" (использовано ",
    L" осколков).",
    L"Ключ успешно восстановлен (",
    L"-из-",
    L")! Сохранено в: ",
    L"Автоматически восстановленный ключ сохранён в: ",
    L"Быстрое разделение из контекстного меню (3/5 без шифрования), запуск...",
    L"Глобальное контекстное меню Windows успешно зарегистрировано (HKLM).",
    L"Глобальное контекстное меню Windows удалено.",

    // Verification messages
    L"Проверка завершена: архив «",
    L"»: ",
    L" осколков прошли проверку SHA-256",
    L", повреждений нет.",
    L", обнаружено повреждённых: ",
    L"!",
    L"По указанному пути не найдено осколков для проверки.",

    L"Проверка завершена: в папке найдено ",
    L" осколков ключа, прошли проверку SHA-256: ",
    L"",
    L", повреждений нет.",
    L", обнаружено повреждённых: ",
    L"!",
    L"По указанному пути не найдено осколков ключа для проверки.",

    // Scan results
    L"Сканирование завершено: найдено ",
    L" групп осколков архива.",
    L"Сканирование завершено: найдено ",
    L" групп осколков ключа.",
    L"Из контекстного меню в список добавлено элементов: ",
    L".",

    // Group listbox formatting fragments
    L"Годных ",
    L"/",
    L" [Восстановимо]",
    L" [Недостаточно осколков]",
    L"Key Set ID: ",
    L"   Порог: ",
    L"   Годных осколков: ",
    L"   → Готово к восстановлению ключа",
    L"   → Недостаточно осколков ключа",
    L"ID архива: ",
    L"   Сжатие: ",
    L"   Размер осколка: ",
    L"Годных осколков: ",
    L"   Отсутствует: ",
    L"",
    L"   [Повреждено и пропущено: ",
    L"   → Готово к восстановлению",
    L"   → Недостаточно годных осколков",
    L"архив",
};

constexpr LangStrings kEsStrings = {
    ActiveLang::EsES,

    // Header
    L"Acerca de",
    L"Idioma",
    L"Idioma del sistema",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"Acerca de SSStorage",
    L"Versión: ",
    L"Arquitectura: ",
    L"Autor: @bg2foa",
    L"Repositorio GitHub: ",
    L"Aceptar",

    // Tabs
    L"Dividir",
    L"Restaurar",
    L"Rest. clave",

    // Common
    L"Carpeta de salida",
    L"Examinar...",
    L"Limpiar",
    L"Listo. Arrastre archivos o carpetas a la ventana, o pulse Añadir.",

    // Split tab
    L"1. Archivos / carpetas a dividir (admite arrastrar y soltar)",
    L"Añadir archivos...",
    L"Añadir carpeta...",
    L"Quitar",
    L"2. Fragmentación y compresión (2 – 255 fragmentos)",
    L"Preajuste",
    {
        L"3 / 5 (Recomendado · tolera perder 2)",
        L"2 / 3 (Doble copia · tolera perder 1)",
        L"4 / 7 (Tolerancia equilibrada)",
        L"5 / 9 (Alta tolerancia a fallos)",
        L"10 / 16 (Recomendado para grandes)",
        L"20 / 64 (Almacenamiento distribuido)",
        L"Personalizado",
    },
    L"Mín. (K)",
    L"Total (N)",
    L"Compresión",
    {
        L"Estándar (MSZIP / DEFLATE)",
        L"Rápida (XPRESS-Huffman)",
        L"Máxima (LZMS)",
        L"Sin compresión (solo TAR)",
    },
    L"3. Cifrado y modo de clave (opcional)",
    L"Cifrado",
    {
        L"Ninguno (solo AONT + Reed-Solomon)",
        L"Contraseña (Argon2id + AES-256-GCM)",
        L"Archivo de clave único (*.ssskey)",
        L"Clave fragmentada (*.ssskey.001 ... 2–64)",
    },
    L"Contraseña",
    L"Confirmar",
    L"Nivel KDF",
    {
        L"Estándar (64 MB, t=3, p=2)",
        L"Alto (256 MB, t=4, p=2)",
        L"Rápido (16 MB, t=2, p=2)",
    },
    L"Ruta clave",
    L"Elegir...",
    L"Carpeta clave",
    L"Clave Kₖ",
    L"Clave Nₖ",
    L"Guardar también una copia .ssskey aparte",
    L"Iniciar división",

    // Restore files tab
    L"1. Seleccionar carpeta o fragmento (busca *.sss automáticamente)",
    L"Escanear",
    L"Añadir frag...",
    L"Verificar carpeta",
    L"2. Grupos de fragmentos (agrupados por UUID de archivo)",
    L"3. Opciones de restauración",
    L"Contraseña",
    L"Archivo clave",
    L"Elegir .ssskey",
    L"Frag. clave",
    L"Elegir .ssskey.*",
    L"Restaurar archivos",
    L"Aún no se han escaneado fragmentos.",
    L"No se encontraron fragmentos SSStorage (*.sss) válidos.",
    L"No se seleccionó ningún grupo de fragmentos.",
    L"La ruta seleccionada no existe.",

    // Key restore tab
    L"1. Seleccionar carpeta o frag. de clave (busca *.ssskey.*)",
    L"2. Grupos de fragmentos de clave (por Key Set UUID)",
    L"3. Restaurar clave (.ssskey)",
    L"Restaurar clave (.ssskey)",
    L"Aún no se han escaneado fragmentos de clave (.ssskey.001 ...).",
    L"No se encontraron fragmentos de clave válidos (*.ssskey.001 ...).",
    L"La ruta seleccionada no existe.",

    // Encryption & compression short labels
    L"Sin cifrado (AONT + frag.)",
    L"Contraseña (Argon2id + AES-256-GCM)",
    L"Clave única (.ssskey)",
    L"Clave fragmentada (.ssskey.001...)",
    {
        L"Sin compresión",
        L"Rápida (XPRESS)",
        L"Estándar (MSZIP)",
        L"Máxima (LZMS)",
        L"Desconocido",
    },

    // Dialog titles
    L"Seleccionar archivos para dividir",
    L"Seleccionar carpeta para dividir",
    L"Elegir ruta del archivo de clave único (.ssskey)",
    L"Elegir carpeta para fragmentos de clave",
    L"Seleccionar carpeta con fragmentos *.sss",
    L"Añadir archivos de fragmentos .sss",
    L"Seleccionar archivo de clave .ssskey",
    L"Seleccionar carpeta con fragmentos .ssskey.*",
    L"Seleccionar carpeta de salida",
    L"Seleccionar carpeta con fragmentos *.ssskey.*",
    L"Seleccionar un fragmento .ssskey.* para buscar en la carpeta",
    L"Guardar archivo de clave reconstruido",

    // File dialog filters
    L"Fragmentos SSStorage (*.sss*)",
    L"Archivo de clave SSStorage (*.ssskey)",
    L"Archivos de clave SSStorage (*.ssskey;*.ssskey.*)",
    L"Fragmentos de clave SSStorage (*.ssskey.*)",
    L"Todos los archivos (*.*)",

    // Status & validation messages
    L"El número de fragmentos solo admite dígitos (0-9).",
    L"La contraseña solo admite letras ASCII, dígitos y símbolos comunes.",
    L"El total de fragmentos (N) debe estar entre 2 y 255.",
    L"El mínimo de fragmentos (K) debe estar entre 2 y 255.",
    L"El mínimo (K) debe ser menor o igual que el total (N).",
    L"El total de fragmentos de clave (Nk) debe estar entre 2 y 64.",
    L"El mínimo de fragmentos de clave (Kk) debe estar entre 2 y 64.",
    L"El mínimo de clave (Kk) debe ser <= total (Nk).",
    L"Añada primero al menos un archivo o carpeta para dividir.",
    L"Especifique una carpeta de salida.",
    L"Introduzca una contraseña de cifrado.",
    L"Las contraseñas no coinciden.",
    L"Especifique la ruta de guardado del archivo .ssskey.",
    L"Escanee y seleccione primero un grupo de fragmentos.",
    L"No hay suficientes fragmentos válidos en el grupo seleccionado.",
    L"Seleccione un archivo .ssskey o una carpeta con fragmentos .ssskey.*.",
    L"El archivo de clave seleccionado (.ssskey) no existe.",
    L"La carpeta de fragmentos de clave seleccionada no existe.",
    L"No se encontraron fragmentos de clave en la carpeta seleccionada.",
    L"No se encontraron fragmentos de clave válidos en la ruta seleccionada.",
    L"No hay suficientes fragmentos de clave válidos para el umbral.",
    L"Los fragmentos de clave seleccionados no coinciden con este grupo.",
    L"Seleccione primero una carpeta o archivo de fragmento para verificar.",
    L"Seleccione primero una carpeta o archivo de fragmento de clave para verificar.",
    L"Escanee y seleccione primero un grupo de fragmentos de clave.",
    L"Especifique la ruta de salida del archivo .ssskey.",
    L"La ruta de salida no puede ser una carpeta existente; indique un archivo .ssskey.",
    L"La carpeta de salida seleccionada no existe.",
    L"La ruta seleccionada no existe.",
    L"No se encontraron fragmentos en la carpeta seleccionada.",
    L"No se encontraron fragmentos válidos en la ruta seleccionada.",
    L"No se encontraron fragmentos válidos en los archivos seleccionados.",
    L"No se modificó el menú contextual (puede haber cancelado el aviso de administrador).",
    L"La operación falló. Compruebe los archivos y la configuración.",
    L"Parámetros no válidos. Revise los datos introducidos.",
    L"No se encontró el archivo o carpeta requerido.",
    L"Error de E/S. Compruebe los permisos o el espacio en disco.",
    L"No hay suficientes fragmentos válidos para completar la restauración.",
    L"Fragmento dañado detectado o discrepancia en la suma SHA-256.",
    L"Los fragmentos seleccionados no pertenecen al mismo archivo o grupo de claves.",
    L"Contraseña o clave no válida, o no coincide con este grupo.",
    L"Contraseña/clave incorrecta o datos dañados (falló la autenticación).",
    L"Error al descomprimir el archivo; los datos pueden estar dañados.",
    L"Falló la verificación de integridad AONT; los fragmentos no coinciden o están dañados.",
    L"Falló la reconstrucción Reed-Solomon. Compruebe la integridad de los fragmentos.",
    L"Operación cancelada.",
    L"Ruta no segura detectada en el archivo; extracción bloqueada.",
    L"Error en la operación criptográfica. Compruebe los parámetros.",
    L"Formato de archivo no válido o dañado.",
    L"El archivo de destino ya existe.",
    L"Error interno. Inténtelo de nuevo.",

    // Progress & completion messages
    L"Procesando, espere...",
    L"Un fragmento supera 4 GB, esperando confirmación...",
    L"División completada. Fragmentos generados: ",
    L" (cada uno ~",
    L").",
    L" Archivo de clave: ",
    L" Fragmentos de clave generados: ",
    L".",
    L"Restauración completada: se restauró \"",
    L"\" en ",
    L" (fragmentos usados: ",
    L").",
    L"Clave restaurada correctamente (",
    L"-de-",
    L"). Guardada en: ",
    L"Clave restaurada automáticamente en: ",
    L"Modo rápido desde el menú contextual (3/5 sin cifrar), iniciando...",
    L"Menú contextual global de Windows registrado (HKLM).",
    L"Menú contextual global de Windows eliminado.",

    // Verification messages
    L"Verificación completada para \"",
    L"\": ",
    L" fragmentos superaron SHA-256",
    L", sin fragmentos dañados.",
    L", dañados: ",
    L"!",
    L"No se encontraron fragmentos verificables en la ruta seleccionada.",

    L"Verificación completada: fragmentos de clave encontrados: ",
    L", superaron SHA-256: ",
    L"",
    L", sin fragmentos dañados.",
    L", dañados: ",
    L"!",
    L"No se encontraron fragmentos de clave verificables en la ruta seleccionada.",

    // Scan results
    L"Escaneo completado. Grupos de fragmentos encontrados: ",
    L".",
    L"Escaneo completado. Grupos de fragmentos de clave encontrados: ",
    L".",
    L"Elementos añadidos desde el menú contextual a la lista: ",
    L".",

    // Group listbox formatting fragments
    L"Válidos ",
    L"/",
    L" [Restaurable]",
    L" [Insuficientes]",
    L"ID de clave: ",
    L"   Umbral: ",
    L"   Válidos: ",
    L"   → Listo para restaurar clave",
    L"   → Faltan fragmentos de clave",
    L"ID archivo: ",
    L"   Comp.: ",
    L"   Tamaño frag.: ",
    L"Válidos: ",
    L"   Faltan: ",
    L"",
    L"   [Dañados omitidos: ",
    L"   → Restaurable",
    L"   → Fragmentos válidos insuficientes",
    L"archivo",
};

constexpr LangStrings kPtStrings = {
    ActiveLang::PtBR,

    // Header
    L"Sobre",
    L"Idioma",
    L"Idioma do sistema",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"Sobre o SSStorage",
    L"Versão: ",
    L"Arquitetura: ",
    L"Autor: @bg2foa",
    L"Repositório GitHub: ",
    L"OK",

    // Tabs
    L"Dividir",
    L"Restaurar",
    L"Rest. chave",

    // Common
    L"Pasta de saída",
    L"Procurar...",
    L"Limpar",
    L"Pronto. Arraste arquivos/pastas para a janela ou clique em Adicionar.",

    // Split tab
    L"1. Arquivos / pastas para dividir (suporta arrastar e soltar)",
    L"Add. arquivos...",
    L"Add. pasta...",
    L"Remover",
    L"2. Fragmentação e compactação (2 – 255 fragmentos)",
    L"Predefinição",
    {
        L"3 / 5 (Recomendado · tolera perder 2)",
        L"2 / 3 (Cópia dupla · tolera perder 1)",
        L"4 / 7 (Tolerância equilibrada)",
        L"5 / 9 (Alta tolerância a falhas)",
        L"10 / 16 (Recomendado p/ grandes)",
        L"20 / 64 (Armazenamento distribuído)",
        L"Personalizado",
    },
    L"Mín. (K)",
    L"Total (N)",
    L"Compactação",
    {
        L"Padrão (MSZIP / DEFLATE)",
        L"Rápida (XPRESS-Huffman)",
        L"Máxima (LZMS)",
        L"Sem compressão (somente TAR)",
    },
    L"3. Criptografia e modo de chave (opcional)",
    L"Criptografia",
    {
        L"Nenhuma (apenas AONT + Reed-Solomon)",
        L"Senha (Argon2id + AES-256-GCM)",
        L"Arquivo de chave único (*.ssskey)",
        L"Chave fragmentada (*.ssskey.001 ... 2–64)",
    },
    L"Senha",
    L"Confirmar",
    L"Perfil KDF",
    {
        L"Padrão (64 MB, t=3, p=2)",
        L"Alto (256 MB, t=4, p=2)",
        L"Rápido (16 MB, t=2, p=2)",
    },
    L"Arq. chave",
    L"Escolher...",
    L"Pasta chave",
    L"Chave Kₖ",
    L"Chave Nₖ",
    L"Salvar também um backup .ssskey avulso",
    L"Iniciar divisão",

    // Restore files tab
    L"1. Selecione pasta ou fragmento (busca *.sss automaticamente)",
    L"Verificar",
    L"Add. frag...",
    L"Verificar pasta",
    L"2. Grupos de fragmentos encontrados (por UUID de arquivo)",
    L"3. Configurações de restauração",
    L"Senha",
    L"Arq. chave",
    L"Selecionar .ssskey",
    L"Frag. chave",
    L"Selecionar .ssskey.*",
    L"Restaurar arquivos",
    L"Nenhum fragmento verificado ainda.",
    L"Nenhum fragmento SSStorage (*.sss) válido encontrado.",
    L"Nenhum grupo de fragmentos selecionado.",
    L"O caminho selecionado não existe.",

    // Key restore tab
    L"1. Selecione pasta ou frag. de chave (busca *.ssskey.*)",
    L"2. Grupos de fragmentos de chave (por Key Set UUID)",
    L"3. Restauração de chave (.ssskey)",
    L"Restaurar chave (.ssskey)",
    L"Nenhum fragmento de chave verificado ainda (.ssskey.001 ...).",
    L"Nenhum fragmento de chave válido encontrado (*.ssskey.001 ...).",
    L"O caminho selecionado não existe.",

    // Encryption & compression short labels
    L"Sem criptografia (AONT + frag.)",
    L"Senha (Argon2id + AES-256-GCM)",
    L"Chave única (.ssskey)",
    L"Chave fragmentada (.ssskey.001...)",
    {
        L"Sem compressão",
        L"Rápida (XPRESS)",
        L"Padrão (MSZIP)",
        L"Máxima (LZMS)",
        L"Desconhecido",
    },

    // Dialog titles
    L"Selecionar arquivos para dividir",
    L"Selecionar pasta para dividir",
    L"Escolher local do arquivo de chave único (.ssskey)",
    L"Escolher pasta de saída para fragmentos de chave",
    L"Selecionar pasta contendo fragmentos *.sss",
    L"Adicionar arquivos de fragmentos .sss",
    L"Selecionar arquivo de chave .ssskey",
    L"Selecionar pasta com fragmentos .ssskey.*",
    L"Selecionar pasta de saída da restauração",
    L"Selecionar pasta contendo fragmentos *.ssskey.*",
    L"Selecionar um fragmento .ssskey.* para buscar na pasta",
    L"Salvar arquivo de chave reconstruído",

    // File dialog filters
    L"Fragmentos SSStorage (*.sss*)",
    L"Arquivo de chave SSStorage (*.ssskey)",
    L"Arquivos de chave SSStorage (*.ssskey;*.ssskey.*)",
    L"Fragmentos de chave SSStorage (*.ssskey.*)",
    L"Todos os arquivos (*.*)",

    // Status & validation messages
    L"A quantidade de fragmentos aceita apenas dígitos (0-9).",
    L"A senha aceita apenas letras ASCII, dígitos e símbolos comuns.",
    L"O total de fragmentos (N) deve estar entre 2 e 255.",
    L"O mínimo de fragmentos (K) deve estar entre 2 e 255.",
    L"O mínimo (K) deve ser menor ou igual ao total (N).",
    L"O total de fragmentos de chave (Nk) deve estar entre 2 e 64.",
    L"O mínimo de fragmentos de chave (Kk) deve estar entre 2 e 64.",
    L"O mínimo de chave (Kk) deve ser <= total (Nk).",
    L"Adicione primeiro pelo menos um arquivo ou pasta para dividir.",
    L"Especifique uma pasta de saída.",
    L"Digite uma senha de criptografia.",
    L"As senhas não coincidem.",
    L"Especifique o caminho para salvar o arquivo .ssskey.",
    L"Verifique e selecione um grupo de fragmentos primeiro.",
    L"Fragmentos válidos insuficientes no grupo selecionado para restaurar.",
    L"Selecione um arquivo .ssskey ou pasta com fragmentos .ssskey.*.",
    L"O arquivo de chave selecionado (.ssskey) não existe.",
    L"A pasta de fragmentos de chave selecionada não existe.",
    L"Nenhum fragmento de chave encontrado na pasta selecionada.",
    L"Nenhum fragmento de chave válido encontrado no caminho selecionado.",
    L"Fragmentos de chave válidos insuficientes para atingir o limite.",
    L"Os fragmentos de chave selecionados não correspondem a este grupo.",
    L"Selecione primeiro uma pasta ou arquivo de fragmento para verificar.",
    L"Selecione primeiro uma pasta ou fragmento de chave para verificar.",
    L"Verifique e selecione primeiro um grupo de fragmentos de chave.",
    L"Especifique o caminho do arquivo .ssskey de saída.",
    L"O caminho de saída não pode ser uma pasta existente; informe um arquivo .ssskey.",
    L"A pasta de saída selecionada não existe.",
    L"O caminho selecionado não existe.",
    L"Nenhum fragmento encontrado na pasta selecionada.",
    L"Nenhum fragmento válido encontrado no caminho selecionado.",
    L"Nenhum fragmento válido encontrado nos arquivos selecionados.",
    L"O menu de contexto não foi alterado (o prompt de administrador pode ter sido cancelado).",
    L"Falha na operação. Verifique os arquivos e as configurações.",
    L"Parâmetros inválidos. Verifique os campos preenchidos.",
    L"Arquivo ou pasta necessária não encontrada.",
    L"Erro de E/S. Verifique as permissões da pasta ou o espaço em disco.",
    L"Fragmentos válidos insuficientes para concluir a restauração.",
    L"Fragmento corrompido detectado ou divergência na soma SHA-256.",
    L"Os fragmentos selecionados não pertencem ao mesmo arquivo ou grupo de chaves.",
    L"Senha ou chave inválida, ou incompatível com este grupo.",
    L"Senha/chave incorreta ou dados corrompidos (falha na autenticação).",
    L"Falha ao descompactar o arquivo; os dados podem estar corrompidos.",
    L"Falha na verificação de integridade AONT; fragmentos incompatíveis ou corrompidos.",
    L"Falha na reconstrução Reed-Solomon. Verifique a integridade dos fragmentos.",
    L"Operação cancelada.",
    L"Caminho inseguro detectado no arquivo; extração bloqueada.",
    L"Falha na operação criptográfica. Verifique os parâmetros.",
    L"Formato de arquivo inválido ou corrompido.",
    L"O arquivo de destino já existe.",
    L"Erro interno. Tente novamente.",

    // Progress & completion messages
    L"Processando, aguarde...",
    L"Um fragmento excede 4 GB, aguardando confirmação...",
    L"Divisão concluída! Arquivos de fragmentos gerados: ",
    L" (aprox. ",
    L" cada).",
    L" Arquivo de chave: ",
    L" Fragmentos de chave gerados: ",
    L".",
    L"Restauração concluída! \"",
    L"\" restaurado em ",
    L" (fragmentos usados: ",
    L").",
    L"Restauração autônoma de chave concluída (",
    L"-de-",
    L")! Salvo em: ",
    L"Chave restaurada automaticamente salva em: ",
    L"Modo rápido pelo menu de contexto (3/5 sem criptografia), iniciando...",
    L"Menu de contexto global do Windows registrado (HKLM).",
    L"Menu de contexto global do Windows removido.",

    // Verification messages
    L"Verificação concluída para \"",
    L"\": ",
    L" fragmentos aprovados no SHA-256",
    L", nenhum fragmento corrompido.",
    L", corrompidos: ",
    L"!",
    L"Nenhum fragmento verificável encontrado no caminho selecionado.",

    L"Verificação concluída: fragmentos de chave encontrados: ",
    L", aprovados no SHA-256: ",
    L"",
    L", nenhum fragmento corrompido.",
    L", corrompidos: ",
    L"!",
    L"Nenhum fragmento de chave verificável encontrado no caminho selecionado.",

    // Scan results
    L"Verificação concluída. Grupos de fragmentos de arquivo encontrados: ",
    L".",
    L"Verificação concluída. Grupos de fragmentos de chave encontrados: ",
    L".",
    L"Itens adicionados do menu de contexto à lista: ",
    L".",

    // Group listbox formatting fragments
    L"Válidos ",
    L"/",
    L" [Restaurável]",
    L" [Insuficientes]",
    L"ID da chave: ",
    L"   Limite: ",
    L"   Válidos: ",
    L"   → Pronto para restaurar chave",
    L"   → Fragmentos de chave insuficientes",
    L"ID arquivo: ",
    L"   Comp.: ",
    L"   Tam. frag.: ",
    L"Válidos: ",
    L"   Ausentes: ",
    L"",
    L"   [Corrompidos ignorados: ",
    L"   → Pronto para restaurar",
    L"   → Fragmentos válidos insuficientes",
    L"arquivo",
};

constexpr LangStrings kFrStrings = {
    ActiveLang::FrFR,

    // Header
    L"À propos",
    L"Langue",
    L"Langue du système",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"À propos de SSStorage",
    L"Version : ",
    L"Architecture : ",
    L"Auteur : @bg2foa",
    L"Dépôt GitHub : ",
    L"OK",

    // Tabs
    L"Fractionner",
    L"Restaurer",
    L"Rest. clé",

    // Common
    L"Dossier de sortie",
    L"Parcourir...",
    L"Effacer",
    L"Prêt. Glissez-déposez des fichiers/dossiers dans la fenêtre ou cliquez sur Ajouter.",

    // Split tab
    L"1. Fichiers / dossiers à fractionner (glisser-déposer pris en charge)",
    L"Ajouter fichiers...",
    L"Ajouter dossier...",
    L"Retirer",
    L"2. Fractionnement et compression (2 – 255 fragments)",
    L"Préréglage",
    {
        L"3 / 5 (Recommandé · tolère 2 pertes)",
        L"2 / 3 (Double copie · tolère 1 perte)",
        L"4 / 7 (Tolérance équilibrée)",
        L"5 / 9 (Haute tolérance)",
        L"10 / 16 (Recommandé gros fichiers)",
        L"20 / 64 (Stockage distribué à froid)",
        L"Personnalisé",
    },
    L"Min (K)",
    L"Total (N)",
    L"Compression",
    {
        L"Standard (MSZIP / DEFLATE)",
        L"Rapide (XPRESS-Huffman)",
        L"Maximale (LZMS)",
        L"Sans compression (TAR seul)",
    },
    L"3. Chiffrement et mode de clé (facultatif)",
    L"Chiffrement",
    {
        L"Aucun (AONT + Reed-Solomon seuls)",
        L"Mot de passe (Argon2id + AES-256-GCM)",
        L"Fichier de clé unique (*.ssskey)",
        L"Clé fragmentée (*.ssskey.001 ... 2–64)",
    },
    L"Mot de passe",
    L"Confirmer",
    L"Profil KDF",
    {
        L"Standard (64 Mo, t=3, p=2)",
        L"Élevé (256 Mo, t=4, p=2)",
        L"Rapide (16 Mo, t=2, p=2)",
    },
    L"Fichier clé",
    L"Choisir...",
    L"Dossier clé",
    L"Clé Kₖ",
    L"Clé Nₖ",
    L"Conserver aussi une copie .ssskey séparée",
    L"Fractionner",

    // Restore files tab
    L"1. Choisir dossier ou fragment (recherche auto *.sss)",
    L"Analyser",
    L"Ajouter...",
    L"Vérifier dossier",
    L"2. Groupes de fragments (regroupés par UUID d'archive)",
    L"3. Paramètres de restauration",
    L"Mot de passe",
    L"Fichier clé",
    L"Choisir .ssskey",
    L"Frags clé",
    L"Choisir .ssskey.*",
    L"Restaurer les fichiers",
    L"Aucun fragment analysé pour le moment.",
    L"Aucun fragment SSStorage (*.sss) valide trouvé.",
    L"Aucun groupe de fragments sélectionné.",
    L"Le chemin sélectionné n'existe pas.",

    // Key restore tab
    L"1. Choisir dossier ou frag. de clé (recherche *.ssskey.*)",
    L"2. Groupes de fragments de clé (par Key Set UUID)",
    L"3. Restauration de clé (.ssskey)",
    L"Restaurer la clé (.ssskey)",
    L"Aucun fragment de clé analysé (.ssskey.001 ...).",
    L"Aucun fragment de clé valide trouvé (*.ssskey.001 ...).",
    L"Le chemin sélectionné n'existe pas.",

    // Encryption & compression short labels
    L"Aucun (AONT + frag.)",
    L"Mot de passe (Argon2id + AES-256-GCM)",
    L"Clé unique (.ssskey)",
    L"Clé fragmentée (.ssskey.001...)",
    {
        L"Sans compression",
        L"Rapide (XPRESS)",
        L"Standard (MSZIP)",
        L"Maximale (LZMS)",
        L"Inconnu",
    },

    // Dialog titles
    L"Sélectionner les fichiers à fractionner",
    L"Sélectionner le dossier à fractionner",
    L"Choisir l'emplacement du fichier de clé unique (.ssskey)",
    L"Choisir le dossier de sortie des fragments de clé",
    L"Sélectionner un dossier contenant des fragments *.sss",
    L"Ajouter des fichiers fragments .sss",
    L"Sélectionner un fichier de clé .ssskey",
    L"Sélectionner le dossier des fragments de clé .ssskey.*",
    L"Sélectionner le dossier de restauration",
    L"Sélectionner le dossier des fragments de clé *.ssskey.*",
    L"Sélectionner un fragment .ssskey.* pour analyser le dossier",
    L"Enregistrer le fichier de clé reconstitué",

    // File dialog filters
    L"Fragments SSStorage (*.sss*)",
    L"Fichier de clé SSStorage (*.ssskey)",
    L"Fichiers de clé SSStorage (*.ssskey;*.ssskey.*)",
    L"Fragments de clé SSStorage (*.ssskey.*)",
    L"Tous les fichiers (*.*)",

    // Status & validation messages
    L"Le nombre de fragments accepte uniquement des chiffres (0-9).",
    L"Le mot de passe accepte uniquement des lettres ASCII, chiffres et symboles courants.",
    L"Le total de fragments (N) doit être compris entre 2 et 255.",
    L"Le minimum de fragments (K) doit être compris entre 2 et 255.",
    L"Le minimum (K) doit être inférieur ou égal au total (N).",
    L"Le total de fragments de clé (Nk) doit être compris entre 2 et 64.",
    L"Le seuil de clé (Kk) doit être compris entre 2 et 64.",
    L"Le seuil de clé (Kk) doit être <= total (Nk).",
    L"Ajoutez d'abord au moins un fichier ou dossier à fractionner.",
    L"Veuillez indiquer un dossier de sortie.",
    L"Veuillez saisir un mot de passe de chiffrement.",
    L"Les mots de passe ne correspondent pas.",
    L"Indiquez le chemin d'enregistrement du fichier .ssskey.",
    L"Analysez et sélectionnez d'abord un groupe de fragments.",
    L"Fragments valides insuffisants dans le groupe sélectionné.",
    L"Sélectionnez un fichier .ssskey ou un dossier contenant des fragments .ssskey.*.",
    L"Le fichier de clé sélectionné (.ssskey) n'existe pas.",
    L"Le dossier de fragments de clé sélectionné n'existe pas.",
    L"Aucun fragment de clé trouvé dans le dossier sélectionné.",
    L"Aucun fragment de clé valide trouvé dans le chemin sélectionné.",
    L"Fragments de clé valides insuffisants pour atteindre le seuil.",
    L"Les fragments de clé sélectionnés ne correspondent pas à ce groupe.",
    L"Sélectionnez d'abord un dossier ou fichier fragment à vérifier.",
    L"Sélectionnez d'abord un dossier ou fragment de clé à vérifier.",
    L"Analysez et sélectionnez d'abord un groupe de fragments de clé.",
    L"Indiquez le chemin de sortie du fichier .ssskey.",
    L"Le chemin de sortie ne peut pas être un dossier existant ; indiquez un fichier .ssskey.",
    L"Le dossier de sortie sélectionné n'existe pas.",
    L"Le chemin sélectionné n'existe pas.",
    L"Aucun fragment trouvé dans le dossier sélectionné.",
    L"Aucun fragment valide trouvé dans le chemin sélectionné.",
    L"Aucun fragment valide trouvé dans les fichiers sélectionnés.",
    L"Menu contextuel non modifié (la demande d'administrateur a peut-être été annulée).",
    L"Échec de l'opération. Vérifiez vos fichiers et paramètres.",
    L"Paramètres non valides. Vérifiez vos saisies.",
    L"Fichier ou dossier requis introuvable.",
    L"Erreur d'E/S. Vérifiez les permissions du dossier ou l'espace disque.",
    L"Fragments valides insuffisants pour terminer la restauration.",
    L"Fragment corrompu détecté ou échec de la somme de contrôle SHA-256.",
    L"Les fragments sélectionnés n'appartiennent pas à la même archive ou clé.",
    L"Mot de passe ou clé non valide, ou incompatible avec ce groupe.",
    L"Mot de passe/clé incorrect ou données corrompues (échec d'authentification).",
    L"Échec de décompression de l'archive ; les données sont peut-être endommagées.",
    L"Échec du contrôle d'intégrité AONT ; fragments incompatibles ou corrompus.",
    L"Échec de décodage Reed-Solomon. Vérifiez l'intégrité et la cohérence des fragments.",
    L"Opération annulée.",
    L"Chemin d'archive non sûr détecté ; extraction bloquée.",
    L"Échec de l'opération cryptographique. Vérifiez les paramètres.",
    L"Format de fichier non valide ou corrompu.",
    L"Le fichier cible existe déjà.",
    L"Erreur interne. Veuillez réessayer.",

    // Progress & completion messages
    L"Traitement en cours, veuillez patienter...",
    L"Un fragment dépasse 4 Go, en attente de confirmation...",
    L"Fractionnement terminé ! Fragments créés : ",
    L" (env. ",
    L" chacun).",
    L" Fichier de clé : ",
    L" Fragments de clé créés : ",
    L".",
    L"Restauration réussie ! « ",
    L" » restauré dans ",
    L" (fragments utilisés : ",
    L").",
    L"Restauration autonome de la clé réussie (",
    L"-sur-",
    L") ! Enregistré dans : ",
    L"Clé restaurée automatiquement dans : ",
    L"Fractionnement rapide via le menu contextuel (3/5 sans chiffrement), démarrage...",
    L"Menu contextuel global Windows enregistré (HKLM).",
    L"Menu contextuel global Windows supprimé.",

    // Verification messages
    L"Vérification terminée pour « ",
    L" » : ",
    L" fragments valides (SHA-256)",
    L", aucun fragment corrompu.",
    L", corrompus : ",
    L" !",
    L"Aucun fichier fragment vérifiable trouvé dans le chemin sélectionné.",

    L"Vérification terminée : fragments de clé trouvés : ",
    L", valides (SHA-256) : ",
    L"",
    L", aucun fragment corrompu.",
    L", corrompus : ",
    L" !",
    L"Aucun fragment de clé vérifiable trouvé dans le chemin sélectionné.",

    // Scan results
    L"Analyse terminée : groupes de fragments d'archive trouvés : ",
    L".",
    L"Analyse terminée : groupes de fragments de clé trouvés : ",
    L".",
    L"Éléments ajoutés depuis le menu contextuel à la liste : ",
    L".",

    // Group listbox formatting fragments
    L"Valides ",
    L"/",
    L" [Restaurable]",
    L" [Insuffisants]",
    L"ID clé : ",
    L"   Seuil : ",
    L"   Valides : ",
    L"   → Prêt à restaurer la clé",
    L"   → Fragments de clé insuffisants",
    L"ID archive : ",
    L"   Comp. : ",
    L"   Taille frag. : ",
    L"Valides : ",
    L"   Manquants : ",
    L"",
    L"   [Corrompus ignorés : ",
    L"   → Prêt à restaurer",
    L"   → Fragments valides insuffisants",
    L"archive",
};

constexpr LangStrings kDeStrings = {
    ActiveLang::DeDE,

    // Header
    L"Über",
    L"Sprache",
    L"Systemsprache",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"Über SSStorage",
    L"Version: ",
    L"Architektur: ",
    L"Autor: @bg2foa",
    L"GitHub-Repository: ",
    L"OK",

    // Tabs
    L"Aufteilen",
    L"Wiederherst.",
    L"Schlüssel",

    // Common
    L"Ausgabeordner",
    L"Durchsuchen...",
    L"Leeren",
    L"Bereit. Dateien/Ordner hierher ziehen oder auf Hinzufügen klicken.",

    // Split tab
    L"1. Aufzuteilende Dateien / Ordner (Drag & Drop)",
    L"Dateien...",
    L"Ordner...",
    L"Entf.",
    L"2. Aufteilung und Komprimierung (2 – 255 Shards)",
    L"Vorlage",
    {
        L"3 / 5 (Empfohlen · 2 Verluste tolerierbar)",
        L"2 / 3 (Doppelte Sicherung · 1 Verlust)",
        L"4 / 7 (Ausgewogene Fehlertoleranz)",
        L"5 / 9 (Hohe Fehlertoleranz)",
        L"10 / 16 (Empfohlen für große Dateien)",
        L"20 / 64 (Verteilte Kaltlagerung)",
        L"Benutzerdefiniert",
    },
    L"Min. (K)",
    L"Gesamt (N)",
    L"Komprimierung",
    {
        L"Standard (MSZIP / DEFLATE)",
        L"Schnell (XPRESS-Huffman)",
        L"Maximal (LZMS)",
        L"Keine (nur TAR)",
    },
    L"3. Verschlüsselung und Schlüsselmodus (optional)",
    L"Verschlüsselung",
    {
        L"Keine (nur AONT + Reed-Solomon)",
        L"Passwort (Argon2id + AES-256-GCM)",
        L"Einzelne Schlüsseldatei (*.ssskey)",
        L"Schlüssel-Shards (*.ssskey.001 ... 2–64)",
    },
    L"Passwort",
    L"Bestätigen",
    L"KDF-Profil",
    {
        L"Standard (64 MB, t=3, p=2)",
        L"Hoch (256 MB, t=4, p=2)",
        L"Schnell (16 MB, t=2, p=2)",
    },
    L"Schlüsseldatei",
    L"Wählen...",
    L"Schlüsselordner",
    L"Schlüssel Kₖ",
    L"Schlüssel Nₖ",
    L"Zusätzliche .ssskey-Sicherung speichern",
    L"Aufteilung starten",

    // Restore files tab
    L"1. Ordner oder Shard wählen (autom. *.sss suchen)",
    L"Scannen",
    L"Hinzufügen...",
    L"Ordner prüfen",
    L"2. Gefundene Shard-Gruppen (nach Archiv-UUID)",
    L"3. Wiederherstellungseinstellungen",
    L"Passwort",
    L"Schlüsseldatei",
    L".ssskey wählen",
    L"Schlüssel-Shards",
    L".ssskey.* wählen",
    L"Dateien wiederherstellen",
    L"Noch keine Shard-Dateien gescannt.",
    L"Keine gültigen SSStorage-Shards (*.sss) gefunden.",
    L"Keine Shard-Gruppe ausgewählt.",
    L"Der gewählte Pfad existiert nicht.",

    // Key restore tab
    L"1. Ordner oder Schlüssel-Shard wählen (autom. *.ssskey.*)",
    L"2. Gefundene Schlüsselgruppen (nach Key-Set-UUID)",
    L"3. Schlüssel wiederherstellen (.ssskey)",
    L"Schlüssel wiederherstellen (.ssskey)",
    L"Noch keine Schlüssel-Shards gescannt (.ssskey.001 ...).",
    L"Keine gültigen Schlüssel-Shards gefunden (*.ssskey.001 ...).",
    L"Der gewählte Pfad existiert nicht.",

    // Encryption & compression short labels
    L"Keine (AONT + Shards)",
    L"Passwort (Argon2id + AES-256-GCM)",
    L"Einzelner Schlüssel (.ssskey)",
    L"Schlüssel-Shards (.ssskey.001...)",
    {
        L"Keine",
        L"Schnell (XPRESS)",
        L"Standard (MSZIP)",
        L"Maximal (LZMS)",
        L"Unbekannt",
    },

    // Dialog titles
    L"Dateien zum Aufteilen auswählen",
    L"Ordner zum Aufteilen auswählen",
    L"Speicherort für einzelne Schlüsseldatei (.ssskey) wählen",
    L"Ausgabeordner für Schlüssel-Shards wählen",
    L"Ordner mit *.sss-Shards auswählen",
    L".sss-Shard-Dateien hinzufügen",
    L".ssskey-Schlüsseldatei auswählen",
    L"Ordner mit .ssskey.*-Schlüssel-Shards auswählen",
    L"Ausgabeordner für Wiederherstellung wählen",
    L"Ordner mit *.ssskey.*-Schlüssel-Shards auswählen",
    L"Eine .ssskey.*-Datei zur Ordnersuche auswählen",
    L"Wiederhergestellte Schlüsseldatei speichern",

    // File dialog filters
    L"SSStorage-Shards (*.sss*)",
    L"SSStorage-Schlüsseldatei (*.ssskey)",
    L"SSStorage-Schlüsseldateien (*.ssskey;*.ssskey.*)",
    L"SSStorage-Schlüssel-Shards (*.ssskey.*)",
    L"Alle Dateien (*.*)",

    // Status & validation messages
    L"Die Shard-Anzahl darf nur Ziffern (0-9) enthalten.",
    L"Das Passwort darf nur ASCII-Buchstaben, Ziffern und übliche Zeichen enthalten.",
    L"Gesamtanzahl der Shards (N) muss zwischen 2 und 255 liegen.",
    L"Mindestanzahl der Shards (K) muss zwischen 2 und 255 liegen.",
    L"Mindestanzahl (K) muss kleiner oder gleich Gesamtanzahl (N) sein.",
    L"Gesamtanzahl der Schlüssel-Shards (Nk) muss zwischen 2 und 64 liegen.",
    L"Mindestanzahl der Schlüssel-Shards (Kk) muss zwischen 2 und 64 liegen.",
    L"Schlüssel-Mindestanzahl (Kk) muss <= Gesamtanzahl (Nk) sein.",
    L"Fügen Sie zuerst mindestens eine Datei oder einen Ordner hinzu.",
    L"Geben Sie einen Ausgabeordner an.",
    L"Geben Sie ein Verschlüsselungspasswort ein.",
    L"Die Passwörter stimmen nicht überein.",
    L"Geben Sie einen Speicherpfad für die .ssskey-Datei an.",
    L"Scannen und wählen Sie zuerst eine Shard-Gruppe aus.",
    L"Nicht genügend gültige Shards in der gewählten Gruppe vorhanden.",
    L"Wählen Sie eine .ssskey-Datei oder einen Ordner mit .ssskey.*-Shards.",
    L"Die gewählte Schlüsseldatei (.ssskey) existiert nicht.",
    L"Der gewählte Ordner für Schlüssel-Shards existiert nicht.",
    L"Im gewählten Ordner wurden keine Schlüssel-Shards gefunden.",
    L"Im gewählten Pfad wurden keine gültigen Schlüssel-Shards gefunden.",
    L"Nicht genügend gültige Schlüssel-Shards für den Schwellenwert.",
    L"Die gewählten Schlüssel-Shards passen nicht zu dieser Shard-Gruppe.",
    L"Wählen Sie zuerst einen Ordner oder eine Shard-Datei zum Prüfen.",
    L"Wählen Sie zuerst einen Ordner oder Schlüssel-Shard zum Prüfen.",
    L"Scannen und wählen Sie zuerst eine Schlüssel-Shard-Gruppe aus.",
    L"Geben Sie den Ausgabepfad für die .ssskey-Datei an.",
    L"Der Ausgabepfad darf kein vorhandener Ordner sein; geben Sie eine .ssskey-Datei an.",
    L"Der gewählte Ausgabeordner existiert nicht.",
    L"Der gewählte Pfad existiert nicht.",
    L"Im gewählten Ordner wurden keine Shard-Dateien gefunden.",
    L"Im gewählten Pfad wurden keine gültigen Shard-Dateien gefunden.",
    L"In den gewählten Dateien wurden keine gültigen Shards gefunden.",
    L"Kontextmenü nicht geändert (Admin-Abfrage wurde möglicherweise abgebrochen).",
    L"Vorgang fehlgeschlagen. Bitte prüfen Sie Dateien und Einstellungen.",
    L"Ungültige Eingabeparameter. Bitte überprüfen Sie Ihre Angaben.",
    L"Erforderliche Datei oder Ordner nicht gefunden.",
    L"E/A-Fehler. Bitte prüfen Sie Ordnerrechte oder Speicherplatz.",
    L"Nicht genügend gültige Shards für die Wiederherstellung.",
    L"Beschädigter Shard erkannt oder SHA-256-Prüfsumme stimmt nicht überein.",
    L"Die gewählten Shards gehören nicht zum selben Archiv oder Schlüsselsatz.",
    L"Ungültiges Passwort oder Schlüssel bzw. nicht passend zu dieser Gruppe.",
    L"Falsches Passwort/Schlüssel oder beschädigte Daten (Authentifizierung fehlgeschlagen).",
    L"Entpacken des Archivs fehlgeschlagen; Daten möglicherweise beschädigt.",
    L"AONT-Integritätsprüfung fehlgeschlagen; Shards inkonsistent oder beschädigt.",
    L"Reed-Solomon-Wiederherstellung fehlgeschlagen. Prüfen Sie die Shard-Integrität.",
    L"Vorgang abgebrochen.",
    L"Unsicherer Archivpfad erkannt; Extraktion blockiert.",
    L"Kryptografischer Vorgang fehlgeschlagen. Bitte Parameter prüfen.",
    L"Ungültiges oder beschädigtes Dateiformat.",
    L"Zieldatei existiert bereits.",
    L"Interner Fehler. Bitte versuchen Sie es erneut.",

    // Progress & completion messages
    L"Wird verarbeitet, bitte warten...",
    L"Einzelner Shard über 4 GB, warte auf Bestätigung...",
    L"Aufteilung abgeschlossen! Erstellte Shard-Dateien: ",
    L" (je ca. ",
    L").",
    L" Schlüsseldatei: ",
    L" Erstellte Schlüssel-Shards: ",
    L".",
    L"Wiederherstellung erfolgreich! \"",
    L"\" wiederhergestellt unter ",
    L" (verwendete Shards: ",
    L").",
    L"Schlüssel wiederhergestellt (",
    L"-von-",
    L")! Gespeichert unter: ",
    L"Automatisch wiederhergestellter Schlüssel gespeichert unter: ",
    L"Schnelle Aufteilung über Kontextmenü (3/5 unverschlüsselt), starte...",
    L"Globales Windows-Kontextmenü registriert (HKLM).",
    L"Globales Windows-Kontextmenü entfernt.",

    // Verification messages
    L"Prüfung abgeschlossen für \"",
    L"\": ",
    L" Shards SHA-256-geprüft",
    L", keine beschädigten Shards.",
    L", beschädigt: ",
    L"!",
    L"Keine prüfbaren Shard-Dateien im gewählten Pfad gefunden.",

    L"Prüfung abgeschlossen: Schlüssel-Shards im Ordner: ",
    L", SHA-256-geprüft: ",
    L"",
    L", keine beschädigten Shards.",
    L", beschädigt: ",
    L"!",
    L"Keine prüfbaren Schlüssel-Shards im gewählten Pfad gefunden.",

    // Scan results
    L"Scan abgeschlossen: Gefundene Archiv-Shard-Gruppen: ",
    L".",
    L"Scan abgeschlossen: Gefundene Schlüssel-Shard-Gruppen: ",
    L".",
    L"Aus dem Kontextmenü zur Liste hinzugefügte Elemente: ",
    L".",

    // Group listbox formatting fragments
    L"Gültig ",
    L"/",
    L" [Wiederherstellbar]",
    L" [Zu wenige]",
    L"Key-Set-ID: ",
    L"   Schwelle: ",
    L"   Gültig: ",
    L"   → Schlüssel wiederherstellbar",
    L"   → Zu wenige Schlüssel-Shards",
    L"Archiv-ID: ",
    L"   Komp.: ",
    L"   Shard-Größe: ",
    L"Gültige Shards: ",
    L"   Fehlend: ",
    L"",
    L"   [Beschädigt übersprungen: ",
    L"   → Wiederherstellbar",
    L"   → Zu wenige gültige Shards",
    L"archiv",
};

constexpr LangStrings kJaStrings = {
    ActiveLang::JaJP,

    // Header
    L"バージョン情報",
    L"言語",
    L"システム設定に従う",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"SSStorage について",
    L"バージョン：",
    L"アーキテクチャ：",
    L"作者：@bg2foa",
    L"GitHub リポジトリ：",
    L"OK",

    // Tabs
    L"分割",
    L"ファイル復元",
    L"鍵復元",

    // Common
    L"出力先フォルダー",
    L"参照...",
    L"クリア",
    L"準備完了。ファイルやフォルダーをウィンドウにドラッグ＆ドロップするか、追加ボタンを押してください。",

    // Split tab
    L"1. 分割するファイル / フォルダー（ドラッグ＆ドロップ対応）",
    L"ファイル追加...",
    L"フォルダー追加...",
    L"削除",
    L"2. 分割と圧縮の設定（2 ～ 255 シャード）",
    L"プリセット",
    {
        L"3 / 5（推奨・2 個まで紛失許容）",
        L"2 / 3（二重バックアップ・1 個まで許容）",
        L"4 / 7（バランス耐障害）",
        L"5 / 9（高耐障害）",
        L"10 / 16（大容量ファイル向け）",
        L"20 / 64（分散コールドストレージ）",
        L"カスタム",
    },
    L"最小復元数 K",
    L"分割数 N",
    L"圧縮方式",
    {
        L"標準圧縮（MSZIP / DEFLATE）",
        L"高速圧縮（XPRESS-Huffman）",
        L"高圧縮（LZMS）",
        L"無圧縮（TAR のみ）",
    },
    L"3. 暗号化と鍵形式（任意）",
    L"暗号化方式",
    {
        L"暗号化なし（AONT + Reed-Solomon 分割のみ）",
        L"パスワード暗号化（Argon2id + AES-256-GCM）",
        L"単一鍵ファイル（*.ssskey）",
        L"分散鍵ファイル（*.ssskey.001 ... 2 ～ 64 片）",
    },
    L"パスワード",
    L"確認入力",
    L"鍵導出強度",
    {
        L"標準（64 MB, t=3, p=2）",
        L"高強度（256 MB, t=4, p=2）",
        L"高速（16 MB, t=2, p=2）",
    },
    L"鍵ファイル",
    L"選択...",
    L"鍵フォルダー",
    L"鍵復元数 Kₖ",
    L"鍵分割数 Nₖ",
    L"単体の .ssskey バックアップも保存する",
    L"分割を開始",

    // Restore files tab
    L"1. フォルダーまたはシャードを選択（同階層の *.sss を自動検索）",
    L"スキャン",
    L"シャード追加...",
    L"整合性を検証",
    L"2. 検出されたシャードグループ（Archive UUID 別）",
    L"3. ファイル復元設定",
    L"パスワード",
    L"鍵ファイル",
    L".ssskey 選択",
    L"鍵シャード",
    L".ssskey.* 選択",
    L"ファイルを復元",
    L"シャードファイルはまだスキャンされていません。",
    L"有効な SSStorage（*.sss）シャードが見つかりません。",
    L"シャードグループが選択されていません。",
    L"選択されたパスが存在しません。",

    // Key restore tab
    L"1. フォルダーまたは鍵シャードを選択（*.ssskey.* を自動検索）",
    L"2. 検出された鍵シャードグループ（Key Set UUID 別）",
    L"3. 鍵復元設定（.ssskey）",
    L"鍵を復元 (.ssskey)",
    L"鍵シャード（.ssskey.001 ...）はまだスキャンされていません。",
    L"有効な鍵シャード（*.ssskey.001 ...）が見つかりません。",
    L"選択されたパスが存在しません。",

    // Encryption & compression short labels
    L"暗号化なし（AONT + 分割）",
    L"パスワード（Argon2id + AES-256-GCM）",
    L"単一鍵ファイル（.ssskey）",
    L"分散鍵ファイル（.ssskey.001...）",
    {
        L"無圧縮",
        L"高速（XPRESS）",
        L"標準（MSZIP）",
        L"高圧縮（LZMS）",
        L"不明",
    },

    // Dialog titles
    L"分割するファイルを選択",
    L"分割するフォルダーを選択",
    L"単一鍵ファイル（.ssskey）の保存先を選択",
    L"鍵シャードの出力先フォルダーを選択",
    L"*.sss シャードを含むフォルダーを選択",
    L".sss シャードファイルを追加",
    L".ssskey 鍵ファイルを選択",
    L".ssskey.* 鍵シャードのあるフォルダーを選択",
    L"復元先フォルダーを選択",
    L"*.ssskey.* 鍵シャードを含むフォルダーを選択",
    L"同フォルダーを自動検索する .ssskey.* シャードを 1 つ選択",
    L"復元した鍵ファイルを保存",

    // File dialog filters
    L"SSStorage シャード (*.sss*)",
    L"SSStorage 鍵ファイル (*.ssskey)",
    L"SSStorage 鍵ファイル (*.ssskey;*.ssskey.*)",
    L"SSStorage 鍵シャード (*.ssskey.*)",
    L"すべてのファイル (*.*)",

    // Status & validation messages
    L"シャード数には半角数字（0-9）のみ入力できます。",
    L"パスワードには半角英数字と一般的な記号のみ使用できます。",
    L"分割数（N）は 2 ～ 255 の範囲で指定してください。",
    L"最小復元数（K）は 2 ～ 255 の範囲で指定してください。",
    L"最小復元数（K）は分割数（N）以下にしてください。",
    L"鍵分割数（Nk）は 2 ～ 64 の範囲で指定してください。",
    L"鍵復元数（Kk）は 2 ～ 64 の範囲で指定してください。",
    L"鍵復元数（Kk）は鍵分割数（Nk）以下にしてください。",
    L"先に分割するファイルまたはフォルダーを追加してください。",
    L"出力先フォルダーを指定してください。",
    L"暗号化パスワードを入力してください。",
    L"パスワードが一致しません。",
    L"単一鍵ファイル（.ssskey）の保存先を指定してください。",
    L"先にスキャンしてシャードグループを選択してください。",
    L"選択したグループの有効シャードが不足しているため復元できません。",
    L"復元済みの .ssskey ファイルか、.ssskey.* 鍵シャードのあるフォルダーを選択してください。",
    L"選択された鍵ファイル（.ssskey）が存在しません。",
    L"選択された鍵シャードフォルダーが存在しません。",
    L"選択されたフォルダーに鍵シャードが見つかりません。",
    L"選択されたパスに有効な鍵シャードが見つかりません。",
    L"有効な鍵シャードが不足しており、復元閾値を満たせません。",
    L"選択された鍵シャードは現在のシャードグループと一致しません。",
    L"検証するフォルダーまたはシャードファイルを先に選択してください。",
    L"検証するフォルダーまたは鍵シャードファイルを先に選択してください。",
    L"先にスキャンして鍵シャードグループを選択してください。",
    L"復元した .ssskey の保存先パスを指定してください。",
    L"出力先に既存のフォルダーは指定できません。.ssskey ファイルを指定してください。",
    L"選択された出力先フォルダーが存在しません。",
    L"選択されたパスが存在しません。",
    L"選択されたフォルダーにシャードファイルが見つかりません。",
    L"選択されたパスに有効なシャードファイルが見つかりません。",
    L"選択されたファイル群に有効なシャードファイルが見つかりません。",
    L"右クリックメニューは変更されませんでした（管理者の承認がキャンセルされた可能性があります）。",
    L"操作に失敗しました。ファイルと設定を確認してください。",
    L"入力パラメーターが無効です。入力内容を確認してください。",
    L"必要なファイルまたはフォルダーが見つかりません。",
    L"ファイル入出力に失敗しました。アクセス権限や空き容量を確認してください。",
    L"有効なシャードが不足しており、復元を完了できません。",
    L"シャードの破損または SHA-256 チェックサム不一致を検出しました。",
    L"選択されたシャードは同じアーカイブまたは鍵グループのものではありません。",
    L"パスワードまたは鍵が無効か、このシャードグループと一致しません。",
    L"パスワードまたは鍵が誤っているか、データが破損しています（認証失敗）。",
    L"アーカイブの展開に失敗しました。データが破損している可能性があります。",
    L"AONT 整合性検証に失敗しました。シャードの不整合または破損の可能性があります。",
    L"Reed-Solomon 復元に失敗しました。シャードの整合性を確認してください。",
    L"操作がキャンセルされました。",
    L"安全でないアーカイブパスを検出したため、展開を中止しました。",
    L"暗号処理に失敗しました。入力パラメーターを確認してください。",
    L"ファイル形式が無効か破損しています。",
    L"対象ファイルは既に存在します。",
    L"内部エラーが発生しました。再試行してください。",

    // Progress & completion messages
    L"処理中です。しばらくお待ちください...",
    L"単一シャードが 4 GB を超えています。確認を待機中...",
    L"分割が完了しました！",
    L" 個のシャードを生成しました（各約 ",
    L"）。",
    L" 鍵ファイル：",
    L" 鍵シャードを ",
    L" 個生成しました。",
    L"復元が完了しました！「",
    L"」を ",
    L" に復元しました（使用シャード数：",
    L"）。",
    L"鍵の単体復元に成功しました（",
    L"-of-",
    L"）！保存先：",
    L"自動復元した鍵ファイルの保存先：",
    L"右クリックのクイック分割モード（既定 3/5・暗号化なし）を開始します...",
    L"すべてのユーザー向けに Windows 右クリックメニュー（HKLM）を登録しました。",
    L"グローバル Windows 右クリックメニューを削除しました。",

    // Verification messages
    L"検証完了：アーカイブ「",
    L"」は ",
    L" 個のシャードが SHA-256 に合格",
    L"、破損シャードはありません。",
    L"、破損シャード：",
    L" 個！",
    L"選択されたパスに検証可能なシャードファイルが見つかりません。",

    L"検証完了：フォルダー内に鍵シャードが ",
    L" 個見つかり、SHA-256 合格：",
    L"",
    L"、破損シャードはありません。",
    L"、破損シャード：",
    L" 個！",
    L"選択されたパスに検証可能な鍵シャードファイルが見つかりません。",

    // Scan results
    L"スキャン完了：アーカイブシャードグループが ",
    L" 件見つかりました。",
    L"スキャン完了：鍵シャードグループが ",
    L" 件見つかりました。",
    L"右クリックメニューから ",
    L" 件の項目を分割リストに追加しました。",

    // Group listbox formatting fragments
    L"有効 ",
    L"/",
    L" [復元可能]",
    L" [シャード不足]",
    L"Key Set ID: ",
    L"   閾値: ",
    L"   有効片: ",
    L"   → 鍵を単体復元可能",
    L"   → 鍵シャード不足",
    L"アーカイブ ID: ",
    L"   圧縮: ",
    L"   単一サイズ: ",
    L"有効シャード: ",
    L"   欠損: ",
    L"",
    L"   [破損スキップ: ",
    L"   → 復元条件を満たしています",
    L"   → 有効シャード不足のため復元不可",
    L"archive",
};

constexpr LangStrings kKoStrings = {
    ActiveLang::KoKR,

    // Header
    L"정보",
    L"언어",
    L"시스템 설정",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuFrFR,
    kLangMenuDeDE,
    kLangMenuJaJP,
    kLangMenuKoKR,
    kLangMenuPtBR,
    kLangMenuRuRU,
    kLangMenuEsES,

    // About dialog
    L"SSStorage 정보",
    L"버전: ",
    L"아키텍처: ",
    L"작성자: @bg2foa",
    L"GitHub 저장소: ",
    L"확인",

    // Tabs
    L"분할",
    L"파일 복원",
    L"키 복원",

    // Common
    L"출력 폴더",
    L"찾아보기...",
    L"지우기",
    L"준비됨. 파일이나 폴더를 창에 끌어다 놓거나 추가 버튼을 클릭하세요.",

    // Split tab
    L"1. 분할할 파일 / 폴더 (드래그 앤 드롭 지원)",
    L"파일 추가...",
    L"폴더 추가...",
    L"제거",
    L"2. 분할 및 압축 설정 (2 ~ 255개 샤드)",
    L"프리셋",
    {
        L"3 / 5 (권장 · 2개 손실 허용)",
        L"2 / 3 (이중 백업 · 1개 손실 허용)",
        L"4 / 7 (균형 잡힌 내결함성)",
        L"5 / 9 (높은 내결함성)",
        L"10 / 16 (대용량 파일 권장)",
        L"20 / 64 (분산 콜드 스토리지)",
        L"사용자 지정",
    },
    L"최소 복원 K",
    L"분할 수 N",
    L"압축 방식",
    {
        L"표준 압축 (MSZIP / DEFLATE)",
        L"고속 압축 (XPRESS-Huffman)",
        L"최대 압축 (LZMS)",
        L"압축 없음 (TAR만)",
    },
    L"3. 암호화 및 키 방식 (선택 사항)",
    L"암호화 방식",
    {
        L"암호화 없음 (AONT + Reed-Solomon 분할)",
        L"비밀번호 암호화 (Argon2id + AES-256-GCM)",
        L"단일 키 파일 (*.ssskey)",
        L"분할 키 파일 (*.ssskey.001 ... 2 ~ 64개)",
    },
    L"비밀번호",
    L"확인",
    L"KDF 강도",
    {
        L"표준 (64 MB, t=3, p=2)",
        L"높음 (256 MB, t=4, p=2)",
        L"빠름 (16 MB, t=2, p=2)",
    },
    L"키 파일",
    L"선택...",
    L"키 폴더",
    L"키 복원 Kₖ",
    L"키 분할 Nₖ",
    L"독립 .ssskey 백업도 함께 저장",
    L"분할 시작",

    // Restore files tab
    L"1. 폴더 또는 샤드 선택 (같은 폴더의 *.sss 자동 검색)",
    L"검색",
    L"샤드 추가...",
    L"폴더 무결성 검증",
    L"2. 검색된 샤드 그룹 (Archive UUID 기준 자동 그룹화)",
    L"3. 파일 복원 설정",
    L"비밀번호",
    L"키 파일",
    L".ssskey 선택",
    L"키 샤드",
    L".ssskey.* 선택",
    L"파일 복원",
    L"아직 검색된 샤드 파일이 없습니다.",
    L"유효한 SSStorage(*.sss) 샤드 파일을 찾을 수 없습니다.",
    L"선택된 샤드 그룹이 없습니다.",
    L"선택한 경로가 존재하지 않습니다.",

    // Key restore tab
    L"1. 폴더 또는 키 샤드 선택 (*.ssskey.* 자동 검색)",
    L"2. 검색된 키 샤드 그룹 (Key Set UUID 기준 자동 그룹화)",
    L"3. 키 복원 설정 (.ssskey)",
    L"키 복원 (.ssskey)",
    L"아직 검색된 키 샤드가 없습니다 (.ssskey.001 ...).",
    L"유효한 키 샤드를 찾을 수 없습니다 (*.ssskey.001 ...).",
    L"선택한 경로가 존재하지 않습니다.",

    // Encryption & compression short labels
    L"암호화 없음 (AONT + 분할)",
    L"비밀번호 (Argon2id + AES-256-GCM)",
    L"단일 키 파일 (.ssskey)",
    L"분할 키 파일 (.ssskey.001...)",
    {
        L"압축 없음",
        L"고속 (XPRESS)",
        L"표준 (MSZIP)",
        L"최대 (LZMS)",
        L"알 수 없음",
    },

    // Dialog titles
    L"분할할 파일 선택",
    L"분할할 폴더 선택",
    L"단일 키 파일(.ssskey) 저장 위치 선택",
    L"키 샤드 출력 폴더 선택",
    L"*.sss 샤드가 있는 폴더 선택",
    L".sss 샤드 파일 추가",
    L".ssskey 키 파일 선택",
    L".ssskey.* 키 샤드 폴더 선택",
    L"복원 출력 폴더 선택",
    L"*.ssskey.* 키 샤드가 있는 폴더 선택",
    L"같은 폴더를 자동 검색할 .ssskey.* 키 샤드 하나 선택",
    L"복원된 키 파일 저장",

    // File dialog filters
    L"SSStorage 샤드 (*.sss*)",
    L"SSStorage 키 파일 (*.ssskey)",
    L"SSStorage 키 파일 (*.ssskey;*.ssskey.*)",
    L"SSStorage 키 샤드 (*.ssskey.*)",
    L"모든 파일 (*.*)",

    // Status & validation messages
    L"샤드 개수는 숫자(0-9)만 입력할 수 있습니다.",
    L"비밀번호는 영문자, 숫자 및 일반 특수문자만 사용할 수 있습니다.",
    L"파일 분할 수(N)는 2 ~ 255 사이여야 합니다.",
    L"최소 복원 수(K)는 2 ~ 255 사이여야 합니다.",
    L"최소 복원 수(K)는 파일 분할 수(N) 이하여야 합니다.",
    L"키 분할 수(Nk)는 2 ~ 64 사이여야 합니다.",
    L"키 복원 수(Kk)는 2 ~ 64 사이여야 합니다.",
    L"키 복원 수(Kk)는 키 분할 수(Nk) 이하여야 합니다.",
    L"먼저 분할할 파일 또는 폴더를 추가하세요.",
    L"출력 폴더를 지정하세요.",
    L"암호화 비밀번호를 입력하세요.",
    L"비밀번호가 일치하지 않습니다.",
    L"단일 키 파일(.ssskey) 저장 경로를 지정하세요.",
    L"먼저 검색하여 샤드 그룹을 선택하세요.",
    L"선택한 그룹에 유효한 샤드가 부족하여 복원할 수 없습니다.",
    L"복원된 .ssskey 파일 또는 .ssskey.* 키 샤드 폴더를 선택하세요.",
    L"선택한 키 파일(.ssskey)이 존재하지 않습니다.",
    L"선택한 키 샤드 폴더가 존재하지 않습니다.",
    L"선택한 폴더에서 키 샤드 파일을 찾을 수 없습니다.",
    L"선택한 경로에서 유효한 키 샤드 파일을 찾을 수 없습니다.",
    L"키 복원 임계값을 충족하기에 유효한 키 샤드가 부족합니다.",
    L"선택한 키 샤드가 현재 샤드 그룹과 일치하지 않습니다.",
    L"검증할 폴더 또는 샤드 파일을 먼저 선택하세요.",
    L"검증할 폴더 또는 키 샤드 파일을 먼저 선택하세요.",
    L"먼저 검색하여 키 샤드 그룹을 선택하세요.",
    L"복원된 .ssskey 저장 경로를 지정하세요.",
    L"출력 경로는 기존 폴더일 수 없습니다. .ssskey 파일 경로를 지정하세요.",
    L"선택한 출력 폴더가 존재하지 않습니다.",
    L"선택한 경로가 존재하지 않습니다.",
    L"선택한 폴더에서 샤드 파일을 찾을 수 없습니다.",
    L"선택한 경로에서 유효한 샤드 파일을 찾을 수 없습니다.",
    L"선택한 파일에서 유효한 샤드 파일을 찾을 수 없습니다.",
    L"우클릭 메뉴가 변경되지 않았습니다 (관리자 승인이 취소되었을 수 있습니다).",
    L"작업에 실패했습니다. 파일과 설정을 확인하세요.",
    L"입력 매개변수가 유효하지 않습니다. 입력 내용을 확인하세요.",
    L"필요한 파일 또는 폴더를 찾을 수 없습니다.",
    L"파일 입출력에 실패했습니다. 폴더 권한이나 디스크 공간을 확인하세요.",
    L"복원을 완료하기에 유효한 샤드가 부족합니다.",
    L"손상된 샤드가 감지되었거나 SHA-256 체크섬이 일치하지 않습니다.",
    L"선택한 샤드가 동일한 아카이브 또는 키 그룹에 속하지 않습니다.",
    L"비밀번호 또는 키가 유효하지 않거나 현재 그룹과 일치하지 않습니다.",
    L"비밀번호/키가 잘못되었거나 데이터가 손상되어 인증에 실패했습니다.",
    L"아카이브 압축 해제에 실패했습니다. 데이터가 손상되었을 수 있습니다.",
    L"AONT 무결성 검증에 실패했습니다. 샤드가 일치하지 않거나 손상되었을 수 있습니다.",
    L"Reed-Solomon 복원에 실패했습니다. 샤드 무결성과 일관성을 확인하세요.",
    L"작업이 취소되었습니다.",
    L"안전하지 않은 아카이브 경로가 감지되어 추출이 차단되었습니다.",
    L"암호화 작업에 실패했습니다. 입력 매개변수를 확인하세요.",
    L"파일 형식이 잘못되었거나 손상되었습니다.",
    L"대상 파일이 이미 존재합니다.",
    L"내부 오류가 발생했습니다. 다시 시도하세요.",

    // Progress & completion messages
    L"처리 중입니다. 잠시만 기다려 주세요...",
    L"단일 샤드가 4 GB를 초과하여 사용자 확인을 기다리는 중...",
    L"분할 완료! 샤드 파일 ",
    L"개 생성 (각 약 ",
    L").",
    L" 키 파일: ",
    L" 키 샤드 ",
    L"개 생성.",
    L"복원 성공! \"",
    L"\" 항목을 ",
    L"(으)로 복원했습니다 (사용 샤드: ",
    L"개).",
    L"독립 키 복원 성공 (",
    L"-of-",
    L")! 저장 위치: ",
    L"자동 복원된 키 파일 저장 위치: ",
    L"우클릭 빠른 분할 모드(기본 3/5, 암호화 없음)를 시작합니다...",
    L"모든 사용자용 Windows 우클릭 메뉴(HKLM)를 등록했습니다.",
    L"전역 Windows 우클릭 메뉴를 제거했습니다.",

    // Verification messages
    L"검증 완료: 아카이브 \"",
    L"\": ",
    L"개 샤드 SHA-256 통과",
    L", 손상된 샤드 없음.",
    L", 손상 감지: ",
    L"개!",
    L"선택한 경로에서 검증 가능한 샤드 파일을 찾을 수 없습니다.",

    L"검증 완료: 폴더에서 키 샤드 ",
    L"개 발견, SHA-256 통과 ",
    L"개",
    L", 손상된 샤드 없음.",
    L", 손상 감지: ",
    L"개!",
    L"선택한 경로에서 검증 가능한 키 샤드 파일을 찾을 수 없습니다.",

    // Scan results
    L"스캔 완료: 아카이브 샤드 그룹 ",
    L"개를 찾았습니다.",
    L"스캔 완료: 키 샤드 그룹 ",
    L"개를 찾았습니다.",
    L"우클릭 메뉴에서 ",
    L"개 항목을 분할 목록에 추가했습니다.",

    // Group listbox formatting fragments
    L"유효 ",
    L"/",
    L" [복원 가능]",
    L" [샤드 부족]",
    L"Key Set ID: ",
    L"   임계값: ",
    L"   유효 샤드: ",
    L"   → 독립 키 복원 가능",
    L"   → 키 샤드 부족",
    L"아카이브 ID: ",
    L"   압축: ",
    L"   단일 크기: ",
    L"유효 샤드: ",
    L"   누락: ",
    L"",
    L"   [손상 건너뜀: ",
    L"   → 복원 조건 충족",
    L"   → 유효 샤드 부족으로 복원 불가",
    L"archive",
};

constexpr ContextMenuStrings kCtxZhCN = {
    ActiveLang::ZhCN,
    L"SecureShardStorage",
    L"开始创建分片",
    L"开始重建文件",
    L"开始重建密钥",
    L"SSStorage 分片文件",
    L"打开并重建分片",
    L"重建分片 (自动检索本目录)...",
    L"校验本目录分片完整性",
    L"重建分片到指定目录 (GUI)...",
    L"SSStorage 密钥文件",
    L"使用此密钥重建分片",
    L"使用此密钥重建分片...",
    L"打开重建文件页签...",
    L"重建密钥 (自动检索本目录)...",
    L"校验本目录密钥分片完整性",
    L"使用本目录密钥分片重建文件...",
};

constexpr ContextMenuStrings kCtxZhTW = {
    ActiveLang::ZhTW,
    L"SecureShardStorage",
    L"建立分片",
    L"開始重建檔案",
    L"開始重建金鑰",
    L"SSStorage 分片檔案",
    L"開啟並重建分片",
    L"重建分片 (自動搜尋本目錄)...",
    L"驗證本目錄分片完整性",
    L"重建分片至指定目錄 (GUI)...",
    L"SSStorage 金鑰檔案",
    L"使用此金鑰重建分片",
    L"使用此金鑰重建分片...",
    L"開啟重建檔案頁籤...",
    L"重建金鑰 (自動搜尋本目錄)...",
    L"驗證本目錄金鑰分片完整性",
    L"使用本目錄金鑰分片重建檔案...",
};

constexpr ContextMenuStrings kCtxEnUS = {
    ActiveLang::EnUS,
    L"SecureShardStorage",
    L"Create Shards",
    L"Start Restoring Files",
    L"Start Restoring Key",
    L"SSStorage Shard File",
    L"Open and Restore Shards",
    L"Restore Shards (Auto-Discover Folder)...",
    L"Verify Folder Shard Integrity",
    L"Restore Shards to Folder (GUI)...",
    L"SSStorage Key File",
    L"Restore Shards with This Key",
    L"Restore Shards with This Key...",
    L"Open Restore Files Tab...",
    L"Restore Key (Auto-Discover Folder)...",
    L"Verify Folder Key Shard Integrity",
    L"Restore Files Using Key Shards in Folder...",
};

constexpr ContextMenuStrings kCtxRuRU = {
    ActiveLang::RuRU,
    L"SecureShardStorage",
    L"Создать осколки",
    L"Начать восстановление файлов",
    L"Начать восстановление ключа",
    L"Файл осколков SSStorage",
    L"Открыть и восстановить",
    L"Восстановить осколки (автопоиск папки)...",
    L"Проверить целостность осколков в папке",
    L"Восстановить осколки в папку (GUI)...",
    L"Файл ключа SSStorage",
    L"Восстановить осколки этим ключом",
    L"Восстановить осколки этим ключом...",
    L"Открыть вкладку восстановления...",
    L"Восстановить ключ (автопоиск папки)...",
    L"Проверить целостность осколков ключа",
    L"Восстановить файлы с осколками ключа в папке...",
};

constexpr ContextMenuStrings kCtxEsES = {
    ActiveLang::EsES,
    L"SecureShardStorage",
    L"Crear fragmentos",
    L"Iniciar restauración de archivos",
    L"Iniciar restauración de clave",
    L"Archivo de fragmentos SSStorage",
    L"Abrir y restaurar fragmentos",
    L"Restaurar fragmentos (búsqueda automática)...",
    L"Verificar integridad de fragmentos",
    L"Restaurar fragmentos en carpeta (GUI)...",
    L"Archivo de clave SSStorage",
    L"Restaurar fragmentos con esta clave",
    L"Restaurar fragmentos con esta clave...",
    L"Abrir pestaña Restaurar...",
    L"Restaurar clave (búsqueda automática)...",
    L"Verificar integridad de fragmentos de clave",
    L"Restaurar archivos con fragmentos de clave...",
};

constexpr ContextMenuStrings kCtxPtBR = {
    ActiveLang::PtBR,
    L"SecureShardStorage",
    L"Criar fragmentos",
    L"Iniciar restauração de arquivos",
    L"Iniciar restauração de chave",
    L"Arquivo de fragmentos SSStorage",
    L"Abrir e restaurar fragmentos",
    L"Restaurar fragmentos (busca automática)...",
    L"Verificar integridade dos fragmentos",
    L"Restaurar fragmentos em pasta (GUI)...",
    L"Arquivo de chave SSStorage",
    L"Restaurar fragmentos com esta chave",
    L"Restaurar fragmentos com esta chave...",
    L"Abrir aba Restaurar...",
    L"Restaurar chave (busca automática)...",
    L"Verificar integridade dos fragmentos de chave",
    L"Restaurar arquivos com fragmentos de chave...",
};

constexpr ContextMenuStrings kCtxFrFR = {
    ActiveLang::FrFR,
    L"SecureShardStorage",
    L"Créer des fragments",
    L"Lancer la restauration des fichiers",
    L"Lancer la restauration de la clé",
    L"Fichier de fragments SSStorage",
    L"Ouvrir et restaurer les fragments",
    L"Restaurer les fragments (recherche auto)...",
    L"Vérifier l'intégrité des fragments du dossier",
    L"Restaurer les fragments vers un dossier (GUI)...",
    L"Fichier de clé SSStorage",
    L"Restaurer les fragments avec cette clé",
    L"Restaurer les fragments avec cette clé...",
    L"Ouvrir l'onglet Restaurer...",
    L"Restaurer la clé (recherche auto)...",
    L"Vérifier l'intégrité des fragments de clé",
    L"Restaurer les fichiers avec les fragments de clé...",
};

constexpr ContextMenuStrings kCtxDeDE = {
    ActiveLang::DeDE,
    L"SecureShardStorage",
    L"Shards erstellen",
    L"Dateien wiederherstellen starten",
    L"Schlüssel wiederherstellen starten",
    L"SSStorage-Shard-Datei",
    L"Shards öffnen und wiederherstellen",
    L"Shards wiederherstellen (Ordner durchsuchen)...",
    L"Shard-Integrität im Ordner prüfen",
    L"Shards in Ordner wiederherstellen (GUI)...",
    L"SSStorage-Schlüsseldatei",
    L"Shards mit diesem Schlüssel wiederherstellen",
    L"Shards mit diesem Schlüssel wiederherstellen...",
    L"Tab Wiederherstellen öffnen...",
    L"Schlüssel wiederherstellen (Ordner durchsuchen)...",
    L"Schlüssel-Shard-Integrität im Ordner prüfen",
    L"Dateien mit Schlüssel-Shards im Ordner wiederherstellen...",
};

constexpr ContextMenuStrings kCtxJaJP = {
    ActiveLang::JaJP,
    L"SecureShardStorage",
    L"シャードを作成",
    L"ファイルの復元を開始",
    L"鍵の復元を開始",
    L"SSStorage シャードファイル",
    L"開いてシャードを復元",
    L"シャードを復元（フォルダー内を自動検索）...",
    L"このフォルダーのシャード整合性を検証",
    L"出力先を指定してシャードを復元 (GUI)...",
    L"SSStorage 鍵ファイル",
    L"この鍵でシャードを復元",
    L"この鍵でシャードを復元...",
    L"ファイル復元タブを開く...",
    L"鍵を復元（フォルダー内を自動検索）...",
    L"このフォルダーの鍵シャード整合性を検証",
    L"このフォルダーの鍵シャードでファイルを復元...",
};

constexpr ContextMenuStrings kCtxKoKR = {
    ActiveLang::KoKR,
    L"SecureShardStorage",
    L"샤드 만들기",
    L"파일 복원 시작",
    L"키 복원 시작",
    L"SSStorage 샤드 파일",
    L"열어서 샤드 복원",
    L"샤드 복원 (현재 폴더 자동 검색)...",
    L"현재 폴더 샤드 무결성 검증",
    L"지정 폴더로 샤드 복원 (GUI)...",
    L"SSStorage 키 파일",
    L"이 키로 샤드 복원",
    L"이 키로 샤드 복원...",
    L"파일 복원 탭 열기...",
    L"키 복원 (현재 폴더 자동 검색)...",
    L"현재 폴더 키 샤드 무결성 검증",
    L"현재 폴더 키 샤드로 파일 복원...",
};

constexpr const wchar_t* kRegPrefsKey = L"Software\\SecureShardStorage";
constexpr const wchar_t* kRegLangVal  = L"Language";

struct FontSearchCtx {
    const wchar_t* target;
    bool found;
};

BOOL CALLBACK enum_font_families_cb(const LOGFONTW* lfe, const TEXTMETRICW*, DWORD, LPARAM lp) {
    auto* ctx = reinterpret_cast<FontSearchCtx*>(lp);
    if (lfe && ctx && _wcsicmp(lfe->lfFaceName, ctx->target) == 0) {
        ctx->found = true;
        return FALSE;
    }
    return TRUE;
}

bool has_system_font(const wchar_t* face) {
    HDC hdc = GetDC(nullptr);
    if (!hdc) return false;
    LOGFONTW lf{};
    lf.lfCharSet = DEFAULT_CHARSET;
    FontSearchCtx ctx{face, false};
    EnumFontFamiliesExW(hdc, &lf, enum_font_families_cb, reinterpret_cast<LPARAM>(&ctx), 0);
    ReleaseDC(nullptr, hdc);
    return ctx.found;
}

} // namespace

LangMode load_lang_mode() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRegPrefsKey, 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        wchar_t buf[32]{};
        DWORD sz = sizeof(buf);
        DWORD type = 0;
        if (RegQueryValueExW(hKey, kRegLangVal, nullptr, &type,
                             reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
            type == REG_SZ) {
            RegCloseKey(hKey);
            if (_wcsicmp(buf, L"zh-CN") == 0 || _wcsicmp(buf, L"zh") == 0) {
                return LangMode::ZhCN;
            }
            if (_wcsicmp(buf, L"zh-TW") == 0 || _wcsicmp(buf, L"zh-HK") == 0 || _wcsicmp(buf, L"zh-MO") == 0) {
                return LangMode::ZhTW;
            }
            if (_wcsicmp(buf, L"en-US") == 0 || _wcsicmp(buf, L"en") == 0) {
                return LangMode::EnUS;
            }
            if (_wcsicmp(buf, L"ru-RU") == 0 || _wcsicmp(buf, L"ru") == 0) {
                return LangMode::RuRU;
            }
            if (_wcsicmp(buf, L"es-ES") == 0 || _wcsicmp(buf, L"es") == 0) {
                return LangMode::EsES;
            }
            if (_wcsicmp(buf, L"pt-BR") == 0 || _wcsicmp(buf, L"pt-PT") == 0 || _wcsicmp(buf, L"pt") == 0) {
                return LangMode::PtBR;
            }
            if (_wcsicmp(buf, L"fr-FR") == 0 || _wcsicmp(buf, L"fr") == 0) {
                return LangMode::FrFR;
            }
            if (_wcsicmp(buf, L"de-DE") == 0 || _wcsicmp(buf, L"de") == 0) {
                return LangMode::DeDE;
            }
            if (_wcsicmp(buf, L"ja-JP") == 0 || _wcsicmp(buf, L"ja") == 0) {
                return LangMode::JaJP;
            }
            if (_wcsicmp(buf, L"ko-KR") == 0 || _wcsicmp(buf, L"ko") == 0) {
                return LangMode::KoKR;
            }
            return LangMode::System;
        }
        RegCloseKey(hKey);
    }
    return LangMode::System;
}

void save_lang_mode(LangMode mode) {
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegPrefsKey, 0, nullptr, REG_OPTION_NON_VOLATILE,
                        KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) {
        return;
    }
    const wchar_t* val = L"system";
    switch (mode) {
        case LangMode::ZhCN: val = L"zh-CN"; break;
        case LangMode::ZhTW: val = L"zh-TW"; break;
        case LangMode::EnUS: val = L"en-US"; break;
        case LangMode::RuRU: val = L"ru-RU"; break;
        case LangMode::EsES: val = L"es-ES"; break;
        case LangMode::PtBR: val = L"pt-BR"; break;
        case LangMode::FrFR: val = L"fr-FR"; break;
        case LangMode::DeDE: val = L"de-DE"; break;
        case LangMode::JaJP: val = L"ja-JP"; break;
        case LangMode::KoKR: val = L"ko-KR"; break;
        case LangMode::System:
        default:             val = L"system"; break;
    }
    RegSetValueExW(hKey, kRegLangVal, 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(val),
                   static_cast<DWORD>((std::wcslen(val) + 1) * sizeof(wchar_t)));
    RegCloseKey(hKey);
}

ActiveLang resolve_lang(LangMode mode) {
    switch (mode) {
        case LangMode::ZhCN: return ActiveLang::ZhCN;
        case LangMode::ZhTW: return ActiveLang::ZhTW;
        case LangMode::EnUS: return ActiveLang::EnUS;
        case LangMode::RuRU: return ActiveLang::RuRU;
        case LangMode::EsES: return ActiveLang::EsES;
        case LangMode::PtBR: return ActiveLang::PtBR;
        case LangMode::FrFR: return ActiveLang::FrFR;
        case LangMode::DeDE: return ActiveLang::DeDE;
        case LangMode::JaJP: return ActiveLang::JaJP;
        case LangMode::KoKR: return ActiveLang::KoKR;
        case LangMode::System:
        default: break;
    }

    LANGID lid = GetUserDefaultUILanguage();
    WORD pri = PRIMARYLANGID(lid);
    if (pri == LANG_CHINESE) {
        WORD sub = SUBLANGID(lid);
        if (sub == SUBLANG_CHINESE_TRADITIONAL ||
            sub == SUBLANG_CHINESE_HONGKONG ||
            sub == SUBLANG_CHINESE_MACAU) {
            return ActiveLang::ZhTW;
        }
        return ActiveLang::ZhCN;
    }
    if (pri == LANG_RUSSIAN)    return ActiveLang::RuRU;
    if (pri == LANG_SPANISH)    return ActiveLang::EsES;
    if (pri == LANG_PORTUGUESE) return ActiveLang::PtBR;
    if (pri == LANG_FRENCH)     return ActiveLang::FrFR;
    if (pri == LANG_GERMAN)     return ActiveLang::DeDE;
    if (pri == LANG_JAPANESE)   return ActiveLang::JaJP;
    if (pri == LANG_KOREAN)     return ActiveLang::KoKR;
    return ActiveLang::EnUS;
}

const LangStrings& get_strings(ActiveLang lang) {
    switch (lang) {
        case ActiveLang::ZhCN: return kZhStrings;
        case ActiveLang::ZhTW: return kZhTwStrings;
        case ActiveLang::EnUS: return kEnStrings;
        case ActiveLang::RuRU: return kRuStrings;
        case ActiveLang::EsES: return kEsStrings;
        case ActiveLang::PtBR: return kPtStrings;
        case ActiveLang::FrFR: return kFrStrings;
        case ActiveLang::DeDE: return kDeStrings;
        case ActiveLang::JaJP: return kJaStrings;
        case ActiveLang::KoKR: return kKoStrings;
    }
    return kZhStrings;
}

const ContextMenuStrings& get_context_menu_strings(ActiveLang lang) {
    switch (lang) {
        case ActiveLang::ZhCN: return kCtxZhCN;
        case ActiveLang::ZhTW: return kCtxZhTW;
        case ActiveLang::EnUS: return kCtxEnUS;
        case ActiveLang::RuRU: return kCtxRuRU;
        case ActiveLang::EsES: return kCtxEsES;
        case ActiveLang::PtBR: return kCtxPtBR;
        case ActiveLang::FrFR: return kCtxFrFR;
        case ActiveLang::DeDE: return kCtxDeDE;
        case ActiveLang::JaJP: return kCtxJaJP;
        case ActiveLang::KoKR: return kCtxKoKR;
    }
    return kCtxZhCN;
}

const wchar_t* lang_to_code(ActiveLang lang) {
    switch (lang) {
        case ActiveLang::ZhCN: return L"zh-CN";
        case ActiveLang::ZhTW: return L"zh-TW";
        case ActiveLang::EnUS: return L"en-US";
        case ActiveLang::RuRU: return L"ru-RU";
        case ActiveLang::EsES: return L"es-ES";
        case ActiveLang::PtBR: return L"pt-BR";
        case ActiveLang::FrFR: return L"fr-FR";
        case ActiveLang::DeDE: return L"de-DE";
        case ActiveLang::JaJP: return L"ja-JP";
        case ActiveLang::KoKR: return L"ko-KR";
    }
    return L"zh-CN";
}

bool parse_lang_code(const std::wstring& code, ActiveLang& out) {
    if (_wcsicmp(code.c_str(), L"zh-CN") == 0 || _wcsicmp(code.c_str(), L"zh") == 0) {
        out = ActiveLang::ZhCN;
        return true;
    }
    if (_wcsicmp(code.c_str(), L"zh-TW") == 0 || _wcsicmp(code.c_str(), L"zh-HK") == 0 || _wcsicmp(code.c_str(), L"zh-MO") == 0) {
        out = ActiveLang::ZhTW;
        return true;
    }
    if (_wcsicmp(code.c_str(), L"en-US") == 0 || _wcsicmp(code.c_str(), L"en") == 0) {
        out = ActiveLang::EnUS;
        return true;
    }
    if (_wcsicmp(code.c_str(), L"ru-RU") == 0 || _wcsicmp(code.c_str(), L"ru") == 0) {
        out = ActiveLang::RuRU;
        return true;
    }
    if (_wcsicmp(code.c_str(), L"es-ES") == 0 || _wcsicmp(code.c_str(), L"es") == 0) {
        out = ActiveLang::EsES;
        return true;
    }
    if (_wcsicmp(code.c_str(), L"pt-BR") == 0 || _wcsicmp(code.c_str(), L"pt-PT") == 0 || _wcsicmp(code.c_str(), L"pt") == 0) {
        out = ActiveLang::PtBR;
        return true;
    }
    if (_wcsicmp(code.c_str(), L"fr-FR") == 0 || _wcsicmp(code.c_str(), L"fr") == 0) {
        out = ActiveLang::FrFR;
        return true;
    }
    if (_wcsicmp(code.c_str(), L"de-DE") == 0 || _wcsicmp(code.c_str(), L"de") == 0) {
        out = ActiveLang::DeDE;
        return true;
    }
    if (_wcsicmp(code.c_str(), L"ja-JP") == 0 || _wcsicmp(code.c_str(), L"ja") == 0) {
        out = ActiveLang::JaJP;
        return true;
    }
    if (_wcsicmp(code.c_str(), L"ko-KR") == 0 || _wcsicmp(code.c_str(), L"ko") == 0) {
        out = ActiveLang::KoKR;
        return true;
    }
    return false;
}

const wchar_t* ui_font_family_for_lang(ActiveLang lang) {
    if (lang == ActiveLang::KoKR) {
        if (has_system_font(L"Malgun Gothic")) return L"Malgun Gothic";
        if (has_system_font(L"Gulim")) return L"Gulim";
    } else if (lang == ActiveLang::JaJP) {
        if (has_system_font(L"Yu Gothic UI")) return L"Yu Gothic UI";
        if (has_system_font(L"Meiryo UI")) return L"Meiryo UI";
    }
    if (has_system_font(L"Microsoft YaHei UI")) return L"Microsoft YaHei UI";
    return L"Segoe UI";
}

} // namespace sss::gui

