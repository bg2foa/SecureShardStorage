#pragma once

#include "crypto.hpp"
#include "format.hpp"
#include "types.hpp"

#include <string>
#include <vector>

namespace sss {

// ============================================================
// Inner Envelope Magic (stored inside compressed/encrypted body)
// ============================================================

struct SplitRequest {
    std::vector<std::wstring> input_paths;
    std::wstring output_dir;
    std::wstring archive_base_name; // e.g. "report.pdf" or "MyFolder"

    uint8_t k = 3;
    uint8_t n = 5;
    CompressMode compress_mode = CompressMode::MszipStd;

    EncryptMode encrypt_mode = EncryptMode::None;
    std::string password_utf8;
    Argon2Params argon2;

    // For SingleKeyFile mode: exact output path of .ssskey (if empty -> output_dir / <base>.ssskey)
    std::wstring single_key_out_path;

    // For ShardedKeyFile mode: independent Kk / Nk + output directory
    uint8_t key_kk = 3;
    uint8_t key_nk = 5;
    std::wstring key_shards_dir;          // If empty -> output_dir
    bool also_save_single_keyfile = false; // Optionally also write <base>.ssskey
    std::wstring optional_single_key_path; // Used if also_save_single_keyfile is true

    // Optional confirmation hook invoked before writing shards if a single shard file exceeds 4 GB.
    // Return true to proceed, false to cancel without writing shard files.
    std::function<bool(uint64_t single_shard_bytes, uint8_t k, uint8_t n, const std::wstring& output_dir)> confirm_large_shards = nullptr;
};

struct SplitResult {
    Uuid128 archive_id{};
    Uuid128 key_set_id{};
    uint64_t orig_tar_size = 0;
    uint64_t compressed_size = 0;
    uint64_t shard_size_each = 0;
    std::vector<std::wstring> shard_files;
    std::wstring single_key_file;
    std::vector<std::wstring> key_shard_files;
};

struct RestoreRequest {
    std::vector<std::wstring> shard_paths;
    std::wstring output_dir;

    // Authentication credentials (depending on archive EncryptMode):
    std::string password_utf8;
    std::wstring key_file_path;                  // Single .ssskey file
    std::vector<std::wstring> key_shard_paths;   // Direct .ssskey.* shards for one-step restore!
    bool also_restore_key = false;               // When restoring via key_shard_paths, also write reconstructed .ssskey into output_dir
};

struct RestoreResult {
    std::wstring restored_name;
    uint8_t k_used = 0;
    uint8_t n_total = 0;
    std::vector<uint8_t> used_shard_indices;
    std::vector<uint8_t> skipped_corrupted_indices;
    std::wstring output_dir;
    std::wstring auto_restored_key_path;
};

struct KeyRestoreRequest {
    std::vector<std::wstring> key_shard_paths;
    std::wstring output_key_path;
    Uuid128 expected_key_set_id{};
    bool check_expected_key_set_id = false;
};

struct KeyRestoreResult {
    std::wstring output_key_path;
    Uuid128 key_set_id{};
    std::string label_utf8;
    uint8_t kk_used = 0;
    uint8_t nk_total = 0;
    std::vector<uint8_t> used_share_xs;
};

// Execute full pipeline: Pack(TAR) -> Compress -> Optional Encrypt -> CSX-AONT -> Reed-Solomon K-of-N
Status split_archive(const SplitRequest& req, SplitResult& res, const ProgressCallback& progress = nullptr);

// Execute full reverse pipeline: RS Decode -> CSX-AONT Invert -> Optional Decrypt -> Decompress -> Safe TAR Extract
Status restore_archive(const RestoreRequest& req, RestoreResult& res, const ProgressCallback& progress = nullptr);

// Standalone key shard reconstruction: Shamir GF(2^8) Lagrange restore -> write .ssskey
Status restore_key_shards(const KeyRestoreRequest& req, KeyRestoreResult& res, const ProgressCallback& progress = nullptr);

// Standalone key generation helper (for CLI `keygen`)
Status generate_key_material(AesKey256& key_out, Uuid128& key_set_id_out);

} // namespace sss
