#pragma once

#include "../core/types.hpp"

#include <string>

namespace sss {

bool is_process_elevated();

// Check whether HKLM right-click context menu is currently installed
bool is_context_menu_installed();

// Direct HKLM install/uninstall (requires administrator privileges)
Status install_context_menu_hklm(const std::wstring& exe_path);
Status uninstall_context_menu_hklm();

// Launch self with UAC elevation (runas) to install/uninstall HKLM context menu
// Returns true if the elevated process exited with code 0.
bool request_elevated_shell_change(bool install);

// Query the full path of the running executable
std::wstring get_module_exe_path();

} // namespace sss
