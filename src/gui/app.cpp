#include "app.hpp"
#include "dialogs.hpp"
#include "i18n.hpp"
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
#include <cstring>
#include <cwctype>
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
constexpr UINT WM_APP_KN_SYNC             = WM_APP + 13;
constexpr UINT WM_APP_AUTO_ACTION         = WM_APP + 14;

constexpr uint8_t kMaxKeyShards = 64;

enum class EditFilterMode : LONG_PTR {
    DigitsOnly = 1,
    PasswordChars = 2,
};

bool is_allowed_digit(wchar_t ch) {
    return ch >= L'0' && ch <= L'9';
}

bool is_allowed_password_char(wchar_t ch) {
    if ((ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z') || (ch >= L'0' && ch <= L'9')) {
        return true;
    }
    switch (ch) {
        case L'!': case L'@': case L'#': case L'$': case L'%':
        case L'^': case L'&': case L'*': case L'(': case L')':
        case L'-': case L'_': case L'=': case L'+': case L'[':
        case L']': case L'{': case L'}': case L'\\': case L'|':
        case L';': case L':': case L'\'': case L'"': case L',':
        case L'.': case L'<': case L'>': case L'/': case L'?':
        case L'~': case L'`':
            return true;
        default:
            return false;
    }
}

bool is_allowed_edit_char(EditFilterMode mode, wchar_t ch) {
    return mode == EditFilterMode::DigitsOnly ? is_allowed_digit(ch) : is_allowed_password_char(ch);
}

bool is_valid_paste_buffer(EditFilterMode mode, const wchar_t* text, size_t len) {
    if (!text || len == 0) return true;
    for (size_t i = 0; i < len; ++i) {
        if (!is_allowed_edit_char(mode, text[i])) return false;
    }
    return true;
}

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
    IDC_BTN_LANG       = 1003,
    IDC_TAB_SPLIT      = 1010,
    IDC_TAB_RESTORE    = 1011,
    IDC_TAB_KEYRESTORE = 1012,

    // Tab 1: Split
    IDC_SPLIT_SEC1          = -110,
    IDC_SPLIT_SEC2          = -111,
    IDC_SPLIT_SEC3          = -112,
    IDC_SPLIT_LBL_OUTDIR    = -113,
    IDC_SPLIT_LBL_PRESET    = -114,
    IDC_SPLIT_LBL_K         = -115,
    IDC_SPLIT_LBL_N         = -116,
    IDC_SPLIT_LBL_COMP      = -117,
    IDC_SPLIT_LBL_ENC       = -118,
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
    IDC_RST_SEC1            = -210,
    IDC_RST_SEC2            = -211,
    IDC_RST_SEC3            = -212,
    IDC_RST_LBL_PASS        = -201,
    IDC_RST_LBL_KEYFILE     = -202,
    IDC_RST_LBL_KEYSHARDS   = -203,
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
    IDC_RST_KEY_INFO_TEXT   = 3016,

    // Tab 3: Key Restore
    IDC_KRST_SEC1           = -310,
    IDC_KRST_SEC2           = -311,
    IDC_KRST_SEC3           = -312,
    IDC_KRST_SEED_PATH      = 4001,
    IDC_KRST_SCAN_DIR       = 4002,
    IDC_KRST_ADD_KEYS       = 4003,
    IDC_KRST_CLEAR          = 4004,
    IDC_KRST_GROUP_LIST     = 4005,
    IDC_KRST_INFO_TEXT      = 4006,
    IDC_KRST_OUT_PATH       = 4007,
    IDC_KRST_OUT_BR         = 4008,
    IDC_KRST_BTN_RUN        = 4009,
    IDC_KRST_BTN_VERIFY     = 4010,
};

struct PresetKn {
    uint8_t k;
    uint8_t n;
};

constexpr PresetKn kPresets[] = {
    {3, 5},
    {2, 3},
    {4, 7},
    {5, 9},
    {10, 16},
    {20, 64},
};
constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));

struct KdfPreset {
    Argon2Params params;
};

constexpr KdfPreset kKdfPresets[] = {
    {{65536, 3, 2}},
    {{262144, 4, 2}},
    {{16384, 2, 2}},
};

struct WorkerResult {
    bool ok = false;
    bool is_restore = false;
    bool is_key_restore = false;
    bool is_verify_only = false;
    std::wstring message;
    std::wstring open_folder_path;
    std::wstring auto_restored_key_path;
};

bool has_trailing_punct(const std::wstring& s) {
    if (s.empty()) return false;
    wchar_t c = s.back();
    return c == L'。' || c == L'！' || c == L'？' || c == L'；' || c == L'.' || c == L'!' || c == L'?';
}

std::wstring ensure_error_punct(std::wstring msg, ActiveLang lang) {
    if (msg.empty()) return get_strings(lang).err_generic;
    const bool use_cjk_period = (lang == ActiveLang::ZhCN || lang == ActiveLang::ZhTW || lang == ActiveLang::JaJP);
    if (!has_trailing_punct(msg)) msg.push_back(use_cjk_period ? L'。' : L'.');
    return msg;
}

const wchar_t* ru_plural(size_t n, const wchar_t* one, const wchar_t* few, const wchar_t* many) {
    const size_t mod100 = n % 100;
    const size_t mod10 = n % 10;
    if (mod100 >= 11 && mod100 <= 14) return many;
    if (mod10 == 1) return one;
    if (mod10 >= 2 && mod10 <= 4) return few;
    return many;
}

std::wstring format_core_error(const Status& st, ActiveLang lang, const std::wstring& fallback = L"") {
    if (st.ok()) return L"";
    const auto& L10n = get_strings(lang);
    const std::wstring fb = fallback.empty() ? L10n.err_generic : fallback;
    const std::string& m = st.message;
    if (m.find("Output directory does not exist") != std::string::npos) {
        return L10n.err_outdir_not_exist;
    }
    if (m.find("does not match this archive") != std::string::npos) {
        return L10n.err_wrong_pass_or_key;
    }
    if (m.find("Insufficient valid key shards") != std::string::npos) {
        return L10n.err_insufficient_key_shards;
    }
    if (m.find("Key shards (.ssskey.*) or reconstructed .ssskey file required") != std::string::npos) {
        return L10n.err_specify_keyfile_or_dir;
    }
    if (m.find("Insufficient valid shards") != std::string::npos) {
        return L10n.err_insufficient_shards;
    }
    if (m.find("No valid SSStorage (.sss) shard files found") != std::string::npos) {
        return fallback.empty() ? std::wstring(L10n.err_no_shards_in_dir) : fallback;
    }
    if (m.find("No valid .ssskey.* key shard files found") != std::string::npos) {
        return fallback.empty() ? std::wstring(L10n.err_no_keyshards_in_dir) : fallback;
    }
    if (m.find("does not exist") != std::string::npos) {
        return L10n.err_file_not_found;
    }
    if (m.find("Unsupported .sss format version") != std::string::npos ||
        m.find("Blocked unsafe path") != std::string::npos ||
        m.find("Inner payload SHA-256") != std::string::npos ||
        m.find("Password is required") != std::string::npos ||
        m.find("Password cannot be empty") != std::string::npos) {
        if (m.find("Inner payload SHA-256") != std::string::npos) return L10n.err_corrupted_shard;
        if (m.find("Password") != std::string::npos) return L10n.err_enter_pass;
        return L10n.err_format;
    }
    switch (st.code) {
        case StatusCode::InvalidArgument:    return L10n.err_invalid_arg;
        case StatusCode::FileNotFound:       return L10n.err_file_not_found;
        case StatusCode::IoError:            return L10n.err_io;
        case StatusCode::InsufficientShards: return L10n.err_core_insufficient;
        case StatusCode::CorruptedShard:     return L10n.err_corrupted_shard;
        case StatusCode::MismatchedShards:   return L10n.err_mismatched_shards;
        case StatusCode::WrongPasswordOrKey: return L10n.err_wrong_pass_or_key;
        case StatusCode::AuthTagMismatch:    return L10n.err_auth_tag;
        case StatusCode::DecompressError:    return L10n.err_decompress;
        case StatusCode::AontError:          return L10n.err_aont;
        case StatusCode::RsError:            return L10n.err_rs;
        case StatusCode::Cancelled:          return L10n.err_cancelled;
        case StatusCode::SecurityViolation:  return L10n.err_security;
        case StatusCode::CryptoError:        return L10n.err_crypto;
        case StatusCode::FormatError:        return L10n.err_format;
        case StatusCode::AlreadyExists:      return L10n.err_already_exists;
        case StatusCode::InternalError:      return fb;
        default:                             return fb;
    }
}

std::wstring localize_progress_stage(const std::wstring& stage, ActiveLang lang) {
    if (lang == ActiveLang::EnUS) return stage;
    if (lang == ActiveLang::ZhCN) {
        if (stage == L"Compressing") return L"正在压缩数据...";
        if (stage == L"Decompressing") return L"正在解压数据...";
        if (stage == L"Encrypting") return L"正在加密数据...";
        if (stage == L"Decrypting") return L"正在解密数据...";
        if (stage == L"AONT Transform") return L"正在执行 AONT 变换...";
        if (stage == L"AONT Invert") return L"正在反演 AONT 变换...";
        if (stage == L"RS Encoding") return L"正在生成 Reed-Solomon 分片...";
        if (stage == L"RS Decoding") return L"正在进行 Reed-Solomon 纠错重建...";
        if (stage == L"Restoring Key") return L"正在重建分片密钥...";
        if (stage == L"Packing TAR") return L"正在打包 TAR 归档...";
        if (stage == L"Extracting TAR") return L"正在安全还原文件...";
        return stage;
    }
    if (lang == ActiveLang::ZhTW) {
        if (stage == L"Compressing") return L"正在壓縮資料...";
        if (stage == L"Decompressing") return L"正在解壓資料...";
        if (stage == L"Encrypting") return L"正在加密資料...";
        if (stage == L"Decrypting") return L"正在解密資料...";
        if (stage == L"AONT Transform") return L"正在執行 AONT 轉換...";
        if (stage == L"AONT Invert") return L"正在反演 AONT 轉換...";
        if (stage == L"RS Encoding") return L"正在產生 Reed-Solomon 分片...";
        if (stage == L"RS Decoding") return L"正在進行 Reed-Solomon 糾錯重建...";
        if (stage == L"Restoring Key") return L"正在重建分片金鑰...";
        if (stage == L"Packing TAR") return L"正在打包 TAR 歸檔...";
        if (stage == L"Extracting TAR") return L"正在安全還原檔案...";
        return stage;
    }
    if (lang == ActiveLang::RuRU) {
        if (stage == L"Compressing") return L"Сжатие данных...";
        if (stage == L"Decompressing") return L"Распаковка данных...";
        if (stage == L"Encrypting") return L"Шифрование данных...";
        if (stage == L"Decrypting") return L"Расшифровка данных...";
        if (stage == L"AONT Transform") return L"Преобразование AONT...";
        if (stage == L"AONT Invert") return L"Обратное преобразование AONT...";
        if (stage == L"RS Encoding") return L"Создание осколков Reed-Solomon...";
        if (stage == L"RS Decoding") return L"Восстановление Reed-Solomon...";
        if (stage == L"Restoring Key") return L"Восстановление ключа...";
        if (stage == L"Packing TAR") return L"Упаковка TAR-архива...";
        if (stage == L"Extracting TAR") return L"Безопасное извлечение TAR...";
        return stage;
    }
    if (lang == ActiveLang::EsES) {
        if (stage == L"Compressing") return L"Comprimiendo datos...";
        if (stage == L"Decompressing") return L"Descomprimiendo datos...";
        if (stage == L"Encrypting") return L"Cifrando datos...";
        if (stage == L"Decrypting") return L"Descifrando datos...";
        if (stage == L"AONT Transform") return L"Aplicando transformación AONT...";
        if (stage == L"AONT Invert") return L"Invirtiendo transformación AONT...";
        if (stage == L"RS Encoding") return L"Generando fragmentos Reed-Solomon...";
        if (stage == L"RS Decoding") return L"Reconstruyendo Reed-Solomon...";
        if (stage == L"Restoring Key") return L"Restaurando clave...";
        if (stage == L"Packing TAR") return L"Empaquetando archivo TAR...";
        if (stage == L"Extracting TAR") return L"Extrayendo archivos de forma segura...";
        return stage;
    }
    if (lang == ActiveLang::PtBR) {
        if (stage == L"Compressing") return L"Compactando dados...";
        if (stage == L"Decompressing") return L"Descompactando dados...";
        if (stage == L"Encrypting") return L"Criptografando dados...";
        if (stage == L"Decrypting") return L"Descriptografando dados...";
        if (stage == L"AONT Transform") return L"Aplicando transformação AONT...";
        if (stage == L"AONT Invert") return L"Invertendo transformação AONT...";
        if (stage == L"RS Encoding") return L"Gerando fragmentos Reed-Solomon...";
        if (stage == L"RS Decoding") return L"Reconstruindo Reed-Solomon...";
        if (stage == L"Restoring Key") return L"Restaurando chave...";
        if (stage == L"Packing TAR") return L"Empacotando arquivo TAR...";
        if (stage == L"Extracting TAR") return L"Extraindo arquivos com segurança...";
        return stage;
    }
    if (lang == ActiveLang::FrFR) {
        if (stage == L"Compressing") return L"Compression des données...";
        if (stage == L"Decompressing") return L"Décompression des données...";
        if (stage == L"Encrypting") return L"Chiffrement des données...";
        if (stage == L"Decrypting") return L"Déchiffrement des données...";
        if (stage == L"AONT Transform") return L"Transformation AONT en cours...";
        if (stage == L"AONT Invert") return L"Inversion de la transformation AONT...";
        if (stage == L"RS Encoding") return L"Création des fragments Reed-Solomon...";
        if (stage == L"RS Decoding") return L"Reconstruction Reed-Solomon...";
        if (stage == L"Restoring Key") return L"Restauration de la clé...";
        if (stage == L"Packing TAR") return L"Création de l'archive TAR...";
        if (stage == L"Extracting TAR") return L"Extraction sécurisée des fichiers...";
        return stage;
    }
    if (lang == ActiveLang::DeDE) {
        if (stage == L"Compressing") return L"Daten werden komprimiert...";
        if (stage == L"Decompressing") return L"Daten werden entpackt...";
        if (stage == L"Encrypting") return L"Daten werden verschlüsselt...";
        if (stage == L"Decrypting") return L"Daten werden entschlüsselt...";
        if (stage == L"AONT Transform") return L"AONT-Transformation läuft...";
        if (stage == L"AONT Invert") return L"AONT-Umkehrung läuft...";
        if (stage == L"RS Encoding") return L"Reed-Solomon-Shards werden erstellt...";
        if (stage == L"RS Decoding") return L"Reed-Solomon-Wiederherstellung läuft...";
        if (stage == L"Restoring Key") return L"Schlüssel wird wiederhergestellt...";
        if (stage == L"Packing TAR") return L"TAR-Archiv wird erstellt...";
        if (stage == L"Extracting TAR") return L"Dateien werden sicher extrahiert...";
        return stage;
    }
    if (lang == ActiveLang::JaJP) {
        if (stage == L"Compressing") return L"データを圧縮しています...";
        if (stage == L"Decompressing") return L"データを展開しています...";
        if (stage == L"Encrypting") return L"データを暗号化しています...";
        if (stage == L"Decrypting") return L"データを復号しています...";
        if (stage == L"AONT Transform") return L"AONT 変換を実行しています...";
        if (stage == L"AONT Invert") return L"AONT 逆変換を実行しています...";
        if (stage == L"RS Encoding") return L"Reed-Solomon シャードを生成しています...";
        if (stage == L"RS Decoding") return L"Reed-Solomon 誤り訂正復元を実行しています...";
        if (stage == L"Restoring Key") return L"分散鍵を復元しています...";
        if (stage == L"Packing TAR") return L"TAR アーカイブを作成しています...";
        if (stage == L"Extracting TAR") return L"ファイルを安全に復元しています...";
        return stage;
    }
    if (lang == ActiveLang::KoKR) {
        if (stage == L"Compressing") return L"데이터 압축 중...";
        if (stage == L"Decompressing") return L"데이터 압축 해제 중...";
        if (stage == L"Encrypting") return L"데이터 암호화 중...";
        if (stage == L"Decrypting") return L"데이터 복호화 중...";
        if (stage == L"AONT Transform") return L"AONT 변환 수행 중...";
        if (stage == L"AONT Invert") return L"AONT 역변환 수행 중...";
        if (stage == L"RS Encoding") return L"Reed-Solomon 샤드 생성 중...";
        if (stage == L"RS Decoding") return L"Reed-Solomon 오류 복원 수행 중...";
        if (stage == L"Restoring Key") return L"분할 키 복원 중...";
        if (stage == L"Packing TAR") return L"TAR 아카이브 패키징 중...";
        if (stage == L"Extracting TAR") return L"파일 안전 복원 중...";
        return stage;
    }
    return stage;
}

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

        lang_mode_ = load_lang_mode();
        active_lang_ = resolve_lang(lang_mode_);
        status_text_ = get_strings(active_lang_).status_ready;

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
    LangMode lang_mode_ = LangMode::System;
    ActiveLang active_lang_ = ActiveLang::ZhCN;

    HFONT font_ui_ = nullptr;
    HFONT font_bold_ = nullptr;
    HFONT font_title_ = nullptr;
    HFONT font_mono_ = nullptr;
    HFONT font_sub_ = nullptr;
    std::wstring active_font_face_;
    HBRUSH brush_bg_ = nullptr;
    HBRUSH brush_surface_ = nullptr;
    HICON icon_app_ = nullptr;

    InitialTab active_tab_ = InitialTab::Split;
    bool busy_ = false;
    std::atomic<bool> cancel_flag_{false};
    std::thread worker_thread_;

    std::vector<FlatButtonState> btn_states_;

    // Header controls
    HWND h_btn_about_ = nullptr;
    HWND h_btn_lang_ = nullptr;
    HWND h_tab_split_ = nullptr;
    HWND h_tab_restore_ = nullptr;
    HWND h_tab_keyrestore_ = nullptr;

    // Tab 1: Split controls
    HWND h_split_sec1_ = nullptr;
    HWND h_split_sec2_ = nullptr;
    HWND h_split_sec3_ = nullptr;
    HWND h_split_lbl_outdir_ = nullptr;
    HWND h_split_lbl_preset_ = nullptr;
    HWND h_split_lbl_k_ = nullptr;
    HWND h_split_lbl_n_ = nullptr;
    HWND h_split_lbl_comp_ = nullptr;
    HWND h_split_lbl_enc_ = nullptr;
    HWND h_split_lbl_p1_ = nullptr;
    HWND h_split_lbl_p2_ = nullptr;
    HWND h_split_lbl_kdf_ = nullptr;
    HWND h_split_lbl_kf_ = nullptr;
    HWND h_split_lbl_kd_ = nullptr;
    HWND h_split_lbl_kk_ = nullptr;
    HWND h_split_lbl_nk_ = nullptr;
    HWND h_split_list_ = nullptr;
    HWND h_split_outdir_ = nullptr;
    HWND h_split_btn_outdir_ = nullptr;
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
    HWND h_split_btn_kf_ = nullptr;
    HWND h_split_btn_kd_ = nullptr;
    HWND h_split_kk_ = nullptr;
    HWND h_split_nk_ = nullptr;
    HWND h_split_chk_also_ = nullptr;
    HWND h_split_run_ = nullptr;
    std::vector<std::wstring> split_inputs_;

    // Tab 2: Restore controls
    HWND h_rst_sec1_ = nullptr;
    HWND h_rst_sec2_ = nullptr;
    HWND h_rst_sec3_ = nullptr;
    HWND h_rst_seed_ = nullptr;
    HWND h_rst_group_list_ = nullptr;
    HWND h_rst_info_ = nullptr;
    HWND h_rst_lbl_pass_ = nullptr;
    HWND h_rst_lbl_keyfile_ = nullptr;
    HWND h_rst_lbl_keyshards_ = nullptr;
    HWND h_rst_lbl_outdir_ = nullptr;
    HWND h_rst_pass_ = nullptr;
    HWND h_rst_keyfile_ = nullptr;
    HWND h_rst_keyshards_ = nullptr;
    HWND h_rst_outdir_ = nullptr;
    HWND h_rst_btn_outdir_ = nullptr;
    HWND h_rst_key_info_ = nullptr;
    HWND h_rst_btn_run_ = nullptr;
    std::vector<DiscoveredArchiveGroup> rst_groups_;
    std::wstring rst_auto_restored_key_;
    std::wstring rst_info_mode_; // "idle" | "empty" | "missing" | "data"

    // Tab 3: Key Restore controls
    HWND h_krst_sec1_ = nullptr;
    HWND h_krst_sec2_ = nullptr;
    HWND h_krst_sec3_ = nullptr;
    HWND h_krst_lbl_outdir_ = nullptr;
    HWND h_krst_seed_ = nullptr;
    HWND h_krst_group_list_ = nullptr;
    HWND h_krst_info_ = nullptr;
    HWND h_krst_out_ = nullptr;
    HWND h_krst_btn_run_ = nullptr;
    std::vector<DiscoveredKeyGroup> krst_groups_;
    std::wstring krst_info_mode_; // "idle" | "empty" | "missing" | "data"

    // Status bar
    std::wstring status_text_;
    bool status_is_error_ = false;
    int progress_pct_ = 0; // 0..100

    std::set<HWND> split_page_hwnds_;
    std::set<HWND> restore_page_hwnds_;
    std::set<HWND> keyrestore_page_hwnds_;
    int last_valid_k_ = 3;
    int last_valid_n_ = 5;
    int last_valid_kk_ = 3;
    int last_valid_nk_ = 5;
    int pending_kn_changed_id_ = 0;
    int pending_key_kn_changed_id_ = 0;
    bool pending_kn_from_dropdown_ = false;
    bool kn_sync_posted_ = false;
    bool kn_sync_suppress_ = false;
    bool kn_checking_ = false;
    bool status_is_kn_validation_err_ = false;

    int S(int px) const { return ScaleDpi(px, dpi_); }
    const LangStrings& L10n() const { return get_strings(active_lang_); }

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
        return make_ctrl(0, L"STATIC", text, SS_LEFT | SS_CENTERIMAGE | SS_NOPREFIX, x, y, w, h, id, false);
    }

    HWND make_kn_label(const wchar_t* text, int x, int y, int w, int h, int id = -1) {
        return make_ctrl(0, L"STATIC", text, SS_OWNERDRAW | SS_NOPREFIX, x, y, w, h, id, false);
    }

    int measure_label_width(const std::wstring& text) {
        if (!font_ui_ || text.empty()) return 0;
        HDC hdc = GetDC(hwnd_);
        if (!hdc) return 0;
        int total_px = 0;
        size_t pos = std::wstring::npos;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] >= 0x2080 && text[i] <= 0x209F) {
                pos = i;
                break;
            }
        }
        HGDIOBJ old = SelectObject(hdc, font_ui_);
        if (pos == std::wstring::npos) {
            SIZE sz{};
            GetTextExtentPoint32W(hdc, text.c_str(), static_cast<int>(text.size()), &sz);
            total_px = sz.cx;
        } else {
            SIZE sz_main{};
            GetTextExtentPoint32W(hdc, text.substr(0, pos).c_str(), static_cast<int>(pos), &sz_main);
            total_px += sz_main.cx;
            if (font_sub_) SelectObject(hdc, font_sub_);
            std::wstring sub = text.substr(pos);
            for (auto& ch : sub) {
                if (ch == 0x2096) ch = L'k';
            }
            SIZE sz_sub{};
            GetTextExtentPoint32W(hdc, sub.c_str(), static_cast<int>(sub.size()), &sz_sub);
            total_px += sz_sub.cx + S(1);
        }
        if (old) SelectObject(hdc, old);
        ReleaseDC(hwnd_, hdc);
        return MulDiv(total_px, 96, static_cast<int>(dpi_ ? dpi_ : 96));
    }

    void draw_kn_label(const DRAWITEMSTRUCT& dis) {
        HDC hdc = dis.hDC;
        RECT rc = dis.rcItem;
        FillRect(hdc, &rc, brush_bg_ ? brush_bg_ : static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));

        std::wstring text = get_edit_text(dis.hwndItem);
        if (text.empty()) return;

        size_t sub_pos = std::wstring::npos;
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] >= 0x2080 && text[i] <= 0x209F) {
                sub_pos = i;
                break;
            }
        }

        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, Palette::Text);
        HFONT old_f = font_ui_ ? static_cast<HFONT>(SelectObject(hdc, font_ui_)) : nullptr;

        if (sub_pos == std::wstring::npos) {
            DrawTextW(hdc, text.c_str(), -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        } else {
            std::wstring main_part = text.substr(0, sub_pos);
            std::wstring sub_part = text.substr(sub_pos);
            for (auto& ch : sub_part) {
                if (ch == 0x2096) ch = L'k';
            }

            TEXTMETRICW tm_main{};
            GetTextMetricsW(hdc, &tm_main);
            int y_main = rc.top + ((rc.bottom - rc.top) - tm_main.tmHeight) / 2;
            RECT main_rc{rc.left, y_main, rc.right, y_main + tm_main.tmHeight};
            DrawTextW(hdc, main_part.c_str(), -1, &main_rc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);

            SIZE sz_main{};
            GetTextExtentPoint32W(hdc, main_part.c_str(), static_cast<int>(main_part.size()), &sz_main);

            if (font_sub_) SelectObject(hdc, font_sub_);
            TEXTMETRICW tm_sub{};
            GetTextMetricsW(hdc, &tm_sub);
            int sub_x = rc.left + sz_main.cx;
            int cap_h = std::max(1, static_cast<int>(tm_main.tmAscent - tm_main.tmInternalLeading));
            int sub_drop = std::max(S(3), (cap_h + 2) / 4);
            int sub_baseline = y_main + tm_main.tmAscent + sub_drop;
            int sub_y = sub_baseline - tm_sub.tmAscent;
            TextOutW(hdc, sub_x, sub_y, sub_part.c_str(), static_cast<int>(sub_part.size()));
        }

        if (old_f) SelectObject(hdc, old_f);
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

    void set_ctrl_rect_logical(HWND ctrl, int x_logical, int y_logical, int w_logical, int h_logical) {
        if (!ctrl) return;
        SetWindowPos(ctrl, nullptr, S(x_logical), S(y_logical), S(w_logical), S(h_logical),
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }

    int place_labeled_input_px(HWND lbl, HWND inp, int lbl_x_px, int right_edge_px, int gap_px, int fixed_w_px = -1) {
        int tw_px = measure_label_width(get_edit_text(lbl));
        int inp_x_px = lbl_x_px + tw_px + gap_px;
        if (lbl) SetWindowPos(lbl, nullptr, lbl_x_px, 0, tw_px + ScaleDpi(2, dpi_), 0,
                              SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
        int target_w = (fixed_w_px > 0) ? fixed_w_px : std::max(40, right_edge_px - inp_x_px);
        if (inp) {
            RECT irc{};
            GetWindowRect(inp, &irc);
            MapWindowPoints(nullptr, hwnd_, reinterpret_cast<POINT*>(&irc), 2);
            SetWindowPos(inp, nullptr, inp_x_px, irc.top, target_w, irc.bottom - irc.top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            wchar_t cls[32]{};
            GetClassNameW(inp, cls, 32);
            if (_wcsicmp(cls, L"ComboBox") == 0) {
                SendMessageW(inp, CB_SETDROPPEDWIDTH, target_w, 0);
            }
        }
        return inp_x_px;
    }

    void set_ctrl_px(HWND ctrl, int x_px, int y_px, int w_px, int h_px) {
        if (!ctrl) return;
        SetWindowPos(ctrl, nullptr, x_px, y_px, w_px, h_px, SWP_NOZORDER | SWP_NOACTIVATE);
        wchar_t cls[32]{};
        GetClassNameW(ctrl, cls, 32);
        if (_wcsicmp(cls, L"ComboBox") == 0) {
            SendMessageW(ctrl, CB_SETDROPPEDWIDTH, w_px, 0);
        }
    }

    int place_labeled_input(HWND lbl, HWND inp, int lbl_x, int inp_w, int gap_logical) {
        int tw = measure_label_width(get_edit_text(lbl));
        int inp_x = lbl_x + tw + gap_logical;
        set_ctrl_xyw(lbl, lbl_x, tw + 2);
        set_ctrl_xyw(inp, inp_x, inp_w);
        wchar_t cls[32]{};
        if (inp && GetClassNameW(inp, cls, 32) && _wcsicmp(cls, L"ComboBox") == 0) {
            SendMessageW(inp, CB_SETDROPPEDWIDTH, S(inp_w), 0);
        }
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

    int fit_btn_width(HWND btn, int min_w, int pad) {
        if (!btn) return min_w;
        return std::max(min_w, measure_label_width(get_edit_text(btn)) + pad);
    }

    HWND make_flat_btn(const wchar_t* text, int x, int y, int w, int h, int id, FlatBtnStyle st = FlatBtnStyle::Secondary) {
        while (btn_states_.size() <= static_cast<size_t>(id)) btn_states_.push_back({});
        btn_states_[id].style = st;
        HWND btn = make_ctrl(0, L"BUTTON", text, BS_OWNERDRAW | WS_TABSTOP, x, y, w, h, id, false);
        if (btn && st == FlatBtnStyle::TextHover) {
            SetWindowSubclass(btn, &MainWindow::TextHoverBtnSubclassProc,
                              static_cast<UINT_PTR>(id), reinterpret_cast<DWORD_PTR>(this));
        }
        return btn;
    }

    void populate_combo(HWND cb, const wchar_t* const* items, int count, int sel, int x, int y, int w, int h, bool editable = false) {
        if (!cb) return;
        SendMessageW(cb, WM_SETREDRAW, FALSE, 0);
        SendMessageW(cb, CB_RESETCONTENT, 0, 0);
        for (int i = 0; i < count; ++i) {
            SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(items[i]));
        }
        SendMessageW(cb, WM_SETREDRAW, TRUE, 0);
        if (!editable && sel >= 0 && sel < count) {
            SendMessageW(cb, CB_SETCURSEL, sel, 0);
        } else if (editable && sel >= 0 && sel < count) {
            set_edit_text(cb, items[sel]);
        }
        set_ctrl_px(cb, S(x), S(y), S(w), S(h));
    }

    HWND make_combo(const wchar_t* const* items, int count, int sel, int x, int y, int w, int h, int id, bool editable = false) {
        DWORD st = (editable ? CBS_DROPDOWN : CBS_DROPDOWNLIST) | WS_VSCROLL | WS_TABSTOP;
        HWND cb = make_ctrl(0, L"COMBOBOX", L"", st, x, y, w, h, id);
        for (int i = 0; i < count; ++i) {
            SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(items[i]));
        }
        if (!editable && sel >= 0 && sel < count) SendMessageW(cb, CB_SETCURSEL, sel, 0);
        else if (editable && sel >= 0 && sel < count) set_edit_text(cb, items[sel]);
        SendMessageW(cb, CB_SETDROPPEDWIDTH, S(w), 0);
        return cb;
    }

    void update_header_layout() {
        const int R = 536;
        const int kHeaderBtnGap = 10;
        const auto& S10n = L10n();

        // Right-align "关于 / About" flush with the content right edge (R=536),
        // and place "语言 / Language" directly to its left with crisp spacing.
        SetWindowTextW(h_btn_about_, S10n.btn_about);
        SetWindowTextW(h_btn_lang_, S10n.btn_language);

        const int about_w = std::max(52, measure_label_width(S10n.btn_about) + 22);
        const int lang_w  = std::max(56, measure_label_width(S10n.btn_language) + 22);
        const int about_x = R - about_w;
        const int lang_x  = about_x - kHeaderBtnGap - lang_w;

        set_ctrl_rect_logical(h_btn_about_, about_x, 12, about_w, 30);
        set_ctrl_rect_logical(h_btn_lang_,  lang_x,  12, lang_w,  30);

        // Keep exact Chinese tab dimensions & positions in both Chinese and English
        SetWindowTextW(h_tab_split_, S10n.tab_split);
        SetWindowTextW(h_tab_restore_, S10n.tab_restore);
        SetWindowTextW(h_tab_keyrestore_, S10n.tab_keyrestore);
        set_ctrl_rect_logical(h_tab_split_, 24, 58, 110, 30);
        set_ctrl_rect_logical(h_tab_restore_, 140, 58, 110, 30);
        set_ctrl_rect_logical(h_tab_keyrestore_, 256, 58, 110, 30);
    }

    void relayout_split_page() {
        const int L = 24;
        const int R = 536;
        const int GAP_LEFT = 14;
        const auto& S10n = L10n();

        const int browse_w = fit_btn_width(h_split_btn_outdir_, 76, 22);
        const int browse_x = R - browse_w;
        const int out_x = L + measure_label_width(S10n.lbl_outdir) + GAP_LEFT;
        place_labeled_input(h_split_lbl_outdir_, h_split_outdir_, L, (browse_x - 4) - out_x, GAP_LEFT);
        center_label_to(h_split_lbl_outdir_, h_split_outdir_);
        set_ctrl_rect_logical(h_split_btn_outdir_, browse_x, 352, browse_w, 24);
        align_control_y(h_split_btn_outdir_, 352, 24);

        // Right-aligned K & N pairs (unified GAP_LEFT spacing matching all other labels)
        const int kn_w = 96;
        const int kn_pair_gap = 16;
        const int n_tw = measure_label_width(S10n.lbl_n);
        const int n_lbl_x = R - kn_w - GAP_LEFT - n_tw;
        place_labeled_input(h_split_lbl_n_, h_split_n_, n_lbl_x, kn_w, GAP_LEFT);

        const int k_tw = measure_label_width(S10n.lbl_k);
        const int k_inp_x = n_lbl_x - kn_pair_gap - kn_w;
        const int k_lbl_x = k_inp_x - GAP_LEFT - k_tw;
        place_labeled_input(h_split_lbl_k_, h_split_k_, k_lbl_x, kn_w, GAP_LEFT);

        // Full-width comboboxes span flush from L + label + gap all the way to R=536
        auto layout_full_combo = [&](HWND lbl, HWND cb, int y, int drop_h) {
            int tw = measure_label_width(get_edit_text(lbl));
            int cb_x = L + tw + GAP_LEFT;
            int cb_w = R - cb_x;
            set_ctrl_rect_logical(lbl, L, y, tw + 2, 24);
            set_ctrl_rect_logical(cb, cb_x, y, cb_w, drop_h);
            SendMessageW(cb, CB_SETDROPPEDWIDTH, S(cb_w), 0);
            center_label_to(lbl, cb);
        };

        layout_full_combo(h_split_lbl_preset_, h_split_preset_, 430, 260);
        layout_full_combo(h_split_lbl_comp_,   h_split_compress_, 500, 180);
        layout_full_combo(h_split_lbl_enc_,    h_split_encmode_, 602, 180);

        int p1_tw = measure_label_width(S10n.lbl_pass1);
        int p2_tw = measure_label_width(S10n.lbl_pass2);
        int p1_inp_w = 176;
        int p2_inp_w = 170;
        if (p1_tw + p2_tw > 112) {
            p1_inp_w = std::clamp((450 - p1_tw - p2_tw) / 2, 110, 176);
            p2_inp_w = p1_inp_w;
        }
        int p1_x = place_labeled_input(h_split_lbl_p1_, h_split_pass1_, L, p1_inp_w, GAP_LEFT);
        int p1_right = p1_x + p1_inp_w;
        int p2_lbl_x = R - p2_inp_w - GAP_LEFT - p2_tw;
        if (p2_lbl_x < p1_right + 14) p2_lbl_x = p1_right + 14;
        p2_inp_w = std::max(100, R - p2_lbl_x - GAP_LEFT - p2_tw);
        place_labeled_input(h_split_lbl_p2_, h_split_pass2_, p2_lbl_x, p2_inp_w, GAP_LEFT);
        layout_full_combo(h_split_lbl_kdf_, h_split_kdf_, 670, 160);
        center_label_to(h_split_lbl_p1_, h_split_pass1_);
        center_label_to(h_split_lbl_p2_, h_split_pass2_);

        // Single keyfile mode (button flush right at R=536)
        const int kf_btn_w = fit_btn_width(h_split_btn_kf_, 122, 26);
        const int kf_btn_x = R - kf_btn_w;
        int kf_x = L + measure_label_width(S10n.lbl_keyfile_path) + GAP_LEFT;
        set_ctrl_rect_logical(h_split_lbl_kf_, L, 636, measure_label_width(S10n.lbl_keyfile_path) + 2, 24);
        set_ctrl_rect_logical(h_split_keyfile_, kf_x, 636, (kf_btn_x - 4) - kf_x, 24);
        set_ctrl_rect_logical(h_split_btn_kf_, kf_btn_x, 636, kf_btn_w, 24);
        center_label_to(h_split_lbl_kf_, h_split_keyfile_);

        // Sharded key mode (button flush right at R=536, matching Output Folder browse button)
        int kd_x = L + measure_label_width(S10n.lbl_keydir) + GAP_LEFT;
        set_ctrl_rect_logical(h_split_lbl_kd_, L, 636, measure_label_width(S10n.lbl_keydir) + 2, 24);
        set_ctrl_rect_logical(h_split_keydir_, kd_x, 636, (browse_x - 4) - kd_x, 24);
        set_ctrl_rect_logical(h_split_btn_kd_, browse_x, 636, browse_w, 24);
        center_label_to(h_split_lbl_kd_, h_split_keydir_);

        const int nk_tw = measure_label_width(S10n.lbl_nk);
        const int nk_lbl_x = R - kn_w - GAP_LEFT - nk_tw;
        place_labeled_input(h_split_lbl_nk_, h_split_nk_, nk_lbl_x, kn_w, GAP_LEFT);

        const int kk_tw = measure_label_width(S10n.lbl_kk);
        const int kk_inp_x = nk_lbl_x - kn_pair_gap - kn_w;
        const int kk_lbl_x = kk_inp_x - GAP_LEFT - kk_tw;
        place_labeled_input(h_split_lbl_kk_, h_split_kk_, kk_lbl_x, kn_w, GAP_LEFT);
        center_label_to(h_split_lbl_kk_, h_split_kk_);
        center_label_to(h_split_lbl_nk_, h_split_nk_);

        const int run_w = fit_btn_width(h_split_run_, 160, 32);
        set_ctrl_rect_logical(h_split_run_, R - run_w, 732, run_w, 32);
    }

    void relayout_restore_page() {
        const int L = 24;
        const int R = 536;
        const int GAP_LEFT = 14;
        const auto& S10n = L10n();

        // Row 1: seed input + Scan Folder + Add Shards... (flush right at R=536)
        HWND btn_scan = GetDlgItem(hwnd_, IDC_RST_SCAN_DIR);
        HWND btn_add  = GetDlgItem(hwnd_, IDC_RST_ADD_SHARDS);
        const int scan_w = fit_btn_width(btn_scan, 82, 22);
        const int add_w  = fit_btn_width(btn_add,  82, 22);
        const int add_x  = R - add_w;
        const int scan_x = add_x - 4 - scan_w;
        set_ctrl_rect_logical(h_rst_seed_, L, 136, scan_x - 4 - L, 25);
        set_ctrl_rect_logical(btn_scan, scan_x, 136, scan_w, 25);
        set_ctrl_rect_logical(btn_add,  add_x,  136, add_w,  25);

        // Row 2: Verify Integrity + Clear
        HWND btn_ver = GetDlgItem(hwnd_, IDC_RST_BTN_VERIFY);
        HWND btn_clr = GetDlgItem(hwnd_, IDC_RST_CLEAR);
        const int ver_w = fit_btn_width(btn_ver, 138, 26);
        const int clr_w = fit_btn_width(btn_clr, 60, 22);
        set_ctrl_rect_logical(btn_ver, L, 170, ver_w, 25);
        set_ctrl_rect_logical(btn_clr, L + ver_w + 4, 170, clr_w, 25);

        int pass_x = L + measure_label_width(S10n.lbl_rst_pass) + GAP_LEFT;
        place_labeled_input(h_rst_lbl_pass_, h_rst_pass_, L, R - pass_x, GAP_LEFT);
        center_label_to(h_rst_lbl_pass_, h_rst_pass_);

        const int pick_w = std::max(
            fit_btn_width(GetDlgItem(hwnd_, IDC_RST_KEYFILE_BR), 104, 22),
            fit_btn_width(GetDlgItem(hwnd_, IDC_RST_KEYSHARDS_BR), 104, 22));
        const int pick_x = R - pick_w;

        int kf_rx = place_labeled_input(h_rst_lbl_keyfile_, h_rst_keyfile_, L, (pick_x - 4) - (L + measure_label_width(S10n.lbl_rst_keyfile) + GAP_LEFT), GAP_LEFT);
        set_ctrl_rect_logical(h_rst_keyfile_, kf_rx, 514, (pick_x - 4) - kf_rx, 24);
        set_ctrl_rect_logical(GetDlgItem(hwnd_, IDC_RST_KEYFILE_BR), pick_x, 514, pick_w, 24);
        center_label_to(h_rst_lbl_keyfile_, h_rst_keyfile_);

        int ks_rx = place_labeled_input(h_rst_lbl_keyshards_, h_rst_keyshards_, L, (pick_x - 4) - (L + measure_label_width(S10n.lbl_rst_keyshards) + GAP_LEFT), GAP_LEFT);
        set_ctrl_rect_logical(h_rst_keyshards_, ks_rx, 542, (pick_x - 4) - ks_rx, 24);
        set_ctrl_rect_logical(GetDlgItem(hwnd_, IDC_RST_KEYSHARDS_BR), pick_x, 542, pick_w, 24);
        center_label_to(h_rst_lbl_keyshards_, h_rst_keyshards_);

        const int browse_w = fit_btn_width(h_rst_btn_outdir_, 76, 22);
        const int browse_x = R - browse_w;
        int out_rx = L + measure_label_width(S10n.lbl_outdir) + GAP_LEFT;
        place_labeled_input(h_rst_lbl_outdir_, h_rst_outdir_, L, (browse_x - 4) - out_rx, GAP_LEFT);
        center_label_to(h_rst_lbl_outdir_, h_rst_outdir_);
        set_ctrl_rect_logical(h_rst_btn_outdir_, browse_x, 514, browse_w, 24);

        const int run_w = fit_btn_width(h_rst_btn_run_, 160, 32);
        set_ctrl_rect_logical(h_rst_btn_run_, R - run_w, 732, run_w, 32);
    }

    void relayout_keyrestore_page() {
        const int L = 24;
        const int R = 536;
        const int GAP_LEFT = 14;
        const auto& S10n = L10n();

        // Row 1: seed input + Scan Folder + Add Shards... (flush right at R=536)
        HWND btn_scan = GetDlgItem(hwnd_, IDC_KRST_SCAN_DIR);
        HWND btn_add  = GetDlgItem(hwnd_, IDC_KRST_ADD_KEYS);
        const int scan_w = fit_btn_width(btn_scan, 82, 22);
        const int add_w  = fit_btn_width(btn_add,  82, 22);
        const int add_x  = R - add_w;
        const int scan_x = add_x - 4 - scan_w;
        set_ctrl_rect_logical(h_krst_seed_, L, 136, scan_x - 4 - L, 25);
        set_ctrl_rect_logical(btn_scan, scan_x, 136, scan_w, 25);
        set_ctrl_rect_logical(btn_add,  add_x,  136, add_w,  25);

        // Row 2: Verify Integrity + Clear
        HWND btn_ver = GetDlgItem(hwnd_, IDC_KRST_BTN_VERIFY);
        HWND btn_clr = GetDlgItem(hwnd_, IDC_KRST_CLEAR);
        const int ver_w = fit_btn_width(btn_ver, 138, 26);
        const int clr_w = fit_btn_width(btn_clr, 60, 22);
        set_ctrl_rect_logical(btn_ver, L, 170, ver_w, 25);
        set_ctrl_rect_logical(btn_clr, L + ver_w + 4, 170, clr_w, 25);

        HWND btn_out_br = GetDlgItem(hwnd_, IDC_KRST_OUT_BR);
        const int browse_w = fit_btn_width(btn_out_br, 76, 22);
        const int browse_x = R - browse_w;
        int out_x = measure_label_width(S10n.lbl_outdir) + L + GAP_LEFT;
        place_labeled_input(h_krst_lbl_outdir_, h_krst_out_, L, (browse_x - 4) - out_x, GAP_LEFT);
        center_label_to(h_krst_lbl_outdir_, h_krst_out_);
        set_ctrl_rect_logical(btn_out_br, browse_x, 514, browse_w, 24);

        const int run_w = fit_btn_width(h_krst_btn_run_, 240, 32);
        set_ctrl_rect_logical(h_krst_btn_run_, R - run_w, 732, run_w, 32);
    }

    void rebuild_split_grouping_labels() {
        // Section 1 & 2 titles are tracked by ID; update by walking split_page_hwnds_
        const auto& S10n = L10n();
        for (HWND h : split_page_hwnds_) {
            int cid = GetDlgCtrlID(h);
            if (cid == IDC_SPLIT_SEC1) SetWindowTextW(h, S10n.split_sec1);
            else if (cid == IDC_SPLIT_SEC2) SetWindowTextW(h, S10n.split_sec2);
            else if (cid == IDC_SPLIT_SEC3) SetWindowTextW(h, S10n.split_sec3);
            else if (cid == -101) SetWindowTextW(h, S10n.lbl_pass1);
            else if (cid == -102) SetWindowTextW(h, S10n.lbl_pass2);
            else if (cid == -103) SetWindowTextW(h, S10n.lbl_kdf);
            else if (cid == -104) SetWindowTextW(h, S10n.lbl_keyfile_path);
            else if (cid == -105) SetWindowTextW(h, S10n.lbl_keydir);
            else if (cid == -106) SetWindowTextW(h, S10n.lbl_kk);
            else if (cid == -107) SetWindowTextW(h, S10n.lbl_nk);
        }
        for (HWND h : restore_page_hwnds_) {
            int cid = GetDlgCtrlID(h);
            if (cid == IDC_RST_SEC1) SetWindowTextW(h, S10n.rst_sec1);
            else if (cid == IDC_RST_SEC2) SetWindowTextW(h, S10n.rst_sec2);
            else if (cid == IDC_RST_SEC3) SetWindowTextW(h, S10n.rst_sec3);
        }
        for (HWND h : keyrestore_page_hwnds_) {
            int cid = GetDlgCtrlID(h);
            if (cid == IDC_KRST_SEC1) SetWindowTextW(h, S10n.krst_sec1);
            else if (cid == IDC_KRST_SEC2) SetWindowTextW(h, S10n.krst_sec2);
            else if (cid == IDC_KRST_SEC3) SetWindowTextW(h, S10n.krst_sec3);
        }
    }

    void reformat_group_listboxes() {
        const auto& S10n = L10n();
        if (!rst_groups_.empty()) {
            int prev_sel = static_cast<int>(SendMessageW(h_rst_group_list_, LB_GETCURSEL, 0, 0));
            SendMessageW(h_rst_group_list_, LB_RESETCONTENT, 0, 0);
            for (const auto& g : rst_groups_) {
                std::wstring line = utf8_to_wide(g.archive_name_utf8)
                    + L"   |   " + std::to_wstring(g.k_threshold) + L"-of-" + std::to_wstring(g.n_total)
                    + L"   |   " + encrypt_mode_label(g.encrypt_mode)
                    + L"   |   " + S10n.grp_valid_prefix + std::to_wstring(g.valid_indices.size())
                    + S10n.grp_valid_suffix + std::to_wstring(g.n_total)
                    + (g.can_restore() ? S10n.grp_restorable : S10n.grp_insufficient);
                SendMessageW(h_rst_group_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
            }
            if (prev_sel < 0 || prev_sel >= static_cast<int>(rst_groups_.size())) prev_sel = 0;
            SendMessageW(h_rst_group_list_, LB_SETCURSEL, prev_sel, 0);
            update_restore_selection_info();
        } else {
            if (rst_info_mode_ == L"idle") SetWindowTextW(h_rst_info_, S10n.rst_idle_info);
            else if (rst_info_mode_ == L"empty") SetWindowTextW(h_rst_info_, S10n.rst_empty_info);
            else if (rst_info_mode_ == L"missing") SetWindowTextW(h_rst_info_, S10n.rst_path_missing_info);
        }

        if (!krst_groups_.empty()) {
            int prev_sel = static_cast<int>(SendMessageW(h_krst_group_list_, LB_GETCURSEL, 0, 0));
            SendMessageW(h_krst_group_list_, LB_RESETCONTENT, 0, 0);
            for (const auto& g : krst_groups_) {
                std::wstring line = utf8_to_wide(g.label_utf8)
                    + L"   |   " + std::to_wstring(g.kk_threshold) + L"-of-" + std::to_wstring(g.nk_total)
                    + L"   |   " + S10n.grp_valid_prefix + std::to_wstring(g.valid_xs.size())
                    + S10n.grp_valid_suffix + std::to_wstring(g.nk_total)
                    + (g.can_restore() ? S10n.grp_key_restorable : S10n.grp_key_insufficient);
                SendMessageW(h_krst_group_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
            }
            if (prev_sel < 0 || prev_sel >= static_cast<int>(krst_groups_.size())) prev_sel = 0;
            SendMessageW(h_krst_group_list_, LB_SETCURSEL, prev_sel, 0);
            const auto& kg = krst_groups_[prev_sel];
            std::wstring info = std::wstring(S10n.grp_key_set_prefix) + format_uuid_short(kg.key_set_id)
                + S10n.grp_key_threshold + std::to_wstring(kg.kk_threshold)
                + S10n.grp_key_valid_prefix + std::to_wstring(kg.valid_xs.size())
                + L"/" + std::to_wstring(kg.nk_total)
                + (kg.can_restore() ? S10n.grp_key_restorable : S10n.grp_key_insufficient);
            SetWindowTextW(h_krst_info_, info.c_str());
        } else {
            if (krst_info_mode_ == L"idle") SetWindowTextW(h_krst_info_, S10n.krst_idle_info);
            else if (krst_info_mode_ == L"empty") SetWindowTextW(h_krst_info_, S10n.krst_empty_info);
            else if (krst_info_mode_ == L"missing") SetWindowTextW(h_krst_info_, S10n.krst_path_missing_info);
        }
    }

    void sync_shell_context_menu(bool force) {
#ifndef SSS_PORTABLE
        sync_user_context_menu_if_installed(get_module_exe_path(), active_lang_, force);
#else
        (void)force;
#endif
    }

    void apply_language() {
        active_lang_ = resolve_lang(lang_mode_);
        const wchar_t* wanted_face = ui_font_family_for_lang(active_lang_);
        if (active_font_face_ != wanted_face) {
            rebuild_fonts_for_lang();
        }
        const auto& S10n = L10n();

        update_header_layout();

        // Buttons & labels across Split tab (flush to R=536)
        rebuild_split_grouping_labels();
        HWND btn_af = GetDlgItem(hwnd_, IDC_SPLIT_ADD_FILES);
        HWND btn_ad = GetDlgItem(hwnd_, IDC_SPLIT_ADD_FOLDER);
        HWND btn_rm = GetDlgItem(hwnd_, IDC_SPLIT_REMOVE);
        HWND btn_cl = GetDlgItem(hwnd_, IDC_SPLIT_CLEAR);
        SetWindowTextW(btn_af, S10n.btn_add_files);
        SetWindowTextW(btn_ad, S10n.btn_add_folder);
        SetWindowTextW(btn_rm, S10n.btn_remove);
        SetWindowTextW(btn_cl, S10n.btn_clear);
        if (active_lang_ == ActiveLang::ZhCN) {
            set_ctrl_rect_logical(btn_af, 268, 130, 84, 24);
            set_ctrl_rect_logical(btn_ad, 356, 130, 88, 24);
            set_ctrl_rect_logical(btn_rm, 448, 130, 42, 24);
            set_ctrl_rect_logical(btn_cl, 494, 130, 42, 24);
        } else {
            const int R = 536;
            const int GAP = 6;
            const int w_af = fit_btn_width(btn_af, 94, 24);
            const int w_ad = fit_btn_width(btn_ad, 96, 24);
            const int w_rm = fit_btn_width(btn_rm, 46, 24);
            const int w_cl = fit_btn_width(btn_cl, 42, 24);
            const int x_cl = R - w_cl;
            const int x_rm = x_cl - GAP - w_rm;
            const int x_ad = x_rm - GAP - w_ad;
            const int x_af = x_ad - GAP - w_af;
            set_ctrl_rect_logical(btn_af, x_af, 130, w_af, 24);
            set_ctrl_rect_logical(btn_ad, x_ad, 130, w_ad, 24);
            set_ctrl_rect_logical(btn_rm, x_rm, 130, w_rm, 24);
            set_ctrl_rect_logical(btn_cl, x_cl, 130, w_cl, 24);
        }

        SetWindowTextW(h_split_lbl_outdir_, S10n.lbl_outdir);
        SetWindowTextW(h_split_btn_outdir_, S10n.btn_browse);
        SetWindowTextW(h_split_lbl_preset_, S10n.lbl_preset);
        SetWindowTextW(h_split_lbl_k_, S10n.lbl_k);
        SetWindowTextW(h_split_lbl_n_, S10n.lbl_n);
        SetWindowTextW(h_split_lbl_comp_, S10n.lbl_compress);
        SetWindowTextW(h_split_lbl_enc_, S10n.lbl_enc);
        SetWindowTextW(h_split_btn_kf_, S10n.btn_choose_loc);
        SetWindowTextW(h_split_btn_kd_, S10n.btn_browse);
        SetWindowTextW(h_split_chk_also_, S10n.chk_also_key);
        SetWindowTextW(h_split_run_, S10n.btn_start_split);

        // Preserve combo selections across language switches
        int comp_sel = static_cast<int>(SendMessageW(h_split_compress_, CB_GETCURSEL, 0, 0));
        if (comp_sel < 0) comp_sel = 0;
        int enc_sel = static_cast<int>(SendMessageW(h_split_encmode_, CB_GETCURSEL, 0, 0));
        if (enc_sel < 0) enc_sel = 0;
        int kdf_sel = static_cast<int>(SendMessageW(h_split_kdf_, CB_GETCURSEL, 0, 0));
        if (kdf_sel < 0) kdf_sel = 0;

        kn_sync_suppress_ = true;
        populate_combo(h_split_preset_, S10n.preset_labels, kPresetCount + 1, 0, 136, 430, 400, 260, true);
        set_edit_text(h_split_k_, std::to_wstring(last_valid_k_));
        set_edit_text(h_split_n_, std::to_wstring(last_valid_n_));
        populate_combo(h_split_compress_, S10n.comp_labels, 4, comp_sel, 136, 500, 400, 180, false);
        populate_combo(h_split_encmode_, S10n.enc_labels, 4, enc_sel, 136, 602, 400, 180, false);
        populate_combo(h_split_kdf_, S10n.kdf_labels, 3, kdf_sel, 136, 670, 400, 160, false);
        kn_sync_suppress_ = false;

        relayout_split_page();
        sync_preset_from_kn();
        strip_edit_border_vcenter(h_split_outdir_);
        strip_edit_border_vcenter(h_split_pass1_);
        strip_edit_border_vcenter(h_split_pass2_);
        strip_edit_border_vcenter(h_split_keyfile_);
        strip_edit_border_vcenter(h_split_keydir_);

        // Restore tab
        SetWindowTextW(GetDlgItem(hwnd_, IDC_RST_SCAN_DIR), S10n.btn_scan_dir);
        SetWindowTextW(GetDlgItem(hwnd_, IDC_RST_ADD_SHARDS), S10n.btn_add_shards);
        SetWindowTextW(GetDlgItem(hwnd_, IDC_RST_BTN_VERIFY), S10n.btn_verify_dir);
        SetWindowTextW(GetDlgItem(hwnd_, IDC_RST_CLEAR), S10n.btn_clear);
        SetWindowTextW(h_rst_lbl_pass_, S10n.lbl_rst_pass);
        SetWindowTextW(h_rst_lbl_keyfile_, S10n.lbl_rst_keyfile);
        SetWindowTextW(GetDlgItem(hwnd_, IDC_RST_KEYFILE_BR), S10n.btn_pick_ssskey);
        SetWindowTextW(h_rst_lbl_keyshards_, S10n.lbl_rst_keyshards);
        SetWindowTextW(GetDlgItem(hwnd_, IDC_RST_KEYSHARDS_BR), S10n.btn_pick_ssskey_shards);
        SetWindowTextW(h_rst_lbl_outdir_, S10n.lbl_outdir);
        SetWindowTextW(h_rst_btn_outdir_, S10n.btn_browse);
        SetWindowTextW(h_rst_btn_run_, S10n.btn_restore_run);
        relayout_restore_page();
        strip_edit_border_vcenter(h_rst_seed_);
        strip_edit_border_vcenter(h_rst_pass_);
        strip_edit_border_vcenter(h_rst_keyfile_);
        strip_edit_border_vcenter(h_rst_keyshards_);
        strip_edit_border_vcenter(h_rst_outdir_);

        // Key Restore tab
        SetWindowTextW(GetDlgItem(hwnd_, IDC_KRST_SCAN_DIR), S10n.btn_scan_dir);
        SetWindowTextW(GetDlgItem(hwnd_, IDC_KRST_ADD_KEYS), S10n.btn_add_shards);
        SetWindowTextW(GetDlgItem(hwnd_, IDC_KRST_BTN_VERIFY), S10n.btn_verify_dir);
        SetWindowTextW(GetDlgItem(hwnd_, IDC_KRST_CLEAR), S10n.btn_clear);
        SetWindowTextW(h_krst_lbl_outdir_, S10n.lbl_outdir);
        SetWindowTextW(GetDlgItem(hwnd_, IDC_KRST_OUT_BR), S10n.btn_browse);
        SetWindowTextW(h_krst_btn_run_, S10n.btn_keyrestore_run);
        relayout_keyrestore_page();
        strip_edit_border_vcenter(h_krst_seed_);
        strip_edit_border_vcenter(h_krst_out_);

        reformat_group_listboxes();
        update_restore_credential_visibility();

        if (!status_is_error_) {
            set_status(S10n.status_ready, false, false);
        }
        InvalidateRect(hwnd_, nullptr, TRUE);
    }

    void show_language_menu() {
        const auto& S10n = L10n();
        HMENU hMenu = CreatePopupMenu();
        if (!hMenu) return;

        struct LangMenuEntry {
            UINT cmd;
            LangMode mode;
            const wchar_t* label;
        };
        const LangMenuEntry kEntries[] = {
            {2,  LangMode::ZhCN, S10n.lang_zh_cn},
            {3,  LangMode::ZhTW, S10n.lang_zh_tw},
            {4,  LangMode::EnUS, S10n.lang_en},
            {5,  LangMode::FrFR, S10n.lang_fr},
            {6,  LangMode::DeDE, S10n.lang_de},
            {7,  LangMode::JaJP, S10n.lang_ja},
            {8,  LangMode::KoKR, S10n.lang_kr},
            {9,  LangMode::PtBR, S10n.lang_pt},
            {10, LangMode::RuRU, S10n.lang_ru},
            {11, LangMode::EsES, S10n.lang_es},
        };
        constexpr UINT kCmdSystem = 1;

        AppendMenuW(hMenu, MF_STRING | (lang_mode_ == LangMode::System ? MF_CHECKED : 0),
                    kCmdSystem, S10n.lang_system);
        AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
        for (const auto& e : kEntries) {
            AppendMenuW(hMenu, MF_STRING | (lang_mode_ == e.mode ? MF_CHECKED : 0),
                        e.cmd, e.label);
        }

        RECT br{};
        GetWindowRect(h_btn_lang_, &br);
        UINT cmd = TrackPopupMenuEx(hMenu, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_RIGHTBUTTON,
                                    br.left, br.bottom + S(2), hwnd_, nullptr);
        DestroyMenu(hMenu);

        if (cmd == kCmdSystem) {
            lang_mode_ = LangMode::System;
            save_lang_mode(lang_mode_);
            apply_language();
            sync_shell_context_menu(true);
            return;
        }
        for (const auto& e : kEntries) {
            if (cmd == e.cmd) {
                lang_mode_ = e.mode;
                save_lang_mode(lang_mode_);
                apply_language();
                sync_shell_context_menu(true);
                return;
            }
        }
    }

    std::wstring compress_mode_label_localized(CompressMode m) const {
        const auto& S10n = L10n();
        switch (m) {
            case CompressMode::Store:      return S10n.comp_short_labels[0];
            case CompressMode::XpressFast: return S10n.comp_short_labels[1];
            case CompressMode::MszipStd:   return S10n.comp_short_labels[2];
            case CompressMode::LzmsMax:    return S10n.comp_short_labels[3];
        }
        return S10n.comp_short_labels[4];
    }

    std::wstring encrypt_mode_label(EncryptMode m) const {
        const auto& S10n = L10n();
        switch (m) {
            case EncryptMode::None:           return S10n.enc_short_none;
            case EncryptMode::Password:       return S10n.enc_short_pass;
            case EncryptMode::SingleKeyFile:  return S10n.enc_short_single;
            case EncryptMode::ShardedKeyFile: return S10n.enc_short_sharded;
        }
        return L"-";
    }

    static BOOL CALLBACK apply_font_to_child_proc(HWND child, LPARAM lp) {
        SendMessageW(child, WM_SETFONT, static_cast<WPARAM>(lp), TRUE);
        return TRUE;
    }

    void rebuild_fonts_for_lang() {
        const wchar_t* face = ui_font_family_for_lang(active_lang_);
        HFONT new_ui    = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                      DEFAULT_PITCH, face);
        HFONT new_bold  = CreateFontW(-S(13), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                      DEFAULT_PITCH, face);
        HFONT new_title = CreateFontW(-S(18), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                      DEFAULT_PITCH, face);
        HFONT new_mono  = CreateFontW(-S(12), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                      FIXED_PITCH, L"Consolas");
        HFONT new_sub   = CreateFontW(-S(8), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                      DEFAULT_PITCH, face);

        HFONT old_ui    = font_ui_;
        HFONT old_bold  = font_bold_;
        HFONT old_title = font_title_;
        HFONT old_mono  = font_mono_;
        HFONT old_sub   = font_sub_;

        font_ui_    = new_ui;
        font_bold_  = new_bold;
        font_title_ = new_title;
        font_mono_  = new_mono;
        font_sub_   = new_sub;
        active_font_face_ = face;

        if (font_ui_) {
            EnumChildWindows(hwnd_, &MainWindow::apply_font_to_child_proc,
                             reinterpret_cast<LPARAM>(font_ui_));
        }

        if (old_ui) DeleteObject(old_ui);
        if (old_bold) DeleteObject(old_bold);
        if (old_title) DeleteObject(old_title);
        if (old_mono) DeleteObject(old_mono);
        if (old_sub) DeleteObject(old_sub);
    }

    void create_fonts() {
        rebuild_fonts_for_lang();
    }

    void build_controls() {
        create_fonts();
        brush_bg_ = CreateSolidBrush(Palette::Bg);
        brush_surface_ = CreateSolidBrush(Palette::Surface);
        icon_app_ = LoadIconW(hinst_, MAKEINTRESOURCEW(101));

        const auto& S10n = L10n();

        // Header top-right: "语言 / Language" on the left of "关于 / About",
        // both using the borderless 75%-black subtle light-gray hover style.
        h_btn_about_ = make_flat_btn(S10n.btn_about, 484, 12, 52, 30, IDC_BTN_ABOUT, FlatBtnStyle::TextHover);
        h_btn_lang_  = make_flat_btn(S10n.btn_language, 412, 12, 62, 30, IDC_BTN_LANG, FlatBtnStyle::TextHover);

        // Tabs (exact Chinese dimensions 110x30 at 24 / 140 / 256 for both Chinese and English labels)
        h_tab_split_      = make_flat_btn(S10n.tab_split,      24,  58, 110, 30, IDC_TAB_SPLIT,      FlatBtnStyle::Ghost);
        h_tab_restore_    = make_flat_btn(S10n.tab_restore,    140, 58, 110, 30, IDC_TAB_RESTORE,    FlatBtnStyle::Ghost);
        h_tab_keyrestore_ = make_flat_btn(S10n.tab_keyrestore, 256, 58, 110, 30, IDC_TAB_KEYRESTORE, FlatBtnStyle::Ghost);

        build_split_page();
        build_restore_page();
        build_keyrestore_page();

        apply_language();
        sync_shell_context_menu(false);
        switch_tab(launch_args_.tab);
        update_split_dynamic_ui();
    }

    void track_split(HWND h) { if (h) split_page_hwnds_.insert(h); }
    void track_restore(HWND h) { if (h) restore_page_hwnds_.insert(h); }
    void track_keyrestore(HWND h) { if (h) keyrestore_page_hwnds_.insert(h); }

    void build_split_page() {
        const int L = 24;
        const int R = 536;
        const auto& S10n = L10n();

        h_split_sec1_ = make_label(S10n.split_sec1, L, 104, R - L, 22, IDC_SPLIT_SEC1);
        track_split(h_split_sec1_);
        track_split(make_flat_btn(S10n.btn_add_files,  246, 130, 92, 24, IDC_SPLIT_ADD_FILES));
        track_split(make_flat_btn(S10n.btn_add_folder, 342, 130, 96, 24, IDC_SPLIT_ADD_FOLDER));
        track_split(make_flat_btn(S10n.btn_remove,     442, 130, 48, 24, IDC_SPLIT_REMOVE));
        track_split(make_flat_btn(S10n.btn_clear,      494, 130, 42, 24, IDC_SPLIT_CLEAR));

        h_split_list_ = make_ctrl(0, L"LISTBOX", L"", LBS_NOTIFY | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                                  L, 160, R - L, 182, -1);
        track_split(h_split_list_);

        // Output dir (positioned closer to the file listbox above than Section 2 title below)
        h_split_lbl_outdir_ = make_label(S10n.lbl_outdir, L, 352, 80, 24, IDC_SPLIT_LBL_OUTDIR);
        track_split(h_split_lbl_outdir_);
        h_split_outdir_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                    120, 352, 336, 24, IDC_SPLIT_OUTDIR);
        track_split(h_split_outdir_);
        h_split_btn_outdir_ = make_flat_btn(S10n.btn_browse, 460, 352, 76, 24, IDC_SPLIT_OUTDIR_BROWSE);
        track_split(h_split_btn_outdir_);

        // Sharding parameters & compression
        h_split_sec2_ = make_label(S10n.split_sec2, L, 398, R - L, 22, IDC_SPLIT_SEC2);
        track_split(h_split_sec2_);

        h_split_lbl_preset_ = make_label(S10n.lbl_preset, L, 430, 60, 24, IDC_SPLIT_LBL_PRESET);
        track_split(h_split_lbl_preset_);
        h_split_preset_ = make_combo(S10n.preset_labels, kPresetCount + 1, 0, 120, 430, R - 120, 260, IDC_SPLIT_PRESET, true);
        track_split(h_split_preset_);

        h_split_lbl_k_ = make_kn_label(S10n.lbl_k, 168, 464, 80, 24, IDC_SPLIT_LBL_K);
        track_split(h_split_lbl_k_);
        h_split_k_ = make_ctrl(0, L"COMBOBOX", L"", CBS_DROPDOWN | WS_VSCROLL | WS_TABSTOP,
                               248, 464, 96, 240, IDC_SPLIT_EDIT_K);
        for (const wchar_t* s : {L"2", L"3", L"4", L"5", L"10", L"20"}) {
            SendMessageW(h_split_k_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        }
        set_edit_text(h_split_k_, L"3");
        attach_combo_edit_filter(h_split_k_, EditFilterMode::DigitsOnly);
        track_split(h_split_k_);

        h_split_lbl_n_ = make_kn_label(S10n.lbl_n, 367, 464, 80, 24, IDC_SPLIT_LBL_N);
        track_split(h_split_lbl_n_);
        h_split_n_ = make_ctrl(0, L"COMBOBOX", L"", CBS_DROPDOWN | WS_VSCROLL | WS_TABSTOP,
                               440, 464, 96, 240, IDC_SPLIT_EDIT_N);
        for (const wchar_t* s : {L"3", L"5", L"7", L"9", L"16", L"64"}) {
            SendMessageW(h_split_n_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        }
        set_edit_text(h_split_n_, L"5");
        attach_combo_edit_filter(h_split_n_, EditFilterMode::DigitsOnly);
        track_split(h_split_n_);

        h_split_lbl_comp_ = make_label(S10n.lbl_compress, L, 500, 60, 24, IDC_SPLIT_LBL_COMP);
        track_split(h_split_lbl_comp_);
        h_split_compress_ = make_combo(S10n.comp_labels, 4, 0, 120, 500, R - 120, 180, IDC_SPLIT_COMPRESS);
        track_split(h_split_compress_);

        // Encryption section
        h_split_sec3_ = make_label(S10n.split_sec3, L, 570, R - L, 22, IDC_SPLIT_SEC3);
        track_split(h_split_sec3_);

        h_split_lbl_enc_ = make_label(S10n.lbl_enc, L, 602, 60, 24, IDC_SPLIT_LBL_ENC);
        track_split(h_split_lbl_enc_);
        h_split_encmode_ = make_combo(S10n.enc_labels, 4, 0, 120, 602, R - 120, 180, IDC_SPLIT_ENCMODE);
        track_split(h_split_encmode_);

        // Dynamic encryption sub-controls
        h_split_lbl_p1_ = make_label(S10n.lbl_pass1, L, 636, 60, 24, -101);
        track_split(h_split_lbl_p1_);
        h_split_pass1_ = make_ctrl(0, L"EDIT", L"", ES_PASSWORD | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                   120, 636, 176, 24, IDC_SPLIT_PASS1);
        track_split(h_split_pass1_);
        attach_edit_filter(h_split_pass1_, EditFilterMode::PasswordChars);

        h_split_lbl_p2_ = make_label(S10n.lbl_pass2, 306, 636, 60, 24, -102);
        track_split(h_split_lbl_p2_);
        h_split_pass2_ = make_ctrl(0, L"EDIT", L"", ES_PASSWORD | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                   366, 636, 170, 24, IDC_SPLIT_PASS2);
        track_split(h_split_pass2_);
        attach_edit_filter(h_split_pass2_, EditFilterMode::PasswordChars);

        h_split_lbl_kdf_ = make_label(S10n.lbl_kdf, L, 670, 60, 24, -103);
        track_split(h_split_lbl_kdf_);
        h_split_kdf_ = make_combo(S10n.kdf_labels, 3, 0, 120, 670, R - 120, 160, IDC_SPLIT_KDF_PRESET);
        track_split(h_split_kdf_);

        // Keyfile single mode
        h_split_lbl_kf_ = make_label(S10n.lbl_keyfile_path, L, 636, 60, 24, -104);
        track_split(h_split_lbl_kf_);
        h_split_keyfile_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                     120, 636, 280, 24, IDC_SPLIT_KEYFILE_PATH);
        track_split(h_split_keyfile_);
        h_split_btn_kf_ = make_flat_btn(S10n.btn_choose_loc, 410, 636, 126, 24, IDC_SPLIT_KEYFILE_BR);
        track_split(h_split_btn_kf_);

        // Key sharded mode
        h_split_lbl_kd_ = make_label(S10n.lbl_keydir, L, 636, 60, 24, -105);
        track_split(h_split_lbl_kd_);
        h_split_keydir_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                    120, 636, 336, 24, IDC_SPLIT_KEYSHARDS_DIR);
        track_split(h_split_keydir_);
        h_split_btn_kd_ = make_flat_btn(S10n.btn_browse, 460, 636, 76, 24, IDC_SPLIT_KEYSHARDS_BR);
        track_split(h_split_btn_kd_);

        h_split_lbl_kk_ = make_kn_label(S10n.lbl_kk, 168, 670, 80, 24, -106);
        track_split(h_split_lbl_kk_);
        h_split_kk_ = make_ctrl(0, L"COMBOBOX", L"", CBS_DROPDOWN | WS_TABSTOP,
                                248, 670, 96, 220, IDC_SPLIT_EDIT_KK);
        for (const wchar_t* s : {L"2", L"3", L"4", L"5", L"10", L"20"}) SendMessageW(h_split_kk_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        set_edit_text(h_split_kk_, L"3");
        attach_combo_edit_filter(h_split_kk_, EditFilterMode::DigitsOnly);
        track_split(h_split_kk_);

        h_split_lbl_nk_ = make_kn_label(S10n.lbl_nk, 367, 670, 80, 24, -107);
        track_split(h_split_lbl_nk_);
        h_split_nk_ = make_ctrl(0, L"COMBOBOX", L"", CBS_DROPDOWN | WS_TABSTOP,
                                440, 670, 96, 220, IDC_SPLIT_EDIT_NK);
        for (const wchar_t* s : {L"2", L"3", L"5", L"7", L"9", L"16", L"32", L"64"}) SendMessageW(h_split_nk_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s));
        set_edit_text(h_split_nk_, L"5");
        attach_combo_edit_filter(h_split_nk_, EditFilterMode::DigitsOnly);
        track_split(h_split_nk_);

        h_split_chk_also_ = make_ctrl(0, L"BUTTON", S10n.chk_also_key,
                                      BS_AUTOCHECKBOX | WS_TABSTOP, L, 702, 380, 24, IDC_SPLIT_CHK_ALSO_KEY, false);
        track_split(h_split_chk_also_);

        // Primary split button at bottom-right of content area
        h_split_run_ = make_flat_btn(S10n.btn_start_split, 376, 732, 160, 32, IDC_SPLIT_RUN, FlatBtnStyle::Primary);
        track_split(h_split_run_);
    }

    void build_restore_page() {
        const int L = 24;
        const int R = 536;
        const auto& S10n = L10n();

        h_rst_sec1_ = make_label(S10n.rst_sec1, L, 104, R - L, 22, IDC_RST_SEC1);
        track_restore(h_rst_sec1_);
        h_rst_seed_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                L, 136, 340, 25, IDC_RST_SEED_PATH);
        track_restore(h_rst_seed_);
        track_restore(make_flat_btn(S10n.btn_scan_dir,   368, 136, 82, 25, IDC_RST_SCAN_DIR));
        track_restore(make_flat_btn(S10n.btn_add_shards, 454, 136, 82, 25, IDC_RST_ADD_SHARDS));

        track_restore(make_flat_btn(S10n.btn_verify_dir, L,   170, 138, 25, IDC_RST_BTN_VERIFY));
        track_restore(make_flat_btn(S10n.btn_clear,      166, 170, 60,  25, IDC_RST_CLEAR));

        h_rst_sec2_ = make_label(S10n.rst_sec2, L, 204, R - L, 22, IDC_RST_SEC2);
        track_restore(h_rst_sec2_);
        h_rst_group_list_ = make_ctrl(0, L"LISTBOX", L"", LBS_NOTIFY | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                                      L, 230, R - L, 204, IDC_RST_GROUP_LIST);
        track_restore(h_rst_group_list_);

        h_rst_info_ = make_ctrl(0, L"STATIC", S10n.rst_idle_info, SS_LEFT | SS_NOPREFIX,
                                L, 442, R - L, 38, IDC_RST_INFO_TEXT, false);
        track_restore(h_rst_info_);

        h_rst_sec3_ = make_label(S10n.rst_sec3, L, 486, R - L, 22, IDC_RST_SEC3);
        track_restore(h_rst_sec3_);

        h_rst_lbl_pass_ = make_label(S10n.lbl_rst_pass, L, 514, 60, 24, IDC_RST_LBL_PASS);
        track_restore(h_rst_lbl_pass_);
        h_rst_pass_ = make_ctrl(0, L"EDIT", L"", ES_PASSWORD | ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                120, 514, R - 120, 24, IDC_RST_PASS);
        track_restore(h_rst_pass_);
        attach_edit_filter(h_rst_pass_, EditFilterMode::PasswordChars);

        h_rst_lbl_keyfile_ = make_label(S10n.lbl_rst_keyfile, L, 514, 60, 24, IDC_RST_LBL_KEYFILE);
        track_restore(h_rst_lbl_keyfile_);
        h_rst_keyfile_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                   120, 514, 308, 24, IDC_RST_KEYFILE);
        track_restore(h_rst_keyfile_);
        track_restore(make_flat_btn(S10n.btn_pick_ssskey, 432, 514, 104, 24, IDC_RST_KEYFILE_BR));

        h_rst_lbl_keyshards_ = make_label(S10n.lbl_rst_keyshards, L, 542, 60, 24, IDC_RST_LBL_KEYSHARDS);
        track_restore(h_rst_lbl_keyshards_);
        h_rst_keyshards_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                     120, 542, 308, 24, IDC_RST_KEYSHARDS);
        track_restore(h_rst_keyshards_);
        track_restore(make_flat_btn(S10n.btn_pick_ssskey_shards, 432, 542, 104, 24, IDC_RST_KEYSHARDS_BR));

        h_rst_lbl_outdir_ = make_label(S10n.lbl_outdir, L, 514, 60, 24);
        track_restore(h_rst_lbl_outdir_);
        h_rst_outdir_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                  120, 514, 336, 24, IDC_RST_OUTDIR);
        track_restore(h_rst_outdir_);
        h_rst_btn_outdir_ = make_flat_btn(S10n.btn_browse, 460, 514, 76, 24, IDC_RST_OUTDIR_BR);
        track_restore(h_rst_btn_outdir_);

        // Auto-restored key banner (shown only after one-step restore via key shards; excluded from restore_page_hwnds_)
        h_rst_key_info_ = make_ctrl(0, L"STATIC", L"", SS_LEFT | SS_CENTERIMAGE | SS_PATHELLIPSIS | SS_NOPREFIX,
                                    L, 546, R - L, 28, IDC_RST_KEY_INFO_TEXT, false);

        h_rst_btn_run_ = make_flat_btn(S10n.btn_restore_run, 376, 732, 160, 32, IDC_RST_BTN_RESTORE, FlatBtnStyle::Primary);
        track_restore(h_rst_btn_run_);
        rst_info_mode_ = L"idle";
    }

    void build_keyrestore_page() {
        const int L = 24;
        const int R = 536;
        const auto& S10n = L10n();

        h_krst_sec1_ = make_label(S10n.krst_sec1, L, 104, R - L, 22, IDC_KRST_SEC1);
        track_keyrestore(h_krst_sec1_);
        h_krst_seed_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                 L, 136, 340, 25, IDC_KRST_SEED_PATH);
        track_keyrestore(h_krst_seed_);
        track_keyrestore(make_flat_btn(S10n.btn_scan_dir,   368, 136, 82, 25, IDC_KRST_SCAN_DIR));
        track_keyrestore(make_flat_btn(S10n.btn_add_shards, 454, 136, 82, 25, IDC_KRST_ADD_KEYS));

        track_keyrestore(make_flat_btn(S10n.btn_verify_dir, L,   170, 138, 25, IDC_KRST_BTN_VERIFY));
        track_keyrestore(make_flat_btn(S10n.btn_clear,      166, 170, 60,  25, IDC_KRST_CLEAR));

        h_krst_sec2_ = make_label(S10n.krst_sec2, L, 204, R - L, 22, IDC_KRST_SEC2);
        track_keyrestore(h_krst_sec2_);
        h_krst_group_list_ = make_ctrl(0, L"LISTBOX", L"", LBS_NOTIFY | WS_VSCROLL | WS_BORDER | WS_TABSTOP,
                                       L, 230, R - L, 204, IDC_KRST_GROUP_LIST);
        track_keyrestore(h_krst_group_list_);

        h_krst_info_ = make_ctrl(0, L"STATIC", S10n.krst_idle_info, SS_LEFT | SS_NOPREFIX,
                                 L, 442, R - L, 38, IDC_KRST_INFO_TEXT, false);
        track_keyrestore(h_krst_info_);

        h_krst_sec3_ = make_label(S10n.krst_sec3, L, 486, R - L, 22, IDC_KRST_SEC3);
        track_keyrestore(h_krst_sec3_);
        h_krst_lbl_outdir_ = make_label(S10n.lbl_outdir, L, 514, 80, 24);
        track_keyrestore(h_krst_lbl_outdir_);
        h_krst_out_ = make_ctrl(0, L"EDIT", L"", ES_AUTOHSCROLL | WS_BORDER | WS_TABSTOP,
                                120, 514, 336, 24, IDC_KRST_OUT_PATH);
        track_keyrestore(h_krst_out_);
        track_keyrestore(make_flat_btn(S10n.btn_browse, 460, 514, 76, 24, IDC_KRST_OUT_BR));

        h_krst_btn_run_ = make_flat_btn(S10n.btn_keyrestore_run, 296, 732, 240, 32, IDC_KRST_BTN_RUN, FlatBtnStyle::Primary);
        track_keyrestore(h_krst_btn_run_);
        krst_info_mode_ = L"idle";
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
        else if (h_rst_key_info_) ShowWindow(h_rst_key_info_, SW_HIDE);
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
        show_id(IDC_RST_LBL_PASS, is_pass); show_id(IDC_RST_PASS, is_pass);
        show_id(IDC_RST_LBL_KEYFILE, is_single || is_sharded);
        show_id(IDC_RST_KEYFILE, is_single || is_sharded);
        show_id(IDC_RST_KEYFILE_BR, is_single || is_sharded);
        show_id(IDC_RST_LBL_KEYSHARDS, is_sharded);
        show_id(IDC_RST_KEYSHARDS, is_sharded);
        show_id(IDC_RST_KEYSHARDS_BR, is_sharded);

        // Keep output directory tightly aligned under active credential rows (matches KeyRestore when none visible)
        const int out_y = is_sharded ? 570 : ((is_pass || is_single) ? 542 : 514);
        align_control_y(h_rst_lbl_outdir_, out_y);
        align_control_y(h_rst_outdir_, out_y);
        align_control_y(h_rst_btn_outdir_, out_y);

        if (h_rst_key_info_) {
            if (!rst_auto_restored_key_.empty()) {
                SetWindowTextW(h_rst_key_info_, (std::wstring(L10n().msg_auto_restored_key_prefix) + rst_auto_restored_key_).c_str());
                align_control_y(h_rst_key_info_, out_y + 32, 28);
                ShowWindow(h_rst_key_info_, active_tab_ == InitialTab::Restore ? SW_SHOW : SW_HIDE);
            } else {
                ShowWindow(h_rst_key_info_, SW_HIDE);
            }
        }
        InvalidateRect(hwnd_, nullptr, FALSE);
    }

    void notify_filter_blocked(EditFilterMode mode) {
        if (mode == EditFilterMode::DigitsOnly) {
            set_status(L10n().err_digits_only, true, true);
        } else {
            set_status(L10n().err_pass_chars_only, true, false);
        }
    }

    void attach_edit_filter(HWND edit, EditFilterMode mode) {
        if (!edit) return;
        SetWindowSubclass(edit, &MainWindow::EditFilterSubclassProc,
                          static_cast<UINT_PTR>(mode), reinterpret_cast<DWORD_PTR>(this));
    }

    void attach_combo_edit_filter(HWND combo, EditFilterMode mode) {
        if (!combo) return;
        if (HWND hEdit = FindWindowExW(combo, nullptr, L"Edit", nullptr)) {
            attach_edit_filter(hEdit, mode);
        }
    }

    static LRESULT CALLBACK EditFilterSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                                   UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
        auto* self = reinterpret_cast<MainWindow*>(dwRefData);
        const auto mode = static_cast<EditFilterMode>(uIdSubclass);
        if (!self) return DefSubclassProc(hwnd, msg, wp, lp);

        switch (msg) {
            case WM_CHAR: {
                if (wp < 0x20 || wp == 0x7F) {
                    break;
                }
                if (!is_allowed_edit_char(mode, static_cast<wchar_t>(wp))) {
                    self->notify_filter_blocked(mode);
                    return 0;
                }
                break;
            }
            case WM_UNICHAR: {
                if (wp == UNICODE_NOCHAR) {
                    return FALSE;
                }
                if (wp < 0x20 || wp == 0x7F) {
                    break;
                }
                if (wp > 0xFFFF || !is_allowed_edit_char(mode, static_cast<wchar_t>(wp))) {
                    self->notify_filter_blocked(mode);
                    return 0;
                }
                break;
            }
            case WM_IME_CHAR: {
                self->notify_filter_blocked(mode);
                return 0;
            }
            case WM_PASTE: {
                bool valid = true;
                if (OpenClipboard(hwnd)) {
                    if (IsClipboardFormatAvailable(CF_UNICODETEXT)) {
                        HANDLE hData = GetClipboardData(CF_UNICODETEXT);
                        if (hData) {
                            const wchar_t* p = static_cast<const wchar_t*>(GlobalLock(hData));
                            if (p) {
                                valid = is_valid_paste_buffer(mode, p, wcslen(p));
                                GlobalUnlock(hData);
                            }
                        }
                    } else if (IsClipboardFormatAvailable(CF_TEXT)) {
                        HANDLE hData = GetClipboardData(CF_TEXT);
                        if (hData) {
                            const char* p = static_cast<const char*>(GlobalLock(hData));
                            if (p) {
                                size_t len = std::strlen(p);
                                for (size_t i = 0; i < len; ++i) {
                                    if (!is_allowed_edit_char(mode, static_cast<wchar_t>(static_cast<unsigned char>(p[i])))) {
                                        valid = false;
                                        break;
                                    }
                                }
                                GlobalUnlock(hData);
                            }
                        }
                    }
                    CloseClipboard();
                }
                if (!valid) {
                    self->notify_filter_blocked(mode);
                    return 0;
                }
                break;
            }
            case WM_NCDESTROY:
                RemoveWindowSubclass(hwnd, &MainWindow::EditFilterSubclassProc, uIdSubclass);
                break;
        }
        return DefSubclassProc(hwnd, msg, wp, lp);
    }

    static LRESULT CALLBACK TextHoverBtnSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                                     UINT_PTR uIdSubclass, DWORD_PTR dwRefData) {
        auto* self = reinterpret_cast<MainWindow*>(dwRefData);
        const int id = static_cast<int>(uIdSubclass);
        if (!self || id < 0 || static_cast<size_t>(id) >= self->btn_states_.size()) {
            return DefSubclassProc(hwnd, msg, wp, lp);
        }

        switch (msg) {
            case WM_MOUSEMOVE: {
                auto& st = self->btn_states_[id];
                if (!st.hovered) {
                    st.hovered = true;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
                    TrackMouseEvent(&tme);
                }
                break;
            }
            case WM_MOUSELEAVE: {
                auto& st = self->btn_states_[id];
                if (st.hovered || st.pressed) {
                    st.hovered = false;
                    st.pressed = false;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                break;
            }
            case WM_LBUTTONDOWN:
            case WM_LBUTTONDBLCLK: {
                auto& st = self->btn_states_[id];
                if (!st.pressed) {
                    st.pressed = true;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                break;
            }
            case WM_LBUTTONUP:
            case WM_CAPTURECHANGED: {
                auto& st = self->btn_states_[id];
                if (st.pressed) {
                    st.pressed = false;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                break;
            }
            case WM_ENABLE: {
                if (wp) {
                    POINT pt{};
                    GetCursorPos(&pt);
                    ScreenToClient(hwnd, &pt);
                    RECT rc{};
                    GetClientRect(hwnd, &rc);
                    bool over = PtInRect(&rc, pt) != FALSE;
                    auto& st = self->btn_states_[id];
                    if (st.hovered != over) {
                        st.hovered = over;
                        InvalidateRect(hwnd, nullptr, FALSE);
                    }
                }
                break;
            }
            case WM_NCDESTROY:
                RemoveWindowSubclass(hwnd, &MainWindow::TextHoverBtnSubclassProc, uIdSubclass);
                break;
        }
        return DefSubclassProc(hwnd, msg, wp, lp);
    }

    void restore_combo_text(HWND combo, const std::wstring& text) {
        kn_sync_suppress_ = true;
        set_edit_text(combo, text);
        kn_sync_suppress_ = false;
        if (HWND hEdit = FindWindowExW(combo, nullptr, L"Edit", nullptr)) {
            SendMessageW(hEdit, EM_SETSEL, static_cast<WPARAM>(text.size()), static_cast<LPARAM>(text.size()));
        }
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

    void handle_kn_sync(int changed_id, bool from_dropdown) {
        if (kn_sync_suppress_ || kn_checking_) return;
        kn_checking_ = true;
        const auto& S10n = L10n();

        int kv = 0, nv = 0;
        bool ok_k = try_parse_exact_int(get_edit_text(h_split_k_), kv);
        bool ok_n = try_parse_exact_int(get_edit_text(h_split_n_), nv);

        bool reverted = false;
        if (changed_id == IDC_SPLIT_EDIT_N && ok_n && nv > kMaxShards) {
            int restore_n = std::clamp(last_valid_n_, static_cast<int>(kMinShards), static_cast<int>(kMaxShards));
            if (ok_k && kv >= kMinShards && kv <= kMaxShards && restore_n < kv) restore_n = kv;
            restore_combo_text(h_split_n_, std::to_wstring(restore_n));
            set_status(S10n.err_n_range, true, true);
            nv = restore_n;
            ok_n = true;
            reverted = true;
        } else if (ok_k && kv > 0 && ok_n && nv >= kMinShards) {
            if (changed_id == IDC_SPLIT_EDIT_K && kv > nv) {
                int restore_k = std::clamp(last_valid_k_, static_cast<int>(kMinShards), nv);
                restore_combo_text(h_split_k_, std::to_wstring(restore_k));
                set_status(S10n.err_k_gt_n, true, true);
                kv = restore_k;
                reverted = true;
            } else if (changed_id == IDC_SPLIT_EDIT_N && from_dropdown && nv < kv) {
                int restore_n = std::clamp(last_valid_n_, kv, static_cast<int>(kMaxShards));
                restore_combo_text(h_split_n_, std::to_wstring(restore_n));
                set_status(S10n.err_k_gt_n, true, true);
                nv = restore_n;
                reverted = true;
            }
        }

        if (!reverted) {
            if (ok_k && kv >= kMinShards && kv <= kMaxShards && ok_n && nv >= kv && nv <= kMaxShards) {
                last_valid_k_ = kv;
                last_valid_n_ = nv;
                clear_kn_error_status_if_needed();
            } else {
                if (ok_k && kv >= kMinShards && kv <= kMaxShards && (!ok_n || kv <= nv)) {
                    last_valid_k_ = kv;
                }
                if (ok_n && nv >= kMinShards && nv <= kMaxShards && (!ok_k || kv <= nv)) {
                    last_valid_n_ = nv;
                }
            }
        }

        sync_preset_from_kn();
        InvalidateRect(hwnd_, nullptr, FALSE);
        kn_checking_ = false;
    }

    void validate_kn_commit(int control_id) {
        if (kn_sync_suppress_ || kn_checking_) return;
        kn_checking_ = true;
        const auto& S10n = L10n();

        int kv = 0, nv = 0;
        bool ok_k = try_parse_exact_int(get_edit_text(h_split_k_), kv);
        bool ok_n = try_parse_exact_int(get_edit_text(h_split_n_), nv);

        if (control_id == IDC_SPLIT_EDIT_N) {
            if (!ok_n || nv < kMinShards || nv > kMaxShards) {
                int restore_n = std::clamp(last_valid_n_, static_cast<int>(kMinShards), static_cast<int>(kMaxShards));
                if (ok_k && kv >= kMinShards && kv <= kMaxShards && restore_n < kv) restore_n = kv;
                restore_combo_text(h_split_n_, std::to_wstring(restore_n));
                set_status(S10n.err_n_range, true, true);
            } else if (ok_k && kv > nv) {
                int restore_n = std::clamp(last_valid_n_, kv, static_cast<int>(kMaxShards));
                restore_combo_text(h_split_n_, std::to_wstring(restore_n));
                set_status(S10n.err_k_gt_n, true, true);
                last_valid_n_ = restore_n;
            } else if (!ok_k || kv <= nv) {
                last_valid_n_ = nv;
                clear_kn_error_status_if_needed();
            }
        } else if (control_id == IDC_SPLIT_EDIT_K) {
            if (!ok_k || kv < kMinShards || kv > kMaxShards) {
                int restore_k = (ok_n && nv >= kMinShards && nv <= kMaxShards)
                                    ? std::clamp(last_valid_k_, static_cast<int>(kMinShards), nv)
                                    : last_valid_k_;
                restore_combo_text(h_split_k_, std::to_wstring(restore_k));
                set_status(S10n.err_k_range, true, true);
            } else if (ok_n && nv >= kMinShards && kv > nv) {
                int restore_k = std::clamp(last_valid_k_, static_cast<int>(kMinShards), nv);
                restore_combo_text(h_split_k_, std::to_wstring(restore_k));
                set_status(S10n.err_k_gt_n, true, true);
            } else if (!ok_n || kv <= nv) {
                last_valid_k_ = kv;
                clear_kn_error_status_if_needed();
            }
        }

        sync_preset_from_kn();
        InvalidateRect(hwnd_, nullptr, FALSE);
        kn_checking_ = false;
    }

    void handle_key_kn_sync(int changed_id, bool from_dropdown) {
        if (kn_sync_suppress_ || kn_checking_) return;
        kn_checking_ = true;
        const auto& S10n = L10n();

        int kkv = 0, nkv = 0;
        bool ok_kk = try_parse_exact_int(get_edit_text(h_split_kk_), kkv);
        bool ok_nk = try_parse_exact_int(get_edit_text(h_split_nk_), nkv);

        bool reverted = false;
        if (changed_id == IDC_SPLIT_EDIT_NK && ok_nk && nkv > kMaxKeyShards) {
            int restore_nk = std::clamp(last_valid_nk_, static_cast<int>(kMinShards), static_cast<int>(kMaxKeyShards));
            if (ok_kk && kkv >= kMinShards && kkv <= kMaxKeyShards && restore_nk < kkv) restore_nk = kkv;
            restore_combo_text(h_split_nk_, std::to_wstring(restore_nk));
            set_status(S10n.err_nk_range, true, true);
            nkv = restore_nk;
            reverted = true;
        } else if (ok_kk && kkv > 0 && ok_nk && nkv >= kMinShards) {
            if (changed_id == IDC_SPLIT_EDIT_KK && kkv > nkv) {
                int restore_kk = std::clamp(last_valid_kk_, static_cast<int>(kMinShards), nkv);
                restore_combo_text(h_split_kk_, std::to_wstring(restore_kk));
                set_status(S10n.err_kk_gt_nk, true, true);
                kkv = restore_kk;
                reverted = true;
            } else if (changed_id == IDC_SPLIT_EDIT_NK && from_dropdown && nkv < kkv) {
                int restore_nk = std::clamp(last_valid_nk_, kkv, static_cast<int>(kMaxKeyShards));
                restore_combo_text(h_split_nk_, std::to_wstring(restore_nk));
                set_status(S10n.err_kk_gt_nk, true, true);
                nkv = restore_nk;
                reverted = true;
            }
        }

        if (!reverted) {
            if (ok_kk && kkv >= kMinShards && kkv <= kMaxKeyShards && ok_nk && nkv >= kkv && nkv <= kMaxKeyShards) {
                last_valid_kk_ = kkv;
                last_valid_nk_ = nkv;
                clear_kn_error_status_if_needed();
            } else {
                if (ok_kk && kkv >= kMinShards && kkv <= kMaxKeyShards && (!ok_nk || kkv <= nkv)) {
                    last_valid_kk_ = kkv;
                }
                if (ok_nk && nkv >= kMinShards && nkv <= kMaxKeyShards && (!ok_kk || kkv <= nkv)) {
                    last_valid_nk_ = nkv;
                }
            }
        }

        InvalidateRect(hwnd_, nullptr, FALSE);
        kn_checking_ = false;
    }

    void validate_key_kn_commit(int control_id) {
        if (kn_sync_suppress_ || kn_checking_) return;
        kn_checking_ = true;
        const auto& S10n = L10n();

        int kkv = 0, nkv = 0;
        bool ok_kk = try_parse_exact_int(get_edit_text(h_split_kk_), kkv);
        bool ok_nk = try_parse_exact_int(get_edit_text(h_split_nk_), nkv);

        if (control_id == IDC_SPLIT_EDIT_NK) {
            if (!ok_nk || nkv < kMinShards || nkv > kMaxKeyShards) {
                int restore_nk = std::clamp(last_valid_nk_, static_cast<int>(kMinShards), static_cast<int>(kMaxKeyShards));
                if (ok_kk && kkv >= kMinShards && kkv <= kMaxKeyShards && restore_nk < kkv) restore_nk = kkv;
                restore_combo_text(h_split_nk_, std::to_wstring(restore_nk));
                set_status(S10n.err_nk_range, true, true);
            } else if (ok_kk && kkv > nkv) {
                int restore_nk = std::clamp(last_valid_nk_, kkv, static_cast<int>(kMaxKeyShards));
                restore_combo_text(h_split_nk_, std::to_wstring(restore_nk));
                set_status(S10n.err_kk_gt_nk, true, true);
                last_valid_nk_ = restore_nk;
            } else if (!ok_kk || kkv <= nkv) {
                last_valid_nk_ = nkv;
                clear_kn_error_status_if_needed();
            }
        } else if (control_id == IDC_SPLIT_EDIT_KK) {
            if (!ok_kk || kkv < kMinShards || kkv > kMaxKeyShards) {
                int restore_kk = (ok_nk && nkv >= kMinShards && nkv <= kMaxKeyShards)
                                     ? std::clamp(last_valid_kk_, static_cast<int>(kMinShards), nkv)
                                     : last_valid_kk_;
                restore_combo_text(h_split_kk_, std::to_wstring(restore_kk));
                set_status(S10n.err_kk_range, true, true);
            } else if (ok_nk && nkv >= kMinShards && kkv > nkv) {
                int restore_kk = std::clamp(last_valid_kk_, static_cast<int>(kMinShards), nkv);
                restore_combo_text(h_split_kk_, std::to_wstring(restore_kk));
                set_status(S10n.err_kk_gt_nk, true, true);
            } else if (!ok_nk || kkv <= nkv) {
                last_valid_kk_ = kkv;
                clear_kn_error_status_if_needed();
            }
        }

        InvalidateRect(hwnd_, nullptr, FALSE);
        kn_checking_ = false;
    }

    void set_status(const std::wstring& text, bool is_err = false, bool is_kn_err = false) {
        status_text_ = text;
        status_is_error_ = is_err;
        status_is_kn_validation_err_ = is_kn_err;
        if (is_err) {
            MessageBeep(MB_ICONWARNING);
        }
        RECT rc = ScaleRect(0, 772, 560, 68, dpi_);
        InvalidateRect(hwnd_, &rc, TRUE);
    }

    void clear_kn_error_status_if_needed() {
        if (status_is_kn_validation_err_) {
            set_status(L10n().status_ready, false, false);
        }
    }

    void apply_launch_args() {
        if (launch_args_.tab == InitialTab::Split) {
            for (const auto& p : launch_args_.split_inputs) add_split_input(p);
            if (!split_inputs_.empty()) {
                SendMessageW(h_split_list_, LB_SETCURSEL, 0, 0);
                BringWindowToTop(hwnd_);
                SetForegroundWindow(hwnd_);
                SetFocus(h_split_list_);
            }
            if (launch_args_.quick_split && !split_inputs_.empty()) {
                fs::path first_p = fs::path(split_inputs_[0]).lexically_normal();
                fs::path parent = first_p.parent_path();
                if (parent.empty()) parent = fs::current_path();
                std::wstring base = first_p.filename().wstring();
                if (base.empty()) base = L10n().grp_archive_fallback;
                set_edit_text(h_split_outdir_, (parent / (base + L"_SSStorage")).wstring());

                kn_sync_suppress_ = true;
                last_valid_k_ = 3;
                last_valid_n_ = 5;
                set_edit_text(h_split_k_, L"3");
                set_edit_text(h_split_n_, L"5");
                kn_sync_suppress_ = false;
                sync_preset_from_kn();
                update_split_dynamic_ui();
                set_status(L10n().msg_quick_split_ready);
                PostMessageW(hwnd_, WM_APP_AUTO_ACTION, 1, 0);
            } else if (!split_inputs_.empty()) {
                set_status(std::wstring(L10n().msg_menu_added_prefix) +
                           std::to_wstring(split_inputs_.size()) + L10n().msg_menu_added_suffix);
            }
        } else if (launch_args_.tab == InitialTab::Restore) {
            if (!launch_args_.restore_output_dir.empty()) set_edit_text(h_rst_outdir_, launch_args_.restore_output_dir);
            if (!launch_args_.restore_key_file.empty()) set_edit_text(h_rst_keyfile_, launch_args_.restore_key_file);
            if (!launch_args_.restore_seed.empty()) {
                set_edit_text(h_rst_seed_, launch_args_.restore_seed);
                scan_restore_path(launch_args_.restore_seed);
                BringWindowToTop(hwnd_);
                SetForegroundWindow(hwnd_);
            }
            if (launch_args_.restore_focus_outdir && h_rst_outdir_) {
                SetFocus(h_rst_outdir_);
                SendMessageW(h_rst_outdir_, EM_SETSEL, 0, -1);
            }
            if (launch_args_.auto_verify && !rst_groups_.empty()) {
                PostMessageW(hwnd_, WM_APP_AUTO_ACTION, 2, 0);
            }
        } else if (launch_args_.tab == InitialTab::KeyRestore) {
            if (!launch_args_.key_restore_seed.empty()) {
                set_edit_text(h_krst_seed_, launch_args_.key_restore_seed);
                scan_keyrestore_path(launch_args_.key_restore_seed);
                BringWindowToTop(hwnd_);
                SetForegroundWindow(hwnd_);
            }
            if (launch_args_.auto_verify_key && !krst_groups_.empty()) {
                PostMessageW(hwnd_, WM_APP_AUTO_ACTION, 3, 0);
            }
        }
    }

    void add_split_input(const std::wstring& path) {
        if (path.empty()) return;
        std::wstring norm_path = fs::path(path).lexically_normal().wstring();
        if (norm_path.empty()) norm_path = path;
        if (std::find(split_inputs_.begin(), split_inputs_.end(), norm_path) != split_inputs_.end()) return;
        split_inputs_.push_back(norm_path);
        SendMessageW(h_split_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(norm_path.c_str()));

        if (split_inputs_.size() == 1) {
            fs::path p(norm_path);
            fs::path parent = p.parent_path();
            if (parent.empty()) parent = fs::current_path();
            if (get_edit_text(h_split_outdir_).empty()) {
                set_edit_text(h_split_outdir_, parent.wstring());
            }
            std::wstring base = p.filename().wstring();
            if (base.empty()) base = L10n().grp_archive_fallback;
            if (get_edit_text(h_split_keyfile_).empty()) {
                set_edit_text(h_split_keyfile_, (parent / (base + L".ssskey")).wstring());
            }
            if (get_edit_text(h_split_keydir_).empty()) {
                set_edit_text(h_split_keydir_, parent.wstring());
            }
            std::error_code ec;
            uint64_t sz = fs::is_regular_file(p, ec) ? fs::file_size(p, ec) : (5ull << 20);
            uint8_t sug_k = 3, sug_n = 5;
            if (sz > (100ull << 20)) { sug_k = 10; sug_n = 16; }
            else if (sz > (10ull << 20)) { sug_k = 5; sug_n = 9; }
            else if (sz < (1ull << 20)) { sug_k = 2; sug_n = 3; }
            kn_sync_suppress_ = true;
            last_valid_k_ = sug_k;
            last_valid_n_ = sug_n;
            set_edit_text(h_split_k_, std::to_wstring(sug_k));
            set_edit_text(h_split_n_, std::to_wstring(sug_n));
            kn_sync_suppress_ = false;
            sync_preset_from_kn();
            InvalidateRect(hwnd_, nullptr, FALSE);
        }
    }

    void scan_restore_path(const std::wstring& path) {
        if (path.empty()) return;
        const auto& S10n = L10n();
        rst_auto_restored_key_.clear();
        std::vector<DiscoveredArchiveGroup> groups;
        Status st = discover_shards_in_path(path, groups);
        rst_groups_.clear();
        SendMessageW(h_rst_group_list_, LB_RESETCONTENT, 0, 0);

        if (!st || groups.empty()) {
            std::error_code ec;
            fs::path p(path);
            std::wstring err_msg;
            if (!fs::exists(p, ec)) {
                err_msg = S10n.err_path_not_exist;
                rst_info_mode_ = L"missing";
                SetWindowTextW(h_rst_info_, S10n.rst_path_missing_info);
            } else if (fs::is_directory(p, ec)) {
                err_msg = S10n.err_no_shards_in_dir;
                rst_info_mode_ = L"empty";
                SetWindowTextW(h_rst_info_, S10n.rst_empty_info);
            } else {
                err_msg = st.code == StatusCode::FileNotFound
                    ? S10n.err_no_shards_in_path
                    : format_core_error(st, active_lang_);
                rst_info_mode_ = L"empty";
                SetWindowTextW(h_rst_info_, S10n.rst_empty_info);
            }
            update_restore_credential_visibility();
            set_status(err_msg, true);
            return;
        }

        rst_groups_ = std::move(groups);
        for (const auto& g : rst_groups_) {
            std::wstring line = utf8_to_wide(g.archive_name_utf8)
                + L"   |   " + std::to_wstring(g.k_threshold) + L"-of-" + std::to_wstring(g.n_total)
                + L"   |   " + encrypt_mode_label(g.encrypt_mode)
                + L"   |   " + S10n.grp_valid_prefix + std::to_wstring(g.valid_indices.size())
                + S10n.grp_valid_suffix + std::to_wstring(g.n_total)
                + (g.can_restore() ? S10n.grp_restorable : S10n.grp_insufficient);
            SendMessageW(h_rst_group_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
        }
        SendMessageW(h_rst_group_list_, LB_SETCURSEL, 0, 0);

        if (get_edit_text(h_rst_outdir_).empty() || get_edit_text(h_rst_outdir_) == L".") {
            fs::path p(path);
            fs::path dir = fs::is_directory(p) ? p : p.parent_path();
            if (dir.empty()) dir = fs::current_path();
            set_edit_text(h_rst_outdir_, dir.wstring());
        }

        if (rst_groups_[0].encrypt_mode == EncryptMode::ShardedKeyFile) {
            std::vector<DiscoveredKeyGroup> kgrps;
            fs::path p(path);
            std::error_code ec;
            fs::path dir = fs::is_directory(p, ec) ? p : p.parent_path();
            if (dir.empty()) dir = fs::current_path(ec);
            if (discover_key_shards_in_path(path, kgrps).ok() && !kgrps.empty()) {
                for (const auto& kg : kgrps) {
                    if (kg.key_set_id == rst_groups_[0].key_set_id) {
                        set_edit_text(h_rst_keyshards_, dir.wstring());
                        break;
                    }
                }
            }
        }

        update_restore_selection_info();
        if (active_lang_ == ActiveLang::RuRU) {
            const size_t cnt = rst_groups_.size();
            set_status(std::wstring(L"Сканирование завершено: ")
                       + (cnt == 1 ? L"найдена " : L"найдено ") + std::to_wstring(cnt) + L" "
                       + ru_plural(cnt, L"группа осколков архива.", L"группы осколков архива.", L"групп осколков архива."));
        } else {
            set_status(std::wstring(S10n.msg_scan_done_archives_prefix) +
                       std::to_wstring(rst_groups_.size()) + S10n.msg_scan_done_archives_suffix);
        }
    }

    void update_restore_selection_info() {
        const auto& S10n = L10n();
        int sel = static_cast<int>(SendMessageW(h_rst_group_list_, LB_GETCURSEL, 0, 0));
        if (sel < 0 || sel >= static_cast<int>(rst_groups_.size())) {
            rst_info_mode_ = L"empty";
            SetWindowTextW(h_rst_info_, S10n.rst_no_sel_info);
            return;
        }
        rst_info_mode_ = L"data";
        const auto& g = rst_groups_[sel];
        std::wstring info = std::wstring(S10n.grp_archive_id) + format_uuid_short(g.archive_id)
            + S10n.grp_compress + compress_mode_label_localized(g.compress_mode)
            + S10n.grp_single_size + format_size_human(g.entries.empty() ? 0 : g.entries[0].file_size)
            + L"\r\n" + S10n.grp_valid_shards_prefix + std::to_wstring(g.valid_indices.size())
            + L"/" + std::to_wstring(g.n_total);
        if (!g.missing_indices.empty()) {
            info += std::wstring(S10n.grp_missing_shards) + std::to_wstring(g.missing_indices.size()) + S10n.grp_missing_shards_suffix;
        }
        if (!g.corrupted_indices.empty()) {
            info += std::wstring(S10n.grp_corrupted_skipped) + std::to_wstring(g.corrupted_indices.size()) + S10n.grp_missing_shards_suffix + L"]";
        }
        info += g.can_restore() ? S10n.grp_meet_restore : S10n.grp_cannot_restore;
        SetWindowTextW(h_rst_info_, info.c_str());
        update_restore_credential_visibility();
    }

    void scan_keyrestore_path(const std::wstring& path) {
        if (path.empty()) return;
        const auto& S10n = L10n();
        std::vector<DiscoveredKeyGroup> groups;
        Status st = discover_key_shards_in_path(path, groups);
        krst_groups_.clear();
        SendMessageW(h_krst_group_list_, LB_RESETCONTENT, 0, 0);

        if (!st || groups.empty()) {
            std::error_code ec;
            fs::path p(path);
            std::wstring err_msg;
            if (!fs::exists(p, ec)) {
                err_msg = S10n.err_path_not_exist;
                krst_info_mode_ = L"missing";
                SetWindowTextW(h_krst_info_, S10n.krst_path_missing_info);
            } else if (fs::is_directory(p, ec)) {
                err_msg = S10n.err_no_keyshards_in_dir;
                krst_info_mode_ = L"empty";
                SetWindowTextW(h_krst_info_, S10n.krst_empty_info);
            } else {
                err_msg = st.code == StatusCode::FileNotFound
                    ? S10n.err_no_valid_keyshards_in_path
                    : format_core_error(st, active_lang_);
                krst_info_mode_ = L"empty";
                SetWindowTextW(h_krst_info_, S10n.krst_empty_info);
            }
            set_status(err_msg, true);
            return;
        }

        krst_groups_ = std::move(groups);
        for (const auto& g : krst_groups_) {
            std::wstring line = utf8_to_wide(g.label_utf8)
                + L"   |   " + std::to_wstring(g.kk_threshold) + L"-of-" + std::to_wstring(g.nk_total)
                + L"   |   " + S10n.grp_valid_prefix + std::to_wstring(g.valid_xs.size())
                + S10n.grp_valid_suffix + std::to_wstring(g.nk_total)
                + (g.can_restore() ? S10n.grp_key_restorable : S10n.grp_key_insufficient);
            SendMessageW(h_krst_group_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
        }
        SendMessageW(h_krst_group_list_, LB_SETCURSEL, 0, 0);

        fs::path p(path);
        fs::path dir = fs::is_directory(p) ? p : p.parent_path();
        if (dir.empty()) dir = fs::current_path();
        std::wstring lbl = utf8_to_wide(krst_groups_[0].label_utf8);
        if (lbl.empty()) lbl = L"restored_key";
        if (lbl.size() >= 7 && _wcsicmp(lbl.c_str() + lbl.size() - 7, L".ssskey") == 0) {
            lbl.resize(lbl.size() - 7);
            if (lbl.empty()) lbl = L"restored_key";
        }
        set_edit_text(h_krst_out_, (dir / (lbl + L".ssskey")).wstring());

        krst_info_mode_ = L"data";
        std::wstring info = std::wstring(S10n.grp_key_set_prefix) + format_uuid_short(krst_groups_[0].key_set_id)
            + S10n.grp_key_threshold + std::to_wstring(krst_groups_[0].kk_threshold)
            + S10n.grp_key_valid_prefix + std::to_wstring(krst_groups_[0].valid_xs.size())
            + L"/" + std::to_wstring(krst_groups_[0].nk_total)
            + (krst_groups_[0].can_restore() ? S10n.grp_key_restorable : S10n.grp_key_insufficient);
        SetWindowTextW(h_krst_info_, info.c_str());
        if (active_lang_ == ActiveLang::RuRU) {
            const size_t cnt = krst_groups_.size();
            set_status(std::wstring(L"Сканирование завершено: ")
                       + (cnt == 1 ? L"найдена " : L"найдено ") + std::to_wstring(cnt) + L" "
                       + ru_plural(cnt, L"группа осколков ключа.", L"группы осколков ключа.", L"групп осколков ключа."));
        } else {
            set_status(std::wstring(S10n.msg_scan_done_keys_prefix) +
                       std::to_wstring(krst_groups_.size()) + S10n.msg_scan_done_keys_suffix);
        }
    }

    void start_split_worker() {
        if (busy_) return;
        const auto& S10n = L10n();
        if (split_inputs_.empty()) {
            set_status(S10n.err_add_input_first, true);
            return;
        }
        std::wstring out_dir = get_edit_text(h_split_outdir_);
        if (out_dir.empty()) {
            set_status(S10n.err_specify_outdir, true);
            return;
        }

        std::wstring ks = get_edit_text(h_split_k_);
        std::wstring ns = get_edit_text(h_split_n_);
        int k_int = 0, n_int = 0;
        if (!try_parse_exact_int(ns, n_int) || n_int < kMinShards || n_int > kMaxShards) {
            set_status(S10n.err_n_range, true, true);
            return;
        }
        if (!try_parse_exact_int(ks, k_int) || k_int < kMinShards || k_int > kMaxShards) {
            set_status(S10n.err_k_range, true, true);
            return;
        }
        if (k_int > n_int) {
            set_status(S10n.err_k_gt_n, true, true);
            return;
        }
        uint8_t k = static_cast<uint8_t>(k_int);
        uint8_t n = static_cast<uint8_t>(n_int);
        last_valid_k_ = k;
        last_valid_n_ = n;
        clear_kn_error_status_if_needed();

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
            if (req.archive_base_name.empty()) req.archive_base_name = S10n.grp_archive_fallback;
        }

        int enc_sel = static_cast<int>(SendMessageW(h_split_encmode_, CB_GETCURSEL, 0, 0));
        if (enc_sel == 1) {
            std::wstring p1 = get_edit_text(h_split_pass1_);
            std::wstring p2 = get_edit_text(h_split_pass2_);
            if (p1.empty()) {
                set_status(S10n.err_enter_pass, true);
                return;
            }
            if (p1 != p2) {
                set_status(S10n.err_pass_mismatch, true);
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
                set_status(S10n.err_specify_single_key, true);
                return;
            }
        } else if (enc_sel == 3) {
            std::wstring kks = get_edit_text(h_split_kk_);
            std::wstring nks = get_edit_text(h_split_nk_);
            int kk_int = 0, nk_int = 0;
            if (!try_parse_exact_int(nks, nk_int) || nk_int < kMinShards || nk_int > kMaxKeyShards) {
                set_status(S10n.err_nk_range, true, true);
                return;
            }
            if (!try_parse_exact_int(kks, kk_int) || kk_int < kMinShards || kk_int > kMaxKeyShards) {
                set_status(S10n.err_kk_range, true, true);
                return;
            }
            if (kk_int > nk_int) {
                set_status(S10n.err_kk_gt_nk, true, true);
                return;
            }
            req.encrypt_mode = EncryptMode::ShardedKeyFile;
            req.key_shards_dir = get_edit_text(h_split_keydir_);
            req.key_kk = static_cast<uint8_t>(kk_int);
            req.key_nk = static_cast<uint8_t>(nk_int);
            last_valid_kk_ = kk_int;
            last_valid_nk_ = nk_int;
            clear_kn_error_status_if_needed();
            req.also_save_single_keyfile = (SendMessageW(h_split_chk_also_, BM_GETCHECK, 0, 0) == BST_CHECKED);
        } else {
            req.encrypt_mode = EncryptMode::None;
        }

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

        const ActiveLang snap_lang = active_lang_;
        begin_worker([this, req = std::move(req), snap_lang]() {
            const auto& W10n = get_strings(snap_lang);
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
                if (snap_lang == ActiveLang::RuRU) {
                    const size_t sc = res.shard_files.size();
                    wr->message = std::wstring(L"Разделение завершено! ")
                        + (sc == 1 ? L"Создан " : L"Создано ") + std::to_wstring(sc) + L" "
                        + ru_plural(sc, L"осколок (размер ~", L"осколка (каждый ~", L"осколков (каждый ~")
                        + format_size_human(res.shard_size_each) + L").";
                    if (!res.single_key_file.empty()) {
                        wr->message += std::wstring(L" Файл ключа: ") + res.single_key_file;
                    }
                    if (!res.key_shard_files.empty()) {
                        const size_t kc = res.key_shard_files.size();
                        wr->message += std::wstring(kc == 1 ? L" Создан " : L" Создано ")
                            + std::to_wstring(kc) + L" "
                            + ru_plural(kc, L"осколок ключа.", L"осколка ключа.", L"осколков ключа.");
                    }
                } else {
                    wr->message = std::wstring(W10n.msg_split_done_prefix) + std::to_wstring(res.shard_files.size())
                        + W10n.msg_split_done_shards + format_size_human(res.shard_size_each) + W10n.msg_split_done_suffix;
                    if (!res.single_key_file.empty()) {
                        wr->message += std::wstring(W10n.msg_split_done_keyfile) + res.single_key_file;
                    }
                    if (!res.key_shard_files.empty()) {
                        wr->message += std::wstring(W10n.msg_split_done_keyshards_prefix)
                            + std::to_wstring(res.key_shard_files.size()) + W10n.msg_split_done_keyshards_suffix;
                    }
                }
                wr->open_folder_path = req.output_dir;
            } else {
                wr->message = format_core_error(st, snap_lang);
            }
            PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
        });
    }

    void start_restore_worker() {
        if (busy_) return;
        const auto& S10n = L10n();
        int sel = static_cast<int>(SendMessageW(h_rst_group_list_, LB_GETCURSEL, 0, 0));
        if (sel < 0 || sel >= static_cast<int>(rst_groups_.size())) {
            set_status(S10n.err_select_archive_first, true);
            return;
        }
        const auto& grp = rst_groups_[sel];
        if (!grp.can_restore()) {
            set_status(S10n.err_insufficient_shards, true);
            return;
        }

        RestoreRequest req;
        for (const auto& e : grp.entries) {
            if (e.checksum_ok) req.shard_paths.push_back(e.path);
        }
        req.output_dir = get_edit_text(h_rst_outdir_);
        if (req.output_dir.empty()) {
            set_status(S10n.err_specify_outdir, true);
            return;
        }
        {
            std::error_code ec;
            fs::path out_p(req.output_dir);
            if (!fs::exists(out_p, ec) || !fs::is_directory(out_p, ec)) {
                set_status(S10n.err_outdir_not_exist, true);
                return;
            }
        }

        if (grp.encrypt_mode == EncryptMode::Password) {
            std::wstring pwd = get_edit_text(h_rst_pass_);
            if (pwd.empty()) {
                set_status(S10n.err_enter_pass, true);
                return;
            }
            req.password_utf8 = wide_to_utf8(pwd);
            set_edit_text(h_rst_pass_, L"");
        } else if (grp.encrypt_mode == EncryptMode::SingleKeyFile) {
            req.key_file_path = get_edit_text(h_rst_keyfile_);
            if (req.key_file_path.empty()) {
                set_status(S10n.err_specify_single_key, true);
                return;
            }
            std::error_code ec;
            if (!fs::exists(fs::path(req.key_file_path), ec)) {
                set_status(S10n.err_keyfile_missing, true);
                return;
            }
        } else if (grp.encrypt_mode == EncryptMode::ShardedKeyFile) {
            req.key_file_path = get_edit_text(h_rst_keyfile_);
            std::wstring ks_seed = get_edit_text(h_rst_keyshards_);
            if (req.key_file_path.empty() && ks_seed.empty()) {
                set_status(S10n.err_specify_keyfile_or_dir, true);
                return;
            }
            std::error_code ec;
            if (!req.key_file_path.empty()) {
                if (!fs::exists(fs::path(req.key_file_path), ec)) {
                    set_status(S10n.err_keyfile_missing, true);
                    return;
                }
            } else {
                fs::path kp(ks_seed);
                if (!fs::exists(kp, ec)) {
                    set_status(S10n.err_keydir_missing, true);
                    return;
                }
                bool kp_is_dir = fs::is_directory(kp, ec);
                std::vector<DiscoveredKeyGroup> kgrps;
                Status kst = discover_key_shards_in_path(ks_seed, kgrps);
                if (!kst.ok() || kgrps.empty()) {
                    if (kp_is_dir) {
                        set_status(S10n.err_no_keyshards_in_dir, true);
                    } else if (kst.code == StatusCode::FileNotFound) {
                        set_status(S10n.err_no_valid_keyshards_in_path, true);
                    } else {
                        set_status(format_core_error(kst, active_lang_), true);
                    }
                    return;
                }
                bool found_matching_id = false;
                bool matching_can_restore = false;
                for (const auto& kg : kgrps) {
                    if (kg.key_set_id == grp.key_set_id) {
                        found_matching_id = true;
                        if (kg.can_restore()) {
                            req.key_shard_paths = kg.valid_paths;
                            matching_can_restore = true;
                            break;
                        }
                    }
                }
                if (!matching_can_restore) {
                    if (found_matching_id) {
                        set_status(S10n.err_insufficient_key_shards, true);
                    } else {
                        set_status(S10n.err_mismatched_key_shards, true);
                    }
                    return;
                }
                req.also_restore_key = true;
            }
        }

        rst_auto_restored_key_.clear();
        update_restore_credential_visibility();

        const ActiveLang snap_lang = active_lang_;
        begin_worker([this, req = std::move(req), snap_lang]() {
            const auto& W10n = get_strings(snap_lang);
            RestoreResult res;
            Status st = restore_archive(req, res, [this](const ProgressInfo& pi) {
                auto* pm = new ProgressMsg{pi.stage, pi.percent};
                if (!PostMessageW(hwnd_, WM_APP_PROGRESS, 0, reinterpret_cast<LPARAM>(pm))) delete pm;
                return true;
            });

            auto* wr = new WorkerResult();
            wr->is_restore = true;
            wr->ok = st.ok();
            if (st.ok()) {
                wr->auto_restored_key_path = res.auto_restored_key_path;
                if (snap_lang == ActiveLang::RuRU) {
                    const size_t uc = res.used_shard_indices.size();
                    wr->message = std::wstring(L"Восстановление выполнено! «") + res.restored_name
                        + L"» восстановлен в " + res.output_dir + L" ("
                        + (uc == 1 ? L"использован " : L"использовано ") + std::to_wstring(uc) + L" "
                        + ru_plural(uc, L"осколок", L"осколка", L"осколков") + L").";
                } else {
                    wr->message = std::wstring(W10n.msg_restore_done_prefix) + res.restored_name
                        + W10n.msg_restore_done_mid + res.output_dir
                        + W10n.msg_restore_done_suffix + std::to_wstring(res.used_shard_indices.size())
                        + L"/" + std::to_wstring(res.n_total) + W10n.msg_restore_done_unit;
                }
                wr->open_folder_path = res.output_dir;
            } else {
                wr->message = format_core_error(st, snap_lang);
            }
            PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
        });
    }

    void start_verify_worker() {
        std::wstring seed = get_edit_text(h_rst_seed_);
        const auto& S10n = L10n();
        if (seed.empty()) {
            set_status(S10n.err_verify_select_first, true);
            return;
        }
        const ActiveLang snap_lang = active_lang_;
        begin_worker([this, seed, snap_lang]() {
            const auto& W10n = get_strings(snap_lang);
            fs::path p(seed);
            std::error_code ec;
            if (!fs::exists(p, ec)) {
                auto* wr = new WorkerResult();
                wr->is_verify_only = true;
                wr->ok = false;
                wr->message = W10n.err_path_not_exist;
                PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
                return;
            }
            bool is_dir = fs::is_directory(p, ec);
            std::vector<DiscoveredArchiveGroup> groups;
            Status st = discover_shards_in_path(seed, groups);
            auto* wr = new WorkerResult();
            wr->is_verify_only = true;
            wr->ok = st.ok();
            if (st.ok() && !groups.empty()) {
                const auto& g = groups[0];
                const size_t vc = g.valid_indices.size();
                const size_t cc = g.corrupted_indices.size();
                if (snap_lang == ActiveLang::RuRU) {
                    wr->message = std::wstring(L"Проверка завершена: архив «") + utf8_to_wide(g.archive_name_utf8)
                        + L"»: " + std::to_wstring(vc) + L"/" + std::to_wstring(g.n_total)
                        + (vc == 1 ? L" осколков прошёл проверку SHA-256" : L" осколков прошли проверку SHA-256")
                        + (cc == 0
                               ? std::wstring(L", повреждений нет.")
                               : (std::wstring(L", повреждено осколков: ") + std::to_wstring(cc) + L"!"));
                } else {
                    wr->message = std::wstring(W10n.msg_verify_archive_prefix) + utf8_to_wide(g.archive_name_utf8)
                        + W10n.msg_verify_archive_mid + std::to_wstring(vc)
                        + L"/" + std::to_wstring(g.n_total) + W10n.msg_verify_archive_pass
                        + (cc == 0
                               ? std::wstring(W10n.msg_verify_no_corrupt)
                               : (std::wstring(W10n.msg_verify_corrupt_mid)
                                  + std::to_wstring(cc) + W10n.msg_verify_corrupt_suffix));
                }
            } else {
                wr->ok = false;
                if (is_dir) {
                    wr->message = W10n.err_no_shards_in_dir;
                } else if (st.code == StatusCode::FileNotFound || st.ok()) {
                    wr->message = W10n.msg_verify_no_checkable_shards;
                } else {
                    wr->message = format_core_error(st, snap_lang);
                }
            }
            PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
        });
    }

    void start_verify_key_shards_worker() {
        std::wstring seed = get_edit_text(h_krst_seed_);
        const auto& S10n = L10n();
        if (seed.empty()) {
            set_status(S10n.err_verify_key_select_first, true);
            return;
        }
        const ActiveLang snap_lang = active_lang_;
        begin_worker([this, seed, snap_lang]() {
            const auto& W10n = get_strings(snap_lang);
            fs::path p(seed);
            std::error_code ec;
            if (!fs::exists(p, ec)) {
                auto* wr = new WorkerResult();
                wr->is_verify_only = true;
                wr->ok = false;
                wr->message = W10n.err_path_not_exist;
                PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
                return;
            }
            bool is_dir = fs::is_directory(p, ec);
            fs::path dir = is_dir ? p : p.parent_path();
            if (dir.empty()) dir = fs::current_path(ec);

            int total_candidates = 0;
            int valid_count = 0;
            int corrupted_count = 0;
            for (const auto& entry : fs::directory_iterator(dir, ec)) {
                if (!entry.is_regular_file(ec)) continue;
                std::wstring fname = entry.path().filename().wstring();
                if (!is_key_shard_filename(fname)) continue;
                total_candidates++;
                KeyShardFile ksf;
                Status st = read_key_shard_file(entry.path().wstring(), ksf);
                secure_zero(ksf.y_share.data(), ksf.y_share.size());
                if (st.ok()) {
                    valid_count++;
                } else {
                    corrupted_count++;
                }
            }

            auto* wr = new WorkerResult();
            wr->is_verify_only = true;
            if (total_candidates > 0) {
                wr->ok = (corrupted_count == 0 && valid_count > 0);
                if (snap_lang == ActiveLang::RuRU) {
                    wr->message = std::wstring(L"Проверка завершена: в папке ")
                        + (total_candidates == 1 ? L"найден " : L"найдено ") + std::to_wstring(total_candidates)
                        + L" " + ru_plural(static_cast<size_t>(total_candidates), L"осколок ключа", L"осколка ключа", L"осколков ключа")
                        + L", " + (valid_count == 1 ? L"прошёл" : L"прошли") + L" проверку SHA-256: "
                        + std::to_wstring(valid_count)
                        + (corrupted_count == 0
                               ? std::wstring(L", повреждений нет.")
                               : (std::wstring(L", обнаружено повреждённых: ") + std::to_wstring(corrupted_count) + L"!"));
                } else {
                    wr->message = std::wstring(W10n.msg_verify_key_prefix) + std::to_wstring(total_candidates)
                        + W10n.msg_verify_key_mid + std::to_wstring(valid_count) + W10n.msg_verify_key_pass
                        + (corrupted_count == 0
                               ? std::wstring(W10n.msg_verify_key_no_corrupt)
                               : (std::wstring(W10n.msg_verify_key_corrupt_mid)
                                  + std::to_wstring(corrupted_count) + W10n.msg_verify_key_corrupt_suffix));
                }
            } else {
                wr->ok = false;
                wr->message = is_dir
                    ? std::wstring(W10n.err_no_keyshards_in_dir)
                    : std::wstring(W10n.msg_verify_no_checkable_keys);
            }
            PostMessageW(hwnd_, WM_APP_DONE, 0, reinterpret_cast<LPARAM>(wr));
        });
    }

    void start_key_restore_worker() {
        if (busy_) return;
        const auto& S10n = L10n();
        int sel = static_cast<int>(SendMessageW(h_krst_group_list_, LB_GETCURSEL, 0, 0));
        if (sel < 0 || sel >= static_cast<int>(krst_groups_.size())) {
            set_status(S10n.err_select_key_group_first, true);
            return;
        }
        const auto& grp = krst_groups_[sel];
        if (!grp.can_restore()) {
            set_status(S10n.err_insufficient_key_shards, true);
            return;
        }
        std::wstring out_path = get_edit_text(h_krst_out_);
        if (out_path.empty()) {
            set_status(S10n.err_keyrestore_specify_out, true);
            return;
        }
        {
            std::error_code ec;
            fs::path p(out_path);
            if (fs::is_directory(p, ec)) {
                set_status(S10n.err_output_is_dir, true);
                return;
            }
            fs::path parent = p.parent_path();
            if (parent.empty()) parent = fs::current_path(ec);
            if (!fs::exists(parent, ec) || !fs::is_directory(parent, ec)) {
                set_status(S10n.err_outdir_not_exist, true);
                return;
            }
        }

        KeyRestoreRequest req;
        req.key_shard_paths = grp.valid_paths;
        req.output_key_path = out_path;
        req.expected_key_set_id = grp.key_set_id;
        req.check_expected_key_set_id = true;

        const ActiveLang snap_lang = active_lang_;
        begin_worker([this, req = std::move(req), snap_lang]() {
            const auto& W10n = get_strings(snap_lang);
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
                wr->message = std::wstring(W10n.msg_keyrestore_done_prefix) + std::to_wstring(res.kk_used)
                    + W10n.msg_keyrestore_done_mid + std::to_wstring(res.nk_total)
                    + W10n.msg_keyrestore_done_suffix + res.output_key_path;
                fs::path p(res.output_key_path);
                wr->open_folder_path = p.parent_path().wstring();
            } else {
                wr->message = format_core_error(st, snap_lang);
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
        set_status(L10n().msg_processing);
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
            if (wr->is_restore) {
                if (wr->ok && !wr->auto_restored_key_path.empty()) {
                    rst_auto_restored_key_ = wr->auto_restored_key_path;
                } else {
                    rst_auto_restored_key_.clear();
                }
                update_restore_credential_visibility();
            }
            set_status(wr->ok ? wr->message : ensure_error_punct(wr->message, active_lang_), !wr->ok);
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

        // 4. Minimalist K-of-N visual shard strip on Split tab (left/right aligned with file listbox)
        if (active_tab_ == InitialTab::Split) {
            uint8_t k = parse_u8_clamped(get_edit_text(h_split_k_), 3, 1, 255);
            uint8_t n = parse_u8_clamped(get_edit_text(h_split_n_), 5, 1, 255);
            if (n < k) n = k;
            RECT strip_bg{S(24), S(532), S(536), S(554)};
            FillRectColor(hdc, strip_bg, Palette::Bg);

            int bar_left = S(24);
            int bar_top = S(536);
            int bar_w = S(512);
            int bar_h = S(12);

            if (n <= 40) {
                int gap = n > 20 ? 1 : 3;
                int cell_w = std::max(2, (bar_w - (n - 1) * S(gap)) / n);
                for (int i = 0; i < n; ++i) {
                    RECT cell{bar_left + i * (cell_w + S(gap)), bar_top,
                              bar_left + i * (cell_w + S(gap)) + cell_w, bar_top + bar_h};
                    if (i < k) {
                        FillRectColor(hdc, cell, Palette::Dark);
                    } else {
                        FillRectColor(hdc, cell, Palette::Bg);
                        DrawBorderRect(hdc, cell, Palette::Dark, 1);
                    }
                }
            } else {
                RECT bar{bar_left, bar_top, bar_left + bar_w, bar_top + bar_h};
                FillRectColor(hdc, bar, Palette::Bg);
                int fill_w = MulDiv(bar_w, k, n);
                if (fill_w > bar_w) fill_w = bar_w;
                if (fill_w > 0) {
                    RECT fill_rc{bar.left, bar.top, bar.left + fill_w, bar.bottom};
                    FillRectColor(hdc, fill_rc, Palette::Dark);
                }
                DrawBorderRect(hdc, bar, Palette::Dark, 1);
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
        DrawTextW(hdc, status_text_.c_str(), -1, &st_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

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
                if (ctl == h_rst_info_ || ctl == h_krst_info_ || ctl == h_rst_key_info_) {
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
                } else if (dis && dis->CtlType == ODT_STATIC) {
                    draw_kn_label(*dis);
                    return TRUE;
                }
                break;
            }

            case WM_COMMAND: {
                const int id = LOWORD(wp);
                const int code = HIWORD(wp);
                const auto& S10n = L10n();

                // Header buttons
                if (id == IDC_BTN_ABOUT && code == BN_CLICKED) {
                    const wchar_t* arch_str = L"x64 (64-bit)";
#ifdef _WIN64
                    const bool is64 = true;
#else
                    const bool is64 = false;
#endif
                    switch (active_lang_) {
                        case ActiveLang::ZhTW:
                            arch_str = is64 ? L"x64 (64-位元)" : L"x86 (32-位元)";
                            break;
                        case ActiveLang::RuRU:
                            arch_str = is64 ? L"x64 (64-бит)" : L"x86 (32-бит)";
                            break;
                        case ActiveLang::EsES:
                        case ActiveLang::PtBR:
                        case ActiveLang::FrFR:
                            arch_str = is64 ? L"x64 (64 bits)" : L"x86 (32 bits)";
                            break;
                        case ActiveLang::DeDE:
                            arch_str = is64 ? L"x64 (64 Bit)" : L"x86 (32 Bit)";
                            break;
                        case ActiveLang::JaJP:
                            arch_str = is64 ? L"x64 (64ビット)" : L"x86 (32ビット)";
                            break;
                        case ActiveLang::KoKR:
                            arch_str = is64 ? L"x64 (64비트)" : L"x86 (32비트)";
                            break;
                        default:
                            arch_str = is64 ? L"x64 (64-bit)" : L"x86 (32-bit)";
                            break;
                    }
                    show_about_dialog(hwnd_, dpi_, utf8_to_wide(kVersionString), arch_str, active_lang_);
                    return 0;
                }
                if (id == IDC_BTN_LANG && code == BN_CLICKED) {
                    show_language_menu();
                    return 0;
                }

                // Tabs
                if (id == IDC_TAB_SPLIT && code == BN_CLICKED) { switch_tab(InitialTab::Split); return 0; }
                if (id == IDC_TAB_RESTORE && code == BN_CLICKED) { switch_tab(InitialTab::Restore); return 0; }
                if (id == IDC_TAB_KEYRESTORE && code == BN_CLICKED) { switch_tab(InitialTab::KeyRestore); return 0; }

                // Split tab
                if (id == IDC_SPLIT_ADD_FILES && code == BN_CLICKED) {
                    std::wstring multi = pick_open_files_dialog(hwnd_, S10n.dlg_pick_split_files);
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
                    std::wstring dir = pick_folder_dialog(hwnd_, S10n.dlg_pick_split_folder);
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
                    std::wstring d = pick_folder_dialog(hwnd_, S10n.dlg_pick_restore_outdir);
                    if (!d.empty()) set_edit_text(h_split_outdir_, d);
                    return 0;
                }
                if (id == IDC_SPLIT_PRESET && code == CBN_SELCHANGE) {
                    int sel = static_cast<int>(SendMessageW(h_split_preset_, CB_GETCURSEL, 0, 0));
                    if (sel >= 0 && sel < kPresetCount) {
                        kn_sync_suppress_ = true;
                        pending_kn_changed_id_ = 0;
                        pending_key_kn_changed_id_ = 0;
                        pending_kn_from_dropdown_ = false;
                        last_valid_k_ = kPresets[sel].k;
                        last_valid_n_ = kPresets[sel].n;
                        set_edit_text(h_split_k_, std::to_wstring(last_valid_k_));
                        set_edit_text(h_split_n_, std::to_wstring(last_valid_n_));
                        kn_sync_suppress_ = false;
                        clear_kn_error_status_if_needed();
                        InvalidateRect(hwnd_, nullptr, FALSE);
                    }
                    return 0;
                }
                if ((id == IDC_SPLIT_EDIT_K || id == IDC_SPLIT_EDIT_N) &&
                    (code == CBN_EDITCHANGE || code == CBN_SELCHANGE || code == CBN_SELENDOK || code == CBN_CLOSEUP)) {
                    pending_kn_changed_id_ = id;
                    if (code == CBN_SELCHANGE || code == CBN_SELENDOK || code == CBN_CLOSEUP) {
                        pending_kn_from_dropdown_ = true;
                    }
                    if (!kn_sync_posted_) {
                        kn_sync_posted_ = true;
                        PostMessageW(hwnd_, WM_APP_KN_SYNC, 0, 0);
                    }
                    return 0;
                }
                if ((id == IDC_SPLIT_EDIT_K || id == IDC_SPLIT_EDIT_N) && code == CBN_KILLFOCUS) {
                    validate_kn_commit(id);
                    return 0;
                }
                if ((id == IDC_SPLIT_EDIT_KK || id == IDC_SPLIT_EDIT_NK) &&
                    (code == CBN_EDITCHANGE || code == CBN_SELCHANGE || code == CBN_SELENDOK || code == CBN_CLOSEUP)) {
                    pending_key_kn_changed_id_ = id;
                    if (code == CBN_SELCHANGE || code == CBN_SELENDOK || code == CBN_CLOSEUP) {
                        pending_kn_from_dropdown_ = true;
                    }
                    if (!kn_sync_posted_) {
                        kn_sync_posted_ = true;
                        PostMessageW(hwnd_, WM_APP_KN_SYNC, 0, 0);
                    }
                    return 0;
                }
                if ((id == IDC_SPLIT_EDIT_KK || id == IDC_SPLIT_EDIT_NK) && code == CBN_KILLFOCUS) {
                    validate_key_kn_commit(id);
                    return 0;
                }
                if (id == IDC_SPLIT_ENCMODE && code == CBN_SELCHANGE) {
                    update_split_dynamic_ui();
                    return 0;
                }
                if (id == IDC_SPLIT_KEYFILE_BR && code == BN_CLICKED) {
                    COMDLG_FILTERSPEC flt[] = {{S10n.flt_ssskey_file, L"*.ssskey"}};
                    std::wstring f = pick_save_file_dialog(hwnd_, S10n.dlg_pick_single_key_out,
                                                           L"archive.ssskey", L"ssskey", flt, 1);
                    if (!f.empty()) set_edit_text(h_split_keyfile_, f);
                    return 0;
                }
                if (id == IDC_SPLIT_KEYSHARDS_BR && code == BN_CLICKED) {
                    std::wstring d = pick_folder_dialog(hwnd_, S10n.dlg_pick_key_shards_dir);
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
                        s = pick_folder_dialog(hwnd_, S10n.dlg_pick_sss_dir);
                        if (s.empty()) return 0;
                        set_edit_text(h_rst_seed_, s);
                    }
                    scan_restore_path(s);
                    return 0;
                }
                if (id == IDC_RST_ADD_SHARDS && code == BN_CLICKED) {
                    COMDLG_FILTERSPEC flt[] = {{S10n.flt_sss_file, L"*.sss;*.sss.*"}, {S10n.flt_all_files, L"*.*"}};
                    std::wstring multi = pick_open_files_dialog(hwnd_, S10n.dlg_pick_sss_shards, flt, 2);
                    std::vector<std::wstring> files;
                    size_t pos = 0;
                    while (pos < multi.size()) {
                        size_t z = multi.find(L'\0', pos);
                        if (z == std::wstring::npos) z = multi.size();
                        if (z > pos) files.push_back(multi.substr(pos, z - pos));
                        pos = z + 1;
                    }
                    if (!files.empty()) {
                        rst_auto_restored_key_.clear();
                        set_edit_text(h_rst_seed_, files[0]);
                        std::vector<DiscoveredArchiveGroup> groups;
                        Status st = discover_shards_from_files(files, groups);
                        if (st.ok() && !groups.empty()) {
                            rst_groups_ = std::move(groups);
                            SendMessageW(h_rst_group_list_, LB_RESETCONTENT, 0, 0);
                            for (const auto& g : rst_groups_) {
                                std::wstring line = utf8_to_wide(g.archive_name_utf8)
                                    + L"   |   " + std::to_wstring(g.k_threshold) + L"-of-" + std::to_wstring(g.n_total)
                                    + L"   |   " + encrypt_mode_label(g.encrypt_mode)
                                    + L"   |   " + S10n.grp_valid_prefix + std::to_wstring(g.valid_indices.size())
                                    + S10n.grp_valid_suffix + std::to_wstring(g.n_total)
                                    + (g.can_restore() ? S10n.grp_restorable : S10n.grp_insufficient);
                                SendMessageW(h_rst_group_list_, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
                            }
                            SendMessageW(h_rst_group_list_, LB_SETCURSEL, 0, 0);
                            update_restore_selection_info();
                        } else {
                            rst_groups_.clear();
                            SendMessageW(h_rst_group_list_, LB_RESETCONTENT, 0, 0);
                            rst_info_mode_ = L"empty";
                            SetWindowTextW(h_rst_info_, S10n.rst_empty_info);
                            update_restore_credential_visibility();
                            set_status(format_core_error(st, active_lang_, S10n.err_no_shards_in_files), true);
                        }
                    }
                    return 0;
                }
                if (id == IDC_RST_CLEAR && code == BN_CLICKED) {
                    rst_auto_restored_key_.clear();
                    set_edit_text(h_rst_seed_, L"");
                    rst_groups_.clear();
                    SendMessageW(h_rst_group_list_, LB_RESETCONTENT, 0, 0);
                    rst_info_mode_ = L"idle";
                    SetWindowTextW(h_rst_info_, S10n.rst_idle_info);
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
                        {S10n.flt_ssskey_any, L"*.ssskey;*.ssskey.*"},
                        {S10n.flt_all_files, L"*.*"}
                    };
                    std::wstring f = pick_open_file_dialog(hwnd_, S10n.dlg_pick_ssskey_file, flt, 2);
                    if (!f.empty()) set_edit_text(h_rst_keyfile_, f);
                    return 0;
                }
                if (id == IDC_RST_KEYSHARDS_BR && code == BN_CLICKED) {
                    std::wstring d = pick_folder_dialog(hwnd_, S10n.dlg_pick_ssskey_dir);
                    if (!d.empty()) set_edit_text(h_rst_keyshards_, d);
                    return 0;
                }
                if (id == IDC_RST_OUTDIR_BR && code == BN_CLICKED) {
                    std::wstring d = pick_folder_dialog(hwnd_, S10n.dlg_pick_restore_outdir);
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
                        s = pick_folder_dialog(hwnd_, S10n.dlg_pick_key_shards_scan_dir);
                        if (s.empty()) return 0;
                        set_edit_text(h_krst_seed_, s);
                    }
                    scan_keyrestore_path(s);
                    return 0;
                }
                if (id == IDC_KRST_ADD_KEYS && code == BN_CLICKED) {
                    COMDLG_FILTERSPEC flt[] = {{S10n.flt_ssskey_shards, L"*.ssskey.*"}, {S10n.flt_all_files, L"*.*"}};
                    std::wstring f = pick_open_file_dialog(hwnd_, S10n.dlg_pick_one_keyshard, flt, 2);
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
                    krst_info_mode_ = L"idle";
                    SetWindowTextW(h_krst_info_, S10n.krst_idle_info);
                    return 0;
                }
                if (id == IDC_KRST_BTN_VERIFY && code == BN_CLICKED) {
                    start_verify_key_shards_worker();
                    return 0;
                }
                if (id == IDC_KRST_OUT_BR && code == BN_CLICKED) {
                    COMDLG_FILTERSPEC flt[] = {{S10n.flt_ssskey_file, L"*.ssskey"}};
                    std::wstring f = pick_save_file_dialog(hwnd_, S10n.dlg_save_restored_key,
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
                    set_status(pm->stage.empty() ? L10n().msg_processing
                                                 : localize_progress_stage(pm->stage, active_lang_), false);
                }
                return 0;
            }

            case WM_KEYDOWN:
                if (wp == VK_RETURN && active_tab_ == InitialTab::Split) {
                    HWND f = GetFocus();
                    if (f && GetParent(f) == h_split_k_) {
                        validate_kn_commit(IDC_SPLIT_EDIT_K);
                        return 0;
                    }
                    if (f && GetParent(f) == h_split_n_) {
                        validate_kn_commit(IDC_SPLIT_EDIT_N);
                        return 0;
                    }
                    if (f && GetParent(f) == h_split_kk_) {
                        validate_key_kn_commit(IDC_SPLIT_EDIT_KK);
                        return 0;
                    }
                    if (f && GetParent(f) == h_split_nk_) {
                        validate_key_kn_commit(IDC_SPLIT_EDIT_NK);
                        return 0;
                    }
                }
                break;

            case WM_APP_AUTO_ACTION: {
                if (wp == 1) {
                    start_split_worker();
                } else if (wp == 2) {
                    start_verify_worker();
                } else if (wp == 3) {
                    start_verify_key_shards_worker();
                }
                return 0;
            }

            case WM_APP_KN_SYNC: {
                kn_sync_posted_ = false;
                int file_id = pending_kn_changed_id_;
                int key_id = pending_key_kn_changed_id_;
                bool from_dd = pending_kn_from_dropdown_;
                pending_kn_changed_id_ = 0;
                pending_key_kn_changed_id_ = 0;
                pending_kn_from_dropdown_ = false;
                if (file_id) {
                    handle_kn_sync(file_id, from_dd);
                }
                if (key_id) {
                    handle_key_kn_sync(key_id, from_dd);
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
                std::wstring msg;
                std::wstring title;
                if (active_lang_ == ActiveLang::ZhCN) {
                    msg = L"检测到单个分片文件大小为 " + format_size_human(cr->single_shard_bytes)
                        + L"，已超过 4 GB（当前分片方案 " + std::to_wstring(cr->k) + L" / " + std::to_wstring(cr->n)
                        + L"）。\r\n\r\n"
                        + L"单片超过 4 GB 可能无法保存到 FAT32 存储设备，且重建时内存占用较大。\r\n"
                        + L"是否仍继续分片？\r\n（如选择「否」，可调整分片方案后重试，例如调小最小恢复数）";
                    title = L"单分片文件超过 4 GB 提示";
                } else if (active_lang_ == ActiveLang::ZhTW) {
                    msg = L"偵測到單個分片檔案大小為 " + format_size_human(cr->single_shard_bytes)
                        + L"，已超過 4 GB（目前分片方案 " + std::to_wstring(cr->k) + L" / " + std::to_wstring(cr->n)
                        + L"）。\r\n\r\n"
                        + L"單片超過 4 GB 可能無法儲存至 FAT32 儲存裝置，且重建時記憶體佔用較大。\r\n"
                        + L"是否仍要繼續分片？\r\n（如選擇「否」，可調整分片方案後重試，例如調小最小恢復數）";
                    title = L"單分片檔案超過 4 GB 提示";
                } else if (active_lang_ == ActiveLang::RuRU) {
                    msg = L"Размер одного осколка составляет " + format_size_human(cr->single_shard_bytes)
                        + L", что превышает 4 ГБ (текущая схема " + std::to_wstring(cr->k) + L" / "
                        + std::to_wstring(cr->n) + L").\r\n\r\n"
                        + L"Осколки более 4 ГБ могут не поместиться на накопитель FAT32 и требуют больше памяти при восстановлении.\r\n"
                        + L"Продолжить разделение?\r\n(Выберите «Нет», чтобы изменить параметры, например уменьшить K)";
                    title = L"Размер осколка превышает 4 ГБ";
                } else if (active_lang_ == ActiveLang::EsES) {
                    msg = L"El tamaño detectado de un solo fragmento es " + format_size_human(cr->single_shard_bytes)
                        + L", lo que supera 4 GB (esquema actual " + std::to_wstring(cr->k) + L" / "
                        + std::to_wstring(cr->n) + L").\r\n\r\n"
                        + L"Los fragmentos de más de 4 GB no caben en unidades FAT32 y aumentan el uso de memoria al restaurar.\r\n"
                        + L"¿Desea continuar con la división?\r\n(Seleccione «No» para ajustar los parámetros, p. ej. aumentar K)";
                    title = L"Un fragmento supera 4 GB";
                } else if (active_lang_ == ActiveLang::PtBR) {
                    msg = L"Foi detectado um fragmento individual de " + format_size_human(cr->single_shard_bytes)
                        + L", que excede 4 GB (esquema atual " + std::to_wstring(cr->k) + L" / "
                        + std::to_wstring(cr->n) + L").\r\n\r\n"
                        + L"Fragmentos acima de 4 GB não podem ser salvos em unidades FAT32 e aumentam o uso de memória na restauração.\r\n"
                        + L"Deseja continuar dividindo?\r\n(Escolha \"Não\" para ajustar os parâmetros, como aumentar K)";
                    title = L"Um fragmento excede 4 GB";
                } else if (active_lang_ == ActiveLang::FrFR) {
                    msg = L"La taille d'un fragment est de " + format_size_human(cr->single_shard_bytes)
                        + L", ce qui dépasse 4 Go (schéma actuel " + std::to_wstring(cr->k) + L" / "
                        + std::to_wstring(cr->n) + L").\r\n\r\n"
                        + L"Un fragment de plus de 4 Go ne peut pas être stocké sur un lecteur FAT32 et augmente la mémoire lors de la restauration.\r\n"
                        + L"Continuer le fractionnement ?\r\n(Choisissez « Non » pour ajuster les paramètres, p. ex. augmenter K)";
                    title = L"Un fragment dépasse 4 Go";
                } else if (active_lang_ == ActiveLang::DeDE) {
                    msg = L"Einzelne Shard-Datei hat eine Größe von " + format_size_human(cr->single_shard_bytes)
                        + L" und überschreitet 4 GB (aktuelles Schema " + std::to_wstring(cr->k) + L" / "
                        + std::to_wstring(cr->n) + L").\r\n\r\n"
                        + L"Einzelne Shards über 4 GB können nicht auf FAT32-Laufwerken gespeichert werden und erhöhen den Speicherbedarf bei der Wiederherstellung.\r\n"
                        + L"Aufteilung trotzdem fortsetzen?\r\n(Wählen Sie \"Nein\", um Parameter wie z. B. K anzupassen)";
                    title = L"Einzelner Shard überschreitet 4 GB";
                } else if (active_lang_ == ActiveLang::JaJP) {
                    msg = L"単一シャードのサイズが " + format_size_human(cr->single_shard_bytes)
                        + L" で、4 GB を超えています（現在の分割設定 " + std::to_wstring(cr->k) + L" / "
                        + std::to_wstring(cr->n) + L"）。\r\n\r\n"
                        + L"4 GB を超える単一シャードは FAT32 ドライブに保存できず、復元時のメモリー使用量も増加します。\r\n"
                        + L"このまま分割を続けますか？\r\n（「いいえ」を選ぶと、K の増加など設定を調整して再試行できます）";
                    title = L"単一シャードが 4 GB を超えています";
                } else if (active_lang_ == ActiveLang::KoKR) {
                    msg = L"단일 샤드 파일 크기가 " + format_size_human(cr->single_shard_bytes)
                        + L"로 4 GB를 초과합니다 (현재 분할 방식 " + std::to_wstring(cr->k) + L" / "
                        + std::to_wstring(cr->n) + L").\r\n\r\n"
                        + L"4 GB를 초과하는 단일 샤드는 FAT32 저장 장치에 저장할 수 없으며 복원 시 메모리 사용량이 커집니다.\r\n"
                        + L"그래도 분할을 계속하시겠습니까?\r\n('아니요'를 선택하면 K를 높이는 등 설정을 조정할 수 있습니다)";
                    title = L"단일 샤드가 4 GB를 초과함";
                } else {
                    msg = L"Detected single shard file size of " + format_size_human(cr->single_shard_bytes)
                        + L", which exceeds 4 GB (current preset " + std::to_wstring(cr->k) + L" / "
                        + std::to_wstring(cr->n) + L").\r\n\r\n"
                        + L"Single shards over 4 GB cannot be stored on FAT32 drives and increase restore memory usage.\r\n"
                        + L"Continue splitting anyway?\r\n(Choose \"No\" to adjust parameters such as increasing K)";
                    title = L"Single Shard Exceeds 4 GB Warning";
                }
                set_status(L10n().msg_large_shard_wait);
                int rc = MessageBoxW(hwnd_, msg.c_str(), title.c_str(),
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
                if (font_sub_) DeleteObject(font_sub_);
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
