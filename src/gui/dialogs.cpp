#include "dialogs.hpp"
#include "i18n.hpp"
#include "theme.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <uxtheme.h>

#include <algorithm>

namespace sss::gui {

void ensure_com_initialized() {
    static bool done = false;
    if (!done) {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        done = true;
    }
}

namespace {

void setup_dialog_options(IFileDialog* dlg, DWORD extra_opts,
                          const COMDLG_FILTERSPEC* filters, UINT filter_count) {
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | extra_opts);
    if (filters && filter_count > 0) {
        dlg->SetFileTypes(filter_count, filters);
        dlg->SetFileTypeIndex(1);
    }
}

std::wstring get_item_path(IShellItem* item) {
    if (!item) return {};
    PWSTR p = nullptr;
    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
        std::wstring res(p);
        CoTaskMemFree(p);
        return res;
    }
    return {};
}

} // namespace

std::wstring pick_open_files_dialog(HWND owner, const wchar_t* title,
                                    const COMDLG_FILTERSPEC* filters, UINT filter_count) {
    ensure_com_initialized();
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg) {
        return {};
    }
    if (title) dlg->SetTitle(title);
    setup_dialog_options(dlg, FOS_ALLOWMULTISELECT | FOS_FILEMUSTEXIST, filters, filter_count);

    std::wstring result;
    if (SUCCEEDED(dlg->Show(owner))) {
        IShellItemArray* items = nullptr;
        if (SUCCEEDED(dlg->GetResults(&items)) && items) {
            DWORD count = 0;
            items->GetCount(&count);
            // Build Windows double-null-delimited buffer for multi-select (or single string if count==1)
            for (DWORD i = 0; i < count; ++i) {
                IShellItem* it = nullptr;
                if (SUCCEEDED(items->GetItemAt(i, &it)) && it) {
                    std::wstring p = get_item_path(it);
                    if (!p.empty()) {
                        result.append(p);
                        result.push_back(L'\0');
                    }
                    it->Release();
                }
            }
            items->Release();
        }
    }
    dlg->Release();
    return result;
}

std::wstring pick_open_file_dialog(HWND owner, const wchar_t* title,
                                   const COMDLG_FILTERSPEC* filters, UINT filter_count) {
    ensure_com_initialized();
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg) {
        return {};
    }
    if (title) dlg->SetTitle(title);
    setup_dialog_options(dlg, FOS_FILEMUSTEXIST, filters, filter_count);

    std::wstring result;
    if (SUCCEEDED(dlg->Show(owner))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            result = get_item_path(item);
            item->Release();
        }
    }
    dlg->Release();
    return result;
}

std::wstring pick_folder_dialog(HWND owner, const wchar_t* title) {
    ensure_com_initialized();
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg) {
        return {};
    }
    if (title) dlg->SetTitle(title);
    setup_dialog_options(dlg, FOS_PICKFOLDERS, nullptr, 0);

    std::wstring result;
    if (SUCCEEDED(dlg->Show(owner))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            result = get_item_path(item);
            item->Release();
        }
    }
    dlg->Release();
    return result;
}

std::wstring pick_save_file_dialog(HWND owner, const wchar_t* title,
                                   const wchar_t* default_name, const wchar_t* default_ext,
                                   const COMDLG_FILTERSPEC* filters, UINT filter_count) {
    ensure_com_initialized();
    IFileSaveDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dlg))) || !dlg) {
        return {};
    }
    if (title) dlg->SetTitle(title);
    if (default_ext) dlg->SetDefaultExtension(default_ext);
    setup_dialog_options(dlg, FOS_OVERWRITEPROMPT, filters, filter_count);
    if (default_name) dlg->SetFileName(default_name);

    std::wstring result;
    if (SUCCEEDED(dlg->Show(owner))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            result = get_item_path(item);
            item->Release();
        }
    }
    dlg->Release();
    return result;
}

void open_folder_in_explorer(const std::wstring& path) {
    if (path.empty()) return;
    ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

std::wstring get_edit_text(HWND edit) {
    if (!edit) return {};
    int len = GetWindowTextLengthW(edit);
    if (len <= 0) return {};
    std::wstring s(static_cast<size_t>(len), L'\0');
    GetWindowTextW(edit, s.data(), len + 1);
    return s;
}

void set_edit_text(HWND edit, const std::wstring& text) {
    if (edit) SetWindowTextW(edit, text.c_str());
}

uint8_t parse_u8_clamped(const std::wstring& s, uint8_t fallback, uint8_t lo, uint8_t hi) {
    try {
        int v = std::stoi(s);
        if (v < lo) return lo;
        if (v > hi) return hi;
        return static_cast<uint8_t>(v);
    } catch (...) {
        return fallback;
    }
}

void draw_flat_button(const DRAWITEMSTRUCT& dis, const FlatButtonState& state, HFONT font) {
    HDC hdc = dis.hDC;
    RECT rc = dis.rcItem;
    const bool disabled = (dis.itemState & ODS_DISABLED) != 0;

    COLORREF bg = Palette::Bg;
    COLORREF border = Palette::Border;
    COLORREF fg = Palette::Text;

    bool draw_border = true;
    if (state.style == FlatBtnStyle::Primary) {
        bg = disabled ? RGB(180, 198, 245) : (state.hovered || state.pressed ? Palette::BlueHover : Palette::Blue);
        border = bg;
        fg = Palette::Bg;
    } else if (state.style == FlatBtnStyle::Dark) {
        bg = disabled ? RGB(140, 140, 146) : (state.hovered || state.pressed ? RGB(45, 45, 52) : Palette::Dark);
        border = bg;
        fg = Palette::Bg;
    } else if (state.style == FlatBtnStyle::Danger) {
        bg = state.hovered ? Palette::RedSoft : Palette::Bg;
        border = disabled ? Palette::Border : Palette::Red;
        fg = disabled ? Palette::Muted : Palette::Red;
    } else if (state.style == FlatBtnStyle::Ghost) {
        bg = state.hovered ? Palette::SurfaceHover : Palette::Bg;
        border = state.hovered ? Palette::Dark : Palette::Border;
        fg = disabled ? Palette::Muted : Palette::Text;
    } else if (state.style == FlatBtnStyle::TextHover) {
        bg = disabled ? Palette::Bg
                        : (state.pressed ? RGB(232, 232, 236)
                                         : (state.hovered ? RGB(242, 242, 244) : Palette::Bg));
        fg = disabled ? Palette::Muted : RGB(64, 64, 64); // 75% black + 25% white
        draw_border = false;
    } else {
        // Secondary: crisp black-and-white flat bordered button
        bg = disabled ? Palette::Surface : (state.hovered || state.pressed ? Palette::SurfaceHover : Palette::Bg);
        border = disabled ? Palette::Border : (state.hovered ? Palette::Dark : RGB(170, 170, 176));
        fg = disabled ? Palette::Muted : Palette::Text;
    }

    FillRectColor(hdc, rc, bg);
    if (draw_border) {
        DrawBorderRect(hdc, rc, border, 1);
    }

    if (draw_border && (dis.itemState & ODS_FOCUS)) {
        RECT fr = rc;
        InflateRect(&fr, -3, -3);
        DrawBorderRect(hdc, fr, (state.style == FlatBtnStyle::Primary || state.style == FlatBtnStyle::Dark)
                                   ? RGB(255, 255, 255) : Palette::Dark, 1);
    }

    wchar_t label[128]{};
    GetWindowTextW(dis.hwndItem, label, 128);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    HGDIOBJ old_font = font ? SelectObject(hdc, font) : nullptr;
    DrawTextW(hdc, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (old_font) SelectObject(hdc, old_font);
}

namespace {

constexpr const wchar_t* kAboutRepoText = L"bg2foa/SecureShardStorage";
constexpr const wchar_t* kAboutRepoUrl  = L"https://github.com/bg2foa/SecureShardStorage";

struct AboutDlgState {
    HINSTANCE hinst = nullptr;
    HICON icon_app = nullptr;
    UINT dpi = 96;
    std::wstring title;
    std::wstring version;
    std::wstring arch;
    ActiveLang lang = ActiveLang::ZhCN;
    HFONT font_ui = nullptr;
    HFONT font_link = nullptr;
    HFONT font_title = nullptr;
    HBRUSH br_bg = nullptr;
    HBRUSH br_footer = nullptr;
    RECT link_rect{};
    bool btn_hover = false;
    bool link_hover = false;
    bool tracking_mouse = false;
    bool done = false;
    int client_w = 354;

    int S(int px) const { return ScaleDpi(px, dpi); }
};

void draw_outline_primary_button(const DRAWITEMSTRUCT& dis, bool hovered, HFONT font) {
    HDC hdc = dis.hDC;
    RECT rc = dis.rcItem;
    FillRectColor(hdc, rc, hovered ? Palette::BlueSoft : Palette::Bg);
    DrawBorderRect(hdc, rc, Palette::Blue, 1);

    wchar_t label[64]{};
    GetWindowTextW(dis.hwndItem, label, 64);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, Palette::Blue);
    HGDIOBJ old = font ? SelectObject(hdc, font) : nullptr;
    DrawTextW(hdc, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (old) SelectObject(hdc, old);
}

LRESULT CALLBACK AboutWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    AboutDlgState* st = reinterpret_cast<AboutDlgState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            st = static_cast<AboutDlgState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
        case WM_CREATE: {
            if (!st) return -1;
            st->hinst = GetModuleHandleW(nullptr);
            st->dpi = GetDpiForWindow(hwnd);
            if (!st->dpi) st->dpi = 96;
            st->icon_app = LoadIconW(st->hinst, MAKEINTRESOURCEW(101));
            const wchar_t* ui_face = ui_font_family_for_lang(st->lang);
            st->font_ui = CreateFontW(-st->S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                      DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                      CLEARTYPE_QUALITY, DEFAULT_PITCH, ui_face);
            st->font_link = CreateFontW(-st->S(13), 0, 0, 0, FW_NORMAL, FALSE, TRUE, FALSE,
                                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                        CLEARTYPE_QUALITY, DEFAULT_PITCH, ui_face);
            st->font_title = CreateFontW(-st->S(21), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                         CLEARTYPE_QUALITY, DEFAULT_PITCH, ui_face);
            st->br_bg = CreateSolidBrush(Palette::Bg);
            st->br_footer = CreateSolidBrush(Palette::Surface);

            const auto& L10n = get_strings(st->lang);
            int ok_w = 66;
            if (st->font_ui) {
                if (HDC hdc = GetDC(hwnd)) {
                    HGDIOBJ old = SelectObject(hdc, st->font_ui);
                    SIZE sz{};
                    GetTextExtentPoint32W(hdc, L10n.about_ok, static_cast<int>(wcslen(L10n.about_ok)), &sz);
                    if (old) SelectObject(hdc, old);
                    int ok_logical = MulDiv(sz.cx, 96, static_cast<int>(st->dpi ? st->dpi : 96));
                    ok_w = std::max(66, ok_logical + 28);

                    const int tx = st->S(44);
                    const int y3 = st->S(148);
                    SelectObject(hdc, st->font_ui);
                    TEXTMETRICW tm{};
                    GetTextMetricsW(hdc, &tm);
                    SIZE pref_sz{};
                    GetTextExtentPoint32W(hdc, L10n.about_repo_prefix,
                                          static_cast<int>(wcslen(L10n.about_repo_prefix)), &pref_sz);
                    int link_x = tx + pref_sz.cx;
                    SIZE link_sz{};
                    if (st->font_link) SelectObject(hdc, st->font_link);
                    GetTextExtentPoint32W(hdc, kAboutRepoText,
                                          static_cast<int>(wcslen(kAboutRepoText)), &link_sz);
                    if (old) SelectObject(hdc, old);
                    ReleaseDC(hwnd, hdc);

                    int line_h = std::max(static_cast<int>(tm.tmHeight), static_cast<int>(link_sz.cy));
                    st->link_rect = {link_x - 1, y3 - 2, link_x + link_sz.cx + 2, y3 + line_h + 2};
                }
            }
            HWND btn = CreateWindowExW(0, L"BUTTON", L10n.about_ok,
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | BS_DEFPUSHBUTTON,
                                       st->S(st->client_w - 20 - ok_w), st->S(196), st->S(ok_w), st->S(28),
                                       hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDOK)),
                                       st->hinst, nullptr);
            if (btn) {
                SendMessageW(btn, WM_SETFONT, reinterpret_cast<WPARAM>(st->font_ui), TRUE);
                SetWindowTheme(btn, L"", L"");
                SetFocus(btn);
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            FillRectColor(hdc, rc, Palette::Bg);

            if (st) {
                // Subtle light-gray footer band matching reference layout
                RECT ftr{0, st->S(182), rc.right, rc.bottom};
                FillRectColor(hdc, ftr, Palette::Surface);
                RECT div{0, st->S(182), rc.right, st->S(183)};
                FillRectColor(hdc, div, Palette::Border);

                if (st->icon_app) {
                    DrawIconEx(hdc, st->S(24), st->S(20), st->icon_app,
                               st->S(42), st->S(42), 0, nullptr, DI_NORMAL);
                }

                SetBkMode(hdc, TRANSPARENT);
                HGDIOBJ old = SelectObject(hdc, st->font_title);
                SetTextColor(hdc, Palette::Blue);
                RECT tr{st->S(82), st->S(20), rc.right - st->S(20), st->S(62)};
                DrawTextW(hdc, st->title.c_str(), -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                SelectObject(hdc, st->font_ui);
                SetTextColor(hdc, Palette::Text);
                const int tx = st->S(44);
                const auto& L10n = get_strings(st->lang);
                std::wstring lines[3] = {
                    std::wstring(L10n.about_version_prefix) + st->version,
                    std::wstring(L10n.about_arch_prefix) + st->arch,
                    L10n.about_author,
                };
                for (int i = 0; i < 3; ++i) {
                    int y = st->S(74 + i * 24);
                    TextOutW(hdc, tx, y, lines[i].c_str(), static_cast<int>(lines[i].size()));
                }

                // Line 4: GitHub Repository + clickable blue underlined hyperlink
                const int y3 = st->S(148);
                const wchar_t* repo_prefix = L10n.about_repo_prefix;
                SetTextColor(hdc, Palette::Text);
                SelectObject(hdc, st->font_ui);
                TextOutW(hdc, tx, y3, repo_prefix, static_cast<int>(wcslen(repo_prefix)));
                SIZE pref_sz{};
                GetTextExtentPoint32W(hdc, repo_prefix, static_cast<int>(wcslen(repo_prefix)), &pref_sz);
                int link_x = tx + pref_sz.cx;

                SelectObject(hdc, st->font_link ? st->font_link : st->font_ui);
                SetTextColor(hdc, st->link_hover ? Palette::BlueHover : Palette::Blue);
                TextOutW(hdc, link_x, y3, kAboutRepoText, static_cast<int>(wcslen(kAboutRepoText)));

                if (old) SelectObject(hdc, old);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_CTLCOLORBTN: {
            if (st && st->br_footer) {
                return reinterpret_cast<LRESULT>(st->br_footer);
            }
            break;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLOREDIT: {
            if (st && st->br_bg) {
                HDC hdc = reinterpret_cast<HDC>(wp);
                SetTextColor(hdc, Palette::Text);
                SetBkColor(hdc, Palette::Bg);
                return reinterpret_cast<LRESULT>(st->br_bg);
            }
            break;
        }
        case WM_SETCURSOR: {
            if (LOWORD(lp) == HTCLIENT && st) {
                POINT pt{};
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                if (PtInRect(&st->link_rect, pt)) {
                    SetCursor(LoadCursorW(nullptr, IDC_HAND));
                    return TRUE;
                }
            }
            break;
        }
        case WM_MOUSEMOVE: {
            if (st && !st->tracking_mouse) {
                TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&tme);
                st->tracking_mouse = true;
            }
            if (st) {
                POINT pt{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
                bool over_link = PtInRect(&st->link_rect, pt) != FALSE;
                if (over_link != st->link_hover) {
                    st->link_hover = over_link;
                    InvalidateRect(hwnd, &st->link_rect, TRUE);
                }
                HWND btn = GetDlgItem(hwnd, IDOK);
                bool over = false;
                if (btn) {
                    RECT brc{};
                    GetWindowRect(btn, &brc);
                    MapWindowPoints(nullptr, hwnd, reinterpret_cast<POINT*>(&brc), 2);
                    over = PtInRect(&brc, pt) != FALSE;
                }
                if (over != st->btn_hover) {
                    st->btn_hover = over;
                    if (btn) InvalidateRect(btn, nullptr, TRUE);
                }
            }
            break;
        }
        case WM_MOUSELEAVE: {
            if (st) {
                st->tracking_mouse = false;
                if (st->link_hover) {
                    st->link_hover = false;
                    InvalidateRect(hwnd, &st->link_rect, TRUE);
                }
                if (st->btn_hover) {
                    st->btn_hover = false;
                    HWND btn = GetDlgItem(hwnd, IDOK);
                    if (btn) InvalidateRect(btn, nullptr, TRUE);
                }
            }
            break;
        }
        case WM_LBUTTONUP: {
            if (st) {
                POINT pt{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
                if (PtInRect(&st->link_rect, pt)) {
                    ShellExecuteW(hwnd, L"open", kAboutRepoUrl, nullptr, nullptr, SW_SHOWNORMAL);
                    return 0;
                }
            }
            break;
        }
        case WM_MEASUREITEM: {
            auto* mis = reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
            if (mis && mis->CtlType == ODT_BUTTON && st) mis->itemHeight = st->S(28);
            return TRUE;
        }
        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if (dis && dis->CtlType == ODT_BUTTON && dis->CtlID == IDOK && st) {
                draw_outline_primary_button(*dis, st->btn_hover, st->font_ui);
                return TRUE;
            }
            break;
        }
        case WM_COMMAND:
            if (LOWORD(wp) == IDOK) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_KEYDOWN:
            if (wp == VK_ESCAPE || wp == VK_RETURN) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            if (st) {
                st->done = true;
                if (st->font_ui) { DeleteObject(st->font_ui); st->font_ui = nullptr; }
                if (st->font_link) { DeleteObject(st->font_link); st->font_link = nullptr; }
                if (st->font_title) { DeleteObject(st->font_title); st->font_title = nullptr; }
                if (st->br_bg) { DeleteObject(st->br_bg); st->br_bg = nullptr; }
                if (st->br_footer) { DeleteObject(st->br_footer); st->br_footer = nullptr; }
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

void show_about_dialog(HWND owner, UINT dpi, const std::wstring& version, const std::wstring& arch,
                      ActiveLang lang) {
    ensure_com_initialized();
    HINSTANCE hinst = GetModuleHandleW(nullptr);
    const wchar_t* cls = L"SSStorageAboutDlgClass";

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &AboutWndProc;
    wc.hInstance = hinst;
    wc.hIcon = LoadIconW(hinst, MAKEINTRESOURCEW(101));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = cls;
    RegisterClassExW(&wc);

    AboutDlgState st;
    st.dpi = dpi ? dpi : 96;
    st.title = L"SSStorage";
    st.version = version;
    st.arch = arch;
    st.lang = lang;

    const auto& L10n = get_strings(lang);
    const wchar_t* ui_face = ui_font_family_for_lang(lang);
    if (HDC hdc = GetDC(owner)) {
        HFONT tf = CreateFontW(-st.S(21), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH, ui_face);
        if (tf) {
            HGDIOBJ old = SelectObject(hdc, tf);
            SIZE sz{};
            GetTextExtentPoint32W(hdc, L10n.about_title, static_cast<int>(wcslen(L10n.about_title)), &sz);
            if (old) SelectObject(hdc, old);
            DeleteObject(tf);
            int title_logical = MulDiv(sz.cx, 96, static_cast<int>(st.dpi ? st.dpi : 96));
            st.client_w = std::max(354, 82 + title_logical + 24);
        }
        HFONT rf = CreateFontW(-st.S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH, ui_face);
        if (rf) {
            HGDIOBJ old = SelectObject(hdc, rf);
            std::wstring full_repo = std::wstring(L10n.about_repo_prefix) + kAboutRepoText;
            SIZE sz{};
            GetTextExtentPoint32W(hdc, full_repo.c_str(), static_cast<int>(full_repo.size()), &sz);
            if (old) SelectObject(hdc, old);
            DeleteObject(rf);
            int repo_logical = MulDiv(sz.cx, 96, static_cast<int>(st.dpi ? st.dpi : 96));
            st.client_w = std::max(st.client_w, 44 + repo_logical + 24);
        }
        ReleaseDC(owner, hdc);
    }

    RECT win_rc{0, 0, st.S(st.client_w), st.S(238)};
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&win_rc, style, FALSE, WS_EX_DLGMODALFRAME);
    int w = win_rc.right - win_rc.left;
    int h = win_rc.bottom - win_rc.top;

    RECT orc{};
    if (owner && GetWindowRect(owner, &orc)) {
        win_rc.left = orc.left + ((orc.right - orc.left) - w) / 2;
        win_rc.top = orc.top + ((orc.bottom - orc.top) - h) / 2;
    } else {
        RECT wa{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        win_rc.left = wa.left + ((wa.right - wa.left) - w) / 2;
        win_rc.top = wa.top + ((wa.bottom - wa.top) - h) / 2;
    }

    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME, cls, L10n.about_title, style,
                               win_rc.left, win_rc.top, w, h, owner, nullptr, hinst, &st);
    if (!dlg) return;

    if (owner) EnableWindow(owner, FALSE);
    ShowWindow(dlg, SW_SHOWNORMAL);
    UpdateWindow(dlg);

    MSG msg{};
    while (!st.done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (owner) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
}

} // namespace sss::gui
