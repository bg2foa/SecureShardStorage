#pragma once

#include "crypto.hpp"
#include "types.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace sss {

// ============================================================
// Data Shard (.sss.001 .. .sss.255) Binary Format
// ============================================================

struct ShardHeader {
    uint8_t version = kFormatVersion;
    uint8_t flags = 0; // bit0: encrypted, bits1-2: EncryptMode, bits3-4: CompressMode
    uint8_t k_threshold = 3;
    uint8_t n_total = 5;
    uint8_t shard_index = 0; // 0..N-1
    uint8_t shard_id_width = 3;
    Uuid128 archive_id{};
    AesNonce96 nonce{};
    uint64_t compressed_size = 0;  // Size before AONT (after optional encryption)
    uint64_t aont_size = 0;        // Size of AONT output before RS padding
    uint32_t kdf_m_cost = 65536;
    uint32_t kdf_t_cost = 3;
    uint8_t kdf_p_cost = 2;
    std::array<uint8_t, 32> kdf_salt{};
    Uuid128 key_set_id{};
    std::string archive_name_utf8; // Base name (e.g. "MyFolder" or "report.pdf")

    EncryptMode encrypt_mode() const {
        return static_cast<EncryptMode>((flags >> 1) & 0x03u);
    }
    CompressMode compress_mode() const {
        return static_cast<CompressMode>((flags >> 3) & 0x03u);
    }
    bool is_encrypted() const {
        return encrypt_mode() != EncryptMode::None;
    }
};

struct ShardFileData {
    ShardHeader header;
    std::vector<uint8_t> payload;
    Sha256Digest stored_trailer{};
};

std::vector<uint8_t> serialize_shard_file(const ShardFileData& data);
Status parse_shard_file(const uint8_t* raw, size_t len, ShardFileData& out, bool verify_checksum = true);
Status read_shard_file(const std::wstring& path, ShardFileData& out, bool verify_checksum = true);
Status write_shard_file(const std::wstring& path, const ShardFileData& data);
Status read_shard_header_only(const std::wstring& path, ShardHeader& header_out, uint64_t& file_size_out);

// Build AAD bound to the archive metadata for AES-256-GCM
std::vector<uint8_t> build_archive_aad(const ShardHeader& hdr);

// ============================================================
// Key File (.ssskey) & Sharded Key (.ssskey.001 .. .ssskey.NNk)
// ============================================================

struct SingleKeyFile {
    Uuid128 key_set_id{};
    AesKey256 key{};
    std::string label_utf8;
};

struct KeyShardFile {
    uint8_t kk_threshold = 2;
    uint8_t nk_total = 3;
    uint8_t share_x = 1; // 1..Nk
    Uuid128 key_set_id{};
    AesKey256 y_share{};
    std::string label_utf8;
};

std::vector<uint8_t> serialize_single_key_file(const SingleKeyFile& kf);
Status parse_single_key_file(const uint8_t* raw, size_t len, SingleKeyFile& out);
Status read_single_key_file(const std::wstring& path, SingleKeyFile& out);
Status write_single_key_file(const std::wstring& path, const SingleKeyFile& kf);

std::vector<uint8_t> serialize_key_shard_file(const KeyShardFile& ks);
Status parse_key_shard_file(const uint8_t* raw, size_t len, KeyShardFile& out);
Status read_key_shard_file(const std::wstring& path, KeyShardFile& out);
Status write_key_shard_file(const std::wstring& path, const KeyShardFile& ks);

// ============================================================
// Directory Auto-Discovery & Multi-Drive Grouping
// ============================================================

struct DiscoveredShardEntry {
    std::wstring path;
    uint8_t shard_index = 0;
    uint64_t file_size = 0;
    bool valid_header = false;
    bool checksum_ok = false;
    std::string error;
};

struct DiscoveredArchiveGroup {
    Uuid128 archive_id{};
    Uuid128 key_set_id{};
    std::string archive_name_utf8;
    uint8_t k_threshold = 0;
    uint8_t n_total = 0;
    EncryptMode encrypt_mode = EncryptMode::None;
    CompressMode compress_mode = CompressMode::MszipStd;
    uint64_t compressed_size = 0;
    uint64_t aont_size = 0;
    std::vector<DiscoveredShardEntry> entries;
    std::vector<uint8_t> valid_indices;
    std::vector<uint8_t> missing_indices;
    std::vector<uint8_t> corrupted_indices;
    bool can_restore() const { return valid_indices.size() >= k_threshold && k_threshold >= kMinShards; }
};

struct DiscoveredKeyGroup {
    Uuid128 key_set_id{};
    std::string label_utf8;
    uint8_t kk_threshold = 0;
    uint8_t nk_total = 0;
    std::vector<std::wstring> valid_paths;
    std::vector<uint8_t> valid_xs;
    std::vector<uint8_t> missing_xs;
    bool can_restore() const { return valid_xs.size() >= kk_threshold && kk_threshold >= 1; }
};

// Auto-scan directory containing seed_path (a folder or .sss file) and group all sibling .sss shards by archive_id
Status discover_shards_in_path(const std::wstring& seed_path,
                               std::vector<DiscoveredArchiveGroup>& groups_out);

// Scan an explicit list of .sss paths (possibly from multiple USB drives/folders)
Status discover_shards_from_files(const std::vector<std::wstring>& file_paths,
                                  std::vector<DiscoveredArchiveGroup>& groups_out);

// Auto-scan directory containing seed_path for .ssskey.* shards
bool is_key_shard_filename(const std::wstring& filename);
Status discover_key_shards_in_path(const std::wstring& seed_path,
                                   std::vector<DiscoveredKeyGroup>& groups_out);

Status discover_key_shards_from_files(const std::vector<std::wstring>& file_paths,
                                      std::vector<DiscoveredKeyGroup>& groups_out);

// Formatting helpers
std::wstring make_shard_filename(const std::wstring& base, uint8_t index_zero_based);
std::wstring make_key_shard_filename(const std::wstring& base, uint8_t share_x_one_based);
std::wstring format_uuid_short(const Uuid128& id);
std::wstring encrypt_mode_label(EncryptMode m);
std::wstring compress_mode_label(CompressMode m);
std::wstring format_size_human(uint64_t bytes);

} // namespace sss
