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

std::wstring normalize_shell_path_arg(const std::wstring& raw) {
    std::wstring s = raw;
    while (s.size() >= 2 && s.front() == L'"' && s.back() == L'"') {
        s = s.substr(1, s.size() - 2);
    }
    // Folder background "%V" or drive roots like D:\ inside quotes "...\" can leave a trailing literal quote
    while (!s.empty() && s.back() == L'"') {
        s.pop_back();
    }
    if (s.empty()) return s;
    std::filesystem::path p(s);
    std::wstring norm = p.lexically_normal().wstring();
    if (!norm.empty()) s = std::move(norm);
    while (s.size() > 3 && (s.back() == L'\\' || s.back() == L'/')) {
        s.pop_back();
    }
    return s;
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
        for (int i = 2; i < argc; ++i) {
            std::wstring p = normalize_shell_path_arg(argv[i]);
            if (!p.empty()) args.split_inputs.push_back(std::move(p));
        }
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    if (cmd == L"--quick-split" && argc >= 3) {
        sss::gui::LaunchArgs args;
        args.tab = sss::gui::InitialTab::Split;
        args.quick_split = true;
        for (int i = 2; i < argc; ++i) {
            std::wstring p = normalize_shell_path_arg(argv[i]);
            if (!p.empty()) args.split_inputs.push_back(std::move(p));
        }
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    if ((cmd == L"--restore-files" || cmd == L"--restore" || cmd == L"--restore-gui" || cmd == L"--verify") && argc >= 3) {
        sss::gui::LaunchArgs args;
        args.tab = sss::gui::InitialTab::Restore;
        args.auto_verify = (cmd == L"--verify");
        args.restore_focus_outdir = (cmd == L"--restore-gui");
        std::wstring raw = normalize_shell_path_arg(argv[2]);
        std::filesystem::path p(raw);
        std::error_code ec;
        args.restore_seed = raw;
        if (std::filesystem::is_directory(p, ec)) {
            args.restore_output_dir = raw;
        } else if (!p.parent_path().empty()) {
            args.restore_output_dir = p.parent_path().lexically_normal().wstring();
        } else {
            args.restore_output_dir = std::filesystem::current_path(ec).wstring();
        }
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    if (cmd == L"--restore-with-key" && argc >= 3) {
        sss::gui::LaunchArgs args;
        args.tab = sss::gui::InitialTab::Restore;
        std::wstring raw = normalize_shell_path_arg(argv[2]);
        std::filesystem::path kp(raw);
        std::error_code ec;
        std::filesystem::path dir = kp.parent_path().empty() ? std::filesystem::current_path(ec) : kp.parent_path();
        args.restore_seed = dir.lexically_normal().wstring();
        args.restore_key_file = raw;
        args.restore_output_dir = dir.lexically_normal().wstring();
        exit_code = sss::gui::run_gui_window(hInstance, args);
        LocalFree(argv);
        return exit_code;
    }

    if ((cmd == L"--restore-key" || cmd == L"--key-restore" || cmd == L"--verify-key") && argc >= 3) {
        sss::gui::LaunchArgs args;
        args.tab = sss::gui::InitialTab::KeyRestore;
        args.auto_verify_key = (cmd == L"--verify-key");
        args.key_restore_seed = normalize_shell_path_arg(argv[2]);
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
