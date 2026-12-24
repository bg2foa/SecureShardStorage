#include "../core/compress.hpp"
#include "../core/types.hpp"
#include "../gui/i18n.hpp"
#include "../shell/context_menu.hpp"
#include "setup_i18n.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace sss;

namespace {

constexpr int IDR_PACKAGE = 201;

constexpr DWORD kAlgLzms = 0x00000005u;
constexpr int kInfoBlockSize = 1;
constexpr uint8_t kPkgMagic[8] = {'S','S','S','P','K','G','0','1'};

using DecompHandle = void*;
using FnCreateDecomp = BOOL(WINAPI*)(DWORD, PVOID, DecompHandle*);
using FnCloseDecomp  = BOOL(WINAPI*)(DecompHandle);
using FnDecompress   = BOOL(WINAPI*)(DecompHandle, LPCVOID, SIZE_T, PVOID, SIZE_T, PSIZE_T);
using FnSetCompInfo  = BOOL(WINAPI*)(DecompHandle, int, LPCVOID, SIZE_T);

template <typename Fn>
Fn sym(HMODULE m, const char* name) {
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(m, name)));
}

uint32_t get_u32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
uint64_t get_u64(const uint8_t* p) {
    return uint64_t(get_u32(p)) | (uint64_t(get_u32(p + 4)) << 32);
}

bool decompress_lzms(const uint8_t* comp, size_t comp_len, size_t orig_len, std::vector<uint8_t>& out) {
    HMODULE mod = LoadLibraryW(L"cabinet.dll");
    if (!mod) return false;
    auto pCreate = sym<FnCreateDecomp>(mod, "CreateDecompressor");
    auto pClose  = sym<FnCloseDecomp>(mod, "CloseDecompressor");
    auto pDecomp = sym<FnDecompress>(mod, "Decompress");
    auto pSetInfo = sym<FnSetCompInfo>(mod, "SetDecompressorInformation");

    DecompHandle h = nullptr;
    if (!pCreate(kAlgLzms, nullptr, &h)) return false;
    DWORD blk = 4u << 20;
    if (pSetInfo) pSetInfo(h, kInfoBlockSize, &blk, sizeof(blk));

    out.resize(orig_len);
    SIZE_T out_len = 0;
    BOOL ok = pDecomp(h, comp, comp_len, out.data(), out.size(), &out_len);
    pClose(h);
    return ok && out_len == orig_len;
}

bool extract_embedded_package(const fs::path& install_dir) {
    HRSRC hRes = FindResourceW(nullptr, MAKEINTRESOURCEW(IDR_PACKAGE), RT_RCDATA);
    if (!hRes) return false;
    HGLOBAL hGlob = LoadResource(nullptr, hRes);
    if (!hGlob) return false;
    const uint8_t* data = static_cast<const uint8_t*>(LockResource(hGlob));
    DWORD sz = SizeofResource(nullptr, hRes);
    if (!data || sz < 12) return false;

    if (std::memcmp(data, kPkgMagic, 8) != 0) return false;
    const uint32_t count = get_u32(data + 8);
    size_t pos = 12;

    std::error_code ec;
    fs::create_directories(install_dir, ec);
    if (ec) return false;

    for (uint32_t i = 0; i < count; ++i) {
        if (pos + 16 > sz) return false;
        uint32_t name_len = get_u32(data + pos);
        uint64_t raw_len  = get_u64(data + pos + 4);
        uint32_t comp_len = get_u32(data + pos + 12);
        pos += 16;
        if (pos + name_len + comp_len > sz) return false;

        std::string name_u8(reinterpret_cast<const char*>(data + pos), name_len);
        pos += name_len;

        std::vector<uint8_t> raw;
        if (!decompress_lzms(data + pos, comp_len, static_cast<size_t>(raw_len), raw)) {
            return false;
        }
        pos += comp_len;

        std::wstring fname = utf8_to_wide(name_u8);
        fs::path out_p = install_dir / fname;
        std::ofstream ofs(out_p, std::ios::binary | std::ios::trunc);
        if (!ofs || !ofs.write(reinterpret_cast<const char*>(raw.data()), static_cast<std::streamsize>(raw.size()))) {
            return false;
        }
    }
    return true;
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

constexpr const wchar_t* kToolSuiteDirName = L"bg2foa-tools";
constexpr const wchar_t* kAppDirName       = L"SecureShardStorage";

std::wstring strip_trailing_seps(std::wstring p) {
    while (p.size() > 3 && (p.back() == L'\\' || p.back() == L'/')) {
        p.pop_back();
    }
    return p;
}

bool path_component_eq(const std::wstring& a, const wchar_t* b) {
    return _wcsicmp(a.c_str(), b) == 0;
}

bool ends_with_app_in_suite(const std::wstring& norm) {
    size_t pos2 = norm.find_last_of(L"\\/");
    if (pos2 == std::wstring::npos) return false;
    std::wstring c2 = norm.substr(pos2 + 1);
    if (!path_component_eq(c2, kAppDirName)) return false;

    std::wstring prefix = norm.substr(0, pos2);
    if (prefix.empty()) return false;
    size_t pos1 = prefix.find_last_of(L"\\/");
    std::wstring c1 = (pos1 == std::wstring::npos) ? prefix : prefix.substr(pos1 + 1);
    return path_component_eq(c1, kToolSuiteDirName);
}

bool ends_with_suite_dir(const std::wstring& norm) {
    size_t pos = norm.find_last_of(L"\\/");
    std::wstring last = (pos == std::wstring::npos) ? norm : norm.substr(pos + 1);
    return path_component_eq(last, kToolSuiteDirName);
}

std::wstring default_install_dir();

std::wstring build_browse_install_dir(const std::wstring& selected_dir) {
    if (selected_dir.empty()) return default_install_dir();
    std::wstring trimmed = strip_trailing_seps(selected_dir);
    if (ends_with_app_in_suite(trimmed)) {
        return trimmed;
    }
    fs::path p(trimmed);
    if (ends_with_suite_dir(trimmed)) {
        return (p / kAppDirName).wstring();
    }
    return (p / kToolSuiteDirName / kAppDirName).wstring();
}

std::wstring default_install_dir() {
    // If previously installed under the bg2foa-tools hierarchy, reuse previous InstallLocation
    HKEY h = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SecureShardStorage",
                      0, KEY_READ, &h) == ERROR_SUCCESS) {
        wchar_t buf[MAX_PATH * 2]{};
        DWORD sz = sizeof(buf);
        DWORD type = 0;
        std::wstring prev;
        if (RegQueryValueExW(h, L"InstallLocation", nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
            type == REG_SZ && buf[0] != L'\0') {
            prev = buf;
        }
        RegCloseKey(h);
        if (!prev.empty()) {
            prev = strip_trailing_seps(prev);
            if (ends_with_app_in_suite(prev)) {
                return prev;
            }
        }
    }

    std::wstring pf = get_known_folder(FOLDERID_ProgramFiles);
    if (pf.empty()) {
#ifdef _WIN64
        pf = L"C:\\Program Files";
#else
        pf = L"C:\\Program Files (x86)";
#endif
    }
    return (fs::path(pf) / kToolSuiteDirName / kAppDirName).wstring();
}

bool create_shortcut(const std::wstring& lnk_path, const std::wstring& target_exe,
                     const std::wstring& args, const std::wstring& desc,
                     const std::wstring& work_dir, const std::wstring& icon_path) {
    IShellLinkW* psl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&psl))) || !psl) {
        return false;
    }
    psl->SetPath(target_exe.c_str());
    if (!args.empty()) psl->SetArguments(args.c_str());
    if (!desc.empty()) psl->SetDescription(desc.c_str());
    if (!work_dir.empty()) psl->SetWorkingDirectory(work_dir.c_str());
    if (!icon_path.empty()) psl->SetIconLocation(icon_path.c_str(), 0);

    IPersistFile* ppf = nullptr;
    HRESULT hr = psl->QueryInterface(IID_PPV_ARGS(&ppf));
    bool ok = false;
    if (SUCCEEDED(hr) && ppf) {
        std::error_code ec;
        fs::path p(lnk_path);
        if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
        ok = SUCCEEDED(ppf->Save(lnk_path.c_str(), TRUE));
        ppf->Release();
    }
    psl->Release();
    return ok;
}

void register_uninstall_entry(const std::wstring& install_dir) {
    const std::wstring key_path = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SecureShardStorage";
    HKEY h = nullptr;
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, key_path.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
                        KEY_WRITE, nullptr, &h, nullptr) != ERROR_SUCCESS) {
        return;
    }

    auto set_sz = [&](const wchar_t* name, const std::wstring& val) {
        RegSetValueExW(h, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(val.c_str()),
                       static_cast<DWORD>((val.size() + 1) * sizeof(wchar_t)));
    };
    auto set_dw = [&](const wchar_t* name, DWORD val) {
        RegSetValueExW(h, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(val));
    };

#ifdef _WIN64
    const wchar_t* disp = L"SecureShardStorage (SSStorage 64-bit)";
#else
    const wchar_t* disp = L"SecureShardStorage (SSStorage 32-bit)";
#endif
    std::wstring exe = (fs::path(install_dir) / L"SSStorage.exe").wstring();
    std::wstring uninst = (fs::path(install_dir) / L"Uninstall.exe").wstring();

    set_sz(L"DisplayName", disp);
    set_sz(L"DisplayVersion", utf8_to_wide(kVersionString));
    set_sz(L"Publisher", L"SecureShardStorage");
    set_sz(L"InstallLocation", install_dir);
    set_sz(L"DisplayIcon", L"\"" + exe + L"\",0");
    set_sz(L"UninstallString", L"\"" + uninst + L"\"");
    set_sz(L"QuietUninstallString", L"\"" + uninst + L"\" /S");
    set_dw(L"NoModify", 1);
    set_dw(L"NoRepair", 1);
    set_dw(L"EstimatedSize", 2048); // ~2 MB in KB

    RegCloseKey(h);
}

struct SemVer {
    int major = -1;
    int minor = 0;
    int patch = 0;
    bool valid() const { return major >= 0; }
};

SemVer parse_semver(const std::wstring& s) {
    SemVer v{};
    int parts[3] = {-1, 0, 0};
    size_t pos = 0;
    for (int idx = 0; idx < 3 && pos < s.size(); ++idx) {
        size_t end = s.find(L'.', pos);
        if (end == std::wstring::npos) end = s.size();
        if (end == pos) return {};
        int val = 0;
        for (size_t i = pos; i < end; ++i) {
            if (s[i] < L'0' || s[i] > L'9') return {};
            val = val * 10 + (s[i] - L'0');
        }
        parts[idx] = val;
        if (end < s.size()) pos = end + 1;
        else break;
    }
    v.major = parts[0];
    v.minor = parts[1];
    v.patch = parts[2];
    return v;
}

int compare_semver(const SemVer& a, const SemVer& b) {
    if (a.major != b.major) return a.major < b.major ? -1 : 1;
    if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
    if (a.patch != b.patch) return a.patch < b.patch ? -1 : 1;
    return 0;
}

SemVer get_installed_semver() {
    HKEY h = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SecureShardStorage",
                      0, KEY_READ, &h) != ERROR_SUCCESS) {
        return {};
    }

    auto query_sz = [&](const wchar_t* name) -> std::wstring {
        wchar_t buf[MAX_PATH * 2]{};
        DWORD sz = sizeof(buf);
        DWORD type = 0;
        if (RegQueryValueExW(h, name, nullptr, &type, reinterpret_cast<LPBYTE>(buf), &sz) == ERROR_SUCCESS &&
            type == REG_SZ && buf[0] != L'\0') {
            return buf;
        }
        return {};
    };

    std::wstring ver_str = query_sz(L"DisplayVersion");
    std::wstring loc_str = query_sz(L"InstallLocation");
    RegCloseKey(h);

    if (ver_str.empty()) return {};
    std::error_code ec;
    if (!loc_str.empty() && !fs::exists(fs::path(loc_str) / L"SSStorage.exe", ec)) {
        return {};
    }
    return parse_semver(ver_str);
}

std::vector<DWORD> find_running_ssstorage_pids() {
    std::vector<DWORD> pids;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return pids;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"SSStorage.exe") == 0) {
                pids.push_back(pe.th32ProcessID);
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return pids;
}

struct CloseEnumCtx {
    const std::vector<DWORD>* pids = nullptr;
};

BOOL CALLBACK close_pid_windows_cb(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<CloseEnumCtx*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != 0 && ctx && ctx->pids &&
        std::find(ctx->pids->begin(), ctx->pids->end(), pid) != ctx->pids->end()) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    return TRUE;
}

void close_running_ssstorage_processes() {
    std::vector<DWORD> pids = find_running_ssstorage_pids();
    if (pids.empty()) return;

    // 1. Attempt graceful close via WM_CLOSE first
    CloseEnumCtx ctx{&pids};
    EnumWindows(close_pid_windows_cb, reinterpret_cast<LPARAM>(&ctx));

    // Wait briefly for graceful exit
    for (int i = 0; i < 20; ++i) {
        if (find_running_ssstorage_pids().empty()) return;
        Sleep(100);
    }

    // 2. Force-terminate any remaining SSStorage.exe processes so file locks are released
    for (DWORD pid : find_running_ssstorage_pids()) {
        HANDLE hProc = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pid);
        if (hProc) {
            TerminateProcess(hProc, 0);
            WaitForSingleObject(hProc, 3000);
            CloseHandle(hProc);
        }
    }
    Sleep(200);
}

std::wstring build_setup_subtitle(const setup::SetupStrings& s) {
#ifdef _WIN64
    return std::wstring(s.subtitle_prefix) + utf8_to_wide(kVersionString) + s.subtitle_arch64_suffix;
#else
    return std::wstring(s.subtitle_prefix) + utf8_to_wide(kVersionString) + s.subtitle_arch32_suffix;
#endif
}

int measure_text_logical_px(HWND hwnd, UINT dpi, HFONT font, const std::wstring& text) {
    if (!hwnd || !font || text.empty()) return 0;
    HDC hdc = GetDC(hwnd);
    if (!hdc) return 0;
    HGDIOBJ old = SelectObject(hdc, font);
    SIZE sz{};
    GetTextExtentPoint32W(hdc, text.c_str(), static_cast<int>(text.size()), &sz);
    if (old) SelectObject(hdc, old);
    ReleaseDC(hwnd, hdc);
    UINT d = dpi ? dpi : 96;
    return MulDiv(sz.cx, 96, static_cast<int>(d));
}

bool perform_install(const std::wstring& install_dir, bool add_context_menu,
                     bool add_start_menu, bool add_desktop, bool launch_after,
                     const setup::SetupStrings& S10n,
                     const std::function<void(const std::wstring&, int)>& on_status) {
    if (on_status) on_status(std::wstring(S10n.status_extracting_prefix) + install_dir + S10n.status_extracting_suffix, 25);
    if (!extract_embedded_package(fs::path(install_dir))) {
        return false;
    }

    std::wstring exe = (fs::path(install_dir) / L"SSStorage.exe").wstring();
    std::wstring uninst = (fs::path(install_dir) / L"Uninstall.exe").wstring();

    if (on_status) on_status(S10n.status_registering, 55);
    register_uninstall_entry(install_dir);

    if (add_start_menu) {
        std::wstring prog_menu = get_known_folder(FOLDERID_CommonPrograms);
        if (!prog_menu.empty()) {
            std::wstring sm_dir = prog_menu + L"\\SecureShardStorage";
            create_shortcut(sm_dir + L"\\SSStorage.lnk", exe, L"",
                            S10n.shortcut_desc_app, install_dir, exe);
            create_shortcut(sm_dir + L"\\" + S10n.uninstall_lnk_name, uninst, L"",
                            S10n.shortcut_desc_uninstall, install_dir, exe);
        }
    }

    if (add_desktop) {
        std::wstring pub_desktop = get_known_folder(FOLDERID_PublicDesktop);
        if (!pub_desktop.empty()) {
            create_shortcut(pub_desktop + L"\\SSStorage.lnk", exe, L"",
                            S10n.shortcut_desc_app, install_dir, exe);
        }
    }

    if (add_context_menu) {
        if (on_status) on_status(S10n.status_context_menu, 85);
        SHELLEXECUTEINFOW sei{};
        sei.cbSize = sizeof(sei);
        sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        sei.lpFile = exe.c_str();
        sei.lpDirectory = install_dir.c_str();
        sei.lpParameters = L"--shell-elevated install";
        sei.nShow = SW_HIDE;
        if (ShellExecuteExW(&sei) && sei.hProcess) {
            WaitForSingleObject(sei.hProcess, 15000);
            DWORD exit_code = 1;
            GetExitCodeProcess(sei.hProcess, &exit_code);
            CloseHandle(sei.hProcess);
            if (exit_code == 0 && is_same_user_as_shell_user()) {
                gui::ActiveLang lang = gui::resolve_lang(gui::load_lang_mode());
                sync_user_context_menu_if_installed(exe, lang, true);
            }
        }
    }

    if (on_status) on_status(S10n.status_done, 100);

    if (launch_after) {
        ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, install_dir.c_str(), SW_SHOWNORMAL);
    }
    return true;
}

// Minimalist flat monochrome palette matching SSStorage
struct Palette {
    static constexpr COLORREF Bg      = RGB(255, 255, 255);
    static constexpr COLORREF Surface = RGB(247, 247, 248);
    static constexpr COLORREF Border  = RGB(212, 212, 216);
    static constexpr COLORREF Dark    = RGB(18, 18, 22);
    static constexpr COLORREF Text    = RGB(24, 24, 27);
    static constexpr COLORREF Muted   = RGB(113, 113, 122);
    static constexpr COLORREF Blue    = RGB(37, 99, 235);
};

void fill_c(HDC hdc, const RECT& r, COLORREF c) {
    HBRUSH br = CreateSolidBrush(c);
    FillRect(hdc, &r, br);
    DeleteObject(br);
}

void draw_border_rect(HDC hdc, const RECT& rc, COLORREF c) {
    fill_c(hdc, {rc.left, rc.top, rc.right, rc.top + 1}, c);
    fill_c(hdc, {rc.left, rc.bottom - 1, rc.right, rc.bottom}, c);
    fill_c(hdc, {rc.left, rc.top, rc.left + 1, rc.bottom}, c);
    fill_c(hdc, {rc.right - 1, rc.top, rc.right, rc.bottom}, c);
}

void draw_flat_btn(const DRAWITEMSTRUCT& dis, bool primary, HFONT font) {
    HDC hdc = dis.hDC;
    RECT rc = dis.rcItem;
    const bool disabled = (dis.itemState & ODS_DISABLED) != 0;
    COLORREF bg = primary ? (disabled ? RGB(175, 195, 240) : Palette::Blue) : Palette::Bg;
    COLORREF bd = primary ? bg : (disabled ? Palette::Border : RGB(160, 160, 168));
    COLORREF fg = primary ? Palette::Bg : (disabled ? Palette::Muted : Palette::Text);

    fill_c(hdc, rc, bg);
    draw_border_rect(hdc, rc, bd);

    wchar_t txt[128]{};
    GetWindowTextW(dis.hwndItem, txt, 128);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, fg);
    HGDIOBJ old = SelectObject(hdc, font);
    DrawTextW(hdc, txt, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (old) SelectObject(hdc, old);
    if (dis.itemState & ODS_FOCUS) {
        RECT fr = rc;
        InflateRect(&fr, -3, -3);
        draw_border_rect(hdc, fr, primary ? RGB(255, 255, 255) : Palette::Dark);
    }
}

struct PromptDlgState {
    HWND owner = nullptr;
    gui::ActiveLang lang = gui::ActiveLang::ZhCN;
    const setup::SetupStrings* L10n = nullptr;
    std::wstring title;
    std::wstring message;
    bool two_buttons = false;
    HFONT font_ui = nullptr;
    HBRUSH br_bg = nullptr;
    HICON icon_app = nullptr;
    UINT dpi = 96;
    int client_w = 400;
    HWND h_btn_left = nullptr;
    HWND h_btn_right = nullptr;
    int result = 0; // 0: exit / cancel / close, 1: confirm ("确定" or "关闭并安装")
    bool done = false;

    int S(int px) const { return MulDiv(px, static_cast<int>(dpi), 96); }

    static LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        PromptDlgState* self = nullptr;
        if (msg == WM_NCCREATE) {
            self = static_cast<PromptDlgState*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        } else {
            self = reinterpret_cast<PromptDlgState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

        switch (msg) {
            case WM_CREATE: {
                self->dpi = GetDpiForWindow(hwnd);
                if (!self->dpi) self->dpi = 96;
                const wchar_t* face = gui::ui_font_family_for_lang(self->lang);
                self->font_ui = CreateFontW(-self->S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                             CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
                self->br_bg = CreateSolidBrush(Palette::Bg);
                self->icon_app = LoadIconW(self->owner ? reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(self->owner, GWLP_HINSTANCE)) : nullptr,
                                            MAKEINTRESOURCEW(101));

                auto mk_btn = [&](const wchar_t* text, int x, int y, int w, int h, int id) -> HWND {
                    HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                              self->S(x), self->S(y), self->S(w), self->S(h),
                                              hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                              reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(self->owner, GWLP_HINSTANCE)), nullptr);
                    SendMessageW(b, WM_SETFONT, reinterpret_cast<WPARAM>(self->font_ui), TRUE);
                    SetWindowTheme(b, L"", L"");
                    return b;
                };

                const auto& s10n = *self->L10n;
                if (!self->two_buttons) {
                    int ok_w = std::max(80, measure_text_logical_px(hwnd, self->dpi, self->font_ui, s10n.prompt_ok) + 30);
                    int ok_x = self->client_w - 24 - ok_w;
                    self->h_btn_right = mk_btn(s10n.prompt_ok, ok_x, 104, ok_w, 30, IDOK);
                } else {
                    int w_l = std::max(96, measure_text_logical_px(hwnd, self->dpi, self->font_ui, s10n.prompt_exit_setup) + 30);
                    int w_r = std::max(112, measure_text_logical_px(hwnd, self->dpi, self->font_ui, s10n.prompt_close_and_install) + 30);
                    int x_r = self->client_w - 24 - w_r;
                    int x_l = x_r - 12 - w_l;
                    self->h_btn_left  = mk_btn(s10n.prompt_exit_setup, x_l, 104, w_l, 30, IDCANCEL);
                    self->h_btn_right = mk_btn(s10n.prompt_close_and_install, x_r, 104, w_r, 30, IDOK);
                }
                SetFocus(self->h_btn_right);
                return 0;
            }

            case WM_ERASEBKGND:
                return 1;

            case WM_PAINT: {
                PAINTSTRUCT ps{};
                HDC hdc = BeginPaint(hwnd, &ps);
                RECT rc{};
                GetClientRect(hwnd, &rc);
                fill_c(hdc, rc, Palette::Bg);
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, Palette::Text);
                HGDIOBJ old = SelectObject(hdc, self->font_ui);
                RECT tr{self->S(24), self->S(20), rc.right - self->S(24), self->S(94)};
                DrawTextW(hdc, self->message.c_str(), -1, &tr, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
                if (old) SelectObject(hdc, old);
                EndPaint(hwnd, &ps);
                return 0;
            }

            case WM_CTLCOLORBTN: {
                return reinterpret_cast<LRESULT>(self->br_bg);
            }

            case WM_MEASUREITEM: {
                auto* mis = reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
                if (mis && mis->CtlType == ODT_BUTTON) mis->itemHeight = self->S(30);
                return TRUE;
            }

            case WM_DRAWITEM: {
                auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
                if (dis && dis->CtlType == ODT_BUTTON) {
                    bool is_primary = (dis->CtlID == IDOK);
                    draw_flat_btn(*dis, is_primary, self->font_ui);
                    return TRUE;
                }
                break;
            }

            case WM_COMMAND: {
                int id = LOWORD(wp);
                if (id == IDOK) {
                    self->result = 1;
                    DestroyWindow(hwnd);
                    return 0;
                }
                if (id == IDCANCEL) {
                    self->result = 0;
                    DestroyWindow(hwnd);
                    return 0;
                }
                break;
            }

            case WM_KEYDOWN: {
                if (wp == VK_ESCAPE) {
                    self->result = 0;
                    DestroyWindow(hwnd);
                    return 0;
                }
                if (wp == VK_RETURN) {
                    HWND f = GetFocus();
                    if (self->h_btn_left && f == self->h_btn_left) {
                        self->result = 0;
                    } else {
                        self->result = 1;
                    }
                    DestroyWindow(hwnd);
                    return 0;
                }
                break;
            }

            case WM_CLOSE:
                self->result = 0;
                DestroyWindow(hwnd);
                return 0;

            case WM_DESTROY:
                if (self->font_ui) DeleteObject(self->font_ui);
                if (self->br_bg) DeleteObject(self->br_bg);
                self->done = true;
                return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
};

int show_prompt_dialog(HWND owner, UINT dpi, gui::ActiveLang lang, const setup::SetupStrings& L10n,
                       const std::wstring& title, const std::wstring& message, bool two_buttons) {
    HINSTANCE hinst = owner ? reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(owner, GWLP_HINSTANCE)) : GetModuleHandleW(nullptr);
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &PromptDlgState::Proc;
        wc.hInstance = hinst;
        wc.hIcon = LoadIconW(hinst, MAKEINTRESOURCEW(101));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = nullptr;
        wc.lpszClassName = L"SSStoragePromptDialogClass";
        RegisterClassExW(&wc);
        registered = true;
    }

    PromptDlgState st;
    st.owner = owner;
    st.lang = lang;
    st.L10n = &L10n;
    st.title = title;
    st.message = message;
    st.two_buttons = two_buttons;
    st.dpi = dpi ? dpi : 96;

    int client_w = 400;
    if (HDC hdc = GetDC(owner)) {
        HFONT f = CreateFontW(-st.S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH, gui::ui_font_family_for_lang(lang));
        if (f) {
            HGDIOBJ old = SelectObject(hdc, f);
            if (two_buttons) {
                SIZE szl{}, szr{};
                GetTextExtentPoint32W(hdc, L10n.prompt_exit_setup, static_cast<int>(wcslen(L10n.prompt_exit_setup)), &szl);
                GetTextExtentPoint32W(hdc, L10n.prompt_close_and_install, static_cast<int>(wcslen(L10n.prompt_close_and_install)), &szr);
                int w_l = std::max(96, MulDiv(szl.cx, 96, static_cast<int>(st.dpi ? st.dpi : 96)) + 30);
                int w_r = std::max(112, MulDiv(szr.cx, 96, static_cast<int>(st.dpi ? st.dpi : 96)) + 30);
                client_w = std::max(client_w, 24 + w_l + 12 + w_r + 24);
            } else {
                SIZE szr{};
                GetTextExtentPoint32W(hdc, L10n.prompt_ok, static_cast<int>(wcslen(L10n.prompt_ok)), &szr);
                int w_r = std::max(80, MulDiv(szr.cx, 96, static_cast<int>(st.dpi ? st.dpi : 96)) + 30);
                client_w = std::max(client_w, 24 + w_r + 24);
            }
            if (old) SelectObject(hdc, old);
            DeleteObject(f);
        }
        if (hdc) ReleaseDC(owner, hdc);
    }
    st.client_w = client_w;

    RECT rc{0, 0, st.S(st.client_w), st.S(152)};
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME | WS_EX_TOPMOST);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;

    int x = 100, y = 100;
    if (owner) {
        RECT orc{};
        GetWindowRect(owner, &orc);
        x = orc.left + ((orc.right - orc.left) - w) / 2;
        y = orc.top + ((orc.bottom - orc.top) - h) / 2;
    }

    if (owner) EnableWindow(owner, FALSE);
    HWND dlg = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, L"SSStoragePromptDialogClass",
                                title.c_str(), WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
                                x, y, w, h, owner, nullptr, hinst, &st);
    if (dlg) {
        ShowWindow(dlg, SW_SHOWNORMAL);
        UpdateWindow(dlg);
        MSG msg{};
        while (!st.done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
            if (!IsDialogMessageW(dlg, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
    if (owner) {
        EnableWindow(owner, TRUE);
        SetActiveWindow(owner);
    }
    return st.result;
}

struct SetupUi {
    HINSTANCE hinst = nullptr;
    HWND hwnd = nullptr;
    gui::ActiveLang lang = gui::ActiveLang::ZhCN;
    HFONT font_ui = nullptr;
    HFONT font_path = nullptr;
    HFONT font_title = nullptr;
    HBRUSH br_bg = nullptr;
    HICON icon_app = nullptr;
    UINT dpi = 96;

    HWND h_path = nullptr;
    HWND h_btn_browse = nullptr;
    HWND h_chk_shell = nullptr;
    HWND h_chk_start = nullptr;
    HWND h_chk_desk = nullptr;
    HWND h_chk_launch = nullptr;
    HWND h_status = nullptr;
    HWND h_btn_install = nullptr;
    HWND h_btn_cancel = nullptr;
    int progress = 0;
    bool done = false;

    int S(int px) const { return MulDiv(px, static_cast<int>(dpi), 96); }
    const setup::SetupStrings& L10n() const { return setup::get_setup_strings(lang); }

    static LRESULT CALLBACK Proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        SetupUi* self = nullptr;
        if (msg == WM_NCCREATE) {
            self = static_cast<SetupUi*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->hwnd = hwnd;
        } else {
            self = reinterpret_cast<SetupUi*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }
        if (!self) return DefWindowProcW(hwnd, msg, wp, lp);

        switch (msg) {
            case WM_CREATE: {
                self->dpi = GetDpiForWindow(hwnd);
                if (!self->dpi) self->dpi = 96;
                const auto& s10n = self->L10n();
                const wchar_t* face = gui::ui_font_family_for_lang(self->lang);
                self->font_ui = CreateFontW(-self->S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                             CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
                // Use Segoe UI for filesystem paths so '\' never renders as '¥'/'₩' in CJK fonts
                self->font_path = CreateFontW(-self->S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                               CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
                self->font_title = CreateFontW(-self->S(18), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                                CLEARTYPE_QUALITY, DEFAULT_PITCH, face);
                self->br_bg = CreateSolidBrush(Palette::Bg);
                self->icon_app = LoadIconW(self->hinst, MAKEINTRESOURCEW(101));

                auto mk = [&](DWORD ex, const wchar_t* cls, const wchar_t* txt, DWORD st,
                              int x, int y, int w, int h, int id) -> HWND {
                    HWND c = CreateWindowExW(ex, cls, txt, WS_CHILD | WS_VISIBLE | st,
                                             self->S(x), self->S(y), self->S(w), self->S(h),
                                             hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                             self->hinst, nullptr);
                    SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(self->font_ui), TRUE);
                    SetWindowTheme(c, L"", L"");
                    return c;
                };

                mk(0, L"STATIC", s10n.lbl_install_dir, SS_LEFT,
                   26, 76, 468, 24, -1);

                int browse_w = std::max(82, measure_text_logical_px(hwnd, self->dpi, self->font_ui, s10n.btn_browse) + 26);
                if (browse_w > 150) browse_w = 150;
                int browse_x = 494 - browse_w;
                int path_w = (browse_x - 8) - 26;

                self->h_path = mk(WS_EX_CLIENTEDGE, L"EDIT", default_install_dir().c_str(),
                                  ES_AUTOHSCROLL | WS_TABSTOP, 26, 102, path_w, 26, 101);
                if (self->h_path && self->font_path) {
                    SendMessageW(self->h_path, WM_SETFONT, reinterpret_cast<WPARAM>(self->font_path), TRUE);
                }
                self->h_btn_browse = mk(0, L"BUTTON", s10n.btn_browse, BS_OWNERDRAW | WS_TABSTOP, browse_x, 102, browse_w, 26, 102);

                mk(0, L"STATIC", s10n.lbl_options, SS_LEFT, 26, 146, 468, 22, -2);
                self->h_chk_shell  = mk(0, L"BUTTON", s10n.chk_shell,
                                        BS_AUTOCHECKBOX | WS_TABSTOP, 26, 172, 468, 24, 103);
                self->h_chk_start  = mk(0, L"BUTTON", s10n.chk_start_menu,
                                        BS_AUTOCHECKBOX | WS_TABSTOP, 26, 200, 468, 24, 104);
                self->h_chk_desk   = mk(0, L"BUTTON", s10n.chk_desktop,
                                        BS_AUTOCHECKBOX | WS_TABSTOP, 26, 228, 468, 24, 105);
                self->h_chk_launch = mk(0, L"BUTTON", s10n.chk_launch,
                                        BS_AUTOCHECKBOX | WS_TABSTOP, 26, 256, 468, 24, 106);

                for (HWND chk : {self->h_chk_shell, self->h_chk_start, self->h_chk_desk, self->h_chk_launch}) {
                    SendMessageW(chk, BM_SETCHECK, BST_CHECKED, 0);
                }

                self->h_status = mk(0, L"STATIC", s10n.status_ready, SS_LEFT,
                                    26, 294, 468, 24, -3);

                int install_w = std::max(92, measure_text_logical_px(hwnd, self->dpi, self->font_ui, s10n.btn_install) + 34);
                int cancel_w  = std::max(78, measure_text_logical_px(hwnd, self->dpi, self->font_ui, s10n.btn_cancel) + 28);
                int install_x = 494 - install_w;
                int cancel_x  = install_x - 10 - cancel_w;

                self->h_btn_cancel  = mk(0, L"BUTTON", s10n.btn_cancel, BS_OWNERDRAW | WS_TABSTOP, cancel_x, 332, cancel_w, 34, 108);
                self->h_btn_install = mk(0, L"BUTTON", s10n.btn_install, BS_OWNERDRAW | WS_TABSTOP, install_x, 332, install_w, 34, 107);
                return 0;
            }

            case WM_ERASEBKGND:
                return 1;

            case WM_PAINT: {
                PAINTSTRUCT ps{};
                HDC hdc = BeginPaint(hwnd, &ps);
                RECT rc{};
                GetClientRect(hwnd, &rc);
                fill_c(hdc, rc, Palette::Bg);
                const auto& s10n = self->L10n();

                // Header bar
                RECT hdr{0, 0, rc.right, self->S(62)};
                fill_c(hdc, hdr, Palette::Bg);
                RECT hline{0, self->S(61), rc.right, self->S(62)};
                fill_c(hdc, hline, Palette::Border);

                if (self->icon_app) {
                    DrawIconEx(hdc, self->S(24), self->S(16), self->icon_app,
                               self->S(30), self->S(30), 0, nullptr, DI_NORMAL);
                }
                SetBkMode(hdc, TRANSPARENT);
                HGDIOBJ old = SelectObject(hdc, self->font_title);
                SetTextColor(hdc, Palette::Dark);
                RECT tr1{self->S(64), self->S(10), rc.right - self->S(16), self->S(38)};
                DrawTextW(hdc, s10n.header_title, -1, &tr1, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                SelectObject(hdc, self->font_ui);
                SetTextColor(hdc, Palette::Muted);
                std::wstring sub = build_setup_subtitle(s10n);
                RECT tr2{self->S(64), self->S(36), rc.right - self->S(16), self->S(56)};
                DrawTextW(hdc, sub.c_str(), -1, &tr2, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

                // Progress bar
                RECT pb{self->S(26), self->S(322), self->S(494), self->S(329)};
                fill_c(hdc, pb, Palette::Surface);
                if (self->progress > 0) {
                    RECT pf = pb;
                    pf.right = pf.left + MulDiv(pb.right - pb.left, self->progress, 100);
                    fill_c(hdc, pf, Palette::Blue);
                }
                // 1px progress border
                fill_c(hdc, {pb.left, pb.top, pb.right, pb.top + 1}, Palette::Border);
                fill_c(hdc, {pb.left, pb.bottom - 1, pb.right, pb.bottom}, Palette::Border);
                fill_c(hdc, {pb.left, pb.top, pb.left + 1, pb.bottom}, Palette::Border);
                fill_c(hdc, {pb.right - 1, pb.top, pb.right, pb.bottom}, Palette::Border);

                if (old) SelectObject(hdc, old);
                EndPaint(hwnd, &ps);
                return 0;
            }

            case WM_CTLCOLORSTATIC: {
                HDC hdc = reinterpret_cast<HDC>(wp);
                SetTextColor(hdc, Palette::Text);
                SetBkColor(hdc, Palette::Bg);
                return reinterpret_cast<LRESULT>(self->br_bg);
            }
            case WM_CTLCOLOREDIT: {
                HDC hdc = reinterpret_cast<HDC>(wp);
                SetTextColor(hdc, Palette::Text);
                SetBkColor(hdc, Palette::Bg);
                return reinterpret_cast<LRESULT>(self->br_bg);
            }

            case WM_MEASUREITEM: {
                auto* mis = reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
                if (mis && mis->CtlType == ODT_BUTTON) mis->itemHeight = self->S(32);
                return TRUE;
            }

            case WM_DRAWITEM: {
                auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
                if (dis && dis->CtlType == ODT_BUTTON) {
                    bool prim = (dis->CtlID == 107);
                    draw_flat_btn(*dis, prim, self->font_ui);
                    return TRUE;
                }
                break;
            }

            case WM_COMMAND: {
                int id = LOWORD(wp);
                const auto& s10n = self->L10n();
                if (id == 102) {
                    IFileDialog* dlg = nullptr;
                    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                                    IID_PPV_ARGS(&dlg))) && dlg) {
                        DWORD opts = 0;
                        dlg->GetOptions(&opts);
                        dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
                        dlg->SetTitle(s10n.dlg_browse_title);
                        if (SUCCEEDED(dlg->Show(hwnd))) {
                            IShellItem* item = nullptr;
                            if (SUCCEEDED(dlg->GetResult(&item)) && item) {
                                PWSTR p = nullptr;
                                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
                                    std::wstring dir = build_browse_install_dir(p);
                                    SetWindowTextW(self->h_path, dir.c_str());
                                    SendMessageW(self->h_path, EM_SETSEL,
                                                 static_cast<WPARAM>(dir.size()),
                                                 static_cast<LPARAM>(dir.size()));
                                    SendMessageW(self->h_path, EM_SCROLLCARET, 0, 0);
                                    CoTaskMemFree(p);
                                }
                                item->Release();
                            }
                        }
                        dlg->Release();
                    }
                    return 0;
                }
                if (id == 108) {
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                    return 0;
                }
                if (id == 107) {
                    if (self->done) {
                        PostMessageW(hwnd, WM_CLOSE, 0, 0);
                        return 0;
                    }
                    int len = GetWindowTextLengthW(self->h_path);
                    std::wstring dir(static_cast<size_t>(len), L'\0');
                    GetWindowTextW(self->h_path, dir.data(), len + 1);
                    if (dir.empty()) {
                        show_prompt_dialog(hwnd, self->dpi, self->lang, s10n,
                                           s10n.prompt_title, s10n.err_empty_dir, false);
                        return 0;
                    }

                    // 1. Compare installed version vs installer version
                    const SemVer cur_ver = parse_semver(utf8_to_wide(kVersionString));
                    const SemVer inst_ver = get_installed_semver();
                    if (inst_ver.valid()) {
                        const int cmp = compare_semver(cur_ver, inst_ver);
                        if (cmp == 0) {
                            show_prompt_dialog(hwnd, self->dpi, self->lang, s10n,
                                               s10n.prompt_title, s10n.msg_same_version, false);
                            PostMessageW(hwnd, WM_CLOSE, 0, 0);
                            return 0;
                        }
                        if (cmp < 0) {
                            show_prompt_dialog(hwnd, self->dpi, self->lang, s10n,
                                               s10n.prompt_title, s10n.msg_newer_version, false);
                            PostMessageW(hwnd, WM_CLOSE, 0, 0);
                            return 0;
                        }
                    }

                    // 2. Check whether SSStorage.exe is currently running
                    if (!find_running_ssstorage_pids().empty()) {
                        int choice = show_prompt_dialog(
                            hwnd, self->dpi, self->lang, s10n,
                            s10n.prompt_title, s10n.msg_running_confirm, true);
                        if (choice == 0) {
                            PostMessageW(hwnd, WM_CLOSE, 0, 0);
                            return 0;
                        }
                        close_running_ssstorage_processes();
                    }

                    EnableWindow(self->h_path, FALSE);
                    EnableWindow(self->h_btn_browse, FALSE);
                    for (HWND chk : {self->h_chk_shell, self->h_chk_start, self->h_chk_desk, self->h_chk_launch}) {
                        EnableWindow(chk, FALSE);
                    }
                    EnableWindow(self->h_btn_install, FALSE);
                    EnableWindow(self->h_btn_cancel, FALSE);
                    bool sh = SendMessageW(self->h_chk_shell, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    bool sm = SendMessageW(self->h_chk_start, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    bool dk = SendMessageW(self->h_chk_desk, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    bool ln = SendMessageW(self->h_chk_launch, BM_GETCHECK, 0, 0) == BST_CHECKED;

                    bool ok = perform_install(dir, sh, sm, dk, ln, s10n, [&](const std::wstring& msg, int pct) {
                        SetWindowTextW(self->h_status, msg.c_str());
                        self->progress = pct;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        UpdateWindow(hwnd);
                    });

                    if (ok) {
                        self->done = true;
                        SetWindowTextW(self->h_status, s10n.status_done);
                        self->progress = 100;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        UpdateWindow(hwnd);
                        PostMessageW(hwnd, WM_CLOSE, 0, 0);
                    } else {
                        SetWindowTextW(self->h_status, s10n.status_failed);
                        MessageBoxW(hwnd, s10n.err_install_body,
                                    s10n.err_install_title, MB_OK | MB_ICONERROR);
                        EnableWindow(self->h_path, TRUE);
                        EnableWindow(self->h_btn_browse, TRUE);
                        for (HWND chk : {self->h_chk_shell, self->h_chk_start, self->h_chk_desk, self->h_chk_launch}) {
                            EnableWindow(chk, TRUE);
                        }
                        EnableWindow(self->h_btn_install, TRUE);
                        EnableWindow(self->h_btn_cancel, TRUE);
                    }
                    return 0;
                }
                break;
            }

            case WM_CLOSE:
                DestroyWindow(hwnd);
                return 0;

            case WM_DESTROY:
                if (self->font_ui) DeleteObject(self->font_ui);
                if (self->font_path) DeleteObject(self->font_path);
                if (self->font_title) DeleteObject(self->font_title);
                if (self->br_bg) DeleteObject(self->br_bg);
                PostQuitMessage(0);
                return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
};

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    if (HMODULE hUser32 = GetModuleHandleW(L"user32.dll")) {
        using FnSetDpiCtx = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        auto pSetCtx = reinterpret_cast<FnSetDpiCtx>(
            reinterpret_cast<void*>(GetProcAddress(hUser32, "SetProcessDpiAwarenessContext")));
        if (pSetCtx) {
            pSetCtx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        }
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool silent = false;
    std::wstring custom_dir;

    if (argv) {
        for (int i = 1; i < argc; ++i) {
            std::wstring a = argv[i];
            if (_wcsicmp(a.c_str(), L"/S") == 0 || _wcsicmp(a.c_str(), L"-S") == 0 ||
                _wcsicmp(a.c_str(), L"--silent") == 0) {
                silent = true;
            } else if ((a.rfind(L"/D=", 0) == 0 || a.rfind(L"-D=", 0) == 0) && a.size() > 3) {
                custom_dir = a.substr(3);
            }
        }
        LocalFree(argv);
    }

    const gui::ActiveLang sys_lang = gui::resolve_lang(gui::LangMode::System);
    const auto& s10n = setup::get_setup_strings(sys_lang);

    if (silent) {
        const SemVer cur_ver = parse_semver(utf8_to_wide(kVersionString));
        const SemVer inst_ver = get_installed_semver();
        if (inst_ver.valid() && compare_semver(cur_ver, inst_ver) <= 0) {
            return 0;
        }
        if (!find_running_ssstorage_pids().empty()) {
            close_running_ssstorage_processes();
        }
        std::wstring dir = custom_dir.empty() ? default_install_dir() : custom_dir;
        return perform_install(dir, true, true, true, false, s10n, nullptr) ? 0 : 1;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &SetupUi::Proc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(101));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = L"SSStorageSetupWindow";
    RegisterClassExW(&wc);

    SetupUi ui;
    ui.hinst = hInstance;
    ui.lang = sys_lang;
    UINT dpi = 96;
    if (HDC hdc = GetDC(nullptr)) {
        dpi = static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSX));
        ReleaseDC(nullptr, hdc);
    }
    if (!dpi) dpi = 96;
    RECT win_rc{0, 0, MulDiv(520, static_cast<int>(dpi), 96), MulDiv(388, static_cast<int>(dpi), 96)};
    const DWORD win_style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRectEx(&win_rc, win_style, FALSE, 0);
    int w = win_rc.right - win_rc.left;
    int h = win_rc.bottom - win_rc.top;
    RECT wa{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    int x = wa.left + ((wa.right - wa.left) - w) / 2;
    int y = wa.top + ((wa.bottom - wa.top) - h) / 2;

    CreateWindowExW(0, wc.lpszClassName, s10n.window_title,
                    win_style,
                    x, y, w, h, nullptr, nullptr, hInstance, &ui);
    ShowWindow(ui.hwnd, SW_SHOWNORMAL);
    UpdateWindow(ui.hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(ui.hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return static_cast<int>(msg.wParam);
}
