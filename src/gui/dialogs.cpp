#include "dialogs.hpp"
#include "theme.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>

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
    } else {
        // Secondary: crisp black-and-white flat bordered button
        bg = disabled ? Palette::Surface : (state.hovered || state.pressed ? Palette::SurfaceHover : Palette::Bg);
        border = disabled ? Palette::Border : (state.hovered ? Palette::Dark : RGB(170, 170, 176));
        fg = disabled ? Palette::Muted : Palette::Text;
    }

    FillRectColor(hdc, rc, bg);
    DrawBorderRect(hdc, rc, border, 1);

    if (dis.itemState & ODS_FOCUS) {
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

} // namespace sss::gui
