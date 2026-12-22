#include "i18n.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace sss::gui {

namespace {

constexpr const wchar_t* kLangMenuZhCN = L"简体中文, [Chinese (Simplified)]";
constexpr const wchar_t* kLangMenuZhTW = L"繁體中文, [Chinese (Traditional)]";
constexpr const wchar_t* kLangMenuEnUS = L"English, [English]";
constexpr const wchar_t* kLangMenuRuRU = L"Русский, [Russian]";

constexpr LangStrings kZhStrings = {
    ActiveLang::ZhCN,

    // Header
    L"关于",
    L"语言",
    L"跟随系统",
    kLangMenuZhCN,
    kLangMenuZhTW,
    kLangMenuEnUS,
    kLangMenuRuRU,

    // About dialog
    L"关于 SSStorage",
    L"版本：",
    L"架构：",
    L"作者：@bg2foa",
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

    // Encryption short labels
    L"不加密 (仅 AONT + 分片)",
    L"密码加密 (Argon2id + AES-256-GCM)",
    L"单一密钥文件 (.ssskey)",
    L"分片密钥文件 (.ssskey.001...)",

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
    kLangMenuRuRU,

    // About dialog
    L"關於 SSStorage",
    L"版本：",
    L"架構：",
    L"作者：@bg2foa",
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

    // Encryption short labels
    L"不加密 (僅 AONT + 分片)",
    L"密碼加密 (Argon2id + AES-256-GCM)",
    L"單一金鑰檔案 (.ssskey)",
    L"分片金鑰檔案 (.ssskey.001...)",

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
    kLangMenuRuRU,

    // About dialog
    L"About SSStorage",
    L"Version: ",
    L"Arch: ",
    L"Author: @bg2foa",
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

    // Encryption short labels
    L"None (AONT + Sharding)",
    L"Password (Argon2id + AES-256-GCM)",
    L"Single Key File (.ssskey)",
    L"Sharded Key Files (.ssskey.001...)",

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
    kLangMenuRuRU,

    // About dialog
    L"О программе SSStorage",
    L"Версия: ",
    L"Архитектура: ",
    L"Автор: @bg2foa",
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

    // Encryption short labels
    L"Без шифрования (AONT + осколки)",
    L"Пароль (Argon2id + AES-256-GCM)",
    L"Единый ключ (.ssskey)",
    L"Осколки ключа (.ssskey.001...)",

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
    L"Число осколков ключа (Nₖ) должно быть от 2 до 64.",
    L"Порог ключа (Kₖ) должен быть от 2 до 64.",
    L"Порог ключа (Kₖ) не может превышать число осколков ключа (Nₖ).",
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

constexpr const wchar_t* kRegPrefsKey = L"Software\\SecureShardStorage";
constexpr const wchar_t* kRegLangVal  = L"Language";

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
    if (mode == LangMode::ZhCN) val = L"zh-CN";
    else if (mode == LangMode::ZhTW) val = L"zh-TW";
    else if (mode == LangMode::EnUS) val = L"en-US";
    else if (mode == LangMode::RuRU) val = L"ru-RU";
    RegSetValueExW(hKey, kRegLangVal, 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(val),
                   static_cast<DWORD>((std::wcslen(val) + 1) * sizeof(wchar_t)));
    RegCloseKey(hKey);
}

ActiveLang resolve_lang(LangMode mode) {
    if (mode == LangMode::ZhCN) return ActiveLang::ZhCN;
    if (mode == LangMode::ZhTW) return ActiveLang::ZhTW;
    if (mode == LangMode::EnUS) return ActiveLang::EnUS;
    if (mode == LangMode::RuRU) return ActiveLang::RuRU;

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
    if (pri == LANG_RUSSIAN) {
        return ActiveLang::RuRU;
    }
    return ActiveLang::EnUS;
}

const LangStrings& get_strings(ActiveLang lang) {
    switch (lang) {
        case ActiveLang::ZhCN: return kZhStrings;
        case ActiveLang::ZhTW: return kZhTwStrings;
        case ActiveLang::EnUS: return kEnStrings;
        case ActiveLang::RuRU: return kRuStrings;
    }
    return kZhStrings;
}

} // namespace sss::gui
