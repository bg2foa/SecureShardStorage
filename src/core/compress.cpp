#include "compress.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace sss_cab {
constexpr DWORD kAlgMszip      = 0x00000002u;
constexpr DWORD kAlgXpressHuff = 0x00000004u;
constexpr DWORD kAlgLzms       = 0x00000005u;
constexpr int kInfoBlockSize   = 1;

using CompHandle = void*;
using DecompHandle = void*;

struct Api {
    HMODULE mod = nullptr;
    using FnCreateComp    = BOOL(WINAPI*)(DWORD, PVOID, CompHandle*);
    using FnCloseComp     = BOOL(WINAPI*)(CompHandle);
    using FnCompress      = BOOL(WINAPI*)(CompHandle, LPCVOID, SIZE_T, PVOID, SIZE_T, PSIZE_T);
    using FnCreateDecomp  = BOOL(WINAPI*)(DWORD, PVOID, DecompHandle*);
    using FnCloseDecomp   = BOOL(WINAPI*)(DecompHandle);
    using FnDecompress    = BOOL(WINAPI*)(DecompHandle, LPCVOID, SIZE_T, PVOID, SIZE_T, PSIZE_T);
    using FnResetComp     = BOOL(WINAPI*)(CompHandle);
    using FnResetDecomp   = BOOL(WINAPI*)(DecompHandle);
    using FnSetCompInfo   = BOOL(WINAPI*)(CompHandle, int, LPCVOID, SIZE_T);

    FnCreateComp   CreateCompressor = nullptr;
    FnCloseComp    CloseCompressor = nullptr;
    FnCompress     Compress = nullptr;
    FnCreateDecomp CreateDecompressor = nullptr;
    FnCloseDecomp  CloseDecompressor = nullptr;
    FnDecompress   Decompress = nullptr;
    FnResetComp    ResetCompressor = nullptr;
    FnResetDecomp  ResetDecompressor = nullptr;
    FnSetCompInfo  SetCompressorInformation = nullptr;

    template <typename Fn>
    static Fn sym(HMODULE m, const char* name) {
        return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(m, name)));
    }

    Api() {
        mod = LoadLibraryW(L"cabinet.dll");
        if (!mod) return;
        CreateCompressor          = sym<FnCreateComp>(mod, "CreateCompressor");
        CloseCompressor           = sym<FnCloseComp>(mod, "CloseCompressor");
        Compress                  = sym<FnCompress>(mod, "Compress");
        CreateDecompressor        = sym<FnCreateDecomp>(mod, "CreateDecompressor");
        CloseDecompressor         = sym<FnCloseDecomp>(mod, "CloseDecompressor");
        Decompress                = sym<FnDecompress>(mod, "Decompress");
        ResetCompressor           = sym<FnResetComp>(mod, "ResetCompressor");
        ResetDecompressor         = sym<FnResetDecomp>(mod, "ResetDecompressor");
        SetCompressorInformation  = sym<FnSetCompInfo>(mod, "SetCompressorInformation");
    }

    bool ready() const {
        return mod && CreateCompressor && CloseCompressor && Compress &&
               CreateDecompressor && CloseDecompressor && Decompress;
    }
};
} // namespace sss_cab

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace sss {

std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()),
                                     nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()),
                        out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring utf8_to_wide(const std::string& u) {
    if (u.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, u.data(), static_cast<int>(u.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, u.data(), static_cast<int>(u.size()), out.data(), needed);
    return out;
}

// ============================================================
// TAR Packing & Safe Extraction (USTAR + PAX path/size)
// ============================================================

namespace {

void tar_write_octal(char* dst, size_t field_size, uint64_t val) {
    std::memset(dst, '0', field_size);
    dst[field_size - 1] = '\0';
    if (val == 0) return;
    size_t pos = field_size - 2;
    while (val > 0 && pos < field_size) {
        dst[pos--] = static_cast<char>('0' + (val & 7ull));
        val >>= 3;
    }
}

uint64_t tar_parse_octal(const char* field, size_t len) {
    uint64_t v = 0;
    size_t i = 0;
    while (i < len && (field[i] == ' ' || field[i] == '\0')) ++i;
    while (i < len && field[i] >= '0' && field[i] <= '7') {
        v = (v << 3) | uint64_t(field[i] - '0');
        ++i;
    }
    return v;
}

void tar_finalize_header(uint8_t hdr[512]) {
    std::memcpy(hdr + 257, "ustar", 5);
    hdr[262] = '\0';
    hdr[263] = '0';
    hdr[264] = '0';
    // Checksum field initially 8 spaces
    std::memset(hdr + 148, ' ', 8);
    uint32_t sum = 0;
    for (size_t i = 0; i < 512; ++i) sum += hdr[i];
    tar_write_octal(reinterpret_cast<char*>(hdr + 148), 7, sum);
    hdr[155] = ' ';
}

void tar_append_pax(std::vector<uint8_t>& out, const std::string& key, const std::string& val) {
    std::string body = " " + key + "=" + val + "\n";
    size_t total = body.size() + 1;
    size_t len_digits = std::to_string(total).size();
    if (len_digits + body.size() != total) {
        total = len_digits + body.size();
    }
    std::string record = std::to_string(total) + body;

    uint8_t hdr[512]{};
    std::memcpy(hdr, "PaxHeaders/entry", 16);
    tar_write_octal(reinterpret_cast<char*>(hdr + 100), 8, 0644);
    tar_write_octal(reinterpret_cast<char*>(hdr + 108), 8, 0);
    tar_write_octal(reinterpret_cast<char*>(hdr + 116), 8, 0);
    tar_write_octal(reinterpret_cast<char*>(hdr + 124), 12, record.size());
    tar_write_octal(reinterpret_cast<char*>(hdr + 136), 12, 0);
    std::memset(hdr + 148, ' ', 8);
    hdr[156] = 'x';
    tar_finalize_header(hdr);

    out.insert(out.end(), hdr, hdr + 512);
    out.insert(out.end(), record.begin(), record.end());
    size_t pad = (512 - (record.size() % 512)) % 512;
    if (pad > 0) out.insert(out.end(), pad, 0);
}

void tar_append_entry(
    std::vector<uint8_t>& out,
    const std::string& raw_name,
    bool is_dir,
    uint64_t file_size,
    const uint8_t* file_data) {

    std::string name = raw_name;
    std::replace(name.begin(), name.end(), '\\', '/');
    while (!name.empty() && name[0] == '/') name.erase(name.begin());
    if (is_dir && !name.empty() && name.back() != '/') name.push_back('/');

    bool need_pax = (name.size() > 100) || (file_size > 077777777777ULL);
    if (need_pax) {
        tar_append_pax(out, "path", name);
        if (file_size > 077777777777ULL) {
            tar_append_pax(out, "size", std::to_string(file_size));
        }
    }

    uint8_t hdr[512]{};
    std::string hdr_name = name;
    std::string hdr_prefix;
    if (hdr_name.size() > 100 && !need_pax) {
        // Split on '/'
        size_t slash = hdr_name.rfind('/', 154);
        if (slash != std::string::npos && slash <= 154) {
            hdr_prefix = hdr_name.substr(0, slash);
            hdr_name = hdr_name.substr(slash + 1);
        }
    }
    std::memcpy(hdr, hdr_name.data(), std::min<size_t>(hdr_name.size(), 100));
    if (!hdr_prefix.empty()) {
        std::memcpy(hdr + 345, hdr_prefix.data(), std::min<size_t>(hdr_prefix.size(), 155));
    }

    tar_write_octal(reinterpret_cast<char*>(hdr + 100), 8, is_dir ? 0755 : 0644);
    tar_write_octal(reinterpret_cast<char*>(hdr + 108), 8, 0);
    tar_write_octal(reinterpret_cast<char*>(hdr + 116), 8, 0);
    tar_write_octal(reinterpret_cast<char*>(hdr + 124), 12,
                    file_size <= 077777777777ULL ? file_size : 0);
    tar_write_octal(reinterpret_cast<char*>(hdr + 136), 12, 0);
    hdr[156] = is_dir ? '5' : '0';
    tar_finalize_header(hdr);

    out.insert(out.end(), hdr, hdr + 512);

    if (!is_dir && file_size > 0 && file_data) {
        out.insert(out.end(), file_data, file_data + file_size);
        size_t pad = (512 - (file_size % 512)) % 512;
        if (pad > 0) out.insert(out.end(), pad, 0);
    }
}

void parse_pax_records(const std::string& text, std::string& out_path, uint64_t& out_size, bool& has_size) {
    size_t pos = 0;
    while (pos < text.size()) {
        size_t sp = text.find(' ', pos);
        if (sp == std::string::npos) break;
        size_t rec_len = 0;
        try {
            rec_len = std::stoull(text.substr(pos, sp - pos));
        } catch (...) {
            break;
        }
        if (rec_len == 0 || pos + rec_len > text.size()) break;
        std::string rec = text.substr(sp + 1, pos + rec_len - sp - 1);
        if (!rec.empty() && rec.back() == '\n') rec.pop_back();
        size_t eq = rec.find('=');
        if (eq != std::string::npos) {
            std::string k = rec.substr(0, eq);
            std::string v = rec.substr(eq + 1);
            if (k == "path") {
                out_path = v;
            } else if (k == "size") {
                try {
                    out_size = std::stoull(v);
                    has_size = true;
                } catch (...) {}
            }
        }
        pos += rec_len;
    }
}

// Reject any path traversal (Zip-Slip) or absolute path on Windows/POSIX
bool is_safe_relative_tar_path(const std::string& raw, std::wstring& clean_out) {
    if (raw.empty()) return false;
    std::string s = raw;
    std::replace(s.begin(), s.end(), '\\', '/');

    // Reject leading slash, UNC, or Windows drive letter (e.g. "C:")
    if (s[0] == '/' || s[0] == '\\') return false;
    if (s.size() >= 2 && s[1] == ':') return false;

    std::vector<std::string> parts;
    size_t i = 0;
    while (i <= s.size()) {
        size_t next = s.find('/', i);
        std::string comp = (next == std::string::npos) ? s.substr(i) : s.substr(i, next - i);
        if (!comp.empty() && comp != ".") {
            if (comp == "..") return false;
            // Reject NTFS alternate data streams or NUL
            if (comp.find(':') != std::string::npos || comp.find('\0') != std::string::npos) {
                return false;
            }
            parts.push_back(std::move(comp));
        }
        if (next == std::string::npos) break;
        i = next + 1;
    }
    if (parts.empty()) return false;

    clean_out.clear();
    for (size_t idx = 0; idx < parts.size(); ++idx) {
        if (idx > 0) clean_out.push_back(L'\\');
        clean_out += utf8_to_wide(parts[idx]);
    }
    return true;
}

bool read_file_bytes(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream ifs(p, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    std::streamsize sz = ifs.tellg();
    if (sz < 0) return false;
    ifs.seekg(0, std::ios::beg);
    out.resize(static_cast<size_t>(sz));
    if (sz > 0 && !ifs.read(reinterpret_cast<char*>(out.data()), sz)) {
        return false;
    }
    return true;
}

} // namespace

Status pack_paths_to_tar(
    const std::vector<std::wstring>& paths,
    std::vector<uint8_t>& tar_out,
    const ProgressCallback& progress) {

    if (paths.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "No input files or folders specified");
    }

    tar_out.clear();
    uint64_t files_done = 0;
    const uint64_t total_items = paths.size();

    for (size_t idx = 0; idx < paths.size(); ++idx) {
        fs::path input_p(paths[idx]);
        std::error_code ec;
        if (!fs::exists(input_p, ec)) {
            return Status::Error(StatusCode::FileNotFound,
                                 "Input path not found: " + wide_to_utf8(paths[idx]));
        }

        std::wstring base_name = input_p.filename().wstring();
        if (base_name.empty()) base_name = input_p.root_name().wstring();

        if (fs::is_regular_file(input_p, ec)) {
            std::vector<uint8_t> content;
            if (!read_file_bytes(input_p, content)) {
                return Status::Error(StatusCode::IoError,
                                     "Failed to read file: " + wide_to_utf8(input_p.wstring()));
            }
            tar_append_entry(tar_out, wide_to_utf8(base_name), false, content.size(), content.data());
        } else if (fs::is_directory(input_p, ec)) {
            tar_append_entry(tar_out, wide_to_utf8(base_name), true, 0, nullptr);
            for (auto it = fs::recursive_directory_iterator(input_p, ec);
                 it != fs::recursive_directory_iterator(); it.increment(ec)) {
                if (ec) {
                    return Status::Error(StatusCode::IoError,
                                         "Directory traversal error: " + ec.message());
                }
                const fs::path& cur = it->path();
                std::string rel_utf8 = wide_to_utf8(base_name) + "/" +
                                       wide_to_utf8(fs::relative(cur, input_p, ec).wstring());
                if (it->is_directory(ec)) {
                    tar_append_entry(tar_out, rel_utf8, true, 0, nullptr);
                } else if (it->is_regular_file(ec)) {
                    std::vector<uint8_t> content;
                    if (!read_file_bytes(cur, content)) {
                        return Status::Error(StatusCode::IoError,
                                             "Failed to read file: " + wide_to_utf8(cur.wstring()));
                    }
                    tar_append_entry(tar_out, rel_utf8, false, content.size(), content.data());
                }
            }
        } else {
            return Status::Error(StatusCode::InvalidArgument,
                                 "Unsupported input path type: " + wide_to_utf8(paths[idx]));
        }

        ++files_done;
        if (progress) {
            ProgressInfo pi{L"Packing", files_done, total_items, -1};
            if (!progress(pi)) {
                return Status::Error(StatusCode::Cancelled, "Operation cancelled");
            }
        }
    }

    // TAR end-of-archive: two 512-byte zero blocks
    tar_out.insert(tar_out.end(), 1024, 0);
    return Status::OK();
}

Status unpack_tar_to_dir(
    const uint8_t* tar_data, size_t tar_len,
    const std::wstring& out_dir,
    const ProgressCallback& progress) {

    if (!tar_data || tar_len == 0) {
        return Status::Error(StatusCode::FormatError, "Empty TAR archive");
    }

    fs::path out_root(out_dir);
    std::error_code ec;
    fs::create_directories(out_root, ec);
    if (ec) {
        return Status::Error(StatusCode::IoError,
                             "Failed to create output directory: " + ec.message());
    }

    size_t pos = 0;
    std::string pax_path;
    uint64_t pax_size = 0;
    bool has_pax_size = false;

    while (pos + 512 <= tar_len) {
        const uint8_t* hdr = tar_data + pos;
        // Check for two zero blocks (end of archive)
        bool all_zero = true;
        for (size_t i = 0; i < 512; ++i) {
            if (hdr[i] != 0) {
                all_zero = false;
                break;
            }
        }
        if (all_zero) break;

        char typeflag = static_cast<char>(hdr[156]);
        uint64_t size = has_pax_size ? pax_size : tar_parse_octal(reinterpret_cast<const char*>(hdr + 124), 12);
        pos += 512;

        if (pos + size > tar_len) {
            return Status::Error(StatusCode::FormatError, "Truncated TAR entry payload");
        }

        if (typeflag == 'x' || typeflag == 'X') {
            std::string pax_str(reinterpret_cast<const char*>(tar_data + pos), static_cast<size_t>(size));
            parse_pax_records(pax_str, pax_path, pax_size, has_pax_size);
            size_t padded = ((size + 511) / 512) * 512;
            pos += static_cast<size_t>(padded);
            continue;
        }

        if (typeflag == 'g') {
            // Global PAX header - skip cleanly
            size_t padded = ((size + 511) / 512) * 512;
            pos += static_cast<size_t>(padded);
            continue;
        }

        std::string name;
        if (!pax_path.empty()) {
            name = pax_path;
        } else {
            char name_buf[101]{};
            char prefix_buf[156]{};
            std::memcpy(name_buf, hdr, 100);
            std::memcpy(prefix_buf, hdr + 345, 155);
            if (prefix_buf[0] != '\0') {
                name = std::string(prefix_buf) + "/" + std::string(name_buf);
            } else {
                name = std::string(name_buf);
            }
        }
        pax_path.clear();
        pax_size = 0;
        has_pax_size = false;

        bool is_dir = (typeflag == '5') || (!name.empty() && name.back() == '/');
        std::wstring rel_wide;
        if (!is_safe_relative_tar_path(name, rel_wide)) {
            return Status::Error(StatusCode::SecurityViolation,
                                 "Blocked unsafe path in archive: " + name);
        }

        fs::path target = out_root / rel_wide;

        if (is_dir) {
            fs::create_directories(target, ec);
            if (ec) {
                return Status::Error(StatusCode::IoError,
                                     "Failed to create directory: " + ec.message());
            }
        } else if (typeflag == '0' || typeflag == '\0') {
            fs::create_directories(target.parent_path(), ec);
            std::ofstream ofs(target, std::ios::binary | std::ios::trunc);
            if (!ofs) {
                return Status::Error(StatusCode::IoError,
                                     "Failed to create extracted file: " + wide_to_utf8(target.wstring()));
            }
            if (size > 0) {
                ofs.write(reinterpret_cast<const char*>(tar_data + pos), static_cast<std::streamsize>(size));
                if (!ofs) {
                    return Status::Error(StatusCode::IoError,
                                         "Failed to write extracted file: " + wide_to_utf8(target.wstring()));
                }
            }
        }

        size_t padded = ((size + 511) / 512) * 512;
        pos += static_cast<size_t>(padded);

        if (progress) {
            ProgressInfo pi{L"Extracting", pos, tar_len, -1};
            if (!progress(pi)) {
                return Status::Error(StatusCode::Cancelled, "Operation cancelled");
            }
        }
    }

    return Status::OK();
}

// ============================================================
// Native Windows cabinet.dll Streaming Compression
// (XPRESS_HUFF / MSZIP / LZMS - zero external dependencies!)
// ============================================================

namespace {

// Dynamically loaded cabinet.dll API
const sss_cab::Api& cab() {
    static sss_cab::Api api;
    return api;
}

constexpr uint8_t kCompMagic[8] = {'S','S','S','C','M','P','0','1'};

inline void write_u32_le(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}

inline void write_u64_le(uint8_t* p, uint64_t v) {
    write_u32_le(p, static_cast<uint32_t>(v & 0xFFFFFFFFull));
    write_u32_le(p + 4, static_cast<uint32_t>(v >> 32));
}

inline uint32_t read_u32_le(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

inline uint64_t read_u64_le(const uint8_t* p) {
    return uint64_t(read_u32_le(p)) | (uint64_t(read_u32_le(p + 4)) << 32);
}

bool mode_to_win_alg(CompressMode mode, DWORD& alg_out, uint32_t& chunk_out) {
    switch (mode) {
        case CompressMode::XpressFast:
            alg_out = sss_cab::kAlgXpressHuff;
            chunk_out = 1u << 20; // 1 MiB
            return true;
        case CompressMode::MszipStd:
            alg_out = sss_cab::kAlgMszip;
            chunk_out = 32768u;   // 32 KiB (MSZIP standard block size)
            return true;
        case CompressMode::LzmsMax:
            alg_out = sss_cab::kAlgLzms;
            chunk_out = 4u << 20; // 4 MiB
            return true;
        default:
            return false;
    }
}

} // namespace

Status compress_buffer(
    const uint8_t* input, size_t len,
    CompressMode mode,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress) {

    if (mode == CompressMode::Store) {
        output.assign(input, input + len);
        return Status::OK();
    }

    DWORD alg = 0;
    uint32_t chunk_size = 0;
    if (!mode_to_win_alg(mode, alg, chunk_size)) {
        return Status::Error(StatusCode::InvalidArgument, "Unsupported compression mode");
    }
    if (!cab().ready()) {
        return Status::Error(StatusCode::InternalError, "Windows cabinet.dll compression API unavailable");
    }

    sss_cab::CompHandle hComp = nullptr;
    if (!cab().CreateCompressor(alg, nullptr, &hComp)) {
        return Status::Error(StatusCode::DecompressError, "CreateCompressor failed");
    }
    struct Guard {
        sss_cab::CompHandle h;
        ~Guard() { if (h) cab().CloseCompressor(h); }
    } guard{hComp};

    // Configure exact block size for non-MSZIP algorithms so streaming stays well within limits
    if (alg != sss_cab::kAlgMszip && cab().SetCompressorInformation) {
        DWORD blk = chunk_size;
        cab().SetCompressorInformation(hComp, sss_cab::kInfoBlockSize, &blk, sizeof(blk));
    }

    // 20-byte header: magic[8] + mode[4] + orig_len[8]
    output.clear();
    output.reserve(len / 2 + 64);
    output.insert(output.end(), kCompMagic, kCompMagic + 8);
    uint8_t meta[12];
    write_u32_le(meta, static_cast<uint32_t>(mode));
    write_u64_le(meta + 4, len);
    output.insert(output.end(), meta, meta + 12);

    // Worst-case compressed size per chunk (if compressible)
    const size_t comp_cap = size_t(chunk_size) * 2 + 65536;
    std::vector<uint8_t> comp_tmp(comp_cap);

    size_t pos = 0;
    while (pos < len) {
        size_t take = std::min<size_t>(chunk_size, len - pos);
        SIZE_T comp_len = 0;

        BOOL ok = cab().Compress(hComp, input + pos, take,
                                 comp_tmp.data(), comp_tmp.size(), &comp_len);
        if (!ok && GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
            comp_tmp.resize(comp_tmp.size() * 2);
            ok = cab().Compress(hComp, input + pos, take,
                               comp_tmp.data(), comp_tmp.size(), &comp_len);
        }
        if (!ok) {
            return Status::Error(StatusCode::DecompressError,
                                 "Windows compression failed (err=" + std::to_string(GetLastError()) + ")");
        }

        // Skip 2-byte MSZIP 'CK' signature for compact storage if present, or store as-is cleanly
        if (comp_len >= take) {
            // Store raw chunk with high bit flag 0x80000000
            uint8_t len_le[4];
            write_u32_le(len_le, static_cast<uint32_t>(take) | 0x80000000u);
            output.insert(output.end(), len_le, len_le + 4);
            output.insert(output.end(), input + pos, input + pos + take);
        } else {
            uint8_t len_le[4];
            write_u32_le(len_le, static_cast<uint32_t>(comp_len));
            output.insert(output.end(), len_le, len_le + 4);
            output.insert(output.end(), comp_tmp.data(), comp_tmp.data() + comp_len);
        }

        if (cab().ResetCompressor) {
            cab().ResetCompressor(hComp);
        }

        pos += take;
        if (progress) {
            ProgressInfo pi{L"Compressing", pos, len, -1};
            if (!progress(pi)) {
                return Status::Error(StatusCode::Cancelled, "Operation cancelled");
            }
        }
    }

    // End-of-stream sentinel 0xFFFFFFFF
    uint8_t eof_le[4];
    write_u32_le(eof_le, 0xFFFFFFFFu);
    output.insert(output.end(), eof_le, eof_le + 4);
    return Status::OK();
}

Status decompress_buffer(
    const uint8_t* input, size_t len,
    CompressMode expected_mode,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress) {

    if (expected_mode == CompressMode::Store) {
        output.assign(input, input + len);
        return Status::OK();
    }

    if (len < 24 || std::memcmp(input, kCompMagic, 8) != 0) {
        return Status::Error(StatusCode::FormatError, "Invalid compressed stream magic");
    }

    uint32_t mode_raw = read_u32_le(input + 8);
    uint64_t orig_len = read_u64_le(input + 12);
    if (static_cast<CompressMode>(mode_raw) != expected_mode) {
        return Status::Error(StatusCode::FormatError, "Compression mode mismatch");
    }

    DWORD alg = 0;
    uint32_t chunk_size = 0;
    if (!mode_to_win_alg(expected_mode, alg, chunk_size)) {
        return Status::Error(StatusCode::FormatError, "Unknown compression algorithm");
    }

    output.clear();
    output.reserve(static_cast<size_t>(std::min<uint64_t>(orig_len, 256ull << 20)));

    sss_cab::DecompHandle hDec = nullptr;
    if (!cab().ready() || !cab().CreateDecompressor(alg, nullptr, &hDec)) {
        return Status::Error(StatusCode::DecompressError, "CreateDecompressor failed");
    }
    struct Guard {
        sss_cab::DecompHandle h;
        ~Guard() { if (h) cab().CloseDecompressor(h); }
    } guard{hDec};

    std::vector<uint8_t> dec_tmp(chunk_size * 2 + 65536);
    size_t pos = 20;
    uint64_t total_out = 0;

    while (pos + 4 <= len) {
        uint32_t tag = read_u32_le(input + pos);
        pos += 4;

        if (tag == 0xFFFFFFFFu) {
            if (total_out != orig_len) {
                return Status::Error(StatusCode::DecompressError, "Decompressed size mismatch");
            }
            return Status::OK();
        }

        bool is_raw = (tag & 0x80000000u) != 0;
        uint32_t payload_len = tag & 0x7FFFFFFFu;
        if (pos + payload_len > len) {
            return Status::Error(StatusCode::DecompressError, "Truncated compressed chunk");
        }

        if (is_raw) {
            output.insert(output.end(), input + pos, input + pos + payload_len);
            total_out += payload_len;
        } else {
            SIZE_T dec_len = 0;
            BOOL ok = cab().Decompress(hDec, input + pos, payload_len,
                                       dec_tmp.data(), dec_tmp.size(), &dec_len);
            if (!ok && GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
                dec_tmp.resize(dec_tmp.size() * 2);
                ok = cab().Decompress(hDec, input + pos, payload_len,
                                     dec_tmp.data(), dec_tmp.size(), &dec_len);
            }
            if (!ok) {
                return Status::Error(StatusCode::DecompressError,
                                     "Windows decompression failed (err=" + std::to_string(GetLastError()) + ")");
            }
            output.insert(output.end(), dec_tmp.data(), dec_tmp.data() + dec_len);
            total_out += dec_len;
        }

        if (cab().ResetDecompressor) {
            cab().ResetDecompressor(hDec);
        }

        pos += payload_len;
        if (progress) {
            ProgressInfo pi{L"Decompressing", pos, len, -1};
            if (!progress(pi)) {
                return Status::Error(StatusCode::Cancelled, "Operation cancelled");
            }
        }
    }

    return Status::Error(StatusCode::DecompressError, "Missing compressed stream end marker");
}

} // namespace sss
