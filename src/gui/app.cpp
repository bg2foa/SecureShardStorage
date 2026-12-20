#include "app.hpp"
#include "dialogs.hpp"
#include "theme.hpp"

#include "../core/compress.hpp"
#include "../core/format.hpp"
#include "../core/pipeline.hpp"
#ifndef SSS_PORTABLE
#include "../shell/context_menu.hpp"
#endif

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <uxtheme.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <set>
#include <thread>

namespace fs = std::filesystem;

namespace sss::gui {

namespace {

constexpr UINT WM_APP_PROGRESS            = WM_APP + 10;
constexpr UINT WM_APP_DONE                = WM_APP + 11;
constexpr UINT WM_APP_CONFIRM_LARGE_SHARD = WM_APP + 12;

struct LargeShardConfirmReq {
    uint64_t single_shard_bytes = 0;
    uint8_t k = 0;
    uint8_t n = 0;
    std::wstring output_dir;
    bool proceed = false;
};

enum ControlId : int {
    // Header & Tabs
    IDC_BTN_ABOUT      = 1002,
#ifndef SSS_PORTABLE
    IDC_BTN_SHELL_MENU = 1001,
#endif
    IDC_TAB_SPLIT      = 1010,
    IDC_TAB_RESTORE    = 1011,
    IDC_TAB_KEYRESTORE = 1012,

    // Tab 1: Split
    IDC_SPLIT_LIST          = 2001,
    IDC_SPLIT_ADD_FILES     = 2002,
    IDC_SPLIT_ADD_FOLDER    = 2003,
    IDC_SPLIT_REMOVE        = 2004,
    IDC_SPLIT_CLEAR         = 2005,
    IDC_SPLIT_OUTDIR        = 2006,
    IDC_SPLIT_OUTDIR_BROWSE = 2007,
    IDC_SPLIT_PRESET        = 2008,
    IDC_SPLIT_EDIT_K        = 2009,
    IDC_SPLIT_EDIT_N        = 2010,
    IDC_SPLIT_COMPRESS      = 2011,
    IDC_SPLIT_ENCMODE       = 2012,
    IDC_SPLIT_PASS1         = 2013,
    IDC_SPLIT_PASS2         = 2014,
    IDC_SPLIT_KDF_PRESET    = 2015,
    IDC_SPLIT_KEYFILE_PATH  = 2016,
    IDC_SPLIT_KEYFILE_BR    = 2017,
    IDC_SPLIT_KEYSHARDS_DIR = 2018,
    IDC_SPLIT_KEYSHARDS_BR  = 2019,
    IDC_SPLIT_EDIT_KK       = 2020,
    IDC_SPLIT_EDIT_NK       = 2021,
    IDC_SPLIT_CHK_ALSO_KEY  = 2022,
    IDC_SPLIT_RUN           = 2023,

    // Tab 2: Restore Data
    IDC_RST_SEED_PATH       = 3001,
    IDC_RST_SCAN_DIR        = 3002,
    IDC_RST_ADD_SHARDS      = 3003,
    IDC_RST_CLEAR           = 3004,
    IDC_RST_GROUP_LIST      = 3005,
    IDC_RST_INFO_TEXT       = 3006,
    IDC_RST_PASS            = 3007,
    IDC_RST_KEYFILE         = 3008,
    IDC_RST_KEYFILE_BR      = 3009,
    IDC_RST_KEYSHARDS       = 3010,
    IDC_RST_KEYSHARDS_BR    = 3011,
    IDC_RST_OUTDIR          = 3012,
    IDC_RST_OUTDIR_BR       = 3013,
    IDC_RST_BTN_RESTORE     = 3014,
    IDC_RST_BTN_VERIFY      = 3015,

    // Tab 3: Key Restore
    IDC_KRST_SEED_PATH      = 4001,
    IDC_KRST_SCAN_DIR       = 4002,
    IDC_KRST_ADD_KEYS       = 4003,
    IDC_KRST_CLEAR          = 4004,
    IDC_KRST_GROUP_LIST     = 4005,
    IDC_KRST_INFO_TEXT      = 4006,
    IDC_KRST_OUT_PATH       = 4007,
    IDC_KRST_OUT_BR         = 4008,
    IDC_KRST_BTN_RUN        = 4009,
};

struct PresetKn {
    uint8_t k;
    uint8_t n;
    const wchar_t* label;
};

constexpr PresetKn kPresets[] = {
    {3, 5,   L"3 / 5 (推荐 · 容忍丢失 2 片)"},
    {2, 3,   L"2 / 3 (双备份 · 容忍丢失 1 片)"},
    {4, 7,   L"4 / 7 (均衡容错)"},
    {5, 9,   L"5 / 9 (高容错)"},
    {10, 16, L"10 / 16 (大容量推荐)"},
    {20, 64, L"20 / 64 (分布式冷存储)"},
};
constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

struct KdfPreset {
    Argon2Params params;
    const wchar_t* label;
};

constexpr KdfPreset kKdfPresets[] = {
    {{65536, 3, 2},  L"标准 (64 MB, t=3, p=2)"},
    {{262144, 4, 2}, L"高强度 (256 MB, t=4, p=2)"},
    {{16384, 2, 2},  L"快速 (16 MB, t=2, p=2)"},
};

struct WorkerResult {
    bool ok = false;
    bool is_key_restore = false;
    bool is_verify_only = false;
    std::wstring message;
    std::wstring open_folder_path;
};

struct ProgressMsg {
    std::wstring stage;
    int percent = 0;
};

void strip_control_theme(HWND hwnd) {
    SetWindowTheme(hwnd, L"", L"");
}

} // namespace

// ============================================================
// Main Application Controller
// ============================================================

class MainWindow {
public:
    MainWindow(HINSTANCE hinst, const LaunchArgs& args)
        : hinst_(hinst), launch_args_(args) {}

    int run(int n_cmd_show) {
        ensure_com_initialized();
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES};
        InitCommonControlsEx(&icc);

        dpi_ = 96;
        if (HDC hdc = GetDC(nullptr)) {
            dpi_ = static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX));
            ReleaseDC(nullptr, hdc);
        }
        if (!dpi_) dpi_ = 96;

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &MainWindow::WndProcThunk;
        wc.hInstance = hinst_;
        wc.hIcon = LoadIconW(hinst_, MAKEINTRESOURCEW(101));
        wc.hIconSm = wc.hIcon;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr; // Painted explicitly for crisp monochrome look
        wc.lpszClassName = L"SSStorageMainWindowClass";
        RegisterClassExW(&wc);

        // Portrait 2:3 aspect ratio (Width : Height = 2 : 3 => Height : Width = 3 : 2)
        const int kClientW = 560;
        const int kClientH = 840;
        RECT win_rc{0, 0, S(kClientW), S(kClientH)};
        const DWORD win_style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        AdjustWindowRectEx(&win_rc, win_style, FALSE, 0);
        int win_w = win_rc.right - win_rc.left;
        int win_h = win_rc.bottom - win_rc.top;
        RECT wa{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        const int max_h = (wa.bottom - wa.top) - S(20);
        if (max_h > 0 && win_h > max_h) {
            const int cur_client_h = win_h - S(kClientH);
            const int client_h = max_h - cur_client_h;
            const int client_w = MulDiv(client_h, 2, 3);
            RECT adj{0, 0, client_w, client_h};
            AdjustWindowRectEx(&adj, win_style, FALSE, 0);
            win_w = adj.right - adj.left;
            win_h = adj.bottom - adj.top;
        }
        const int x = wa.left + ((wa.right - wa.left) - win_w) / 2;
        const int y = wa.top + ((wa.bottom - wa.top) - win_h) / 2;

        hwnd_ = CreateWindowExW(
            0, wc.lpszClassName, L"SSStorage - SecureShardStorage",
            win_style,
            x, y, win_w, win_h, nullptr, nullptr, hinst_, this);

        if (!hwnd_) return 1;

        ShowWindow(hwnd_, n_cmd_show);
        UpdateWindow(hwnd_);

        // Apply initial launch arguments (from right-click context menu or startup)
        apply_launch_args();

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            if (!IsDialogMessageW(hwnd_, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        return static_cast<int>(msg.wParam);
    }

private:
    HINSTANCE hinst_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT dpi_ = 96;
    LaunchArgs launch_args_;

    HFONT font_ui_ = nullptr;
    HFONT font_bold_ = nullptr;
    HFONT font_title_ = nullptr;
    HFONT font_mono_ = nullptr;
    HBRUSH brush_bg_ = nullptr;
    HBRUSH brush_surface_ = nullptr;
    HICON icon_app_ = nullptr;

    InitialTab active_tab_ = InitialTab::Split;
    bool busy_ = false;
    std::atomic<bool> cancel_flag_{false};
    std::thread worker_thread_;

    std::vector<FlatButtonState> btn_states_;

    // Tab 1: Split controls
    HWND h_split_list_ = nullptr;
    HWND h_split_outdir_ = nullptr;
    HWND h_split_preset_ = nullptr;
    HWND h_split_k_ = nullptr;
    HWND h_split_n_ = nullptr;
    HWND h_split_compress_ = nullptr;
    HWND h_split_encmode_ = nullptr;
    HWND h_split_pass1_ = nullptr;
    HWND h_split_pass2_ = nullptr;
    HWND h_split_kdf_ = nullptr;
    HWND h_split_keyfile_ = nullptr;
    HWND h_split_keydir_ = nullptr;
    HWND h_split_kk_ = nullptr;
    HWND h_split_nk_ = nullptr;
    HWND h_split_chk_also_ = nullptr;
    HWND h_split_run_ = nullptr;
    std::vector<std::wstring> split_inputs_;

    // Tab 2: Restore controls
    HWND h_rst_seed_ = nullptr;
    HWND h_rst_group_list_ = nullptr;
    HWND h_rst_info_ = nullptr;
    HWND h_rst_pass_ = nullptr;
    HWND h_rst_keyfile_ = nullptr;
    HWND h_rst_keyshards_ = nullptr;
    HWND h_rst_outdir_ = nullptr;
    HWND h_rst_btn_run_ = nullptr;
    std::vector<DiscoveredArchiveGroup> rst_groups_;

    // Tab 3: Key Restore controls
    HWND h_krst_seed_ = nullptr;
    HWND h_krst_group_list_ = nullptr;
    HWND h_krst_info_ = nullptr;
    HWND h_krst_out_ = nullptr;
    HWND h_krst_btn_run_ = nullptr;
    std::vector<DiscoveredKeyGroup> krst_groups_;

    // Status bar
    std::wstring status_text_ = L"就绪。可拖拽文件/文件夹到窗口，或点击添加按钮。";
    bool status_is_error_ = false;
    int progress_pct_ = 0; // 0..100

    std::set<HWND> split_page_hwnds_;
    std::set<HWND> restore_page_hwnds_;
    std::set<HWND> keyrestore_page_hwnds_;

    int S(int px) const { return ScaleDpi(px, dpi_); }

    static LRESULT CALLBACK WndProcThunk(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        MainWindow* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            self = static_cast<MainWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->hwnd_ = hwnd;
        } else {
            self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        return self ? self->wnd_proc(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
    }

    HWND make_ctrl(DWORD ex, const wchar_t* cls, const wchar_t* text, DWORD style,
                   int x, int y, int w, int h, int id, bool strip_theme = true) {
        HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style,
                                 S(x), S(y), S(w), S(h), hwnd_,
                                 reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                 hinst_, nullptr);
        if (c) {
            SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font_ui_), TRUE);
            if (strip_theme) strip_control_theme(c);
        }
        return c;
    }

    HWND make_label(const wchar_t* text, int x, int y, int w, int h, int id = -1) {
        return make_ctrl(0, L"STATIC", text, SS_LEFT | SS_CENTERIMAGE, x, y, w, h, id, false);
    }

    int measure_label_width(const std::wstring& text) {
        if (!font_ui_ || text.empty()) return 0;
        HDC hdc = GetDC(hwnd_);
        if (!hdc) return 0;
        HGDIOBJ old = SelectObject(hdc, font_ui_);
        SIZE sz{};
        GetTextExtentPoint32W(hdc, text.c_str(), static_cast<int>(text.size()), &sz);
        if (old) SelectObject(hdc, old);
        ReleaseDC(hwnd_, hdc);
        return MulDiv(sz.cx, 96, static_cast<int>(dpi_ ? dpi_ : 96));
    }

    void set_ctrl_xyw(HWND ctrl, int x_logical, int w_logical = -1) {
        if (!ctrl) return;
        RECT rc{};
        GetWindowRect(ctrl, &rc);
        MapWindowPoints(nullptr, hwnd_, reinterpret_cast<POINT*>(&rc), 2);
        SetWindowPos(ctrl, nullptr, S(x_logical), rc.top,
                     w_logical > 0 ? S(w_logical) : (rc.right - rc.left),
                     rc.bottom - rc.top, SWP_NOZORDER);
    }

    int place_labeled_input(HWND lbl, HWND inp, int lbl_x, int inp_w, int gap_logical) {
        int tw = measure_label_width(get_edit_text(lbl));
        int inp_x = lbl_x + tw + gap_logical;
        set_ctrl_xyw(lbl, lbl_x, tw + 2);
        set_ctrl_xyw(inp, inp_x, inp_w);
        return inp_x;
    }

    void align_control_y(HWND target, int y, int h = -1) {
        if (!target) return;
        RECT rc{};
        GetWindowRect(target, &rc);
        MapWindowPoints(nullptr, hwnd_, reinterpret_cast<POINT*>(&rc), 2);
        SetWindowPos(target, nullptr, rc.left, S(y),
                     rc.right - rc.left,
                     h > 0 ? S(h) : (rc.bottom - rc.top), SWP_NOZORDER);
    }

    void center_label_to(HWND label, HWND target) {
        if (!label || !target) return;
        RECT rc{}, lrc{};
        GetWindowRect(target, &rc);
        GetWindowRect(label, &lrc);
        MapWindowPoints(nullptr, hwnd_, reinterpret_cast<POINT*>(&rc), 2);
        MapWindowPoints(nullptr, hwnd_, reinterpret_cast<POINT*>(&lrc), 2);
        SetWindowPos(label, nullptr, lrc.left, rc.top, lrc.right - lrc.left,
                     rc.bottom - rc.top, SWP_NOZORDER);
    }

    void align_edit_text_vcenter(HWND edit) {
        if (!edit) return;
        RECT rc{};
        SendMessageW(edit, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&rc));
        RECT wrc{};
        GetClientRect(edit, &wrc);
        int font_h = S(18);
        if (HDC hdc = GetDC(edit)) {
            HGDIOBJ old = SelectObject(hdc, font_ui_);
            TEXTMETRICW tm{};
            if (GetTextMetricsW(hdc, &tm)) font_h = tm.tmHeight;
            if (old) SelectObject(hdc, old);
            ReleaseDC(edit, hdc);
        }
        int pad = (wrc.bottom - wrc.top - font_h) / 2;
        if (pad < 2) pad = 2;
        rc.top = pad;
        rc.bottom = wrc.bottom;
        SendMessageW(edit, EM_SETRECT, 0, reinterpret_cast<LPARAM>(&rc));
    }

    void strip_edit_border_vcenter(HWND edit) {
        if (!edit) return;
        RECT rc{};
        GetWindowRect(edit, &rc);
        MapWindowPoints(nullptr, hwnd_, reinterpret_cast<POINT*>(&rc), 2);
        SetWindowPos(edit, nullptr, rc.left, rc.top, rc.right - rc.left, S(24), SWP_NOZORDER);
        align_edit_text_vcenter(edit);
    }

    HWND make_flat_btn(const wchar_t* text, int x, int y, int w, int h, int id, FlatBtnStyle st = FlatBtnStyle::Secondary) {
        while (btn_states_.size() <= static_cast<size_t>(id)) btn_states_.push_back({});
        btn_states_[id].style = st;
        return make_ctrl(0, L"BUTTON", text, BS_OWNERDRAW | WS_TABSTOP, x, y, w, h, id, false);
    }

    HWND make_combo(const wchar_t** items, int count, int sel, int x, int y, int w, int h, int id, bool editable = false) {
        DWORD st = (editable ? CBS_DROPDOWN : CBS_DROPDOWNLIST) | WS_VSCROLL | WS_TABSTOP;
        HWND cb = make_ctrl(0, L"COMBOBOX", L"", st, x, y, w, h, id);
        for (int i = 0; i < count; ++i) {
            SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(items[i]));
        }
        if (sel >= 0 && sel < count) SendMessageW(cb, CB_SETCURSEL, sel, 0);
        return cb;
    }

    void create_fonts() {
        if (font_ui_) DeleteObject(font_ui_);
        if (font_bold_) DeleteObject(font_bold_);
        if (font_title_) DeleteObject(font_title_);
        if (font_mono_) DeleteObject(font_mono_);

        font_ui_    = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, L"Microsoft YaHei UI");
        font_bold_  = CreateFontW(-S(13), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, L"Microsoft YaHei UI");
        font_title_ = CreateFontW(-S(18), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH, L"Microsoft YaHei UI");
        font_mono_  = CreateFontW(-S(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  FIXED_PITCH, L"Consolas");
    }

    void build_controls() {
        create_fonts();
        brush_bg_ = CreateSolidBrush(Palette::Bg);
        brush_surface_ = CreateSolidBrush(Palette::Surface);
        icon_app_ = LoadIconW(hinst_, MAKEINTRESOURCEW(101));

        // Header right buttons
        make_flat_btn(L"关于", 448, 12, 64, 30, IDC_BTN_ABOUT, FlatBtnStyle::Ghost);
#ifndef SSS_PORTABLE
        make_flat_btn(is_context_menu_installed() ? L"卸载右键菜单 (全局)" : L"安装右键菜单 (全局)",
                      274, 12, 166, 30, IDC_BTN_SHELL_MENU, FlatBtnStyle::Secondary);
#endif

        // Tabs
        make_flat_btn(L"分片打包", 24, 58, 110, 30, IDC_TAB_SPLIT, FlatBtnStyle::Ghost);
        make_flat_btn(L"重建文件", 140, 58, 110, 30, IDC_TAB_RESTORE, FlatBtnStyle::Ghost);
        make_flat_btn(L"重建密钥", 256, 58, 110, 30, IDC_TAB_KEYRESTORE, FlatBtnStyle::Ghost);

        build_split_page();
        build_restore_page();
        build_keyrestore_page();

        switch_tab(launch_args_.tab);
        update_split_dynamic_ui();
    }

    void track_split(HWND h) { if (h) split_page_hwnds_.insert(h); }
    void track_restore(HWND h) { if (h) restore_page_hwnds_.insert(h); }
    void track_keyrestore(HWND h) { if (h) keyrestore_page_hwnds_.insert(h); }

    void build_split_page() {
        const int L = 24;
        const int R = 536;
        const int GAP_LEFT = 14;   // Left-side label text right -> input left
        const int GAP_RIGHT = 8;   // Right-side label text right -> input left (slightly shorter than GAP_LEFT)

        // Input files section (tall listbox in 2:3 portrait layout)
        track_split(make_label(L"1. 待分片文件 / 文件夹 (支持直接拖拽到窗口)", L, 104, R - L, 22));
        track_split(make_flat_btn(L"添加文件...", 268, 130, 84, 24, IDC_SPLIT_ADD_FILES));
        track_split(make_flat_btn(L"添加文件夹...", 356, 130, 88, 24, IDC_SPLIT_ADD_FOLDER));
        track_split(make_flat_btn(L"移除", 448, 130, 42, 24, IDC_SPLIT_REMOVE));
        track_split(make_flat_btn(L"清空", 494, 130, 42, 24, IDC_SPLIT_CLEAR));

        h_split_list_ = make_ctrl(0, L"LISTBOX", L"", LBS_NOTIFY | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                                  L, 160, R - L, 156, IDC_SPLIT_LIST);
        track_split(h_split_list_);

        // Output dir
        HWND lbl_out = make_label(L"输出目录", L, 332, 60, 24);
        track_split(lbl_out);
        h_split_outdir_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                    90, 332, 364, 24, IDC_SPLIT_OUTDIR);
        track_split(h_split_outdir_);
        strip_edit_border_vcenter(h_split_outdir_);
        HWND btn_out = make_flat_btn(L"浏览...", 462, 332, 74, 24, IDC_SPLIT_OUTDIR_BROWSE);
        track_split(btn_out);
        int left_inp_x = place_labeled_input(lbl_out, h_split_outdir_, L, 454 - (L + measure_label_width(L"输出目录") + GAP_LEFT), GAP_LEFT);
        center_label_to(lbl_out, h_split_outdir_);
        align_control_y(btn_out, 332, 24);

        // Sharding parameters (dropdowns & input boxes ONLY - zero sliders!)
        track_split(make_label(L"2. 分片方案与压缩设置 (2 ~ 255 片)", L, 372, R - L, 22));

        const wchar_t* preset_labels[kPresetCount + 1]{};
        for (int i = 0; i < kPresetCount; ++i) preset_labels[i] = kPresets[i].label;
        preset_labels[kPresetCount] = L"自定义";

        HWND lbl_preset = make_label(L"预设方案", L, 404, 60, 24);
        track_split(lbl_preset);
        h_split_preset_ = make_combo(preset_labels, kPresetCount + 1, 0, left_inp_x, 404, R - left_inp_x, 260, IDC_SPLIT_PRESET);
        track_split(h_split_preset_);

        HWND lbl_k = make_label(L"最小恢复数", L, 438, 80, 24);
        track_split(lbl_k);
        h_split_k_ = make_ctrl(0, L"COMBOBOX", L"", CBS_DROPDOWN | WS_VSCROLL | WS_TABSTOP,
                               103, 438, 108, 240, IDC_SPLIT_EDIT_K);
        for (const wchar_t* s : {L"2", L"3", L"4", L"5", L"10", L"20"}) {
            SendMessageW(h_split_k_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        }
        set_edit_text(h_split_k_, L"3");
        track_split(h_split_k_);

        HWND lbl_n = make_label(L"总分片数", 368, 438, 64, 24);
        track_split(lbl_n);
        h_split_n_ = make_ctrl(0, L"COMBOBOX", L"", CBS_DROPDOWN | WS_VSCROLL | WS_TABSTOP,
                               428, 438, 108, 240, IDC_SPLIT_EDIT_N);
        for (const wchar_t* s : {L"3", L"5", L"7", L"9", L"16", L"64"}) {
            SendMessageW(h_split_n_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        }
        set_edit_text(h_split_n_, L"5");
        track_split(h_split_n_);

        // Compression row (same left X as preset above & encrypt below, stretched to R)
        const wchar_t* comp_labels[] = {
            L"标准压缩 (MSZIP / DEFLATE)",
            L"快速压缩 (XPRESS-Huffman)",
            L"高压缩率 (LZMS)",
            L"不压缩 (仅 TAR 打包)",
        };
        HWND lbl_comp = make_label(L"压缩方式", L, 474, 60, 24);
        track_split(lbl_comp);
        h_split_compress_ = make_combo(comp_labels, 4, 0, left_inp_x, 474, R - left_inp_x, 180, IDC_SPLIT_COMPRESS);
        track_split(h_split_compress_);

        // Align Section 2 labels & inputs cleanly
        const int kn_w = 108;
        const int n_tw = measure_label_width(L"总分片数");
        const int n_lbl_x = R - kn_w - GAP_RIGHT - n_tw;
        place_labeled_input(lbl_n, h_split_n_, n_lbl_x, kn_w, GAP_RIGHT);
        place_labeled_input(lbl_k, h_split_k_, L, kn_w, GAP_LEFT);
        place_labeled_input(lbl_preset, h_split_preset_, L, R - left_inp_x, GAP_LEFT);
        place_labeled_input(lbl_comp, h_split_compress_, L, R - left_inp_x, GAP_LEFT);
        center_label_to(lbl_preset, h_split_preset_);
        center_label_to(lbl_k, h_split_k_);
        center_label_to(lbl_n, h_split_n_);
        center_label_to(lbl_comp, h_split_compress_);

        // Encryption section
        track_split(make_label(L"3. 可选加密与密钥方式", L, 544, R - L, 22));

        const wchar_t* enc_labels[] = {
            L"不加密 (仅 AONT 变换 + Reed-Solomon 分片)",
            L"传统密码加密 (Argon2id + AES-256-GCM)",
            L"单一密钥文件 (*.ssskey)",
            L"分片密钥文件 (*.ssskey.001 ... 独立阈值/总数)",
        };
        HWND lbl_enc = make_label(L"加密方式", L, 576, 60, 24);
        track_split(lbl_enc);
        h_split_encmode_ = make_combo(enc_labels, 4, 0, left_inp_x, 576, R - left_inp_x, 180, IDC_SPLIT_ENCMODE);
        track_split(h_split_encmode_);
        place_labeled_input(lbl_enc, h_split_encmode_, L, R - left_inp_x, GAP_LEFT);
        center_label_to(lbl_enc, h_split_encmode_);

        // Dynamic encryption sub-controls
        HWND lbl_p1 = make_label(L"输入密码", L, 636, 60, 24, -101);
        track_split(lbl_p1);
        h_split_pass1_ = make_ctrl(0, L"EDIT", L"", ES_PASSWORD | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                   left_inp_x, 636, 176, 24, IDC_SPLIT_PASS1);
        track_split(h_split_pass1_);
        strip_edit_border_vcenter(h_split_pass1_);

        HWND lbl_p2 = make_label(L"确认密码", 306, 636, 60, 24, -102);
        track_split(lbl_p2);
        h_split_pass2_ = make_ctrl(0, L"EDIT", L"", ES_PASSWORD | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                   366, 636, 170, 24, IDC_SPLIT_PASS2);
        track_split(h_split_pass2_);
        strip_edit_border_vcenter(h_split_pass2_);

        const wchar_t* kdf_labels[3]{kKdfPresets[0].label, kKdfPresets[1].label, kKdfPresets[2].label};
        HWND lbl_kdf = make_label(L"密码强度", L, 670, 60, 24, -103);
        track_split(lbl_kdf);
        h_split_kdf_ = make_combo(kdf_labels, 3, 0, left_inp_x, 670, R - left_inp_x, 160, IDC_SPLIT_KDF_PRESET);
        track_split(h_split_kdf_);

        int p1_x = place_labeled_input(lbl_p1, h_split_pass1_, L, 176, GAP_LEFT);
        int p2_tw = measure_label_width(L"确认密码");
        int p2_lbl_x = R - 170 - GAP_RIGHT - p2_tw;
        if (p2_lbl_x < p1_x + 176 + 24) p2_lbl_x = p1_x + 176 + 24;
        place_labeled_input(lbl_p2, h_split_pass2_, p2_lbl_x, R - p2_lbl_x - GAP_RIGHT - p2_tw, GAP_RIGHT);
        place_labeled_input(lbl_kdf, h_split_kdf_, L, R - left_inp_x, GAP_LEFT);

        center_label_to(lbl_p1, h_split_pass1_);
        center_label_to(lbl_p2, h_split_pass2_);
        center_label_to(lbl_kdf, h_split_kdf_);

        // Keyfile single mode
        HWND lbl_kf = make_label(L"密钥路径", L, 636, 60, 24, -104);
        track_split(lbl_kf);
        h_split_keyfile_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                     left_inp_x, 636, 333, 24, IDC_SPLIT_KEYFILE_PATH);
        track_split(h_split_keyfile_);
        strip_edit_border_vcenter(h_split_keyfile_);
        HWND btn_kf = make_flat_btn(L"选择位置...", 430, 636, 106, 24, IDC_SPLIT_KEYFILE_BR);
        track_split(btn_kf);
        place_labeled_input(lbl_kf, h_split_keyfile_, L, 333, GAP_LEFT);
        center_label_to(lbl_kf, h_split_keyfile_);
        align_control_y(btn_kf, 636, 24);

        // Key sharded mode
        HWND lbl_kd = make_label(L"密钥目录", L, 636, 60, 24, -105);
        track_split(lbl_kd);
        h_split_keydir_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                    left_inp_x, 636, 351, 24, IDC_SPLIT_KEYSHARDS_DIR);
        track_split(h_split_keydir_);
        strip_edit_border_vcenter(h_split_keydir_);
        HWND btn_kd = make_flat_btn(L"浏览...", 444, 636, 92, 24, IDC_SPLIT_KEYSHARDS_BR);
        track_split(btn_kd);
        place_labeled_input(lbl_kd, h_split_keydir_, L, 351, GAP_LEFT);
        center_label_to(lbl_kd, h_split_keydir_);
        align_control_y(btn_kd, 636, 24);

        HWND lbl_kk = make_label(L"密钥恢复数", L, 670, 80, 24, -106);
        track_split(lbl_kk);
        h_split_kk_ = make_ctrl(0, L"COMBOBOX", L"", CBS_DROPDOWN | WS_TABSTOP,
                                103, 670, 104, 220, IDC_SPLIT_EDIT_KK);
        for (const wchar_t* s : {L"2", L"3", L"4", L"5"}) SendMessageW(h_split_kk_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        set_edit_text(h_split_kk_, L"3");
        track_split(h_split_kk_);

        HWND lbl_nk = make_label(L"密钥分片数", 359, 670, 80, 24, -107);
        track_split(lbl_nk);
        h_split_nk_ = make_ctrl(0, L"COMBOBOX", L"", CBS_DROPDOWN | WS_TABSTOP,
                                432, 670, 104, 220, IDC_SPLIT_EDIT_NK);
        for (const wchar_t* s : {L"3", L"5", L"7", L"9"}) SendMessageW(h_split_nk_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        set_edit_text(h_split_nk_, L"5");
        track_split(h_split_nk_);

        h_split_chk_also_ = make_ctrl(0, L"BUTTON", L"同时保留一份完整 .ssskey 备份",
                                      BS_AUTOCHECKBOX | WS_TABSTOP, L, 702, 320, 24, IDC_SPLIT_CHK_ALSO_KEY, false);
        track_split(h_split_chk_also_);

        int kk_x = place_labeled_input(lbl_kk, h_split_kk_, L, 104, GAP_LEFT);
        int nk_tw = measure_label_width(L"密钥分片数");
        int nk_lbl_x = R - 104 - GAP_RIGHT - nk_tw;
        if (nk_lbl_x < kk_x + 104 + 28) nk_lbl_x = kk_x + 104 + 28;
        place_labeled_input(lbl_nk, h_split_nk_, nk_lbl_x, R - nk_lbl_x - GAP_RIGHT - nk_tw, GAP_RIGHT);
        align_control_y(h_split_chk_also_, 702, 24);

        center_label_to(lbl_kk, h_split_kk_);
        center_label_to(lbl_nk, h_split_nk_);

        // Primary split button at bottom-right of content area
        h_split_run_ = make_flat_btn(L"开始分片打包", 376, 732, 160, 32, IDC_SPLIT_RUN, FlatBtnStyle::Primary);
        track_split(h_split_run_);
    }

    void build_restore_page() {
        const int L = 24;
        const int R = 536;
        const int GAP_LEFT = 14;

        track_restore(make_label(L"1. 选择目录或分片文件 (自动检索同目录下全部 *.sss 分片)", L, 104, R - L, 22));
        h_rst_seed_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                L, 136, 360, 25, IDC_RST_SEED_PATH);
        track_restore(h_rst_seed_);
        strip_edit_border_vcenter(h_rst_seed_);
        track_restore(make_flat_btn(L"扫描目录", 392, 136, 68, 25, IDC_RST_SCAN_DIR));
        track_restore(make_flat_btn(L"添加分片...", 468, 136, 68, 25, IDC_RST_ADD_SHARDS));

        track_restore(make_flat_btn(L"校验本目录完整性", L, 170, 136, 25, IDC_RST_BTN_VERIFY));
        track_restore(make_flat_btn(L"清空", 168, 170, 60, 25, IDC_RST_CLEAR));

        track_restore(make_label(L"2. 检索到的分片归档列表 (按 Archive UUID 自动归组)", L, 210, R - L, 22));
        h_rst_group_list_ = make_ctrl(0, L"LISTBOX", L"", LBS_NOTIFY | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                                      L, 240, R - L, 120, IDC_RST_GROUP_LIST);
        track_restore(h_rst_group_list_);

        h_rst_info_ = make_ctrl(0, L"STATIC", L"尚未扫描到分片文件。", SS_LEFT,
                                L, 368, R - L, 44, IDC_RST_INFO_TEXT, false);
        track_restore(h_rst_info_);

        track_restore(make_label(L"3. 解密凭据与输出设置", L, 424, R - L, 22));
        HWND lbl_rp = make_label(L"解压密码", L, 456, 60, 25, -201);
        track_restore(lbl_rp);
        h_rst_pass_ = make_ctrl(0, L"EDIT", L"", ES_PASSWORD | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                90, 456, R - 90, 25, IDC_RST_PASS);
        track_restore(h_rst_pass_);
        strip_edit_border_vcenter(h_rst_pass_);
        int rx = place_labeled_input(lbl_rp, h_rst_pass_, L, R - 90, GAP_LEFT);
        center_label_to(lbl_rp, h_rst_pass_);

        HWND lbl_rkf = make_label(L"密钥文件", L, 492, 60, 25, -202);
        track_restore(lbl_rkf);
        h_rst_keyfile_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                   rx, 492, 342, 25, IDC_RST_KEYFILE);
        track_restore(h_rst_keyfile_);
        strip_edit_border_vcenter(h_rst_keyfile_);
        HWND btn_rkf = make_flat_btn(L"选 .ssskey", 440, 492, 96, 25, IDC_RST_KEYFILE_BR);
        track_restore(btn_rkf);
        place_labeled_input(lbl_rkf, h_rst_keyfile_, L, 342, GAP_LEFT);
        center_label_to(lbl_rkf, h_rst_keyfile_);

        HWND lbl_rks = make_label(L"密钥分片", L, 528, 60, 25, -203);
        track_restore(lbl_rks);
        h_rst_keyshards_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                     rx, 528, 342, 25, IDC_RST_KEYSHARDS);
        track_restore(h_rst_keyshards_);
        strip_edit_border_vcenter(h_rst_keyshards_);
        HWND btn_rks = make_flat_btn(L"选 .ssskey.*", 440, 528, 96, 25, IDC_RST_KEYSHARDS_BR);
        track_restore(btn_rks);
        place_labeled_input(lbl_rks, h_rst_keyshards_, L, 342, GAP_LEFT);
        center_label_to(lbl_rks, h_rst_keyshards_);

        HWND lbl_ro = make_label(L"输出到", L, 564, 60, 25);
        track_restore(lbl_ro);
        h_rst_outdir_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                  rx, 564, 364, 25, IDC_RST_OUTDIR);
        track_restore(h_rst_outdir_);
        strip_edit_border_vcenter(h_rst_outdir_);
        HWND btn_ro = make_flat_btn(L"浏览...", 462, 564, 74, 25, IDC_RST_OUTDIR_BR);
        track_restore(btn_ro);
        place_labeled_input(lbl_ro, h_rst_outdir_, L, 364, std::max(GAP_LEFT, rx - L - measure_label_width(L"输出到")));
        center_label_to(lbl_ro, h_rst_outdir_);

        h_rst_btn_run_ = make_flat_btn(L"立即重建文件", 376, 732, 160, 32, IDC_RST_BTN_RESTORE, FlatBtnStyle::Primary);
        track_restore(h_rst_btn_run_);
    }

    void build_keyrestore_page() {
        const int L = 24;
        const int R = 536;
        const int GAP_LEFT = 14;

        track_keyrestore(make_label(L"1. 选择目录或密钥分片文件 (自动检索同目录下 *.ssskey.*)", L, 104, R - L, 22));
        h_krst_seed_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                 L, 136, 360, 25, IDC_KRST_SEED_PATH);
        track_keyrestore(h_krst_seed_);
        strip_edit_border_vcenter(h_krst_seed_);
        track_keyrestore(make_flat_btn(L"扫描目录", 392, 136, 68, 25, IDC_KRST_SCAN_DIR));
        track_keyrestore(make_flat_btn(L"添加分片...", 468, 136, 68, 25, IDC_KRST_ADD_KEYS));

        track_keyrestore(make_flat_btn(L"清空", L, 170, 64, 25, IDC_KRST_CLEAR));

        track_keyrestore(make_label(L"2. 发现的密钥分片组 (按 Key Set UUID 自动归组)", L, 210, R - L, 22));
        h_krst_group_list_ = make_ctrl(0, L"LISTBOX", L"", LBS_NOTIFY | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                                       L, 240, R - L, 152, IDC_KRST_GROUP_LIST);
        track_keyrestore(h_krst_group_list_);

        h_krst_info_ = make_ctrl(0, L"STATIC", L"尚未扫描到密钥分片 (.ssskey.001 ...)。", SS_LEFT,
                                 L, 400, R - L, 44, IDC_KRST_INFO_TEXT, false);
        track_keyrestore(h_krst_info_);

        track_keyrestore(make_label(L"3. 独立重建输出 (.ssskey)", L, 464, R - L, 22));
        HWND lbl_ko = make_label(L"保存为", L, 496, 60, 25);
        track_keyrestore(lbl_ko);
        h_krst_out_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                90, 496, 342, 25, IDC_KRST_OUT_PATH);
        track_keyrestore(h_krst_out_);
        strip_edit_border_vcenter(h_krst_out_);
        HWND btn_ko = make_flat_btn(L"选择路径...", 440, 496, 96, 25, IDC_KRST_OUT_BR);
        track_keyrestore(btn_ko);
        place_labeled_input(lbl_ko, h_krst_out_, L, 342, GAP_LEFT);
        center_label_to(lbl_ko, h_krst_out_);

        track_keyrestore(make_label(L"提示：收集不少于最小密钥阈值个密钥分片即可独立重建 .ssskey。",
                                     L, 534, R - L, 24));

        h_krst_btn_run_ = make_flat_btn(L"独立重建密钥 (.ssskey)", 312, 732, 224, 32, IDC_KRST_BTN_RUN, FlatBtnStyle::Primary);
        track_keyrestore(h_krst_btn_run_);
    }

    void switch_tab(InitialTab tab) {
        active_tab_ = tab;
        auto show_set = [](const std::set<HWND>& s, bool show) {
            for (HWND h : s) ShowWindow(h, show ? SW_SHOW : SW_HIDE);
        };
        show_set(split_page_hwnds_, tab == InitialTab::Split);
        show_set(restore_page_hwnds_, tab == InitialTab::Restore);
        show_set(keyrestore_page_hwnds_, tab == InitialTab::KeyRestore);
        if (tab == InitialTab::Split) update_split_dynamic_ui();
        if (tab == InitialTab::Restore) update_restore_credential_visibility();
        InvalidateRect(hwnd_, nullptr, TRUE);
    }

    void update_split_dynamic_ui() {
        int enc = static_cast<int>(SendMessageW(h_split_encmode_, CB_GETCURSEL, 0, 0));
        bool is_pass = (enc == 1);
        bool is_single = (enc == 2);
        bool is_sharded = (enc == 3);

        auto show_id = [&](int id, bool show) {
            HWND h = GetDlgItem(hwnd_, id);
            if (h) ShowWindow(h, show ? SW_SHOW : SW_HIDE);
        };

        show_id(-101, is_pass); show_id(IDC_SPLIT_PASS1, is_pass);
        show_id(-102, is_pass); show_id(IDC_SPLIT_PASS2, is_pass);
        show_id(-103, is_pass); show_id(IDC_SPLIT_KDF_PRESET, is_pass);

        show_id(-104, is_single); show_id(IDC_SPLIT_KEYFILE_PATH, is_single); show_id(IDC_SPLIT_KEYFILE_BR, is_single);

        show_id(-105, is_sharded); show_id(IDC_SPLIT_KEYSHARDS_DIR, is_sharded);
        show_id(IDC_SPLIT_KEYSHARDS_BR, is_sharded);
        show_id(-106, is_sharded); show_id(IDC_SPLIT_EDIT_KK, is_sharded);
        show_id(-107, is_sharded); show_id(IDC_SPLIT_EDIT_NK, is_sharded);
        show_id(IDC_SPLIT_CHK_ALSO_KEY, is_sharded);

        InvalidateRect(hwnd_, nullptr, FALSE);
    }

    void update_restore_credential_visibility() {
        bool has_sel = !rst_groups_.empty();
        EncryptMode mode = EncryptMode::None;
        if (has_sel) {
            int sel = static_cast<int>(SendMessageW(h_rst_group_list_, LB_GETCURSEL, 0, 0));
            if (sel >= 0 && sel < static_cast<int>(rst_groups_.size())) {
                mode = rst_groups_[sel].encrypt_mode;
            } else {
                mode = rst_groups_[0].encrypt_mode;
            }
        }
        // Hide irrelevant credential boxes cleanly (shows password OR keyfile/keyshards!)
        const bool is_pass = has_sel && (mode == EncryptMode::Password);
        const bool is_single = has_sel && (mode == EncryptMode::SingleKeyFile);
        const bool is_sharded = has_sel && (mode == EncryptMode::ShardedKeyFile);
        auto show_id = [&](int id, bool show) {
            HWND h = GetDlgItem(hwnd_, id);
            if (h) ShowWindow(h, show ? SW_SHOW : SW_HIDE);
        };
        show_id(-201, is_pass); show_id(IDC_RST_PASS, is_pass);
        show_id(-202, is_single || is_sharded); show_id(IDC_RST_KEYFILE, is_single || is_sharded); show_id(IDC_RST_KEYFILE_BR, is_single || is_sharded);
        show_id(-203, is_sharded); show_id(IDC_RST_KEYSHARDS, is_sharded); show_id(IDC_RST_KEYSHARDS_BR, is_sharded);
    }

    static bool try_parse_exact_int(const std::wstring& s, int& out) {
        size_t start = 0, end = s.size();
        while (start < end && (s[start] == L' ' || s[start] == L'\t')) ++start;
        while (end > start && (s[end - 1] == L' ' || s[end - 1] == L'\t')) --end;
        if (start >= end) return false;
        long val = 0;
        for (size_t i = start; i < end; ++i) {
            if (s[i] < L'0' || s[i] > L'9') return false;
            val = val * 10 + (s[i] - L'0');
            if (val > 1000000) return false;
        }
        out = static_cast<int>(val);
        return true;
    }

    void sync_preset_from_kn() {
        int kv = 0, nv = 0;
        int matched = kPresetCount;
        if (try_parse_exact_int(get_edit_text(h_split_k_), kv) &&
            try_parse_exact_int(get_edit_text(h_split_n_), nv)) {
            for (int i = 0; i < kPresetCount; ++i) {
                if (kPresets[i].k == kv && kPresets[i].n == nv) {
                    matched = i;
                    break;
                }
            }
        }
        int cur = static_cast<int>(SendMessageW(h_split_preset_, CB_GETCURSEL, 0, 0));
        if (cur != matched) {
            SendMessageW(h_split_preset_, CB_SETCURSEL, matched, 0);
        }
    }

#ifndef SSS_PORTABLE
    void update_shell_menu_button() {
        HWND b = GetDlgItem(hwnd_, IDC_BTN_SHELL_MENU);
        if (!b) return;
        bool inst = is_context_menu_installed();
        SetWindowTextW(b, inst ? L"卸载右键菜单 (全局)" : L"安装右键菜单 (全局)");
        btn_states_[IDC_BTN_SHELL_MENU].style = inst ? FlatBtnStyle::Danger : FlatBtnStyle::Secondary;
        InvalidateRect(b, nullptr, TRUE);
    }
#endif

    void set_status(const std::wstring& text, bool is_err = false) {
        status_text_ = text;
        status_is_error_ = is_err;
        RECT rc = ScaleRect(0, 772, 560, 68, dpi_);
        InvalidateRect(hwnd_, &rc, TRUE);
    }

    void apply_launch_args() {
        if (launch_args_.tab == InitialTab::Split) {
            for (const auto& p : launch_args_.split_inputs) add_split_input(p);
        } else if (launch_args_.tab == InitialTab::Restore) {
            if (!launch_args_.restore_output_dir.empty()) set_edit_text(h_rst_outdir_, launch_args_.restore_output_dir);
            if (!launch_args_.restore_key_file.empty()) set_edit_text(h_rst_keyfile_, launch_args_.restore_key_file);
            if (!launch_args_.restore_seed.empty()) {
                set_edit_text(h_rst_seed_, launch_args_.restore_seed);
                scan_restore_path(launch_args_.restore_seed);
            }
        } else if (launch_args_.tab == InitialTab::KeyRestore) {
            if (!launch_args_.key_restore_seed.empty()) {
                set_edit_text(h_krst_seed_, launch_args_.key_restore_seed);
                scan_keyrestore_path(launch_args_.key_restore_seed);
            }
        }
    }

    void add_split_input(const std::wstring& path) {
        if (path.empty()) return;
        if (std::find(split_inputs_.begin(), split_inputs_.end(), path) != split_inputs_.end()) return;
        split_inputs_.push_back(path);
        SendMessageW(h_split_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(path.c_str()));

        // Auto-populate output dir, key dir, key path, and K/N defaults from first added item
        if (split_inputs_.size() == 1) {
            fs::path p(path);
            fs::path parent = p.parent_path();
            if (parent.empty()) parent = fs::current_path();
            if (get_edit_text(h_split_outdir_).empty()) {
                set_edit_text(h_split_outdir_, parent.wstring());
            }
            std::wstring base = p.filename().wstring();
            if (base.empty()) base = L"archive";
            if (get_edit_text(h_split_keyfile_).empty()) {
                set_edit_text(h_split_keyfile_, (parent / (base + L".ssskey")).wstring());
            }
            if (get_edit_text(h_split_keydir_).empty()) {
                set_edit_text(h_split_keydir_, parent.wstring());
            }
            // Smart K/N suggestion based on input size
            std::error_code ec;
            uint64_t sz = fs::is_regular_file(p, ec) ? fs::file_size(p, ec) : (5ull << 20);
            uint8_t sug_k = 3, sug_n = 5;
            if (sz > (100ull << 20)) { sug_k = 10; sug_n = 16; }
            else if (sz > (10ull << 20)) { sug_k = 5; sug_n = 9; }
            else if (sz < (1ull << 20)) { sug_k = 2; sug_n = 3; }
            set_edit_text(h_split_k_, std::to_wstring(sug_k));
            set_edit_text(h_split_n_, std::to_wstring(sug_n));
            sync_preset_from_kn();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }

    void scan_restore_path(const std::wstring& path) {
        if (path.empty()) return;
        std::vector<DiscoveredArchiveGroup> groups;
        Status st = discover_shards_in_path(path, groups);
        rst_groups_.clear();
        SendMessageW(h_rst_group_list_, LB_RESETCONTENT, 0, 0);

        if (!st || groups.empty()) {
            SetWindowTextW(h_rst_info_, L"未检索到有效的 SSStorage (*.sss) 分片文件。");
            update_restore_credential_visibility();
            set_status(st.ok() ? L"未找到分片文件。" : utf8_to_wide(st.message), true);
            return;
        }

        rst_groups_ = std::move(groups);
        for (const auto& g : rst_groups_) {
            std::wstring line = utf8_to_wide(g.archive_name_utf8)
                + L"   |   " + std::to_wstring(g.k_threshold) + L"-of-" + std::to_wstring(g.n_total)
                + L"   |   " + encrypt_mode_label(g.encrypt_mode)
                + L"   |   有效 " + std::to_wstring(g.valid_indices.size()) + L"/" + std::to_wstring(g.n_total)
                + (g.can_restore() ? L" [可恢复]" : L" [分片不足]");
            SendMessageW(h_rst_group_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
        }
        SendMessageW(h_rst_group_list_, LB_SETCURSEL, 0, 0);

        // Default output directory to parent folder of scanned shards
        if (get_edit_text(h_rst_outdir_).empty() || get_edit_text(h_rst_outdir_) == L".") {
            fs::path p(path);
            fs::path dir = fs::is_directory(p) ? p : p.parent_path();
            if (dir.empty()) dir = fs::current_path();
            set_edit_text(h_rst_outdir_, dir.wstring());
        }

        // If sharded keyfile mode, check if sibling .ssskey.* exist automatically
        if (rst_groups_[0].encrypt_mode == EncryptMode::ShardedKeyFile) {
            std::vector<DiscoveredKeyGroup> kgrps;
            if (discover_key_shards_in_path(path, kgrps).ok() && !kgrps.empty() &&
                kgrps[0].key_set_id == rst_groups_[0].key_set_id) {
                set_edit_text(h_rst_keyshards_, path);
            }
        }

        update_restore_selection_info();
        set_status(L"扫描完成：共发现 " + std::to_wstring(rst_groups_.size()) + L" 组归档分片。");
    }

    void update_restore_selection_info() {
        int sel = static_cast<int>(SendMessageW(h_rst_group_list_, LB_GETCURSEL, 0, 0));
        if (sel < 0 || sel >= static_cast<int>(rst_groups_.size())) {
            SetWindowTextW(h_rst_info_, L"未选择分片归档。");
            return;
        }
        const auto& g = rst_groups_[sel];
        std::wstring info = L"归档 ID: " + format_uuid_short(g.archive_id)
            + L"   压缩: " + compress_mode_label(g.compress_mode)
            + L"   单片大小: " + format_size_human(g.entries.empty() ? 0 : g.entries[0].file_size)
            + L"\r\n有效分片: " + std::to_wstring(g.valid_indices.size()) + L"/" + std::to_wstring(g.n_total);
        if (!g.missing_indices.empty()) {
            info += L"   缺失: " + std::to_wstring(g.missing_indices.size()) + L" 片";
        }
        if (!g.corrupted_indices.empty()) {
            info += L"   [损坏已跳过: " + std::to_wstring(g.corrupted_indices.size()) + L" 片]";
        }
        info += g.can_restore() ? L"   → 满足恢复条件" : L"   → 有效分片不足，无法恢复";
        SetWindowTextW(h_rst_info_, info.c_str());
        update_restore_credential_visibility();
    }

    void scan_keyrestore_path(const std::wstring& path) {
        if (path.empty()) return;
        std::vector<DiscoveredKeyGroup> groups;
        Status st = discover_key_shards_in_path(path, groups);
        krst_groups_.clear();
        SendMessageW(h_krst_group_list_, LB_RESETCONTENT, 0, 0);

        if (!st || groups.empty()) {
            SetWindowTextW(h_krst_info_, L"未检索到有效的密钥分片 (*.ssskey.001 ...)。");
            set_status(st.ok() ? L"未找到密钥分片。" : utf8_to_wide(st.message), true);
            return;
        }

        krst_groups_ = std::move(groups);
        for (const auto& g : krst_groups_) {
            std::wstring line = utf8_to_wide(g.label_utf8)
                + L"   |   " + std::to_wstring(g.kk_threshold) + L"-of-" + std::to_wstring(g.nk_total)
                + L"   |   已找到 " + std::to_wstring(g.valid_xs.size()) + L"/" + std::to_wstring(g.nk_total)
                + L" [可重建]";
            SendMessageW(h_krst_group_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
        }
        SendMessageW(h_krst_group_list_, LB_SETCURSEL, 0, 0);

        fs::path p(path);
        fs::path dir = fs::is_directory(p) ? p : p.parent_path();
        if (dir.empty()) dir = fs::current_path();
        std::wstring lbl = utf8_to_wide(krst_groups_[0].label_utf8);
        if (lbl.empty()) lbl = L"restored_key";
        set_edit_text(h_krst_out_, (dir / (lbl + L".ssskey")).wstring());

        std::wstring info = L"Key Set ID: " + format_uuid_short(krst_groups_[0].key_set_id)
            + L"   阈值: " + std::to_wstring(krst_groups_[0].kk_threshold)
            + L"   有效分片: " + std::to_wstring(krst_groups_[0].valid_xs.size())
            + L"/" + std::to_wstring(krst_groups_[0].nk_total)
            + (krst_groups_[0].can_restore() ? L"   → 可独立重建密钥" : L"   → 密钥分片不足");
        SetWindowTextW(h_krst_info_, info.c_str());
        set_status(L"扫描完成：发现 " + std::to_wstring(krst_groups_.size()) + L" 组密钥分片。");
    }

    void start_split_worker() {
        if (busy_) return;
        if (split_inputs_.empty()) {
            set_status(L"请先添加需要分片打包的文件或文件夹。", true);
            return;
        }
        std::wstring out_dir = get_edit_text(h_split_outdir_);
        if (out_dir.empty()) {
            set_status(L"请指定输出目录。", true);
            return;
        }

        uint8_t k = parse_u8_clamped(get_edit_text(h_split_k_), 3, kMinShards, kMaxShards);
        uint8_t n = parse_u8_clamped(get_edit_text(h_split_n_), 5, kMinShards, kMaxShards);
        if (n < k) {
            set_status(L"总分片数 N 不能小于最小恢复数 K。", true);
            return;
        }

        SplitRequest req;
        req.input_paths = split_inputs_;
        req.output_dir = out_dir;
        req.k = k;
        req.n = n;
        switch (SendMessageW(h_split_compress_, CB_GETCURSEL, 0, 0)) {
            case 1: req.compress_mode = CompressMode::XpressFast; break;
            case 2: req.compress_mode = CompressMode::LzmsMax; break;
            case 3: req.compress_mode = CompressMode::Store; break;
            default: req.compress_mode = CompressMode::MszipStd; break;
        }

        if (!split_inputs_.empty()) {
            fs::path first_p(split_inputs_[0]);
            req.archive_base_name = first_p.filename().wstring();
            if (req.archive_base_name.empty()) req.archive_base_name = L"archive";
        }

        int enc_sel = static_cast<int>(SendMessageW(h_split_encmode_, CB_GETCURSEL, 0, 0));
        if (enc_sel == 1) {
            std::wstring p1 = get_edit_text(h_split_pass1_);
            std::wstring p2 = get_edit_text(h_split_pass2_);
            if (p1.empty()) {
                set_status(L"请输入加密密码。", true);
                return;
            }
            if (p1 != p2) {
                set_status(L"两次输入的密码不一致。", true);
                return;
            }
            req.encrypt_mode = EncryptMode::Password;
            req.password_utf8 = wide_to_utf8(p1);
            int kdf_sel = static_cast<int>(SendMessageW(h_split_kdf_, CB_GETCURSEL, 0, 0));
            if (kdf_sel >= 0 && kdf_sel < 3) req.argon2 = kKdfPresets[kdf_sel].params;
        } else if (enc_sel == 2) {
            req.encrypt_mode = EncryptMode::SingleKeyFile;
            req.single_key_out_path = get_edit_text(h_split_keyfile_);
            if (req.single_key_out_path.empty()) {
                set_status(L"请指定单一密钥文件 (.ssskey) 的保存路径。", true);
                return;
            }
        } else if (enc_sel == 3) {
            req.encrypt_mode = EncryptMode::ShardedKeyFile;
            req.key_shards_dir = get_edit_text(h_split_keydir_);
            req.key_kk = parse_u8_clamped(get_edit_text(h_split_kk_), k, kMinShards, kMaxShards);
            req.key_nk = parse_u8_clamped(get_edit_text(h_split_nk_), n, kMinShards, kMaxShards);
            if (req.key_nk < req.key_kk) {
                set_status(L"密钥分片总数 Nk 不能小于密钥最小恢复数 Kk。", true);
                return;
            }
            req.also_save_single_keyfile = (SendMessageW(h_split_chk_also_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else {
            req.encrypt_mode = EncryptMode::None;
        }

        // Clear password input boxes immediately after reading
        set_edit_text(h_split_pass1_, L"");
        set_edit_text(h_split_pass2_, L"");

        req.confirm_large_shards = [this](uint64_t single_shard_bytes, uint8_t rk, uint8_t rn,
                                          const std::wstring& rdir) -> bool {
            auto* cr = new LargeShardConfirmReq{single_shard_bytes, rk, rn, rdir, false};
            SendMessageW(hwnd_, WM_APP_CONFIRM_LARGE_SHARD, 0, reinterpret_cast<LPARAM>(cr));
            bool ok = cr->proceed;
            delete cr;
            return ok;
        };

        begin_worker([this, req = std::move(req)]() {
            SplitResult res;
            Status st = split_archive(req, res, [this](const ProgressInfo& pi) {
                if (cancel_flag_) return false;
                auto* pm = new ProgressMsg{pi.stage, pi.percent};
                if (!PostMessageW(hwnd_, WM_APP_PROGRESS, 0, reinterpret_cast<LPARAM>(pm))) delete pm;
                return true;
            });

            auto* wr = new WorkerResult();
            wr->ok = st.ok();
            if (st.ok()) {
                wr->message = L"分片打包完成！已生成 " + std::to_wstring(res.shard_files.size())
                    + L" 个分片文件 (每片约 " + format_size_human(res.shard_size_each) + L")。";
                if (!res.single_key_file.empty()) {
                    wr->message += L" 密钥文件：" + res.single_key_file;
                }
                if (!res.key_shard_files.empty()) {
                    wr->message += L" 已生成 " + std::to_wstring(res.key_shard_files.size()) + L" 个密钥分片。";
                }
                wr->open_folder_path = req.output_dir;
            } else {
                wr->message = utf8_to_wide(st.message);
            }
            PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
        });
    }

    void start_restore_worker() {
        if (busy_) return;
        int sel = static_cast<int>(SendMessageW(h_rst_group_list_, LB_GETCURSEL, 0, 0));
        if (sel < 0 || sel >= static_cast<int>(rst_groups_.size())) {
            set_status(L"请先扫描并选择一个分片归档。", true);
            return;
        }
        const auto& grp = rst_groups_[sel];
        if (!grp.can_restore()) {
            set_status(L"当前归档的有效分片数量不足，无法恢复。", true);
            return;
        }

        RestoreRequest req;
        for (const auto& e : grp.entries) {
            if (e.checksum_ok) req.shard_paths.push_back(e.path);
        }
        req.output_dir = get_edit_text(h_rst_outdir_);
        if (req.output_dir.empty()) {
            set_status(L"请指定恢复输出目录。", true);
            return;
        }

        if (grp.encrypt_mode == EncryptMode::Password) {
            std::wstring pwd = get_edit_text(h_rst_pass_);
            if (pwd.empty()) {
                set_status(L"该归档采用密码加密，请输入密码。", true);
                return;
            }
            req.password_utf8 = wide_to_utf8(pwd);
            set_edit_text(h_rst_pass_, L"");
        } else if (grp.encrypt_mode == EncryptMode::SingleKeyFile) {
            req.key_file_path = get_edit_text(h_rst_keyfile_);
            if (req.key_file_path.empty()) {
                set_status(L"该归档采用单一密钥文件加密，请选择 .ssskey 文件。", true);
                return;
            }
        } else if (grp.encrypt_mode == EncryptMode::ShardedKeyFile) {
            req.key_file_path = get_edit_text(h_rst_keyfile_);
            std::wstring ks_seed = get_edit_text(h_rst_keyshards_);
            if (req.key_file_path.empty() && ks_seed.empty()) {
                set_status(L"请选择重建后的 .ssskey 文件，或选择 .ssskey.* 密钥分片所在目录。", true);
                return;
            }
            if (req.key_file_path.empty()) {
                std::vector<DiscoveredKeyGroup> kgrps;
                if (discover_key_shards_in_path(ks_seed, kgrps).ok() && !kgrps.empty()) {
                    for (const auto& kg : kgrps) {
                        if (kg.key_set_id == grp.key_set_id && kg.can_restore()) {
                            req.key_shard_paths = kg.valid_paths;
                            break;
                        }
                    }
                }
                if (req.key_shard_paths.empty()) {
                    set_status(L"未能找到与该归档匹配的足够 .ssskey.* 密钥分片。", true);
                    return;
                }
            }
        }

        begin_worker([this, req = std::move(req)]() {
            RestoreResult res;
            Status st = restore_archive(req, res, [this](const ProgressInfo& pi) {
                auto* pm = new ProgressMsg{pi.stage, pi.percent};
                if (!PostMessageW(hwnd_, WM_APP_PROGRESS, 0, reinterpret_cast<LPARAM>(pm))) delete pm;
                return true;
            });

            auto* wr = new WorkerResult();
            wr->ok = st.ok();
            if (st.ok()) {
                wr->message = L"重建成功！已恢复「" + res.restored_name + L"」到 " + res.output_dir
                    + L" (使用 " + std::to_wstring(res.used_shard_indices.size()) + L"/" + std::to_wstring(res.n_total) + L" 片)。";
                wr->open_folder_path = res.output_dir;
            } else {
                wr->message = utf8_to_wide(st.message);
            }
            PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
        });
    }

    void start_verify_worker() {
        std::wstring seed = get_edit_text(h_rst_seed_);
        if (seed.empty()) {
            set_status(L"请先选择目录或分片文件再校验。", true);
            return;
        }
        begin_worker([this, seed]() {
            std::vector<DiscoveredArchiveGroup> groups;
            Status st = discover_shards_in_path(seed, groups);
            auto* wr = new WorkerResult();
            wr->is_verify_only = true;
            wr->ok = st.ok();
            if (st.ok() && !groups.empty()) {
                const auto& g = groups[0];
                wr->message = L"校验完成：归档「" + utf8_to_wide(g.archive_name_utf8) + L"」共 "
                    + std::to_wstring(g.valid_indices.size()) + L"/" + std::to_wstring(g.n_total) + L" 片 SHA-256 校验通过"
                    + (g.corrupted_indices.empty() ? L"，无损坏分片。" : (L"，检测到 " + std::to_wstring(g.corrupted_indices.size()) + L" 片损坏！"));
            } else {
                wr->message = utf8_to_wide(st.ok() ? "未找到可校验的分片。" : st.message);
                wr->ok = false;
            }
            PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
        });
    }

    void start_key_restore_worker() {
        if (busy_) return;
        int sel = static_cast<int>(SendMessageW(h_krst_group_list_, LB_GETCURSEL, 0, 0));
        if (sel < 0 || sel >= static_cast<int>(krst_groups_.size())) {
            set_status(L"请先扫描并选择一组密钥分片。", true);
            return;
        }
        const auto& grp = krst_groups_[sel];
        if (!grp.can_restore()) {
            set_status(L"密钥分片数量不足，无法重建。", true);
            return;
        }
        std::wstring out_path = get_edit_text(h_krst_out_);
        if (out_path.empty()) {
            set_status(L"请指定重建后的 .ssskey 保存路径。", true);
            return;
        }

        KeyRestoreRequest req;
        req.key_shard_paths = grp.valid_paths;
        req.output_key_path = out_path;
        req.expected_key_set_id = grp.key_set_id;
        req.check_expected_key_set_id = true;

        begin_worker([this, req = std::move(req)]() {
            KeyRestoreResult res;
            Status st = restore_key_shards(req, res, [this](const ProgressInfo& pi) {
                auto* pm = new ProgressMsg{pi.stage, pi.percent};
                if (!PostMessageW(hwnd_, WM_APP_PROGRESS, 0, reinterpret_cast<LPARAM>(pm))) delete pm;
                return true;
            });

            auto* wr = new WorkerResult();
            wr->is_key_restore = true;
            wr->ok = st.ok();
            if (st.ok()) {
                wr->message = L"密钥独立重建成功 (" + std::to_wstring(res.kk_used) + L"-of-" + std::to_wstring(res.nk_total)
                    + L")！已保存至：" + res.output_key_path;
                fs::path p(res.output_key_path);
                wr->open_folder_path = p.parent_path().wstring();
            } else {
                wr->message = utf8_to_wide(st.message);
            }
            PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
        });
    }

    void begin_worker(std::function<void()> fn) {
        if (worker_thread_.joinable()) worker_thread_.join();
        busy_ = true;
        cancel_flag_ = false;
        progress_pct_ = 0;
        EnableWindow(h_split_run_, FALSE);
        EnableWindow(h_rst_btn_run_, FALSE);
        EnableWindow(h_krst_btn_run_, FALSE);
        set_status(L"正在处理，请稍候...");
        worker_thread_ = std::thread(std::move(fn));
    }

    void on_worker_done(WorkerResult* wr) {
        std::unique_ptr<WorkerResult> guard(wr);
        if (worker_thread_.joinable()) worker_thread_.join();
        busy_ = false;
        EnableWindow(h_split_run_, TRUE);
        EnableWindow(h_rst_btn_run_, TRUE);
        EnableWindow(h_krst_btn_run_, TRUE);
        progress_pct_ = wr && wr->ok ? 100 : 0;
        if (wr) {
            set_status(wr->message, !wr->ok);
            if (wr->ok && !wr->open_folder_path.empty()) {
                open_folder_in_explorer(wr->open_folder_path);
            }
        }
    }

    void paint_window(HDC hdc) {
        RECT rc{};
        GetClientRect(hwnd_, &rc);

        // 1. Pure white background
        FillRectColor(hdc, rc, Palette::Bg);

        // 2. Top Header (0..54)
        RECT hdr{0, 0, rc.right, S(54)};
        FillRectColor(hdc, hdr, Palette::Bg);
        RECT hdr_line{0, S(53), rc.right, S(54)};
        FillRectColor(hdc, hdr_line, Palette::Divider);

        // App icon
        if (icon_app_) {
            DrawIconEx(hdc, S(24), S(12), icon_app_, S(28), S(28), 0, nullptr, DI_NORMAL);
        }

        SetBkMode(hdc, TRANSPARENT);
        HGDIOBJ old_f = SelectObject(hdc, font_title_);
        SetTextColor(hdc, Palette::Dark);
        RECT t_brand{S(60), S(10), S(200), S(42)};
        DrawTextW(hdc, L"SSStorage", -1, &t_brand, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        // 3. Tab bar bottom divider + crisp blue 2px active tab indicator
        RECT tab_line{0, S(92), rc.right, S(93)};
        FillRectColor(hdc, tab_line, Palette::Divider);

        int tab_x = (active_tab_ == InitialTab::Split) ? 24
                  : (active_tab_ == InitialTab::Restore) ? 140 : 256;
        RECT tab_ind{0, S(90), 0, S(93)};
        tab_ind.left = S(tab_x + 6);
        tab_ind.right = S(tab_x + 104);
        FillRectColor(hdc, tab_ind, Palette::Blue);

        // 4. Horizontal dividers inside Split tab & bottom status bar
        if (active_tab_ == InitialTab::Split) {
            RECT d1{S(24), S(532), S(536), S(533)};
            FillRectColor(hdc, d1, Palette::Divider);
        }

        // Minimalist K-of-N visual shard strip on Split tab (left/right aligned with file listbox)
        if (active_tab_ == InitialTab::Split) {
            uint8_t k = parse_u8_clamped(get_edit_text(h_split_k_), 3, 1, 255);
            uint8_t n = parse_u8_clamped(get_edit_text(h_split_n_), 5, 1, 255);
            if (n < k) n = k;
            RECT strip_bg{S(24), S(506), S(536), S(528)};
            FillRectColor(hdc, strip_bg, Palette::Bg);

            int bar_left = S(24);
            int bar_top = S(510);
            int bar_w = S(512);
            int bar_h = S(12);
            int visible_n = std::min<int>(n, 40);
            int gap = visible_n > 20 ? 1 : 3;
            int cell_w = std::max(2, (bar_w - (visible_n - 1) * S(gap)) / visible_n);
            int actual_k = (n <= 40) ? k : std::max(1, (k * visible_n) / n);

            for (int i = 0; i < visible_n; ++i) {
                RECT cell{bar_left + i * (cell_w + S(gap)), bar_top,
                          bar_left + i * (cell_w + S(gap)) + cell_w, bar_top + bar_h};
                if (i < actual_k) {
                    FillRectColor(hdc, cell, Palette::Dark);
                } else {
                    FillRectColor(hdc, cell, Palette::Bg);
                    DrawBorderRect(hdc, cell, Palette::Dark, 1);
                }
            }
        }

        // 5. Bottom Status & Progress Bar (772..840)
        RECT bot_line{0, S(772), rc.right, S(773)};
        FillRectColor(hdc, bot_line, Palette::Divider);

        // Crisp flat progress bar
        RECT pb_bg{S(24), S(784), S(536), S(792)};
        FillRectColor(hdc, pb_bg, Palette::Surface);
        if (progress_pct_ > 0) {
            RECT pb_fill = pb_bg;
            pb_fill.right = pb_fill.left + MulDiv(pb_bg.right - pb_bg.left, progress_pct_, 100);
            FillRectColor(hdc, pb_fill, Palette::Blue);
        }
        DrawBorderRect(hdc, pb_bg, Palette::Border, 1);

        // Status text
        SelectObject(hdc, font_ui_);
        SetTextColor(hdc, status_is_error_ ? Palette::Red : Palette::Text);
        RECT st_rc{S(24), S(802), S(536), S(832)};
        DrawTextW(hdc, status_text_.c_str(), -1, &st_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        if (old_f) SelectObject(hdc, old_f);
    }

    LRESULT wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
            case WM_CREATE:
                dpi_ = GetDpiForWindow(hwnd);
                if (!dpi_) dpi_ = GetDpiForSystem();
                build_controls();
                return 0;

            case WM_ERASEBKGND:
                return 1;

            case WM_PAINT: {
                PAINTSTRUCT ps{};
                HDC hdc = BeginPaint(hwnd, &ps);
                paint_window(hdc);
                EndPaint(hwnd, &ps);
                return 0;
            }

            case WM_CTLCOLORSTATIC: {
                HDC hdc = reinterpret_cast<HDC>(wp);
                HWND ctl = reinterpret_cast<HWND>(lp);
                if (ctl == h_rst_info_ || ctl == h_krst_info_) {
                    SetTextColor(hdc, Palette::Dark);
                    SetBkColor(hdc, Palette::Surface);
                    return reinterpret_cast<LRESULT>(brush_surface_);
                }
                if (ctl == h_split_chk_also_) {
                    SetTextColor(hdc, Palette::Text);
                    SetBkColor(hdc, Palette::Bg);
                    return reinterpret_cast<LRESULT>(brush_bg_);
                }
                SetTextColor(hdc, Palette::Text);
                SetBkColor(hdc, Palette::Bg);
                return reinterpret_cast<LRESULT>(brush_bg_);
            }

            case WM_CTLCOLOREDIT:
            case WM_CTLCOLORLISTBOX: {
                HDC hdc = reinterpret_cast<HDC>(wp);
                SetTextColor(hdc, Palette::Text);
                SetBkColor(hdc, Palette::Bg);
                return reinterpret_cast<LRESULT>(brush_bg_);
            }

            case WM_MEASUREITEM: {
                auto* mis = reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
                if (mis && mis->CtlType == ODT_BUTTON) {
                    mis->itemHeight = S(30);
                }
                return TRUE;
            }

            case WM_DRAWITEM: {
                auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
                if (dis && dis->CtlType == ODT_BUTTON) {
                    if (dis->CtlID >= 0 && static_cast<size_t>(dis->CtlID) < btn_states_.size()) {
                        draw_flat_button(*dis, btn_states_[dis->CtlID], font_ui_);
                        return TRUE;
                    }
                }
                break;
            }

            case WM_COMMAND: {
                const int id = LOWORD(wp);
                const int code = HIWORD(wp);

                // Header buttons
                if (id == IDC_BTN_ABOUT && code == BN_CLICKED) {
#ifdef _WIN64
                    const wchar_t* arch_str = L"x64 (64-bit)";
#else
                    const wchar_t* arch_str = L"x86 (32-bit)";
#endif
                    show_about_dialog(hwnd_, dpi_, utf8_to_wide(kVersionString), arch_str);
                    return 0;
                }
#ifndef SSS_PORTABLE
                if (id == IDC_BTN_SHELL_MENU && code == BN_CLICKED) {
                    bool inst = is_context_menu_installed();
                    if (request_elevated_shell_change(!inst)) {
                        update_shell_menu_button();
                        set_status(!inst ? L"已成功为所有用户注册 Windows 右键菜单 (HKLM)。"
                                         : L"已成功卸载全局 Windows 右键菜单。");
                    } else {
                        set_status(L"未更改右键菜单（可能取消了管理员授权）。", true);
                    }
                    return 0;
                }
#endif

                // Tabs
                if (id == IDC_TAB_SPLIT && code == BN_CLICKED) { switch_tab(InitialTab::Split); return 0; }
                if (id == IDC_TAB_RESTORE && code == BN_CLICKED) { switch_tab(InitialTab::Restore); return 0; }
                if (id == IDC_TAB_KEYRESTORE && code == BN_CLICKED) { switch_tab(InitialTab::KeyRestore); return 0; }

                // Split tab
                if (id == IDC_SPLIT_ADD_FILES && code == BN_CLICKED) {
                    std::wstring multi = pick_open_files_dialog(hwnd_, L"选择要分片打包的文件");
                    size_t pos = 0;
                    while (pos < multi.size()) {
                        size_t z = multi.find(L'\0', pos);
                        if (z == std::wstring::npos) z = multi.size();
                        if (z > pos) add_split_input(multi.substr(pos, z - pos));
                        pos = z + 1;
                    }
                    return 0;
                }
                if (id == IDC_SPLIT_ADD_FOLDER && code == BN_CLICKED) {
                    std::wstring dir = pick_folder_dialog(hwnd_, L"选择要分片打包的文件夹");
                    if (!dir.empty()) add_split_input(dir);
                    return 0;
                }
                if (id == IDC_SPLIT_REMOVE && code == BN_CLICKED) {
                    int sel = static_cast<int>(SendMessageW(h_split_list_, LB_GETCURSEL, 0, 0));
                    if (sel >= 0 && sel < static_cast<int>(split_inputs_.size())) {
                        split_inputs_.erase(split_inputs_.begin() + sel);
                        SendMessageW(h_split_list_, LB_DELETESTRING, sel, 0);
                    }
                    return 0;
                }
                if (id == IDC_SPLIT_CLEAR && code == BN_CLICKED) {
                    split_inputs_.clear();
                    SendMessageW(h_split_list_, LB_RESETCONTENT, 0, 0);
                    return 0;
                }
                if (id == IDC_SPLIT_OUTDIR_BROWSE && code == BN_CLICKED) {
                    std::wstring d = pick_folder_dialog(hwnd_, L"选择分片文件输出目录");
                    if (!d.empty()) set_edit_text(h_split_outdir_, d);
                    return 0;
                }
                if (id == IDC_SPLIT_PRESET && code == CBN_SELCHANGE) {
                    int sel = static_cast<int>(SendMessageW(h_split_preset_, CB_GETCURSEL, 0, 0));
                    if (sel >= 0 && sel < kPresetCount) {
                        set_edit_text(h_split_k_, std::to_wstring(kPresets[sel].k));
                        set_edit_text(h_split_n_, std::to_wstring(kPresets[sel].n));
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    }
                    return 0;
                }
                if ((id == IDC_SPLIT_EDIT_K || id == IDC_SPLIT_EDIT_N) &&
                    (code == CBN_EDITCHANGE || code == CBN_SELCHANGE)) {
                    sync_preset_from_kn();
                    InvalidateRect(hwnd_, nullptr, FALSE);
                    return 0;
                }
                if (id == IDC_SPLIT_ENCMODE && code == CBN_SELCHANGE) {
                    update_split_dynamic_ui();
                    return 0;
                }
                if (id == IDC_SPLIT_KEYFILE_BR && code == BN_CLICKED) {
                    COMDLG_FILTERSPEC flt[] = {{L"SSStorage 密钥文件 (*.ssskey)", L"*.ssskey"}};
                    std::wstring f = pick_save_file_dialog(hwnd_, L"保存单一密钥文件",
                                                           L"archive.ssskey", L"ssskey", flt, 1);
                    if (!f.empty()) set_edit_text(h_split_keyfile_, f);
                    return 0;
                }
                if (id == IDC_SPLIT_KEYSHARDS_BR && code == BN_CLICKED) {
                    std::wstring d = pick_folder_dialog(hwnd_, L"选择密钥分片输出目录");
                    if (!d.empty()) set_edit_text(h_split_keydir_, d);
                    return 0;
                }
                if (id == IDC_SPLIT_RUN && code == BN_CLICKED) {
                    start_split_worker();
                    return 0;
                }

                // Restore tab
                if (id == IDC_RST_SCAN_DIR && code == BN_CLICKED) {
                    std::wstring s = get_edit_text(h_rst_seed_);
                    if (s.empty()) {
                        s = pick_folder_dialog(hwnd_, L"选择包含 *.sss 分片的文件夹");
                        if (s.empty()) return 0;
                        set_edit_text(h_rst_seed_, s);
                    }
                    scan_restore_path(s);
                    return 0;
                }
                if (id == IDC_RST_ADD_SHARDS && code == BN_CLICKED) {
                    COMDLG_FILTERSPEC flt[] = {{L"SSStorage 分片 (*.sss*)", L"*.sss;*.sss.*"}, {L"所有文件 (*.*)", L"*.*"}};
                    std::wstring multi = pick_open_files_dialog(hwnd_, L"添加 .sss 分片文件", flt, 2);
                    std::vector<std::wstring> files;
                    size_t pos = 0;
                    while (pos < multi.size()) {
                        size_t z = multi.find(L'\0', pos);
                        if (z == std::wstring::npos) z = multi.size();
                        if (z > pos) files.push_back(multi.substr(pos, z - pos));
                        pos = z + 1;
                    }
                    if (!files.empty()) {
                        set_edit_text(h_rst_seed_, files[0]);
                        std::vector<DiscoveredArchiveGroup> groups;
                        if (discover_shards_from_files(files, groups).ok()) {
                            rst_groups_ = std::move(groups);
                            SendMessageW(h_rst_group_list_, LB_RESETCONTENT, 0, 0);
                            for (const auto& g : rst_groups_) {
                                std::wstring line = utf8_to_wide(g.archive_name_utf8)
                                    + L"   |   " + std::to_wstring(g.k_threshold) + L"-of-" + std::to_wstring(g.n_total)
                                    + L"   |   有效 " + std::to_wstring(g.valid_indices.size()) + L"/" + std::to_wstring(g.n_total)
                                    + (g.can_restore() ? L" [可恢复]" : L" [分片不足]");
                                SendMessageW(h_rst_group_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
                            }
                            SendMessageW(h_rst_group_list_, LB_SETCURSEL, 0, 0);
                            update_restore_selection_info();
                        }
                    }
                    return 0;
                }
                if (id == IDC_RST_CLEAR && code == BN_CLICKED) {
                    set_edit_text(h_rst_seed_, L"");
                    rst_groups_.clear();
                    SendMessageW(h_rst_group_list_, LB_RESETCONTENT, 0, 0);
                    SetWindowTextW(h_rst_info_, L"尚未扫描到分片文件。");
                    update_restore_credential_visibility();
                    return 0;
                }
                if (id == IDC_RST_GROUP_LIST && code == LBN_SELCHANGE) {
                    update_restore_selection_info();
                    return 0;
                }
                if (id == IDC_RST_BTN_VERIFY && code == BN_CLICKED) {
                    start_verify_worker();
                    return 0;
                }
                if (id == IDC_RST_KEYFILE_BR && code == BN_CLICKED) {
                    COMDLG_FILTERSPEC flt[] = {
                        {L"SSStorage 密钥文件 (*.ssskey;*.ssskey.*)", L"*.ssskey;*.ssskey.*"},
                        {L"所有文件 (*.*)", L"*.*"}
                    };
                    std::wstring f = pick_open_file_dialog(hwnd_, L"选择 .ssskey 密钥文件", flt, 2);
                    if (!f.empty()) set_edit_text(h_rst_keyfile_, f);
                    return 0;
                }
                if (id == IDC_RST_KEYSHARDS_BR && code == BN_CLICKED) {
                    std::wstring d = pick_folder_dialog(hwnd_, L"选择 .ssskey.* 密钥分片所在目录");
                    if (!d.empty()) set_edit_text(h_rst_keyshards_, d);
                    return 0;
                }
                if (id == IDC_RST_OUTDIR_BR && code == BN_CLICKED) {
                    std::wstring d = pick_folder_dialog(hwnd_, L"选择重建输出目录");
                    if (!d.empty()) set_edit_text(h_rst_outdir_, d);
                    return 0;
                }
                if (id == IDC_RST_BTN_RESTORE && code == BN_CLICKED) {
                    start_restore_worker();
                    return 0;
                }

                // Key Restore tab
                if (id == IDC_KRST_SCAN_DIR && code == BN_CLICKED) {
                    std::wstring s = get_edit_text(h_krst_seed_);
                    if (s.empty()) {
                        s = pick_folder_dialog(hwnd_, L"选择包含 *.ssskey.* 密钥分片的目录");
                        if (s.empty()) return 0;
                        set_edit_text(h_krst_seed_, s);
                    }
                    scan_keyrestore_path(s);
                    return 0;
                }
                if (id == IDC_KRST_ADD_KEYS && code == BN_CLICKED) {
                    COMDLG_FILTERSPEC flt[] = {{L"SSStorage 密钥分片 (*.ssskey.*)", L"*.ssskey.*"}, {L"所有文件 (*.*)", L"*.*"}};
                    std::wstring f = pick_open_file_dialog(hwnd_, L"选择一个 .ssskey.* 密钥分片以自动检索同目录分片", flt, 2);
                    if (!f.empty()) {
                        set_edit_text(h_krst_seed_, f);
                        scan_keyrestore_path(f);
                    }
                    return 0;
                }
                if (id == IDC_KRST_CLEAR && code == BN_CLICKED) {
                    set_edit_text(h_krst_seed_, L"");
                    krst_groups_.clear();
                    SendMessageW(h_krst_group_list_, LB_RESETCONTENT, 0, 0);
                    SetWindowTextW(h_krst_info_, L"尚未扫描到密钥分片 (.ssskey.001 ...)。");
                    return 0;
                }
                if (id == IDC_KRST_OUT_BR && code == BN_CLICKED) {
                    COMDLG_FILTERSPEC flt[] = {{L"SSStorage 密钥文件 (*.ssskey)", L"*.ssskey"}};
                    std::wstring f = pick_save_file_dialog(hwnd_, L"保存重建后的密钥文件",
                                                           L"restored.ssskey", L"ssskey", flt, 1);
                    if (!f.empty()) set_edit_text(h_krst_out_, f);
                    return 0;
                }
                if (id == IDC_KRST_BTN_RUN && code == BN_CLICKED) {
                    start_key_restore_worker();
                    return 0;
                }
                break;
            }

            case WM_DROPFILES: {
                HDROP hDrop = reinterpret_cast<HDROP>(wp);
                UINT cnt = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
                for (UINT i = 0; i < cnt; ++i) {
                    wchar_t buf[MAX_PATH * 2]{};
                    DragQueryFileW(hDrop, i, buf, static_cast<UINT>(std::size(buf)));
                    if (active_tab_ == InitialTab::Split) {
                        add_split_input(buf);
                    } else if (active_tab_ == InitialTab::Restore) {
                        switch_tab(InitialTab::Restore);
                        set_edit_text(h_rst_seed_, buf);
                        scan_restore_path(buf);
                    } else if (active_tab_ == InitialTab::KeyRestore) {
                        set_edit_text(h_krst_seed_, buf);
                        scan_keyrestore_path(buf);
                    }
                }
                DragFinish(hDrop);
                return 0;
            }

            case WM_APP_PROGRESS: {
                std::unique_ptr<ProgressMsg> pm(reinterpret_cast<ProgressMsg*>(lp));
                if (pm) {
                    progress_pct_ = pm->percent;
                    set_status(pm->stage.empty() ? L"正在处理..." : pm->stage, false);
                }
                return 0;
            }

            case WM_APP_DONE: {
                on_worker_done(reinterpret_cast<WorkerResult*>(lp));
                return 0;
            }

            case WM_APP_CONFIRM_LARGE_SHARD: {
                auto* cr = reinterpret_cast<LargeShardConfirmReq*>(lp);
                if (!cr) return 0;
                std::wstring msg = L"检测到单个分片文件大小为 " + format_size_human(cr->single_shard_bytes)
                    + L"，已超过 4 GB（当前分片方案 " + std::to_wstring(cr->k) + L" / " + std::to_wstring(cr->n)
                    + L"）。\r\n\r\n"
                    + L"单片超过 4 GB 可能无法保存到 FAT32 存储设备，且重建时内存占用较大。\r\n"
                    + L"是否仍继续分片？\r\n（如选择「否」，可调整分片方案后重试，例如调小最小恢复数）";
                set_status(L"单片超过 4 GB，等待用户确认...");
                int rc = MessageBoxW(hwnd_, msg.c_str(), L"单分片文件超过 4 GB 提示",
                                     MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2);
                cr->proceed = (rc == IDYES);
                return 0;
            }

            case WM_CLOSE:
                cancel_flag_ = true;
                if (worker_thread_.joinable()) worker_thread_.join();
                DestroyWindow(hwnd);
                return 0;

            case WM_DESTROY:
                if (font_ui_) DeleteObject(font_ui_);
                if (font_bold_) DeleteObject(font_bold_);
                if (font_title_) DeleteObject(font_title_);
                if (font_mono_) DeleteObject(font_mono_);
                if (brush_bg_) DeleteObject(brush_bg_);
                if (brush_surface_) DeleteObject(brush_surface_);
                PostQuitMessage(0);
                return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
};

int run_gui_window(HINSTANCE hinst, const LaunchArgs& args) {
    MainWindow app(hinst, args);
    return app.run(SW_SHOWNORMAL);
}

} // namespace sss::gui
