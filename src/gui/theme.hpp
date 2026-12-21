#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace sss::gui {

// Minimalist flat monochrome palette (Black & White primary, Blue accent, Red error only)
struct Palette {
    static constexpr COLORREF Bg           = RGB(255, 255, 255); // Pure white canvas
    static constexpr COLORREF Surface      = RGB(247, 247, 248); // Subtle card / dropzone
    static constexpr COLORREF SurfaceHover = RGB(237, 237, 240); // Hover fill
    static constexpr COLORREF Border       = RGB(212, 212, 216); // Crisp 1px neutral border
    static constexpr COLORREF Divider      = RGB(228, 228, 231); // Subtle horizontal line
    static constexpr COLORREF Dark         = RGB(18, 18, 22);    // Near-black primary text / active border
    static constexpr COLORREF Text         = RGB(24, 24, 27);    // Body text
    static constexpr COLORREF Muted        = RGB(113, 113, 122); // Secondary hint text
    static constexpr COLORREF Blue         = RGB(37, 99, 235);   // Primary accent
    static constexpr COLORREF BlueHover    = RGB(29, 78, 216);   // Primary accent hover
    static constexpr COLORREF BlueSoft     = RGB(239, 246, 255); // Soft accent highlight
    static constexpr COLORREF Red          = RGB(220, 38, 38);   // Error / danger
    static constexpr COLORREF RedSoft      = RGB(254, 242, 242); // Error banner tint
};

inline int ScaleDpi(int px, UINT dpi) {
    return MulDiv(px, static_cast<int>(dpi ? dpi : 96u), 96);
}

inline RECT ScaleRect(int x, int y, int w, int h, UINT dpi) {
    return {ScaleDpi(x, dpi), ScaleDpi(y, dpi), ScaleDpi(x + w, dpi), ScaleDpi(y + h, dpi)};
}

inline void FillRectColor(HDC hdc, const RECT& rc, COLORREF color) {
    HBRUSH br = CreateSolidBrush(color);
    FillRect(hdc, &rc, br);
    DeleteObject(br);
}

inline void DrawBorderRect(HDC hdc, const RECT& rc, COLORREF color, int thickness = 1) {
    HBRUSH br = CreateSolidBrush(color);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    RECT top{rc.left, rc.top, rc.right, rc.top + thickness};
    RECT bot{rc.left, rc.bottom - thickness, rc.right, rc.bottom};
    RECT lft{rc.left, rc.top, rc.left + thickness, rc.bottom};
    RECT rgt{rc.right - thickness, rc.top, rc.right, rc.bottom};
    FillRect(hdc, &top, br);
    FillRect(hdc, &bot, br);
    FillRect(hdc, &lft, br);
    FillRect(hdc, &rgt, br);
    (void)w; (void)h;
    DeleteObject(br);
}

enum class FlatBtnStyle {
    Primary,   // Solid flat Blue with white text
    Dark,      // Solid flat Black with white text
    Secondary, // White background with crisp 1px dark/gray border & black text
    Danger,    // White background with crisp Red border & Red text
    Ghost,     // Subtle borderless / flat outline button
    TextHover, // Borderless 75% black text with subtle light-gray hover background (About button only)
};

struct FlatButtonState {
    FlatBtnStyle style = FlatBtnStyle::Secondary;
    bool hovered = false;
    bool pressed = false;
};

void draw_flat_button(const DRAWITEMSTRUCT& dis, const FlatButtonState& state, HFONT font);

} // namespace sss::gui
