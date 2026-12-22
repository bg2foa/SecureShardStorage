#include "context_menu.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#include <vector>

namespace sss {

namespace {

constexpr const wchar_t* kClassesKey = L"Software\\Classes";
constexpr const wchar_t* kPrefsKey = L"Software\\SecureShardStorage";
constexpr const wchar_t* kPrefLangVal = L"Language";
constexpr const wchar_t* kPrefShellLangVal = L"ShellLang";
constexpr const wchar_t* kPrefShellExeVal  = L"ShellExe";
constexpr const wchar_t* kPrefShellSchemaVal = L"ShellSchema";
constexpr const wchar_t* kShellSchemaVer = L"2";
constexpr const wchar_t* kMenuKeyName = L"SecureShardStorage";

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

void delete_reg_value(HKEY root, const std::wstring& subkey, const wchar_t* value_name) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        RegDeleteValueW(hKey, value_name);
        RegCloseKey(hKey);
    }
}

std::wstring read_reg_sz(HKEY root, const std::wstring& subkey, const wchar_t* value_name) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(root, subkey.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        wchar_t buf[MAX_PATH * 2]{};
        DWORD sz = sizeof(buf);
        DWORD type = 0;
        LONG rc = RegQueryValueExW(hKey, value_name, nullptr, &type,
                                   reinterpret_cast<LPBYTE>(buf), &sz);
        RegCloseKey(hKey);
        if (rc == ERROR_SUCCESS && type == REG_SZ) {
            return std::wstring(buf);
        }
    }
    return {};
}

bool has_menu_in_root(HKEY root) {
    HKEY hKey = nullptr;
    const std::wstring key_path = std::wstring(kClassesKey) + L"\\*\\shell\\" + kMenuKeyName;
    if (RegOpenKeyExW(root, key_path.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        wchar_t buf[128]{};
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

struct MenuItemSpec {
    const wchar_t* id;
    const wchar_t* label;
    std::wstring args_template; // e.g. L"--split \"%1\""
    bool separator_before = false;
};

Status write_subcommands_menu(
    HKEY root,
    const std::wstring& menu_progid,
    const std::wstring& exe_path,
    const std::vector<MenuItemSpec>& items) {

    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\" + menu_progid);

    for (const auto& item : items) {
        std::wstring item_key = std::wstring(kClassesKey) + L"\\" + menu_progid + L"\\shell\\" + item.id;
        std::wstring cmd_key = item_key + L"\\command";

        Status st = set_reg_sz(root, item_key, nullptr, item.label);
        if (!st) return st;
        st = set_reg_sz(root, item_key, L"MUIVerb", item.label);
        if (!st) return st;
        st = set_reg_sz(root, item_key, L"Icon", L"\"" + exe_path + L"\",0");
        if (!st) return st;
        if (item.separator_before) {
            st = set_reg_sz(root, item_key, L"CommandFlags", L"32"); // ECF_SEPARATORBEFORE
            if (!st) return st;
        }

        std::wstring cmd_line = L"\"" + exe_path + L"\"";
        if (!item.args_template.empty()) {
            cmd_line += L" " + item.args_template;
        }
        st = set_reg_sz(root, cmd_key, nullptr, cmd_line);
        if (!st) return st;
    }

    return Status::OK();
}

Status write_cascading_verb(
    HKEY root,
    const std::wstring& root_subkey,
    const std::wstring& exe_path,
    const wchar_t* display_name,
    const std::wstring& menu_progid,
    bool allow_multiselect = false) {

    const std::wstring icon_val = L"\"" + exe_path + L"\",0";

    Status st = set_reg_sz(root, root_subkey, nullptr, display_name);
    if (!st) return st;
    st = set_reg_sz(root, root_subkey, L"MUIVerb", display_name);
    if (!st) return st;
    st = set_reg_sz(root, root_subkey, L"Icon", icon_val);
    if (!st) return st;
    // Use Windows 7/10/11 recommended ExtendedSubCommandsKey (do NOT set empty SubCommands="")
    st = set_reg_sz(root, root_subkey, L"ExtendedSubCommandsKey", menu_progid);
    if (!st) return st;
    st = set_reg_empty_sz(root, root_subkey, L"NeverDefault");
    if (!st) return st;
    if (allow_multiselect) {
        st = set_reg_sz(root, root_subkey, L"MultiSelectModel", L"Player");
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
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SSStorage.Shard\\shell\\" + kMenuKeyName);
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SSStorage.Key\\shell\\" + kMenuKeyName);

    // Delete ExtendedSubCommandsKey submenu definitions (both HKLM and HKCU namespaces)
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.File");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.Bg");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.Shard");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.Key");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.Menu.KeyShard");

    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.UserMenu.File");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.UserMenu.Bg");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.UserMenu.Shard");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.UserMenu.Key");
    delete_reg_tree(root, std::wstring(kClassesKey) + L"\\SecureShardStorage.UserMenu.KeyShard");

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

void remove_prog_if_ours(HKEY root, const std::wstring& ext_key, const wchar_t* expected_prog) {
    HKEY h = nullptr;
    if (RegOpenKeyExW(root, ext_key.c_str(), 0, KEY_READ, &h) == ERROR_SUCCESS) {
        wchar_t buf[128]{};
        DWORD sz = sizeof(buf);
        DWORD type = 0;
        if (RegQueryValueExW(h, nullptr, nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
            type == REG_SZ && _wcsicmp(buf, expected_prog) == 0) {
            RegCloseKey(h);
            delete_reg_tree(root, ext_key);
            return;
        }
        RegCloseKey(h);
    }
}

Status write_context_menu_entries(HKEY root,
                                  const std::wstring& exe_path,
                                  gui::ActiveLang lang,
                                  const wchar_t* prog_prefix,
                                  bool register_extensions,
                                  bool register_app_branding) {
    const auto& ctx = gui::get_context_menu_strings(lang);
    const std::wstring icon_val = L"\"" + exe_path + L"\",0";
    const std::wstring menu_suffix = std::wstring(L"\\shell\\") + kMenuKeyName;
    const std::wstring pfx(prog_prefix);

    const std::wstring prog_file     = pfx + L"File";
    const std::wstring prog_bg       = pfx + L"Bg";
    const std::wstring prog_shard    = pfx + L"Shard";
    const std::wstring prog_key      = pfx + L"Key";
    const std::wstring prog_keyshard = pfx + L"KeyShard";

    // 1. All Files (*\shell\SecureShardStorage) & Folders (Directory\shell\SecureShardStorage)
    const std::vector<MenuItemSpec> common_items = {
        {L"01split",        ctx.menu_split,         L"--split \"%1\"",         false},
        {L"02restorefiles", ctx.menu_restore_files, L"--restore-files \"%1\"", false},
        {L"03restorekey",   ctx.menu_restore_key,   L"--restore-key \"%1\"",   false},
    };
    Status st = write_subcommands_menu(root, prog_file, exe_path, common_items);
    if (!st) return st;

    st = write_cascading_verb(
        root, std::wstring(kClassesKey) + L"\\*" + menu_suffix, exe_path, ctx.menu_brand, prog_file, true);
    if (!st) return st;

    st = write_cascading_verb(
        root, std::wstring(kClassesKey) + L"\\Directory" + menu_suffix, exe_path, ctx.menu_brand, prog_file, true);
    if (!st) return st;

    // 2. Folder background (Directory\Background\shell\SecureShardStorage)
    const std::vector<MenuItemSpec> bg_items = {
        {L"01splitbg",        ctx.menu_split,         L"--split \"%V\"",         false},
        {L"02restorefilesbg", ctx.menu_restore_files, L"--restore-files \"%V\"", false},
        {L"03restorekeybg",   ctx.menu_restore_key,   L"--restore-key \"%V\"",   false},
    };
    st = write_subcommands_menu(root, prog_bg, exe_path, bg_items);
    if (!st) return st;
    st = write_cascading_verb(
        root, std::wstring(kClassesKey) + L"\\Directory\\Background" + menu_suffix, exe_path, ctx.menu_brand, prog_bg, false);
    if (!st) return st;

    // 3. .sss private extension, ProgID & SystemFileAssociations (SSStorage.Shard)
    if (register_extensions) {
        st = set_reg_sz(root, std::wstring(kClassesKey) + L"\\.sss", nullptr, L"SSStorage.Shard");
        if (!st) return st;
        st = set_reg_empty_sz(root, std::wstring(kClassesKey) + L"\\.sss\\OpenWithProgids", L"SSStorage.Shard");
        if (!st) return st;
    }

    const std::wstring prog_shard_key = std::wstring(kClassesKey) + L"\\SSStorage.Shard";
    st = set_reg_sz(root, prog_shard_key, nullptr, ctx.shard_type);
    if (!st) return st;
    st = set_reg_sz(root, prog_shard_key + L"\\DefaultIcon", nullptr, icon_val);
    if (!st) return st;
    st = set_reg_sz(root, prog_shard_key + L"\\shell\\open", nullptr, ctx.shard_open);
    if (!st) return st;
    st = set_reg_sz(root, prog_shard_key + L"\\shell\\open", L"MUIVerb", ctx.shard_open);
    if (!st) return st;
    st = set_reg_sz(root, prog_shard_key + L"\\shell\\open", L"Icon", icon_val);
    if (!st) return st;
    st = set_reg_sz(root, prog_shard_key + L"\\shell\\open\\command", nullptr,
                    L"\"" + exe_path + L"\" --restore \"%1\"");
    if (!st) return st;

    const std::vector<MenuItemSpec> shard_items = {
        {L"01split",      ctx.menu_split,       L"",                     false},
        {L"02restore",    ctx.shard_restore,    L"--restore \"%1\"",     false},
        {L"03verify",     ctx.shard_verify,     L"--verify \"%1\"",      false},
        {L"04restoregui", ctx.shard_restore_gui, L"--restore-gui \"%1\"", false},
    };
    st = write_subcommands_menu(root, prog_shard, exe_path, shard_items);
    if (!st) return st;
    st = write_cascading_verb(root, prog_shard_key + menu_suffix, exe_path, ctx.menu_brand, prog_shard, false);
    if (!st) return st;
    st = write_cascading_verb(root, std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.sss" + menu_suffix,
                              exe_path, ctx.menu_brand, prog_shard, false);
    if (!st) return st;

    // 4. .ssskey private extension, ProgID & SystemFileAssociations (SSStorage.Key)
    if (register_extensions) {
        st = set_reg_sz(root, std::wstring(kClassesKey) + L"\\.ssskey", nullptr, L"SSStorage.Key");
        if (!st) return st;
        st = set_reg_empty_sz(root, std::wstring(kClassesKey) + L"\\.ssskey\\OpenWithProgids", L"SSStorage.Key");
        if (!st) return st;
    }

    const std::wstring prog_key_key = std::wstring(kClassesKey) + L"\\SSStorage.Key";
    st = set_reg_sz(root, prog_key_key, nullptr, ctx.key_type);
    if (!st) return st;
    st = set_reg_sz(root, prog_key_key + L"\\DefaultIcon", nullptr, icon_val);
    if (!st) return st;
    st = set_reg_sz(root, prog_key_key + L"\\shell\\open", nullptr, ctx.key_open);
    if (!st) return st;
    st = set_reg_sz(root, prog_key_key + L"\\shell\\open", L"MUIVerb", ctx.key_open);
    if (!st) return st;
    st = set_reg_sz(root, prog_key_key + L"\\shell\\open", L"Icon", icon_val);
    if (!st) return st;
    st = set_reg_sz(root, prog_key_key + L"\\shell\\open\\command", nullptr,
                    L"\"" + exe_path + L"\" --restore-with-key \"%1\"");
    if (!st) return st;

    const std::vector<MenuItemSpec> key_items = {
        {L"01split",   ctx.menu_split,            L"",                           false},
        {L"02usekey",  ctx.key_use,               L"--restore-with-key \"%1\"", false},
        {L"03restore", ctx.key_open_restore_tab,  L"--restore \"%1\"",           false},
    };
    st = write_subcommands_menu(root, prog_key, exe_path, key_items);
    if (!st) return st;
    st = write_cascading_verb(root, prog_key_key + menu_suffix, exe_path, ctx.menu_brand, prog_key, false);
    if (!st) return st;
    st = write_cascading_verb(root, std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.ssskey" + menu_suffix,
                              exe_path, ctx.menu_brand, prog_key, false);
    if (!st) return st;

    // 5. .ssskey.* sharded key files (SystemFileAssociations\.ssskey.*\shell\SecureShardStorage)
    const std::vector<MenuItemSpec> keyshard_items = {
        {L"01split",      ctx.menu_split,            L"",                     false},
        {L"02keyrestore", ctx.keyshard_restore_key,  L"--key-restore \"%1\"", false},
        {L"03verifykey",  ctx.keyshard_verify,       L"--verify-key \"%1\"",  false},
        {L"04restore",    ctx.keyshard_restore_files, L"--restore \"%1\"",    false},
    };
    st = write_subcommands_menu(root, prog_keyshard, exe_path, keyshard_items);
    if (!st) return st;
    st = write_cascading_verb(root, std::wstring(kClassesKey) + L"\\SystemFileAssociations\\.ssskey.*" + menu_suffix,
                              exe_path, ctx.menu_brand, prog_keyshard, false);
    if (!st) return st;

    // 6. Application branding (Windows 10/11 Open With / SupportedTypes)
    if (register_app_branding) {
        const std::wstring app_key = std::wstring(kClassesKey) + L"\\Applications\\SSStorage.exe";
        set_reg_sz(root, app_key, L"FriendlyAppName", L"SSStorage");
        set_reg_sz(root, app_key + L"\\DefaultIcon", nullptr, icon_val);
        set_reg_sz(root, app_key + L"\\shell\\open\\command", nullptr, L"\"" + exe_path + L"\" \"%1\"");
        set_reg_empty_sz(root, app_key + L"\\SupportedTypes", L".sss");
        set_reg_empty_sz(root, app_key + L"\\SupportedTypes", L".ssskey");
        set_reg_empty_sz(root, app_key + L"\\SupportedTypes", L".ssskey.*");
    }

    return Status::OK();
}

void cleanup_hkcu_internal(bool keep_language_pref) {
    delete_all_menu_keys(HKEY_CURRENT_USER);
    remove_prog_if_ours(HKEY_CURRENT_USER, std::wstring(kClassesKey) + L"\\.sss", L"SSStorage.Shard");
    remove_prog_if_ours(HKEY_CURRENT_USER, std::wstring(kClassesKey) + L"\\.ssskey", L"SSStorage.Key");
    delete_reg_tree(HKEY_CURRENT_USER, std::wstring(kClassesKey) + L"\\SSStorage.Shard");
    delete_reg_tree(HKEY_CURRENT_USER, std::wstring(kClassesKey) + L"\\SSStorage.Key");
    delete_reg_tree(HKEY_CURRENT_USER, std::wstring(kClassesKey) + L"\\Applications\\SSStorage.exe");
    delete_reg_value(HKEY_CURRENT_USER, kPrefsKey, kPrefShellLangVal);
    delete_reg_value(HKEY_CURRENT_USER, kPrefsKey, kPrefShellExeVal);
    delete_reg_value(HKEY_CURRENT_USER, kPrefsKey, kPrefShellSchemaVal);
    if (!keep_language_pref) {
        delete_reg_value(HKEY_CURRENT_USER, kPrefsKey, kPrefLangVal);
    }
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

bool is_same_user_as_shell_user() {
    auto get_token_sid = [](HANDLE proc, std::vector<BYTE>& out) -> bool {
        HANDLE tok = nullptr;
        if (!OpenProcessToken(proc, TOKEN_QUERY, &tok)) return false;
        DWORD sz = 0;
        GetTokenInformation(tok, TokenUser, nullptr, 0, &sz);
        bool ok = false;
        if (sz > 0) {
            out.resize(sz);
            DWORD ret = 0;
            ok = (GetTokenInformation(tok, TokenUser, out.data(), sz, &ret) != FALSE);
        }
        CloseHandle(tok);
        return ok;
    };

    std::vector<BYTE> cur_buf, sh_buf;
    if (!get_token_sid(GetCurrentProcess(), cur_buf)) return true;
    HWND hShell = GetShellWindow();
    if (!hShell) return true;
    DWORD pid = 0;
    GetWindowThreadProcessId(hShell, &pid);
    if (!pid) return true;
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return true;
    bool got_sh = get_token_sid(hProc, sh_buf);
    CloseHandle(hProc);
    if (!got_sh) return true;
    auto* u1 = reinterpret_cast<TOKEN_USER*>(cur_buf.data());
    auto* u2 = reinterpret_cast<TOKEN_USER*>(sh_buf.data());
    return EqualSid(u1->User.Sid, u2->User.Sid) != FALSE;
}

bool is_context_menu_installed_hklm() {
    return has_menu_in_root(HKEY_LOCAL_MACHINE);
}

bool is_context_menu_installed_hkcu() {
    return has_menu_in_root(HKEY_CURRENT_USER);
}

bool is_context_menu_installed() {
    return is_context_menu_installed_hklm() || is_context_menu_installed_hkcu();
}

std::wstring get_installed_context_menu_lang() {
    if (is_context_menu_installed_hkcu()) {
        return read_reg_sz(HKEY_CURRENT_USER, kPrefsKey, kPrefShellLangVal);
    }
    return {};
}

Status install_context_menu_hklm(const std::wstring& exe_path, gui::ActiveLang lang) {
    if (exe_path.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "Empty executable path");
    }
    if (!is_process_elevated()) {
        return Status::Error(StatusCode::IoError, "Administrator privileges (HKLM) are required");
    }

    // Remove any legacy menu keys before installing clean entries
    delete_all_menu_keys(HKEY_LOCAL_MACHINE);

    Status st = write_context_menu_entries(
        HKEY_LOCAL_MACHINE, exe_path, lang, L"SecureShardStorage.Menu.", true, true);
    if (!st) return st;

    notify_shell_assoc_changed();
    return Status::OK();
}

Status uninstall_context_menu_hklm() {
    if (!is_process_elevated()) {
        return Status::Error(StatusCode::IoError, "Administrator privileges (HKLM) are required");
    }

    delete_all_menu_keys(HKEY_LOCAL_MACHINE);
    remove_prog_if_ours(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\.sss", L"SSStorage.Shard");
    remove_prog_if_ours(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\.ssskey", L"SSStorage.Key");
    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\SSStorage.Shard");
    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\SSStorage.Key");
    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\Applications\\SSStorage.exe");

    // Also remove current user's HKCU overlay if present
    cleanup_hkcu_internal(true);

    notify_shell_assoc_changed();
    return Status::OK();
}

Status install_context_menu_hkcu(const std::wstring& exe_path,
                                 gui::ActiveLang lang,
                                 bool full_user_install) {
    if (exe_path.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "Empty executable path");
    }

    // Clean existing HKCU menu keys first so stale subkeys never linger
    delete_all_menu_keys(HKEY_CURRENT_USER);

    // When HKLM is NOT installed (full_user_install=true), register .sss/.ssskey in HKCU too;
    // when HKLM IS installed (overlay mode), leave extension keys alone and only override menu & ProgID labels.
    const bool register_ext = full_user_install;
    const bool register_app = full_user_install;

    Status st = write_context_menu_entries(
        HKEY_CURRENT_USER, exe_path, lang, L"SecureShardStorage.UserMenu.", register_ext, register_app);
    if (!st) return st;

    set_reg_sz(HKEY_CURRENT_USER, kPrefsKey, kPrefShellLangVal, gui::lang_to_code(lang));
    set_reg_sz(HKEY_CURRENT_USER, kPrefsKey, kPrefShellExeVal, exe_path);
    set_reg_sz(HKEY_CURRENT_USER, kPrefsKey, kPrefShellSchemaVal, kShellSchemaVer);

    notify_shell_assoc_changed();
    return Status::OK();
}

Status uninstall_context_menu_hkcu() {
    cleanup_hkcu_internal(true);
    notify_shell_assoc_changed();
    return Status::OK();
}

Status sync_user_context_menu_if_installed(const std::wstring& exe_path,
                                           gui::ActiveLang lang,
                                           bool force) {
    if (exe_path.empty() || !is_context_menu_installed()) {
        return Status::OK();
    }

    const bool hklm_installed = is_context_menu_installed_hklm();
    const bool full_user_install = !hklm_installed;
    const std::wstring wanted_lang = gui::lang_to_code(lang);

    if (!force && is_context_menu_installed_hkcu()) {
        std::wstring cur_lang   = read_reg_sz(HKEY_CURRENT_USER, kPrefsKey, kPrefShellLangVal);
        std::wstring cur_exe    = read_reg_sz(HKEY_CURRENT_USER, kPrefsKey, kPrefShellExeVal);
        std::wstring cur_schema = read_reg_sz(HKEY_CURRENT_USER, kPrefsKey, kPrefShellSchemaVal);
        if (_wcsicmp(cur_lang.c_str(), wanted_lang.c_str()) == 0 &&
            _wcsicmp(cur_exe.c_str(), exe_path.c_str()) == 0 &&
            cur_schema == kShellSchemaVer) {
            return Status::OK();
        }
    }

    return install_context_menu_hkcu(exe_path, lang, full_user_install);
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
    if (exit_code != 0) return false;

    // Sync or clean the interactive user's HKCU hive from this non-elevated process
    if (is_same_user_as_shell_user()) {
        if (install) {
            gui::ActiveLang lang = gui::resolve_lang(gui::load_lang_mode());
            sync_user_context_menu_if_installed(exe, lang, true);
        } else {
            uninstall_context_menu_hkcu();
        }
    }
    return true;
}

} // namespace sss
