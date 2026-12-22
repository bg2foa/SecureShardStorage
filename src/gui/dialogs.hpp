#pragma once

#include "i18n.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shobjidl.h>

#include <string>
#include <vector>

namespace sss::gui {

void ensure_com_initialized();

std::wstring pick_open_files_dialog(HWND owner, const wchar_t* title,
                                    const COMDLG_FILTERSPEC* filters = nullptr,
                                    UINT filter_count = 0);

std::wstring pick_open_file_dialog(HWND owner, const wchar_t* title,
                                   const COMDLG_FILTERSPEC* filters = nullptr,
                                   UINT filter_count = 0);

std::wstring pick_folder_dialog(HWND owner, const wchar_t* title);

std::wstring pick_save_file_dialog(HWND owner, const wchar_t* title,
                                   const wchar_t* default_name = nullptr,
                                   const wchar_t* default_ext = nullptr,
                                   const COMDLG_FILTERSPEC* filters = nullptr,
                                   UINT filter_count = 0);

void open_folder_in_explorer(const std::wstring& path);

std::wstring get_edit_text(HWND edit);
void set_edit_text(HWND edit, const std::wstring& text);
uint8_t parse_u8_clamped(const std::wstring& s, uint8_t fallback, uint8_t lo, uint8_t hi);

void show_about_dialog(HWND owner, UINT dpi, const std::wstring& version, const std::wstring& arch,
                      ActiveLang lang = ActiveLang::ZhCN);

} // namespace sss::gui
