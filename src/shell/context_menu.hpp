#pragma once

#include "../core/types.hpp"
#include "../gui/i18n.hpp"

#include <string>

namespace sss {

bool is_process_elevated();
bool is_same_user_as_shell_user();

// Check whether HKLM / HKCU right-click context menus are currently installed
bool is_context_menu_installed_hklm();
bool is_context_menu_installed_hkcu();
bool is_context_menu_installed();

// Query currently synced context menu language code (e.g. L"en-US"), or empty if unknown
std::wstring get_installed_context_menu_lang();

// Direct HKLM install/uninstall (requires administrator privileges)
Status install_context_menu_hklm(const std::wstring& exe_path,
                                 gui::ActiveLang lang = gui::ActiveLang::ZhCN);
Status uninstall_context_menu_hklm();

// Silent HKCU per-user install/sync/uninstall (no administrator privileges required)
// When full_user_install is false (overlay mode while HKLM is installed),
// .sss/.ssskey extension keys in HKCU are left untouched.
Status install_context_menu_hkcu(const std::wstring& exe_path,
                                 gui::ActiveLang lang,
                                 bool full_user_install = false);
Status uninstall_context_menu_hkcu();

// Sync HKCU right-click context menu language if context menu is registered (no UAC).
// When force is false, skips registry writes if HKCU already matches lang and exe_path.
Status sync_user_context_menu_if_installed(const std::wstring& exe_path,
                                           gui::ActiveLang lang,
                                           bool force = false);

// Launch self with UAC elevation (runas) to install/uninstall HKLM context menu,
// and also sync/clean the current user's HKCU overlay.
// Returns true if the elevated process exited with code 0.
bool request_elevated_shell_change(bool install);

// Query the full path of the running executable
std::wstring get_module_exe_path();

} // namespace sss
