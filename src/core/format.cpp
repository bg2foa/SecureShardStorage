#include "format.hpp"
#include "compress.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>

namespace fs = std::filesystem;

namespace sss {

namespace {

constexpr uint8_t kShardMagic[8] = {'S','S','S','H','R','D','0','1'};
constexpr uint8_t kKeyMagic[8]   = {'S','S','S','K','K','E','Y','1'};
constexpr uint8_t kKeyShMagic[8] = {'S','S','S','K','S','H','0','1'};

inline void put_u16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
}
inline void put_u32(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}
inline void put_u64(uint8_t* p, uint64_t v) {
    put_u32(p, static_cast<uint32_t>(v & 0xFFFFFFFFull));
    put_u32(p + 4, static_cast<uint32_t>(v >> 32));
}

inline uint16_t get_u16(const uint8_t* p) {
    return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}
inline uint32_t get_u32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
inline uint64_t get_u64(const uint8_t* p) {
    return uint64_t(get_u32(p)) | (uint64_t(get_u32(p + 4)) << 32);
}

bool read_entire_file(const fs::path& p, std::vector<uint8_t>& out) {
    std::ifstream ifs(p, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    std::streamsize sz = ifs.tellg();
    if (sz < 0) return false;
    ifs.seekg(0, std::ios::beg);
    out.resize(static_cast<size_t>(sz));
    if (sz > 0 && !ifs.read(reinterpret_cast<char*>(out.data()), sz)) return false;
    return true;
}

bool read_prefix_and_verify(const fs::path& p, size_t prefix_len,
                            std::vector<uint8_t>& prefix_out,
                            Sha256Digest& trailer_out,
                            uint64_t& file_size_out) {
    std::ifstream ifs(p, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    std::streamsize sz = ifs.tellg();
    if (sz < 0) return false;
    file_size_out = static_cast<uint64_t>(sz);
    if (file_size_out < prefix_len + kTrailerSize) return false;

    ifs.seekg(0, std::ios::beg);
    prefix_out.resize(prefix_len);
    if (!ifs.read(reinterpret_cast<char*>(prefix_out.data()), static_cast<std::streamsize>(prefix_len))) {
        return false;
    }

    ifs.seekg(static_cast<std::streamoff>(file_size_out - kTrailerSize), std::ios::beg);
    if (!ifs.read(reinterpret_cast<char*>(trailer_out.data()), kTrailerSize)) {
        return false;
    }
    return true;
}

bool verify_file_sha256_streaming(const fs::path& p, Sha256Digest& expected_out) {
    std::ifstream ifs(p, std::ios::binary | std::ios::ate);
    if (!ifs) return false;
    std::streamsize sz = ifs.tellg();
    if (sz < kTrailerSize) return false;
    uint64_t body_len = static_cast<uint64_t>(sz) - kTrailerSize;

    ifs.seekg(static_cast<std::streamoff>(body_len), std::ios::beg);
    if (!ifs.read(reinterpret_cast<char*>(expected_out.data()), kTrailerSize)) return false;

    ifs.seekg(0, std::ios::beg);
    Sha256Hasher hasher;
    if (!hasher.init()) return false;

    std::vector<uint8_t> buf(65536);
    uint64_t rem = body_len;
    while (rem > 0) {
        size_t chunk = static_cast<size_t>(std::min<uint64_t>(rem, buf.size()));
        if (!ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(chunk))) {
            return false;
        }
        hasher.update(buf.data(), chunk);
        rem -= chunk;
    }
    Sha256Digest actual = hasher.finish();
    return actual == expected_out;
}

bool has_sss_extension(const std::wstring& filename) {
    std::wstring low = filename;
    for (auto& ch : low) ch = static_cast<wchar_t>(towlower(ch));
    // Matches *.sss or *.sss.NNN
    size_t pos = low.rfind(L".sss");
    if (pos == std::wstring::npos) return false;
    size_t tail_len = low.size() - (pos + 4);
    if (tail_len == 0) return true;
    if (low[pos + 4] != L'.') return false;
    for (size_t i = pos + 5; i < low.size(); ++i) {
        if (low[i] < L'0' || low[i] > L'9') return false;
    }
    return (tail_len >= 2 && tail_len <= 5);
}

bool has_ssskey_shard_extension(const std::wstring& filename) {
    std::wstring low = filename;
    for (auto& ch : low) ch = static_cast<wchar_t>(towlower(ch));
    size_t pos = low.rfind(L".ssskey.");
    if (pos == std::wstring::npos) return false;
    if (pos + 8 >= low.size()) return false;
    for (size_t i = pos + 8; i < low.size(); ++i) {
        if (low[i] < L'0' || low[i] > L'9') return false;
    }
    return true;
}

} // namespace

bool is_key_shard_filename(const std::wstring& filename) {
    return has_ssskey_shard_extension(filename);
}

// ============================================================
// Data Shard Serialization
// ============================================================

std::vector<uint8_t> serialize_shard_file(const ShardFileData& data) {
    const auto& h = data.header;
    const uint16_t name_len = static_cast<uint16_t>(std::min<size_t>(h.archive_name_utf8.size(), 510));
    const size_t total_len = kShardHeaderSizeFixed + name_len + data.payload.size() + kTrailerSize;

    std::vector<uint8_t> buf(total_len, 0);
    std::memcpy(buf.data() + 0, kShardMagic, 8);
    buf[8] = h.version;
    buf[9] = h.flags;
    buf[10] = h.k_threshold;
    buf[11] = h.n_total;
    buf[12] = h.shard_index;
    buf[13] = h.shard_id_width;
    put_u16(buf.data() + 14, name_len);
    std::memcpy(buf.data() + 16, h.archive_id.data(), 16);
    std::memcpy(buf.data() + 32, h.nonce.data(), 12);
    put_u64(buf.data() + 48, h.compressed_size);
    put_u64(buf.data() + 56, h.aont_size);
    put_u32(buf.data() + 64, h.kdf_m_cost);
    put_u32(buf.data() + 68, h.kdf_t_cost);
    buf[72] = h.kdf_p_cost;
    buf[73] = h.shard_id_width;
    std::memcpy(buf.data() + 80, h.kdf_salt.data(), 32);
    std::memcpy(buf.data() + 112, h.key_set_id.data(), 16);

    size_t pos = kShardHeaderSizeFixed;
    if (name_len > 0) {
        std::memcpy(buf.data() + pos, h.archive_name_utf8.data(), name_len);
        pos += name_len;
    }
    if (!data.payload.empty()) {
        std::memcpy(buf.data() + pos, data.payload.data(), data.payload.size());
        pos += data.payload.size();
    }

    Sha256Digest digest = sha256(buf.data(), pos);
    std::memcpy(buf.data() + pos, digest.data(), kTrailerSize);
    return buf;
}

Status parse_shard_file(const uint8_t* raw, size_t len, ShardFileData& out, bool verify_checksum) {
    if (!raw || len < kShardHeaderSizeFixed + kTrailerSize) {
        return Status::Error(StatusCode::FormatError, "Shard file too small");
    }
    if (std::memcmp(raw, kShardMagic, 8) != 0) {
        return Status::Error(StatusCode::FormatError, "Invalid .sss shard magic header");
    }

    const uint8_t version = raw[8];
    if (version != kFormatVersion) {
        return Status::Error(StatusCode::FormatError, "Unsupported .sss format version");
    }

    const uint16_t name_len = get_u16(raw + 14);
    if (len < static_cast<size_t>(kShardHeaderSizeFixed) + name_len + kTrailerSize) {
        return Status::Error(StatusCode::FormatError, "Corrupted shard header (name_len overflow)");
    }

    const size_t body_len = len - kTrailerSize;
    if (verify_checksum) {
        Sha256Digest actual = sha256(raw, body_len);
        if (std::memcmp(actual.data(), raw + body_len, kTrailerSize) != 0) {
            return Status::Error(StatusCode::CorruptedShard, "Shard SHA-256 checksum mismatch");
        }
    }

    ShardHeader h;
    h.version = version;
    h.flags = raw[9];
    h.k_threshold = raw[10];
    h.n_total = raw[11];
    h.shard_index = raw[12];
    h.shard_id_width = raw[73];
    if (h.k_threshold < kMinShards || h.n_total < h.k_threshold || h.n_total > kMaxShards || h.shard_index >= h.n_total) {
        return Status::Error(StatusCode::FormatError, "Invalid shard K/N/index metadata");
    }
    std::memcpy(h.archive_id.data(), raw + 16, 16);
    std::memcpy(h.nonce.data(), raw + 32, 12);
    h.compressed_size = get_u64(raw + 48);
    h.aont_size = get_u64(raw + 56);
    h.kdf_m_cost = get_u32(raw + 64);
    h.kdf_t_cost = get_u32(raw + 68);
    h.kdf_p_cost = raw[72];
    std::memcpy(h.kdf_salt.data(), raw + 80, 32);
    std::memcpy(h.key_set_id.data(), raw + 112, 16);
    h.archive_name_utf8.assign(reinterpret_cast<const char*>(raw + kShardHeaderSizeFixed), name_len);

    const size_t payload_off = kShardHeaderSizeFixed + name_len;
    const size_t payload_len = body_len - payload_off;

    out.header = std::move(h);
    out.payload.assign(raw + payload_off, raw + payload_off + payload_len);
    std::memcpy(out.stored_trailer.data(), raw + body_len, kTrailerSize);
    return Status::OK();
}

Status read_shard_file(const std::wstring& path, ShardFileData& out, bool verify_checksum) {
    std::vector<uint8_t> raw;
    if (!read_entire_file(fs::path(path), raw)) {
        return Status::Error(StatusCode::IoError, "Failed to read shard file");
    }
    return parse_shard_file(raw.data(), raw.size(), out, verify_checksum);
}

Status write_shard_file(const std::wstring& path, const ShardFileData& data) {
    std::vector<uint8_t> buf = serialize_shard_file(data);
    fs::path p(path);
    std::error_code ec;
    if (p.has_parent_path()) {
        fs::create_directories(p.parent_path(), ec);
    }
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        return Status::Error(StatusCode::IoError, "Failed to create shard file for writing");
    }
    if (!buf.empty() && !ofs.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size()))) {
        return Status::Error(StatusCode::IoError, "Failed to write shard file");
    }
    return Status::OK();
}

Status read_shard_header_only(const std::wstring& path, ShardHeader& header_out, uint64_t& file_size_out) {
    std::vector<uint8_t> pre(kShardHeaderSizeFixed);
    Sha256Digest tr{};
    if (!read_prefix_and_verify(fs::path(path), kShardHeaderSizeFixed, pre, tr, file_size_out)) {
        return Status::Error(StatusCode::FormatError, "Unable to read shard header");
    }
    if (std::memcmp(pre.data(), kShardMagic, 8) != 0) {
        return Status::Error(StatusCode::FormatError, "Not a valid .sss shard file");
    }
    const uint16_t name_len = get_u16(pre.data() + 14);
    if (file_size_out < static_cast<uint64_t>(kShardHeaderSizeFixed) + name_len + kTrailerSize) {
        return Status::Error(StatusCode::FormatError, "Shard file truncated");
    }
    std::ifstream ifs(fs::path(path), std::ios::binary);
    ifs.seekg(kShardHeaderSizeFixed, std::ios::beg);
    std::string name_str(name_len, '\0');
    if (name_len > 0 && !ifs.read(name_str.data(), name_len)) {
        return Status::Error(StatusCode::IoError, "Failed to read shard name");
    }

    ShardHeader h;
    h.version = pre[8];
    h.flags = pre[9];
    h.k_threshold = pre[10];
    h.n_total = pre[11];
    h.shard_index = pre[12];
    h.shard_id_width = pre[73];
    if (h.k_threshold < kMinShards || h.n_total < h.k_threshold || h.n_total > kMaxShards || h.shard_index >= h.n_total) {
        return Status::Error(StatusCode::FormatError, "Invalid shard parameters");
    }
    std::memcpy(h.archive_id.data(), pre.data() + 16, 16);
    std::memcpy(h.nonce.data(), pre.data() + 32, 12);
    h.compressed_size = get_u64(pre.data() + 48);
    h.aont_size = get_u64(pre.data() + 56);
    h.kdf_m_cost = get_u32(pre.data() + 64);
    h.kdf_t_cost = get_u32(pre.data() + 68);
    h.kdf_p_cost = pre[72];
    std::memcpy(h.kdf_salt.data(), pre.data() + 80, 32);
    std::memcpy(h.key_set_id.data(), pre.data() + 112, 16);
    h.archive_name_utf8 = std::move(name_str);

    header_out = std::move(h);
    return Status::OK();
}

std::vector<uint8_t> build_archive_aad(const ShardHeader& hdr) {
    // 75 bytes binding archive identity + parameters + compressed_size + KDF salt
    std::vector<uint8_t> aad;
    aad.reserve(75);
    aad.insert(aad.end(), hdr.archive_id.begin(), hdr.archive_id.end());
    aad.push_back(hdr.flags);
    aad.push_back(hdr.k_threshold);
    aad.push_back(hdr.n_total);
    uint8_t sz_le[8];
    put_u64(sz_le, hdr.compressed_size);
    aad.insert(aad.end(), sz_le, sz_le + 8);
    aad.insert(aad.end(), hdr.key_set_id.begin(), hdr.key_set_id.end());
    aad.insert(aad.end(), hdr.kdf_salt.begin(), hdr.kdf_salt.end());
    return aad;
}

// ============================================================
// Single Key File & Sharded Key File
// ============================================================

std::vector<uint8_t> serialize_single_key_file(const SingleKeyFile& kf) {
    const uint32_t label_len = static_cast<uint32_t>(kf.label_utf8.size());
    const size_t total = kKeyHeaderSizeFixed + label_len + kKeySize + kTrailerSize;
    std::vector<uint8_t> buf(total, 0);

    std::memcpy(buf.data() + 0, kKeyMagic, 8);
    buf[8] = kFormatVersion;
    buf[9] = 0;
    put_u32(buf.data() + 12, label_len);
    std::memcpy(buf.data() + 16, kf.key_set_id.data(), 16);

    size_t pos = kKeyHeaderSizeFixed;
    if (label_len > 0) {
        std::memcpy(buf.data() + pos, kf.label_utf8.data(), label_len);
        pos += label_len;
    }
    std::memcpy(buf.data() + pos, kf.key.data(), kKeySize);
    pos += kKeySize;

    Sha256Digest dig = sha256(buf.data(), pos);
    std::memcpy(buf.data() + pos, dig.data(), kTrailerSize);
    return buf;
}

Status parse_single_key_file(const uint8_t* raw, size_t len, SingleKeyFile& out) {
    if (!raw || len < kKeyHeaderSizeFixed + kKeySize + kTrailerSize) {
        return Status::Error(StatusCode::FormatError, "Key file too small");
    }
    if (std::memcmp(raw, kKeyMagic, 8) != 0) {
        return Status::Error(StatusCode::FormatError, "Invalid .ssskey magic header");
    }
    const uint32_t label_len = get_u32(raw + 12);
    const size_t expected = kKeyHeaderSizeFixed + size_t(label_len) + kKeySize + kTrailerSize;
    if (len != expected) {
        return Status::Error(StatusCode::CorruptedShard, "Key file size mismatch");
    }

    Sha256Digest actual = sha256(raw, len - kTrailerSize);
    if (std::memcmp(actual.data(), raw + len - kTrailerSize, kTrailerSize) != 0) {
        return Status::Error(StatusCode::CorruptedShard, "Key file SHA-256 checksum mismatch");
    }

    std::memcpy(out.key_set_id.data(), raw + 16, 16);
    out.label_utf8.assign(reinterpret_cast<const char*>(raw + kKeyHeaderSizeFixed), label_len);
    std::memcpy(out.key.data(), raw + kKeyHeaderSizeFixed + label_len, kKeySize);
    return Status::OK();
}

Status read_single_key_file(const std::wstring& path, SingleKeyFile& out) {
    std::vector<uint8_t> raw;
    if (!read_entire_file(fs::path(path), raw)) {
        return Status::Error(StatusCode::IoError, "Failed to read key file");
    }
    return parse_single_key_file(raw.data(), raw.size(), out);
}

Status write_single_key_file(const std::wstring& path, const SingleKeyFile& kf) {
    std::vector<uint8_t> buf = serialize_single_key_file(kf);
    fs::path p(path);
    std::error_code ec;
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        secure_zero(buf);
        return Status::Error(StatusCode::IoError, "Failed to write .ssskey file");
    }
    bool ok = ofs.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size())).good();
    secure_zero(buf);
    if (!ok) return Status::Error(StatusCode::IoError, "Failed to flush .ssskey file");
    return Status::OK();
}

std::vector<uint8_t> serialize_key_shard_file(const KeyShardFile& ks) {
    const uint32_t label_len = static_cast<uint32_t>(ks.label_utf8.size());
    const size_t total = kKeyHeaderSizeFixed + label_len + kKeySize + kTrailerSize;
    std::vector<uint8_t> buf(total, 0);

    std::memcpy(buf.data() + 0, kKeyShMagic, 8);
    buf[8] = kFormatVersion;
    buf[9] = ks.kk_threshold;
    buf[10] = ks.nk_total;
    buf[11] = ks.share_x;
    put_u32(buf.data() + 12, label_len);
    std::memcpy(buf.data() + 16, ks.key_set_id.data(), 16);

    size_t pos = kKeyHeaderSizeFixed;
    if (label_len > 0) {
        std::memcpy(buf.data() + pos, ks.label_utf8.data(), label_len);
        pos += label_len;
    }
    std::memcpy(buf.data() + pos, ks.y_share.data(), kKeySize);
    pos += kKeySize;

    Sha256Digest dig = sha256(buf.data(), pos);
    std::memcpy(buf.data() + pos, dig.data(), kTrailerSize);
    return buf;
}

Status parse_key_shard_file(const uint8_t* raw, size_t len, KeyShardFile& out) {
    if (!raw || len < kKeyHeaderSizeFixed + kKeySize + kTrailerSize) {
        return Status::Error(StatusCode::FormatError, "Key shard file too small");
    }
    if (std::memcmp(raw, kKeyShMagic, 8) != 0) {
        return Status::Error(StatusCode::FormatError, "Invalid .ssskey shard magic header");
    }
    const uint32_t label_len = get_u32(raw + 12);
    const size_t expected = kKeyHeaderSizeFixed + size_t(label_len) + kKeySize + kTrailerSize;
    if (len != expected) {
        return Status::Error(StatusCode::CorruptedShard, "Key shard file size mismatch");
    }

    Sha256Digest actual = sha256(raw, len - kTrailerSize);
    if (std::memcmp(actual.data(), raw + len - kTrailerSize, kTrailerSize) != 0) {
        return Status::Error(StatusCode::CorruptedShard, "Key shard SHA-256 checksum mismatch");
    }

    out.kk_threshold = raw[9];
    out.nk_total = raw[10];
    out.share_x = raw[11];
    if (out.kk_threshold < 1 || out.nk_total < out.kk_threshold || out.nk_total > kMaxShards ||
        out.share_x == 0 || out.share_x > out.nk_total) {
        return Status::Error(StatusCode::FormatError, "Invalid key shard parameters");
    }

    std::memcpy(out.key_set_id.data(), raw + 16, 16);
    out.label_utf8.assign(reinterpret_cast<const char*>(raw + kKeyHeaderSizeFixed), label_len);
    std::memcpy(out.y_share.data(), raw + kKeyHeaderSizeFixed + label_len, kKeySize);
    return Status::OK();
}

Status read_key_shard_file(const std::wstring& path, KeyShardFile& out) {
    std::vector<uint8_t> raw;
    if (!read_entire_file(fs::path(path), raw)) {
        return Status::Error(StatusCode::IoError, "Failed to read key shard file");
    }
    return parse_key_shard_file(raw.data(), raw.size(), out);
}

Status write_key_shard_file(const std::wstring& path, const KeyShardFile& ks) {
    std::vector<uint8_t> buf = serialize_key_shard_file(ks);
    fs::path p(path);
    std::error_code ec;
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) {
        secure_zero(buf);
        return Status::Error(StatusCode::IoError, "Failed to write .ssskey shard file");
    }
    bool ok = ofs.write(reinterpret_cast<const char*>(buf.data()), static_cast<std::streamsize>(buf.size())).good();
    secure_zero(buf);
    if (!ok) return Status::Error(StatusCode::IoError, "Failed to flush .ssskey shard file");
    return Status::OK();
}

// ============================================================
// Auto-Discovery & Grouping
// ============================================================

Status discover_shards_from_files(const std::vector<std::wstring>& file_paths,
                                  std::vector<DiscoveredArchiveGroup>& groups_out) {
    groups_out.clear();
    if (file_paths.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "No shard files provided");
    }

    for (const auto& path : file_paths) {
        fs::path p(path);
        std::error_code ec;
        if (!fs::is_regular_file(p, ec)) continue;

        ShardHeader hdr;
        uint64_t fsize = 0;
        if (!read_shard_header_only(path, hdr, fsize).ok()) {
            continue;
        }

        // Find or create group by archive_id
        auto it = std::find_if(groups_out.begin(), groups_out.end(),
                               [&](const DiscoveredArchiveGroup& g) { return g.archive_id == hdr.archive_id; });
        if (it == groups_out.end()) {
            DiscoveredArchiveGroup grp;
            grp.archive_id = hdr.archive_id;
            grp.key_set_id = hdr.key_set_id;
            grp.archive_name_utf8 = hdr.archive_name_utf8;
            grp.k_threshold = hdr.k_threshold;
            grp.n_total = hdr.n_total;
            grp.encrypt_mode = hdr.encrypt_mode();
            grp.compress_mode = hdr.compress_mode();
            grp.compressed_size = hdr.compressed_size;
            grp.aont_size = hdr.aont_size;
            groups_out.push_back(std::move(grp));
            it = std::prev(groups_out.end());
        }

        // Skip duplicate shard_index within same group (keep first valid one)
        DiscoveredShardEntry entry;
        entry.path = path;
        entry.shard_index = hdr.shard_index;
        entry.file_size = fsize;
        entry.valid_header = true;

        Sha256Digest expected_tr{};
        if (verify_file_sha256_streaming(p, expected_tr)) {
            entry.checksum_ok = true;
        } else {
            entry.checksum_ok = false;
            entry.error = "SHA-256 checksum mismatch";
        }

        it->entries.push_back(std::move(entry));
    }

    // Populate valid / missing / corrupted shard index sets per group
    for (auto& grp : groups_out) {
        std::vector<bool> valid_slot(grp.n_total, false);
        std::vector<bool> corrupt_slot(grp.n_total, false);
        for (const auto& e : grp.entries) {
            if (e.checksum_ok) {
                valid_slot[e.shard_index] = true;
            } else if (!valid_slot[e.shard_index]) {
                corrupt_slot[e.shard_index] = true;
            }
        }
        for (uint8_t i = 0; i < grp.n_total; ++i) {
            if (valid_slot[i]) {
                grp.valid_indices.push_back(i);
            } else if (corrupt_slot[i]) {
                grp.corrupted_indices.push_back(i);
            } else {
                grp.missing_indices.push_back(i);
            }
        }
    }

    if (groups_out.empty()) {
        return Status::Error(StatusCode::FileNotFound, "No valid SSStorage (.sss) shard files found");
    }

    // Sort groups so restorable groups with most valid shards appear first
    std::sort(groups_out.begin(), groups_out.end(), [](const DiscoveredArchiveGroup& a, const DiscoveredArchiveGroup& b) {
        if (a.can_restore() != b.can_restore()) return a.can_restore();
        if (a.valid_indices.size() != b.valid_indices.size()) return a.valid_indices.size() > b.valid_indices.size();
        return a.archive_name_utf8 < b.archive_name_utf8;
    });

    return Status::OK();
}

Status discover_shards_in_path(const std::wstring& seed_path,
                               std::vector<DiscoveredArchiveGroup>& groups_out) {
    fs::path p(seed_path);
    std::error_code ec;
    if (!fs::exists(p, ec)) {
        return Status::Error(StatusCode::FileNotFound, "Path does not exist: " + wide_to_utf8(seed_path));
    }

    fs::path dir = fs::is_directory(p, ec) ? p : p.parent_path();
    std::vector<std::wstring> candidates;
    std::wstring seed_canonical = fs::weakly_canonical(p, ec).wstring();
    if (!seed_canonical.empty() && fs::is_regular_file(p, ec)) {
        candidates.push_back(seed_canonical);
    }

    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        if (!has_sss_extension(entry.path().filename().wstring())) continue;
        std::wstring full = entry.path().wstring();
        if (full == seed_canonical) continue;
        candidates.push_back(std::move(full));
    }

    Status st = discover_shards_from_files(candidates, groups_out);
    if (!st) return st;

    // If seed_path was a specific .sss file, move its matching archive group to index 0
    if (fs::is_regular_file(p, ec)) {
        ShardHeader seed_hdr;
        uint64_t fsize = 0;
        if (read_shard_header_only(seed_canonical.empty() ? p.wstring() : seed_canonical, seed_hdr, fsize).ok()) {
            for (size_t i = 0; i < groups_out.size(); ++i) {
                if (groups_out[i].archive_id == seed_hdr.archive_id) {
                    if (i > 0) std::swap(groups_out[0], groups_out[i]);
                    break;
                }
            }
        }
    }

    return Status::OK();
}

Status discover_key_shards_from_files(const std::vector<std::wstring>& file_paths,
                                      std::vector<DiscoveredKeyGroup>& groups_out) {
    groups_out.clear();
    for (const auto& path : file_paths) {
        KeyShardFile ks;
        if (!read_key_shard_file(path, ks).ok()) continue;

        auto it = std::find_if(groups_out.begin(), groups_out.end(),
                               [&](const DiscoveredKeyGroup& g) { return g.key_set_id == ks.key_set_id; });
        if (it == groups_out.end()) {
            DiscoveredKeyGroup grp;
            grp.key_set_id = ks.key_set_id;
            grp.label_utf8 = ks.label_utf8;
            grp.kk_threshold = ks.kk_threshold;
            grp.nk_total = ks.nk_total;
            groups_out.push_back(std::move(grp));
            it = std::prev(groups_out.end());
        }

        if (std::find(it->valid_xs.begin(), it->valid_xs.end(), ks.share_x) == it->valid_xs.end()) {
            it->valid_xs.push_back(ks.share_x);
            it->valid_paths.push_back(path);
        }
    }

    for (auto& grp : groups_out) {
        for (uint8_t x = 1; x <= grp.nk_total; ++x) {
            if (std::find(grp.valid_xs.begin(), grp.valid_xs.end(), x) == grp.valid_xs.end()) {
                grp.missing_xs.push_back(x);
            }
        }
    }

    if (groups_out.empty()) {
        return Status::Error(StatusCode::FileNotFound, "No valid .ssskey.* key shard files found");
    }
    return Status::OK();
}

Status discover_key_shards_in_path(const std::wstring& seed_path,
                                   std::vector<DiscoveredKeyGroup>& groups_out) {
    fs::path p(seed_path);
    std::error_code ec;
    if (!fs::exists(p, ec)) {
        return Status::Error(StatusCode::FileNotFound, "Path does not exist");
    }

    fs::path dir = fs::is_directory(p, ec) ? p : p.parent_path();
    std::vector<std::wstring> candidates;
    if (fs::is_regular_file(p, ec)) {
        candidates.push_back(p.wstring());
    }

    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        if (!has_ssskey_shard_extension(entry.path().filename().wstring())) continue;
        std::wstring full = entry.path().wstring();
        if (fs::is_regular_file(p, ec) && full == p.wstring()) continue;
        candidates.push_back(std::move(full));
    }

    return discover_key_shards_from_files(candidates, groups_out);
}

// ============================================================
// Formatting Helpers
// ============================================================

std::wstring make_shard_filename(const std::wstring& base, uint8_t index_zero_based) {
    wchar_t num[16]{};
    std::swprintf(num, 16, L"%03u", static_cast<unsigned>(index_zero_based + 1));
    return base + L".sss." + num;
}

std::wstring make_key_shard_filename(const std::wstring& base, uint8_t share_x_one_based) {
    wchar_t num[16]{};
    std::swprintf(num, 16, L"%03u", static_cast<unsigned>(share_x_one_based));
    return base + L".ssskey." + num;
}

std::wstring format_uuid_short(const Uuid128& id) {
    char hex[17]{};
    for (int i = 0; i < 8; ++i) std::snprintf(hex + i * 2, 3, "%02X", id[i]);
    return utf8_to_wide(hex);
}

std::wstring encrypt_mode_label(EncryptMode m) {
    switch (m) {
        case EncryptMode::None: return L"不加密 (仅 AONT + 分片)";
        case EncryptMode::Password: return L"密码加密 (Argon2id + AES-256-GCM)";
        case EncryptMode::SingleKeyFile: return L"单一密钥文件 (.ssskey)";
        case EncryptMode::ShardedKeyFile: return L"分片密钥文件 (.ssskey.001...)";
    }
    return L"未知";
}

std::wstring compress_mode_label(CompressMode m) {
    switch (m) {
        case CompressMode::Store: return L"不压缩 (极速)";
        case CompressMode::XpressFast: return L"快速压缩 (XPRESS)";
        case CompressMode::MszipStd: return L"标准压缩 (MSZIP)";
        case CompressMode::LzmsMax: return L"高压缩率 (LZMS)";
    }
    return L"未知";
}

std::wstring format_size_human(uint64_t bytes) {
    wchar_t buf[64]{};
    if (bytes < 1024ull) {
        std::swprintf(buf, 64, L"%llu B", static_cast<unsigned long long>(bytes));
    } else if (bytes < 1024ull * 1024ull) {
        std::swprintf(buf, 64, L"%.2f KB", double(bytes) / 1024.0);
    } else if (bytes < 1024ull * 1024ull * 1024ull) {
        std::swprintf(buf, 64, L"%.2f MB", double(bytes) / (1024.0 * 1024.0));
    } else {
        std::swprintf(buf, 64, L"%.2f GB", double(bytes) / (1024.0 * 1024.0 * 1024.0));
    }
    return buf;
}

} // namespace sss
