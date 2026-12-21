#include "i18n.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace sss::gui {

namespace {

constexpr LangStrings kZhStrings = {
    ActiveLang::Zh,

    // Header
    L"关于",
    L"语言",
    L"跟随系统",
    L"中文",
    L"English",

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

constexpr LangStrings kEnStrings = {
    ActiveLang::En,

    // Header
    L"About",
    L"Language",
    L"Follow System",
    L"中文",
    L"English",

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
    L"Restore complete! Restored \"",
    L"\" to ",
    L" (used ",
    L" shards).",
    L"Key restored (",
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
            if (_wcsicmp(buf, L"en-US") == 0 || _wcsicmp(buf, L"en") == 0) {
                return LangMode::EnUS;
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
    else if (mode == LangMode::EnUS) val = L"en-US";
    RegSetValueExW(hKey, kRegLangVal, 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(val),
                   static_cast<DWORD>((std::wcslen(val) + 1) * sizeof(wchar_t)));
    RegCloseKey(hKey);
}

ActiveLang resolve_lang(LangMode mode) {
    if (mode == LangMode::ZhCN) return ActiveLang::Zh;
    if (mode == LangMode::EnUS) return ActiveLang::En;
    LANGID lid = GetUserDefaultUILanguage();
    return (PRIMARYLANGID(lid) == LANG_CHINESE) ? ActiveLang::Zh : ActiveLang::En;
}

const LangStrings& get_strings(ActiveLang lang) {
    return lang == ActiveLang::En ? kEnStrings : kZhStrings;
}

} // namespace sss::gui
