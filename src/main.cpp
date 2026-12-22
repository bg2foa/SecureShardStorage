#include "cli/cli.hpp"
#include "gui/app.hpp"
#ifndef SSS_PORTABLE
#include "shell/context_menu.hpp"
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

void attach_parent_console_if_needed() {
    // If stdout/stderr are not redirected to a pipe/file, attach parent console for interactive CLI output
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (hOut == nullptr || hOut == INVALID_HANDLE_VALUE) {
        if (AttachConsole(ATTACH_PARENT_PROCESS)) {
            FILE* fp = nullptr;
            freopen_s(&fp, "CONOUT$", "w", stdout);
            freopen_s(&fp, "CONOUT$", "w", stderr);
            freopen_s(&fp, "CONIN$", "r", stdin);
        }
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    // Enable Per-Monitor V2 DPI awareness explicitly before querying screen DPI
    if (HMODULE hUser32 = GetModuleHandleW(L"user32.dll")) {
        using FnSetDpiCtx = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto pSetCtx = reinterpret_cast<FnSetDpiCtx>(
            reinterpret_cast<void*>(GetProcAddress(hUser32, "SetProcessDpiAwarenessContext")));
        if (pSetCtx) {
            pSetCtx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        }
    }

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 1;

    int exit_code = 0;

#ifndef SSS_PORTABLE
    // 1. Silent elevated HKLM shell registration/unregistration helper
    if (argc >= 3 && std::wstring(argv[1]) == L"--shell-elevated") {
        std::wstring action = argv[2];
        sss::Status st;
        if (action == L"install") {
            sss::gui::ActiveLang lang = sss::gui::resolve_lang(sss::gui::load_lang_mode());
            for (int i = 3; i + 1 < argc; ++i) {
                if (std::wstring(argv[i]) == L"--lang") {
                    sss::gui::parse_lang_code(argv[i + 1], lang);
                }
            }
            st = sss::install_context_menu_hklm(sss::get_module_exe_path(), lang);
        } else {
            st = sss::uninstall_context_menu_hklm();
        }
        exit_code = st.ok() ? 0 : 1;
        LocalFree(argv);
        return exit_code;
    }

    // 2. Silent/full uninstall support
    if (argc >= 2 && std::wstring(argv[1]) == L"--uninstall") {
        sss::uninstall_context_menu_hklm();
        LocalFree(argv);
        return 0;
    }
#endif

    // 3. GUI launch modes (default & right-click context menu hooks)
    if (argc <= 1) {
        sss::gui::LaunchArgs args;
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    std::wstring cmd = argv[1];
    if (cmd == L"--split" && argc >= 3) {
        sss::gui::LaunchArgs args;
        args.tab = sss::gui::InitialTab::Split;
        for (int i = 2; i < argc; ++i) args.split_inputs.push_back(argv[i]);
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    if (cmd == L"--quick-split" && argc >= 3) {
        sss::gui::LaunchArgs args;
        args.tab = sss::gui::InitialTab::Split;
        args.quick_split = true;
        for (int i = 2; i < argc; ++i) args.split_inputs.push_back(argv[i]);
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    if ((cmd == L"--restore" || cmd == L"--restore-gui" || cmd == L"--verify") && argc >= 3) {
        sss::gui::LaunchArgs args;
        args.tab = sss::gui::InitialTab::Restore;
        args.auto_verify = (cmd == L"--verify");
        args.restore_focus_outdir = (cmd == L"--restore-gui");
        std::filesystem::path p(argv[2]);
        std::error_code ec;
        args.restore_seed = p.wstring();
        args.restore_output_dir = std::filesystem::is_directory(p, ec)
            ? p.wstring()
            : (p.parent_path().empty() ? std::filesystem::current_path(ec).wstring() : p.parent_path().wstring());
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    if (cmd == L"--restore-with-key" && argc >= 3) {
        sss::gui::LaunchArgs args;
        args.tab = sss::gui::InitialTab::Restore;
        std::filesystem::path kp(argv[2]);
        std::error_code ec;
        std::filesystem::path dir = kp.parent_path().empty() ? std::filesystem::current_path(ec) : kp.parent_path();
        args.restore_seed = dir.wstring();
        args.restore_key_file = kp.wstring();
        args.restore_output_dir = dir.wstring();
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    if ((cmd == L"--key-restore" || cmd == L"--verify-key") && argc >= 3) {
        sss::gui::LaunchArgs args;
        args.tab = sss::gui::InitialTab::KeyRestore;
        args.auto_verify_key = (cmd == L"--verify-key");
        args.key_restore_seed = argv[2];
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    // 4. CLI commands (preserves full CLI modularity!)
    attach_parent_console_if_needed();
    int cli_rc = sss::try_run_cli(argc, argv);
    if (cli_rc >= 0) {
        LocalFree(argv);
        return cli_rc;
    }

    // Unknown argument with no recognized CLI command -> open GUI
    sss::gui::LaunchArgs args;
    exit_code = sss::gui::run_gui_window(hInstance, args);
    LocalFree(argv);
    return exit_code;
}
