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
};

Status write_cascading_verb(
    const std::wstring& root_subkey,
    const std::wstring& exe_path,
    const std::vector<MenuItemSpec>& items) {

    const std::wstring icon_val = L"\"" + exe_path + L"\",0";

    Status st = set_reg_sz(HKEY_LOCAL_MACHINE, root_subkey, nullptr, L"SSStorage");
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, root_subkey, L"MUIVerb", L"SSStorage");
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, root_subkey, L"Icon", icon_val);
    if (!st) return st;
    st = set_reg_empty_sz(HKEY_LOCAL_MACHINE, root_subkey, L"SubCommands");
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, root_subkey, L"Position", L"Top");
    if (!st) return st;

    for (const auto& item : items) {
        std::wstring item_key = root_subkey + L"\\shell\\" + item.id;
        std::wstring cmd_key = item_key + L"\\command";

        st = set_reg_sz(HKEY_LOCAL_MACHINE, item_key, nullptr, item.label);
        if (!st) return st;
        st = set_reg_sz(HKEY_LOCAL_MACHINE, item_key, L"Icon", icon_val);
        if (!st) return st;

        std::wstring cmd_line = L"\"" + exe_path + L"\" " + item.args_template;
        st = set_reg_sz(HKEY_LOCAL_MACHINE, cmd_key, nullptr, cmd_line);
        if (!st) return st;
    }

    return Status::OK();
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
    const std::wstring key_path = std::wstring(kClassesKey) + L"\\*\\shell\\SSStorage";
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, key_path.c_str(), 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        RegCloseKey(hKey);
        return true;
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

    const std::wstring icon_val = L"\"" + exe_path + L"\",0";

    // 1. Files (*\shell\SSStorage) & Folders (Directory\shell\SSStorage)
    const std::vector<MenuItemSpec> file_folder_items = {
        {L"01splitgui",   L"打包并分片 (GUI)...",           L"--split \"%1\""},
        {L"02splitquick", L"快速分片打包 (默认 3/5)...",    L"split --quick \"%1\""},
        {L"03restore",    L"重建分片 (自动检索本目录)...",  L"--restore \"%1\""},
        {L"04keyrestore", L"重建密钥...",                   L"--key-restore \"%1\""},
    };

    Status st = write_cascading_verb(
        std::wstring(kClassesKey) + L"\\*\\shell\\SSStorage", exe_path, file_folder_items);
    if (!st) return st;

    st = write_cascading_verb(
        std::wstring(kClassesKey) + L"\\Directory\\shell\\SSStorage", exe_path, file_folder_items);
    if (!st) return st;

    // 2. Folder background (Directory\Background\shell\SSStorage)
    const std::vector<MenuItemSpec> bg_items = {
        {L"01restorebg",    L"重建当前目录分片...", L"--restore \"%V\""},
        {L"02keyrestorebg", L"重建当前目录密钥...", L"--key-restore \"%V\""},
        {L"03opengui",      L"打开 SSStorage",       L""},
    };
    st = write_cascading_verb(
        std::wstring(kClassesKey) + L"\\Directory\\Background\\shell\\SSStorage", exe_path, bg_items);
    if (!st) return st;

    // 3. .sss private extension & ProgID (SSStorage.Shard)
    st = set_reg_sz(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\.sss", nullptr, L"SSStorage.Shard");
    if (!st) return st;

    const std::wstring prog_shard = std::wstring(kClassesKey) + L"\\SSStorage.Shard";
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_shard, nullptr, L"SSStorage 分片文件");
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_shard + L"\\DefaultIcon", nullptr, icon_val);
    if (!st) return st;

    const std::vector<MenuItemSpec> shard_items = {
        {L"01restore",    L"重建分片 (自动检索本目录)...",    L"--restore \"%1\""},
        {L"02restoregui", L"重建分片到指定目录 (GUI)...",     L"--restore-gui \"%1\""},
        {L"03verify",     L"校验本目录分片完整性",           L"verify \"%1\""},
        {L"04split",      L"打包并分片其他文件 (GUI)...",     L"--split \"%1\""},
    };
    st = write_cascading_verb(prog_shard + L"\\shell\\SSStorage", exe_path, shard_items);
    if (!st) return st;

    // 4. .ssskey private extension & ProgID (SSStorage.Key)
    st = set_reg_sz(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\.ssskey", nullptr, L"SSStorage.Key");
    if (!st) return st;

    const std::wstring prog_key = std::wstring(kClassesKey) + L"\\SSStorage.Key";
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_key, nullptr, L"SSStorage 密钥文件");
    if (!st) return st;
    st = set_reg_sz(HKEY_LOCAL_MACHINE, prog_key + L"\\DefaultIcon", nullptr, icon_val);
    if (!st) return st;

    const std::vector<MenuItemSpec> key_items = {
        {L"01usekey",  L"使用此密钥重建分片...", L"--restore-with-key \"%1\""},
        {L"02opengui", L"打开 SSStorage",         L""},
    };
    st = write_cascading_verb(prog_key + L"\\shell\\SSStorage", exe_path, key_items);
    if (!st) return st;

    // 5. Application branding (Windows 10/11 "显示更多选项" / Open With)
    const std::wstring app_key = std::wstring(kClassesKey) + L"\\Applications\\SSStorage.exe";
    set_reg_sz(HKEY_LOCAL_MACHINE, app_key, L"FriendlyAppName", L"SSStorage");
    set_reg_sz(HKEY_LOCAL_MACHINE, app_key + L"\\DefaultIcon", nullptr, icon_val);
    set_reg_sz(HKEY_LOCAL_MACHINE, app_key + L"\\shell\\open\\command", nullptr, L"\"" + exe_path + L"\" \"%1\"");

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
    return Status::OK();
}

Status uninstall_context_menu_hklm() {
    if (!is_process_elevated()) {
        return Status::Error(StatusCode::IoError, "Administrator privileges (HKLM) are required");
    }

    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\*\\shell\\SSStorage");
    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\Directory\\shell\\SSStorage");
    delete_reg_tree(HKEY_LOCAL_MACHINE, std::wstring(kClassesKey) + L"\\Directory\\Background\\shell\\SSStorage");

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

    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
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
