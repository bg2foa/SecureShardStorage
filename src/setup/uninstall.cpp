#include "../gui/i18n.hpp"
#include "setup_i18n.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>

#include <filesystem>
#include <string>

namespace fs = std::filesystem;

namespace {

std::wstring get_install_dir() {
    wchar_t buf[MAX_PATH * 2]{};
    DWORD len = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    if (len == 0 || len >= std::size(buf)) return {};
    return fs::path(std::wstring(buf, len)).parent_path().wstring();
}

std::wstring get_known_folder(REFKNOWNFOLDERID id) {
    PWSTR p = nullptr;
    std::wstring out;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) {
        out = p;
        CoTaskMemFree(p);
    }
    return out;
}

void remove_shortcut(const std::wstring& lnk_path) {
    DeleteFileW(lnk_path.c_str());
}

void remove_all_shortcuts_in_dir(const std::wstring& dir) {
    if (dir.empty()) return;
    std::error_code ec;
    if (!fs::exists(dir, ec) || !fs::is_directory(dir, ec)) return;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        std::wstring ext = entry.path().extension().wstring();
        if (_wcsicmp(ext.c_str(), L".lnk") == 0) {
            DeleteFileW(entry.path().c_str());
        }
    }
}

void remove_dir_if_empty(const std::wstring& dir) {
    RemoveDirectoryW(dir.c_str());
}

void remove_hkcu_prog_if_ours(const wchar_t* ext_key, const wchar_t* expected_prog) {
    HKEY h = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, ext_key, 0, KEY_READ, &h) == ERROR_SUCCESS) {
        wchar_t buf[128]{};
        DWORD sz = sizeof(buf);
        DWORD type = 0;
        if (RegQueryValueExW(h, nullptr, nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
            type == REG_SZ && _wcsicmp(buf, expected_prog) == 0) {
            RegCloseKey(h);
            RegDeleteTreeW(HKEY_CURRENT_USER, ext_key);
            return;
        }
        RegCloseKey(h);
    }
}

void cleanup_hkcu_context_menu_direct() {
    const wchar_t* keys[] = {
        L"Software\\Classes\\*\\shell\\SecureShardStorage",
        L"Software\\Classes\\Directory\\shell\\SecureShardStorage",
        L"Software\\Classes\\Directory\\Background\\shell\\SecureShardStorage",
        L"Software\\Classes\\SystemFileAssociations\\.sss\\shell\\SecureShardStorage",
        L"Software\\Classes\\SystemFileAssociations\\.ssskey\\shell\\SecureShardStorage",
        L"Software\\Classes\\SystemFileAssociations\\.ssskey.*\\shell\\SecureShardStorage",
        L"Software\\Classes\\SSStorage.Shard\\shell\\SecureShardStorage",
        L"Software\\Classes\\SSStorage.Key\\shell\\SecureShardStorage",
        L"Software\\Classes\\SecureShardStorage.Menu.File",
        L"Software\\Classes\\SecureShardStorage.Menu.Bg",
        L"Software\\Classes\\SecureShardStorage.Menu.Shard",
        L"Software\\Classes\\SecureShardStorage.Menu.Key",
        L"Software\\Classes\\SecureShardStorage.Menu.KeyShard",
        L"Software\\Classes\\SecureShardStorage.UserMenu.File",
        L"Software\\Classes\\SecureShardStorage.UserMenu.Bg",
        L"Software\\Classes\\SecureShardStorage.UserMenu.Shard",
        L"Software\\Classes\\SecureShardStorage.UserMenu.Key",
        L"Software\\Classes\\SecureShardStorage.UserMenu.KeyShard",
        L"Software\\Classes\\SSStorage.Shard",
        L"Software\\Classes\\SSStorage.Key",
        L"Software\\Classes\\Applications\\SSStorage.exe",
    };
    for (const wchar_t* k : keys) {
        RegDeleteTreeW(HKEY_CURRENT_USER, k);
    }
    remove_hkcu_prog_if_ours(L"Software\\Classes\\.sss", L"SSStorage.Shard");
    remove_hkcu_prog_if_ours(L"Software\\Classes\\.ssskey", L"SSStorage.Key");
    HKEY hPref = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\SecureShardStorage", 0, KEY_SET_VALUE, &hPref) == ERROR_SUCCESS) {
        RegDeleteValueW(hPref, L"ShellLang");
        RegDeleteValueW(hPref, L"ShellExe");
        RegCloseKey(hPref);
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSH, nullptr, nullptr);
}

void run_ssstorage_uninstall_shell(const std::wstring& install_dir) {
    std::wstring exe = (fs::path(install_dir) / L"SSStorage.exe").wstring();
    if (!fs::exists(exe)) return;
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    sei.lpFile = exe.c_str();
    sei.lpParameters = L"--shell-elevated uninstall";
    sei.nShow = SW_HIDE;
    if (ShellExecuteExW(&sei) && sei.hProcess) {
        WaitForSingleObject(sei.hProcess, 15000);
        CloseHandle(sei.hProcess);
    }
}

void spawn_delayed_self_delete(const std::wstring& install_dir) {
    // Wait 1 second for Uninstall.exe process to exit, then remove remaining files & folder
    std::wstring cmd = L"cmd.exe /c ping 127.0.0.1 -n 2 >nul & rd /s /q \"" + install_dir + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    std::wstring mutable_cmd = cmd;
    if (CreateProcessW(nullptr, mutable_cmd.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool silent = false;
    if (argv) {
        for (int i = 1; i < argc; ++i) {
            std::wstring a = argv[i];
            if (_wcsicmp(a.c_str(), L"/S") == 0 || _wcsicmp(a.c_str(), L"-S") == 0 ||
                _wcsicmp(a.c_str(), L"--silent") == 0) {
                silent = true;
            }
        }
        LocalFree(argv);
    }

    const sss::gui::ActiveLang sys_lang = sss::gui::resolve_lang(sss::gui::LangMode::System);
    const auto& s10n = sss::setup::get_setup_strings(sys_lang);

    if (!silent) {
        int rc = MessageBoxW(
            nullptr,
            s10n.uninstall_confirm_body,
            s10n.uninstall_title,
            MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
        if (rc != IDYES) return 0;
    }

    std::wstring install_dir = get_install_dir();
    if (install_dir.empty()) return 1;

    // 1. Uninstall global HKLM and per-user HKCU right-click context menus
    run_ssstorage_uninstall_shell(install_dir);
    cleanup_hkcu_context_menu_direct();

    // 2. Remove Start Menu & Desktop shortcuts
    std::wstring prog_menu = get_known_folder(FOLDERID_CommonPrograms);
    if (!prog_menu.empty()) {
        std::wstring sm_dir = prog_menu + L"\\SecureShardStorage";
        remove_shortcut(sm_dir + L"\\SSStorage.lnk");
        remove_shortcut(sm_dir + L"\\卸载 SSStorage.lnk");
        remove_all_shortcuts_in_dir(sm_dir);
        remove_dir_if_empty(sm_dir);
    }
    std::wstring pub_desktop = get_known_folder(FOLDERID_PublicDesktop);
    if (!pub_desktop.empty()) {
        remove_shortcut(pub_desktop + L"\\SSStorage.lnk");
    }

    // 3. Remove Add/Remove Programs registry entry
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SecureShardStorage");

    // 4. Delete SSStorage.exe immediately and schedule Uninstall.exe + folder cleanup
    DeleteFileW((fs::path(install_dir) / L"SSStorage.exe").c_str());
    spawn_delayed_self_delete(install_dir);

    if (!silent) {
        MessageBoxW(nullptr, s10n.uninstall_done_body,
                    s10n.uninstall_done_title, MB_OK | MB_ICONINFORMATION);
    }
    return 0;
}
