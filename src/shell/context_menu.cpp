#include "context_menu.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

namespace sss {

namespace {

constexpr const wchar_t* kClassesKey = L"Software\\Classes";
constexpr const wchar_t* kMenuKeyName = L"SecureShardStorage";
constexpr const wchar_t* kMenuDisplayName = L"SecureShardStorage";

Status set_reg_sz(HKEY root, const std::wstring& subkey, const wchar_t* value_name, const std::wstring& value) {
    HKEY hKey = nullptr;
    LONG rc = RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
                              KEY_WRITE, nullptr, &hKey, nullptr);
    if (rc != ERROR_SUCCESS) {
        return Status::Error(StatusCode::IoError, "Failed to create registry key (admin rights required)");
    }
    rc = RegSetValueExW(hKey, value_name, 0, REG_SZ,
                        reinterpret_cast<const BYTE*>(value.c_str()),
                        static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hKey);
    if (rc != ERROR_SUCCESS) {
        return Status::Error(StatusCode::IoError, "Failed to set registry value");
    }
    return Status::OK();
}

Status set_reg_empty_sz(HKEY root, const std::wstring& subkey, const wchar_t* value_name) {
    return set_reg_sz(root, subkey, value_name, L"");
}

void delete_reg_tree(HKEY root, const std::wstring& subkey) {
    RegDeleteTreeW(root, subkey.c_str());
}

struct MenuItemSpec {
    const wchar_t* id;
    const wchar_t* label;
    std::wstring args_template; // e.g. L"--split \"%1\""
    bool separator_before = false;
};

Status write_subcommands_menu(
    const std::wstring& menu_progid,
    const std::wstring& exe_path,
    const std::vector<MenuItemSpec>& items) {

    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\" + menu_progid);

    for (const auto& item : items) {
        std::wstring item_key = std::wstring(kClassesKey) + L"\\" + menu_progid + L"\\shell\\" + item.id;
        std::wstring cmd_key = item_key + L"\\command";

        Status st = set_reg_sz(HKEY_LOCAL_MACHINE, item_key, nullptr, item.label);
        if (!st) return st;
        st = set_reg_sz(HKEY_LOCAL_MACHINE, item_key, L"MUIVerb", item.label);
        if (!st) return st;
        st = set_reg_sz(HKEY_LOCAL_MACHINE, item_key, L"Icon", L"\"" + exe_path + L"\",0");
        if (!st) return st;
        if (item.separator_before) {
            st = set_reg_sz(HKEY_LOCAL_MACHINE, item_key, L"CommandFlags", L"32"); // ECF_SEPARATORBEFORE
            if (!st) return st;
        }

        std::wstring cmd_line = L"\"" + exe_path + L"\"";
        if (!item.args_template.empty()) {
            cmd_line += L" " + item.args_template;
        }
        st = set_reg_sz(HKEY_LOCAL_MACHINE, cmd_key, nullptr, cmd_line);
        if (!st) return st;
    }

    return Status::OK();
}

Status write_cascading_verb(
    const std::wstring& root_subkey,
    const std::wstring& exe_path,
    const std::wstring& menu_progid,
    bool allow_multiselect = false) {

    const std::wstring icon_val = L"\"" + exe_path + L"\",0";

    Status st = set_reg_sz(HKEY_LOCAL_MACHINE, root_subkey, nullptr, kMenuDisplayName);
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, root_subkey, L"MUIVerb", kMenuDisplayName);
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, root_subkey, L"Icon", icon_val);
    if (!st) return st;
    // Use Windows 7/10/11 recommended ExtendedSubCommandsKey (do NOT set empty SubCommands="")
    st = set_reg_sz(HKEY_LOCAL_MACHINE, root_subkey, L"ExtendedSubCommandsKey", menu_progid);
    if (!st) return st;
    st = set_reg_empty_sz(HKEY_LOCAL_MACHINE, root_subkey, L"NeverDefault");
    if (!st) return st;
    if (allow_multiselect) {
        st = set_reg_sz(HKEY_LOCAL_MACHINE, root_subkey, L"MultiSelectModel", L"Player");
        if (!st) return st;
    }

    return Status::OK();
}

void notify_shell_assoc_changed() {
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr);
    DWORD_PTR res = 0;
    SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                        reinterpret_cast<LPARAM>(L"Software\\Classes"),
                        SMTO_ABORTIFHUNG, 3000, &res);
}

void delete_all_menu_keys(HKEY root) {
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\*\\shell\\" + kMenuKeyName);
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\Directory\\shell\\" + kMenuKeyName);
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\Directory\\Background\\shell\\" + kMenuKeyName);
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.sss\\shell\\" + kMenuKeyName);
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.ssskey\\shell\\" + kMenuKeyName);
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.ssskey.*\\shell\\" + kMenuKeyName);

    // Delete ExtendedSubCommandsKey submenu definitions
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.File");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.Bg");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.Shard");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.Key");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.KeyShard");

    // Clean up legacy key names from previous versions
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\*\\shell\\SSStorage");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\Directory\\shell\\SSStorage");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\Directory\\Background\\shell\\SSStorage");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.sss\\shell\\SSStorage");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.ssskey\\shell\\SSStorage");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.ssskey.*\\shell\\SSStorage");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\*\\shell\\SSStorageSplit");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\Directory\\shell\\SSStorageSplit");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\Directory\\Background\\shell\\SSStorageSplit");
}

} // namespace

std::wstring get_module_exe_path() {
    wchar_t buf[MAX_PATH * 2]{};
    DWORD len = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    if (len == 0 || len >= std::size(buf)) return {};
    return std::wstring(buf, len);
}

bool is_process_elevated() {
    BOOL elevated = FALSE;
    HANDLE token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        TOKEN_ELEVATION elev{};
        DWORD sz = 0;
        if (GetTokenInformation(token, TokenElevation, &elev, sizeof(elev), &sz)) {
            elevated = elev.TokenIsElevated;
        }
        CloseHandle(token);
    }
    return elevated != FALSE;
}

bool is_context_menu_installed() {
    HKEY hKey = nullptr;
    const std::wstring key_path = std::wstring(kClassesKey) + L"\\*\\shell\\" + kMenuKeyName;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key_path.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        wchar_t buf[64]{};
        DWORD sz = sizeof(buf);
        DWORD type = 0;
        bool ok = (RegQueryValueExW(hKey, L"ExtendedSubCommandsKey", nullptr, &type,
                                    reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
                   type == REG_SZ && buf[0] != L'\0');
        RegCloseKey(hKey);
        if (ok) return true;
    }
    return false;
}

Status install_context_menu_hklm(const std::wstring& exe_path) {
    if (exe_path.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "Empty executable path");
    }
    if (!is_process_elevated()) {
        return Status::Error(StatusCode::IoError, "Administrator privileges (HKLM) are required");
    }

    // Remove any legacy menu keys before installing clean entries
    delete_all_menu_keys(HKEY_LOCAL_MACHINE);

    const std::wstring icon_val = L"\"" + exe_path + L"\",0";
    const std::wstring menu_suffix = std::wstring(L"\\shell\\") + kMenuKeyName;

    // 1. All Files (*\shell\SecureShardStorage) & Folders (Directory\shell\SecureShardStorage)
    const std::vector<MenuItemSpec> split_only_items = {
        {L"01split", L"开始创建分片", L"--split \"%1\"", false},
    };
    Status st = write_subcommands_menu(L"SecureShardStorage.Menu.File", exe_path, split_only_items);
    if (!st) return st;

    st = write_cascading_verb(
        std::wstring(kClassesKey) + L"\\*" + menu_suffix, exe_path, L"SecureShardStorage.Menu.File", true);
    if (!st) return st;

    st = write_cascading_verb(
        std::wstring(kClassesKey) + L"\\Directory" + menu_suffix, exe_path, L"SecureShardStorage.Menu.File", true);
    if (!st) return st;

    // 2. Folder background (Directory\Background\shell\SecureShardStorage)
    const std::vector<MenuItemSpec> bg_items = {
        {L"01splitbg", L"开始创建分片", L"--split \"%V\"", false},
    };
    st = write_subcommands_menu(L"SecureShardStorage.Menu.Bg", exe_path, bg_items);
    if (!st) return st;
    st = write_cascading_verb(
        std::wstring(kClassesKey) + L"\\Directory\\Background" + menu_suffix, exe_path, L"SecureShardStorage.Menu.Bg", false);
    if (!st) return st;

    // 3. .sss private extension, ProgID & SystemFileAssociations (SSStorage.Shard)
    st = set_reg_sz(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\.sss", nullptr, L"SSStorage.Shard");
    if (!st) return st;
    st = set_reg_empty_sz(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\.sss\\OpenWithProgids", L"SSStorage.Shard");
    if (!st) return st;

    const std::wstring prog_shard = std::wstring(kClassesKey) + L"\\SSStorage.Shard";
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_shard, nullptr, L"SSStorage 分片文件");
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_shard + L"\\DefaultIcon", nullptr, icon_val);
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_shard + L"\\shell\\open", nullptr, L"打开并重建分片");
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_shard + L"\\shell\\open", L"Icon", icon_val);
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_shard + L"\\shell\\open\\command", nullptr,
                    L"\"" + exe_path + L"\" --restore \"%1\"");
    if (!st) return st;

    const std::vector<MenuItemSpec> shard_items = {
        {L"01split",      L"开始创建分片",                L"",                     false},
        {L"02restore",    L"重建分片 (自动检索本目录)...", L"--restore \"%1\"",     false},
        {L"03verify",     L"校验本目录分片完整性",        L"--verify \"%1\"",      false},
        {L"04restoregui", L"重建分片到指定目录 (GUI)...",  L"--restore-gui \"%1\"", false},
    };
    st = write_subcommands_menu(L"SecureShardStorage.Menu.Shard", exe_path, shard_items);
    if (!st) return st;
    st = write_cascading_verb(prog_shard + menu_suffix, exe_path, L"SecureShardStorage.Menu.Shard", false);
    if (!st) return st;
    st = write_cascading_verb(std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.sss" + menu_suffix,
                              exe_path, L"SecureShardStorage.Menu.Shard", false);
    if (!st) return st;

    // 4. .ssskey private extension, ProgID & SystemFileAssociations (SSStorage.Key)
    st = set_reg_sz(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\.ssskey", nullptr, L"SSStorage.Key");
    if (!st) return st;
    st = set_reg_empty_sz(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\.ssskey\\OpenWithProgids", L"SSStorage.Key");
    if (!st) return st;

    const std::wstring prog_key = std::wstring(kClassesKey) + L"\\SSStorage.Key";
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_key, nullptr, L"SSStorage 密钥文件");
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_key + L"\\DefaultIcon", nullptr, icon_val);
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_key + L"\\shell\\open", nullptr, L"使用此密钥重建分片");
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_key + L"\\shell\\open", L"Icon", icon_val);
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_key + L"\\shell\\open\\command", nullptr,
                    L"\"" + exe_path + L"\" --restore-with-key \"%1\"");
    if (!st) return st;

    const std::vector<MenuItemSpec> key_items = {
        {L"01split",   L"开始创建分片",           L"",                           false},
        {L"02usekey",  L"使用此密钥重建分片...",   L"--restore-with-key \"%1\"", false},
        {L"03restore", L"打开重建文件页签...",     L"--restore \"%1\"",           false},
    };
    st = write_subcommands_menu(L"SecureShardStorage.Menu.Key", exe_path, key_items);
    if (!st) return st;
    st = write_cascading_verb(prog_key + menu_suffix, exe_path, L"SecureShardStorage.Menu.Key", false);
    if (!st) return st;
    st = write_cascading_verb(std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.ssskey" + menu_suffix,
                              exe_path, L"SecureShardStorage.Menu.Key", false);
    if (!st) return st;

    // 5. .ssskey.* sharded key files (SystemFileAssociations\.ssskey.*\shell\SecureShardStorage)
    const std::vector<MenuItemSpec> keyshard_items = {
        {L"01split",      L"开始创建分片",                L"",                     false},
        {L"02keyrestore", L"重建密钥 (自动检索本目录)...", L"--key-restore \"%1\"", false},
        {L"03verifykey",  L"校验本目录密钥分片完整性",    L"--verify-key \"%1\"",  false},
        {L"04restore",    L"使用本目录密钥分片重建文件...", L"--restore \"%1\"",     false},
    };
    st = write_subcommands_menu(L"SecureShardStorage.Menu.KeyShard", exe_path, keyshard_items);
    if (!st) return st;
    st = write_cascading_verb(std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.ssskey.*" + menu_suffix,
                              exe_path, L"SecureShardStorage.Menu.KeyShard", false);
    if (!st) return st;

    // 6. Application branding (Windows 10/11 Open With / SupportedTypes)
    const std::wstring app_key = std::wstring(kClassesKey) + L"\\Applications\\SSStorage.exe";
    set_reg_sz(HKEY_LOCAL_MACHINE, app_key, L"FriendlyAppName", L"SSStorage");
    set_reg_sz(HKEY_LOCAL_MACHINE, app_key + L"\\DefaultIcon", nullptr, icon_val);
    set_reg_sz(HKEY_LOCAL_MACHINE, app_key + L"\\shell\\open\\command", nullptr, L"\"" + exe_path + L"\" \"%1\"");
    set_reg_empty_sz(HKEY_LOCAL_MACHINE, app_key + L"\\SupportedTypes", L".sss");
    set_reg_empty_sz(HKEY_LOCAL_MACHINE, app_key + L"\\SupportedTypes", L".ssskey");
    set_reg_empty_sz(HKEY_LOCAL_MACHINE, app_key + L"\\SupportedTypes", L".ssskey.*");

    notify_shell_assoc_changed();
    return Status::OK();
}

Status uninstall_context_menu_hklm() {
    if (!is_process_elevated()) {
        return Status::Error(StatusCode::IoError, "Administrator privileges (HKLM) are required");
    }

    delete_all_menu_keys(HKEY_LOCAL_MACHINE);

    // Remove .sss / .ssskey ProgID links only if still pointing to SSStorage
    auto remove_if_ours = [](const std::wstring& ext_key, const wchar_t* expected_prog) {
        HKEY h = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, ext_key.c_str(), 0, KEY_READ, &h) == ERROR_SUCCESS) {
            wchar_t buf[128]{};
            DWORD sz = sizeof(buf);
            DWORD type = 0;
            if (RegQueryValueExW(h, nullptr, nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
                type == REG_SZ && _wcsicmp(buf, expected_prog) == 0) {
                RegCloseKey(h);
                delete_reg_tree(HKEY_LOCAL_MACHINE, ext_key);
                return;
            }
            RegCloseKey(h);
        }
    };

    remove_if_ours(std::wstring(kClassesKey) + L"\\.sss", L"SSStorage.Shard");
    remove_if_ours(std::wstring(kClassesKey) + L"\\.ssskey", L"SSStorage.Key");
    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\SSStorage.Shard");
    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\SSStorage.Key");
    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\Applications\\SSStorage.exe");

    notify_shell_assoc_changed();
    return Status::OK();
}

bool request_elevated_shell_change(bool install) {
    std::wstring exe = get_module_exe_path();
    if (exe.empty()) return false;

    std::wstring params = install ? L"--shell-elevated install" : L"--shell-elevated uninstall";
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    sei.lpVerb = L"runas";
    sei.lpFile = exe.c_str();
    sei.lpParameters = params.c_str();
    sei.nShow = SW_HIDE;

    if (!ShellExecuteExW(&sei) || !sei.hProcess) {
        return false; // User cancelled UAC or error
    }

    WaitForSingleObject(sei.hProcess, 30000);
    DWORD exit_code = 1;
    GetExitCodeProcess(sei.hProcess, &exit_code);
    CloseHandle(sei.hProcess);
    return exit_code == 0;
}

} // namespace sss
