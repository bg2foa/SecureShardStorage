#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>
#include <vector>

namespace sss::gui {

enum class InitialTab {
    Split = 0,
    Restore = 1,
    KeyRestore = 2,
};

struct LaunchArgs {
    InitialTab tab = InitialTab::Split;
    std::vector<std::wstring> split_inputs;
    std::wstring restore_seed;
    std::wstring restore_output_dir;
    std::wstring restore_key_file;
    std::wstring key_restore_seed;
};

int run_gui_window(HINSTANCE hinst, const LaunchArgs& args);

} // namespace sss::gui
