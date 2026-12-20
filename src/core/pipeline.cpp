#include "pipeline.hpp"
#include "compress.hpp"
#include "shard.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>

namespace fs = std::filesystem;

namespace sss {

namespace {

constexpr uint8_t kInnerMagic[8] = {'S','S','S','I','N','N','R','1'};
constexpr size_t kInnerHeaderSize = 48; // magic[8] + tar_size[8] + tar_sha256[32]

inline void put_u64(uint8_t* p, uint64_t v) {
    for (int i = 0; i < 8; ++i) p[i] = static_cast<uint8_t>((v >> (i * 8)) & 0xFFu);
}
inline uint64_t get_u64(const uint8_t* p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v |= (uint64_t(p[i]) << (i * 8));
    return v;
}

struct ScopedKeyGuard {
    AesKey256 key{};
    ~ScopedKeyGuard() { secure_zero(key.data(), key.size()); }
};

struct ScopedVecGuard {
    std::vector<uint8_t> buf;
    ~ScopedVecGuard() { secure_zero(buf); }
};

std::wstring sanitize_base_name(const std::wstring& name) {
    std::wstring out = name;
    for (auto& ch : out) {
        if (ch == L'\\' || ch == L'/' || ch == L':' || ch == L'*' ||
            ch == L'?' || ch == L'"' || ch == L'<' || ch == L'>' || ch == L'|') {
            ch = L'_';
        }
    }
    while (!out.empty() && (out.back() == L' ' || out.back() == L'.')) {
        out.pop_back();
    }
    if (out.empty()) out = L"archive";
    return out;
}

} // namespace

Status generate_key_material(AesKey256& key_out, Uuid128& key_set_id_out) {
    random_bytes(key_out.data(), key_out.size());
    key_set_id_out = generate_uuid();
    return Status::OK();
}

// ============================================================
// Full Pipeline: Pack -> Compress -> Encrypt -> CSX-AONT -> RS
// ============================================================

Status split_archive(const SplitRequest& req, SplitResult& res, const ProgressCallback& progress) {
    res = SplitResult{};

    if (req.input_paths.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "At least one input file or folder is required");
    }
    if (req.k < kMinShards || req.n < req.k || req.n > kMaxShards) {
        return Status::Error(StatusCode::InvalidArgument, "Shard counts must satisfy 2 <= K <= N <= 255");
    }
    if (req.encrypt_mode == EncryptMode::Password && req.password_utf8.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "Password cannot be empty in password encryption mode");
    }
    if (req.encrypt_mode == EncryptMode::ShardedKeyFile) {
        if (req.key_kk < kMinShards || req.key_nk < req.key_kk || req.key_nk > kMaxShards) {
            return Status::Error(StatusCode::InvalidArgument, "Key shard counts must satisfy 2 <= Kk <= Nk <= 255");
        }
    }

    // 1. Pack input files/folders into TAR stream
    ScopedVecGuard tar_guard;
    Status st = pack_paths_to_tar(req.input_paths, tar_guard.buf, progress);
    if (!st) return st;
    res.orig_tar_size = tar_guard.buf.size();

    // 2. Wrap TAR in authenticated inner envelope
    ScopedVecGuard inner_guard;
    inner_guard.buf.assign(kInnerHeaderSize + tar_guard.buf.size(), 0);
    std::memcpy(inner_guard.buf.data(), kInnerMagic, 8);
    put_u64(inner_guard.buf.data() + 8, tar_guard.buf.size());
    Sha256Digest tar_digest = sha256(tar_guard.buf.data(), tar_guard.buf.size());
    std::memcpy(inner_guard.buf.data() + 16, tar_digest.data(), 32);
    if (!tar_guard.buf.empty()) {
        std::memcpy(inner_guard.buf.data() + kInnerHeaderSize, tar_guard.buf.data(), tar_guard.buf.size());
    }
    secure_zero(tar_guard.buf);
    std::vector<uint8_t>().swap(tar_guard.buf);

    // 3. Compress payload
    ScopedVecGuard comp_guard;
    st = compress_buffer(inner_guard.buf.data(), inner_guard.buf.size(), req.compress_mode, comp_guard.buf, progress);
    secure_zero(inner_guard.buf);
    if (!st) return st;
    res.compressed_size = comp_guard.buf.size();

    // 4. Prepare metadata & optional AES-256-GCM encryption
    const Uuid128 archive_id = generate_uuid();
    Uuid128 key_set_id{};
    AesNonce96 nonce{};
    std::array<uint8_t, 32> kdf_salt{};
    ScopedKeyGuard key_guard;

    const std::string base_utf8 = wide_to_utf8(req.archive_base_name);
    const uint8_t flags = static_cast<uint8_t>(
        (req.encrypt_mode != EncryptMode::None ? 1u : 0u) |
        (static_cast<uint8_t>(req.encrypt_mode) << 1) |
        (static_cast<uint8_t>(req.compress_mode) << 3));

    ScopedVecGuard body_guard;
    if (req.encrypt_mode != EncryptMode::None) {
        random_bytes(nonce.data(), nonce.size());

        if (req.encrypt_mode == EncryptMode::Password) {
            key_set_id = generate_uuid();
            random_bytes(kdf_salt.data(), kdf_salt.size());
            st = derive_key_argon2id(req.password_utf8, kdf_salt.data(), kdf_salt.size(),
                                     req.argon2, key_guard.key);
            if (!st) return st;
        } else {
            // SingleKeyFile or ShardedKeyFile
            generate_key_material(key_guard.key, key_set_id);
        }

        ShardHeader aad_hdr;
        aad_hdr.archive_id = archive_id;
        aad_hdr.flags = flags;
        aad_hdr.k_threshold = req.k;
        aad_hdr.n_total = req.n;
        aad_hdr.compressed_size = res.compressed_size;
        aad_hdr.key_set_id = key_set_id;
        aad_hdr.kdf_salt = kdf_salt;

        std::vector<uint8_t> aad = build_archive_aad(aad_hdr);
        AesTag128 tag{};
        st = aes256_gcm_encrypt(key_guard.key, nonce, aad.data(), aad.size(),
                                comp_guard.buf.data(), comp_guard.buf.size(),
                                body_guard.buf, tag);
        secure_zero(comp_guard.buf);
        if (!st) return st;

        // Prepend 16-byte GCM authentication tag to ciphertext
        body_guard.buf.insert(body_guard.buf.begin(), tag.begin(), tag.end());
    } else {
        body_guard.buf = std::move(comp_guard.buf);
    }

    res.archive_id = archive_id;
    res.key_set_id = key_set_id;

    // 5. CSX-AONT All-Or-Nothing Transform
    ScopedVecGuard aont_guard;
    st = aont_transform(body_guard.buf.data(), body_guard.buf.size(), aont_guard.buf, progress);
    secure_zero(body_guard.buf);
    if (!st) return st;

    // 6. Cauchy Reed-Solomon K-of-N Erasure Coding
    std::vector<std::vector<uint8_t>> rs_shards;
    st = rs_encode(aont_guard.buf.data(), aont_guard.buf.size(), req.k, req.n, rs_shards, progress);
    secure_zero(aont_guard.buf);
    if (!st) return st;

    // 7. Warn if single shard file exceeds 4 GB, letting user decide before writing to disk
    const uint64_t single_shard_file_bytes =
        static_cast<uint64_t>(kShardHeaderSizeFixed) + static_cast<uint64_t>(base_utf8.size()) +
        static_cast<uint64_t>(rs_shards.empty() ? 0 : rs_shards[0].size()) + static_cast<uint64_t>(kTrailerSize);
    if (exceeds_large_shard_limit(single_shard_file_bytes) && req.confirm_large_shards) {
        if (!req.confirm_large_shards(single_shard_file_bytes, req.k, req.n, req.output_dir)) {
            for (auto& s : rs_shards) secure_zero(s);
            return Status::Error(StatusCode::Cancelled,
                                 "Split cancelled: single shard size exceeds 4 GB (" +
                                 wide_to_utf8(format_size_human(single_shard_file_bytes)) + ")");
        }
    }

    // Write .sss.001 .. .sss.0NN files
    fs::path out_dir(req.output_dir);
    std::error_code ec;
    fs::create_directories(out_dir, ec);
    if (ec) {
        return Status::Error(StatusCode::IoError, "Failed to create output directory: " + ec.message());
    }

    std::wstring clean_base = sanitize_base_name(req.archive_base_name);
    for (uint8_t i = 0; i < req.n; ++i) {
        ShardFileData sfd;
        sfd.header.version = kFormatVersion;
        sfd.header.flags = flags;
        sfd.header.k_threshold = req.k;
        sfd.header.n_total = req.n;
        sfd.header.shard_index = i;
        sfd.header.shard_id_width = 3;
        sfd.header.archive_id = archive_id;
        sfd.header.nonce = nonce;
        sfd.header.compressed_size = res.compressed_size;
        sfd.header.aont_size = aont_guard.buf.size();
        sfd.header.kdf_m_cost = req.argon2.m_cost_kib;
        sfd.header.kdf_t_cost = req.argon2.t_cost;
        sfd.header.kdf_p_cost = static_cast<uint8_t>(std::min<uint32_t>(req.argon2.p_cost, 255));
        sfd.header.kdf_salt = kdf_salt;
        sfd.header.key_set_id = key_set_id;
        sfd.header.archive_name_utf8 = base_utf8;
        sfd.payload = std::move(rs_shards[i]);

        fs::path shard_path = out_dir / make_shard_filename(clean_base, i);
        st = write_shard_file(shard_path.wstring(), sfd);
        secure_zero(sfd.payload);
        if (!st) return st;

        if (i == 0) res.shard_size_each = fs::file_size(shard_path, ec);
        res.shard_files.push_back(shard_path.wstring());
    }

    // 8. Write key material (.ssskey or .ssskey.001 .. .ssskey.0NNk)
    if (req.encrypt_mode == EncryptMode::SingleKeyFile) {
        fs::path key_path = req.single_key_out_path.empty()
            ? (out_dir / (clean_base + L".ssskey"))
            : fs::path(req.single_key_out_path);

        SingleKeyFile kf;
        kf.key_set_id = key_set_id;
        kf.key = key_guard.key;
        kf.label_utf8 = base_utf8;

        st = write_single_key_file(key_path.wstring(), kf);
        secure_zero(kf.key.data(), kf.key.size());
        if (!st) return st;
        res.single_key_file = key_path.wstring();
    } else if (req.encrypt_mode == EncryptMode::ShardedKeyFile) {
        fs::path kdir = req.key_shards_dir.empty() ? out_dir : fs::path(req.key_shards_dir);
        fs::create_directories(kdir, ec);
        if (ec) {
            return Status::Error(StatusCode::IoError, "Failed to create key shards directory");
        }

        std::vector<ShamirKeyShare> shares;
        st = shamir_split_key(key_guard.key, req.key_kk, req.key_nk, shares);
        if (!st) return st;

        for (const auto& sh : shares) {
            KeyShardFile ksf;
            ksf.kk_threshold = req.key_kk;
            ksf.nk_total = req.key_nk;
            ksf.share_x = sh.x;
            ksf.key_set_id = key_set_id;
            ksf.y_share = sh.y;
            ksf.label_utf8 = base_utf8;

            fs::path ks_path = kdir / make_key_shard_filename(clean_base, sh.x);
            st = write_key_shard_file(ks_path.wstring(), ksf);
            secure_zero(ksf.y_share.data(), ksf.y_share.size());
            if (!st) return st;
            res.key_shard_files.push_back(ks_path.wstring());
        }

        if (req.also_save_single_keyfile) {
            fs::path single_path = req.optional_single_key_path.empty()
                ? (out_dir / (clean_base + L".ssskey"))
                : fs::path(req.optional_single_key_path);
            SingleKeyFile kf;
            kf.key_set_id = key_set_id;
            kf.key = key_guard.key;
            kf.label_utf8 = base_utf8;
            st = write_single_key_file(single_path.wstring(), kf);
            secure_zero(kf.key.data(), kf.key.size());
            if (!st) return st;
            res.single_key_file = single_path.wstring();
        }
    }

    return Status::OK();
}

// ============================================================
// Full Reverse Pipeline: RS Decode -> AONT -> Decrypt -> Decompress -> TAR
// ============================================================

Status restore_archive(const RestoreRequest& req, RestoreResult& res, const ProgressCallback& progress) {
    res = RestoreResult{};

    if (req.shard_paths.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "No shard files provided");
    }
    if (req.output_dir.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "Output directory is required");
    }
    {
        std::error_code ec;
        fs::path out_dir(req.output_dir);
        if (!fs::exists(out_dir, ec) || !fs::is_directory(out_dir, ec)) {
            return Status::Error(StatusCode::FileNotFound, "Output directory does not exist");
        }
    }

    // Expand any single-file path (e.g. from right-click) to also include sibling .sss files in its directory
    std::vector<std::wstring> expanded_paths;
    std::vector<Uuid128> seed_archive_ids;
    std::error_code ec;
    for (const auto& sp : req.shard_paths) {
        fs::path p(sp);
        if (!fs::exists(p, ec)) continue;
        if (fs::is_directory(p, ec)) {
            for (const auto& e : fs::directory_iterator(p, ec)) {
                if (e.is_regular_file(ec)) {
                    ShardHeader h;
                    uint64_t sz = 0;
                    if (read_shard_header_only(e.path().wstring(), h, sz).ok()) {
                        seed_archive_ids.push_back(h.archive_id);
                        expanded_paths.push_back(e.path().wstring());
                    }
                }
            }
        } else {
            ShardHeader h;
            uint64_t sz = 0;
            if (read_shard_header_only(p.wstring(), h, sz).ok()) {
                seed_archive_ids.push_back(h.archive_id);
                expanded_paths.push_back(p.wstring());
            }
        }
    }

    // Also scan sibling directories for any additional shards belonging to the discovered archive_id(s)
    for (const auto& sp : req.shard_paths) {
        fs::path p(sp);
        fs::path dir = fs::is_directory(p, ec) ? p : p.parent_path();
        if (dir.empty() || !fs::exists(dir, ec)) continue;
        for (const auto& e : fs::directory_iterator(dir, ec)) {
            if (!e.is_regular_file(ec)) continue;
            ShardHeader h;
            uint64_t sz = 0;
            if (!read_shard_header_only(e.path().wstring(), h, sz).ok()) continue;
            bool matches_seed = std::find(seed_archive_ids.begin(), seed_archive_ids.end(), h.archive_id) != seed_archive_ids.end();
            if (matches_seed) {
                std::wstring full = e.path().wstring();
                if (std::find(expanded_paths.begin(), expanded_paths.end(), full) == expanded_paths.end()) {
                    expanded_paths.push_back(std::move(full));
                }
            }
        }
    }

    std::vector<DiscoveredArchiveGroup> groups;
    Status st = discover_shards_from_files(expanded_paths, groups);
    if (!st) return st;

    const auto& grp = groups[0];
    if (!grp.can_restore()) {
        return Status::Error(StatusCode::InsufficientShards,
                             "Insufficient valid shards: found " + std::to_string(grp.valid_indices.size()) +
                             " valid out of " + std::to_string(grp.n_total) +
                             " (need at least " + std::to_string(grp.k_threshold) + ")");
    }

    // Read K valid shards (extra valid shards beyond K can tolerate late read errors!)
    std::vector<RsShard> rs_shards;
    rs_shards.reserve(grp.k_threshold);
    ShardHeader hdr{};
    bool have_hdr = false;

    for (const auto& entry : grp.entries) {
        if (!entry.checksum_ok) {
            res.skipped_corrupted_indices.push_back(entry.shard_index);
            continue;
        }
        if (rs_shards.size() >= grp.k_threshold) break;

        ShardFileData sfd;
        st = read_shard_file(entry.path, sfd, true);
        if (!st) {
            res.skipped_corrupted_indices.push_back(entry.shard_index);
            continue;
        }
        if (!have_hdr) {
            hdr = sfd.header;
            have_hdr = true;
        }
        res.used_shard_indices.push_back(sfd.header.shard_index);
        rs_shards.push_back({sfd.header.shard_index, std::move(sfd.payload)});
    }

    if (rs_shards.size() < grp.k_threshold || !have_hdr) {
        return Status::Error(StatusCode::InsufficientShards, "Failed to load K valid shards for reconstruction");
    }

    res.restored_name = utf8_to_wide(hdr.archive_name_utf8);
    res.k_used = hdr.k_threshold;
    res.n_total = hdr.n_total;
    res.output_dir = req.output_dir;

    // 1. Reed-Solomon decode
    ScopedVecGuard aont_guard;
    st = rs_decode(rs_shards, hdr.k_threshold, hdr.n_total, static_cast<size_t>(hdr.aont_size),
                   aont_guard.buf, progress);
    for (auto& s : rs_shards) secure_zero(s.data);
    if (!st) return st;

    // 2. CSX-AONT invert
    ScopedVecGuard body_guard;
    const size_t padded_body_len = (static_cast<size_t>(hdr.aont_size) >= 32)
                                       ? static_cast<size_t>(hdr.aont_size) - 32
                                       : 0;
    st = aont_invert(aont_guard.buf.data(), aont_guard.buf.size(), padded_body_len,
                     body_guard.buf, progress);
    secure_zero(aont_guard.buf);
    if (!st) return st;

    // 3. Optional decryption
    ScopedVecGuard comp_guard;
    ScopedKeyGuard auto_key_guard;
    bool has_auto_key = false;
    if (hdr.is_encrypted()) {
        if (body_guard.buf.size() < kAesTagSize + hdr.compressed_size) {
            return Status::Error(StatusCode::FormatError, "Encrypted payload is truncated");
        }

        ScopedKeyGuard key_guard;
        if (hdr.encrypt_mode() == EncryptMode::Password) {
            if (req.password_utf8.empty()) {
                return Status::Error(StatusCode::WrongPasswordOrKey, "Password is required to restore this archive");
            }
            Argon2Params ap;
            ap.m_cost_kib = hdr.kdf_m_cost;
            ap.t_cost = hdr.kdf_t_cost;
            ap.p_cost = hdr.kdf_p_cost;
            st = derive_key_argon2id(req.password_utf8, hdr.kdf_salt.data(), hdr.kdf_salt.size(), ap, key_guard.key);
            if (!st) return st;
        } else if (hdr.encrypt_mode() == EncryptMode::SingleKeyFile) {
            if (req.key_file_path.empty()) {
                return Status::Error(StatusCode::WrongPasswordOrKey, "Key file (.ssskey) is required to restore this archive");
            }
            SingleKeyFile kf;
            st = read_single_key_file(req.key_file_path, kf);
            if (!st) return st;
            if (kf.key_set_id != hdr.key_set_id) {
                secure_zero(kf.key.data(), kf.key.size());
                return Status::Error(StatusCode::WrongPasswordOrKey, "Key file (.ssskey) does not match this archive");
            }
            key_guard.key = kf.key;
            secure_zero(kf.key.data(), kf.key.size());
        } else if (hdr.encrypt_mode() == EncryptMode::ShardedKeyFile) {
            if (!req.key_file_path.empty()) {
                SingleKeyFile kf;
                st = read_single_key_file(req.key_file_path, kf);
                if (!st) return st;
                if (kf.key_set_id != hdr.key_set_id) {
                    secure_zero(kf.key.data(), kf.key.size());
                    return Status::Error(StatusCode::WrongPasswordOrKey, "Key file (.ssskey) does not match this archive");
                }
                key_guard.key = kf.key;
                secure_zero(kf.key.data(), kf.key.size());
            } else if (!req.key_shard_paths.empty()) {
                std::vector<ShamirKeyShare> shares;
                uint8_t kk = 0;
                for (const auto& kp : req.key_shard_paths) {
                    KeyShardFile ksf;
                    if (!read_key_shard_file(kp, ksf).ok()) continue;
                    if (ksf.key_set_id != hdr.key_set_id) continue;
                    kk = ksf.kk_threshold;
                    shares.push_back({ksf.share_x, ksf.y_share});
                }
                if (kk == 0 || shares.size() < kk) {
                    return Status::Error(StatusCode::InsufficientShards, "Insufficient valid key shards (.ssskey.*)");
                }
                st = shamir_restore_key(shares, kk, key_guard.key);
                for (auto& sh : shares) secure_zero(sh.y.data(), sh.y.size());
                if (!st) return st;
                if (req.also_restore_key) {
                    auto_key_guard.key = key_guard.key;
                    has_auto_key = true;
                }
            } else {
                return Status::Error(StatusCode::WrongPasswordOrKey, "Key shards (.ssskey.*) or reconstructed .ssskey file required");
            }
        }

        AesTag128 tag{};
        std::memcpy(tag.data(), body_guard.buf.data(), kAesTagSize);
        const uint8_t* ct_ptr = body_guard.buf.data() + kAesTagSize;
        const size_t ct_len = static_cast<size_t>(hdr.compressed_size);

        std::vector<uint8_t> aad = build_archive_aad(hdr);
        st = aes256_gcm_decrypt(key_guard.key, hdr.nonce, aad.data(), aad.size(),
                                ct_ptr, ct_len, tag, comp_guard.buf);
        secure_zero(body_guard.buf);
        if (!st) return st;
    } else {
        comp_guard.buf = std::move(body_guard.buf);
    }

    // 4. Decompress
    ScopedVecGuard inner_guard;
    st = decompress_buffer(comp_guard.buf.data(), comp_guard.buf.size(), hdr.compress_mode(),
                           inner_guard.buf, progress);
    secure_zero(comp_guard.buf);
    if (!st) return st;

    // 5. Verify inner authenticated envelope
    if (inner_guard.buf.size() < kInnerHeaderSize ||
        std::memcmp(inner_guard.buf.data(), kInnerMagic, 8) != 0) {
        return Status::Error(StatusCode::FormatError, "Invalid inner envelope after decompression");
    }
    const uint64_t expected_tar_size = get_u64(inner_guard.buf.data() + 8);
    if (inner_guard.buf.size() != kInnerHeaderSize + expected_tar_size) {
        return Status::Error(StatusCode::CorruptedShard, "Inner payload length mismatch");
    }
    Sha256Digest expected_tar_sha{};
    std::memcpy(expected_tar_sha.data(), inner_guard.buf.data() + 16, 32);
    Sha256Digest actual_tar_sha = sha256(inner_guard.buf.data() + kInnerHeaderSize, static_cast<size_t>(expected_tar_size));
    if (actual_tar_sha != expected_tar_sha) {
        return Status::Error(StatusCode::CorruptedShard, "Inner payload SHA-256 integrity verification failed");
    }

    // 6. Safe TAR extraction into output_dir
    st = unpack_tar_to_dir(inner_guard.buf.data() + kInnerHeaderSize, static_cast<size_t>(expected_tar_size),
                           req.output_dir, progress);
    if (!st) {
        secure_zero(inner_guard.buf);
        return st;
    }

    // 7. Optionally persist reconstructed .ssskey alongside restored archive when using raw key shards
    if (req.also_restore_key && has_auto_key &&
        hdr.encrypt_mode() == EncryptMode::ShardedKeyFile &&
        req.key_file_path.empty() && !req.key_shard_paths.empty()) {
        std::wstring clean_base = res.restored_name;
        for (auto& ch : clean_base) {
            if (ch == L'/' || ch == L'\\' || ch == L':' || ch == L'*' ||
                ch == L'?' || ch == L'"' || ch == L'<' || ch == L'>' || ch == L'|') {
                ch = L'_';
            }
        }
        if (clean_base.empty()) clean_base = L"restored_key";
        fs::path key_out = fs::path(req.output_dir) / (clean_base + L".ssskey");

        SingleKeyFile restored_kf;
        restored_kf.key_set_id = hdr.key_set_id;
        restored_kf.key = auto_key_guard.key;
        restored_kf.label_utf8 = hdr.archive_name_utf8;
        st = write_single_key_file(key_out.wstring(), restored_kf);
        secure_zero(restored_kf.key.data(), restored_kf.key.size());
        if (!st) {
            secure_zero(inner_guard.buf);
            return st;
        }
        res.auto_restored_key_path = key_out.wstring();
    }

    secure_zero(inner_guard.buf);
    return Status::OK();
}

// ============================================================
// Standalone Key Reconstruction (.ssskey.001... -> .ssskey)
// ============================================================

Status restore_key_shards(const KeyRestoreRequest& req, KeyRestoreResult& res, const ProgressCallback& progress) {
    res = KeyRestoreResult{};

    if (req.key_shard_paths.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "No key shard files provided");
    }
    if (req.output_key_path.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "Output .ssskey path is required");
    }
    {
        std::error_code ec;
        fs::path out_p(req.output_key_path);
        if (fs::is_directory(out_p, ec)) {
            return Status::Error(StatusCode::InvalidArgument, "Output path points to a directory");
        }
        fs::path parent = out_p.parent_path();
        if (!parent.empty() && (!fs::exists(parent, ec) || !fs::is_directory(parent, ec))) {
            return Status::Error(StatusCode::FileNotFound, "Output directory does not exist");
        }
    }

    std::vector<ShamirKeyShare> shares;
    std::vector<bool> seen_x(256, false);
    uint8_t kk = 0;
    uint8_t nk = 0;
    Uuid128 key_set_id{};
    std::string label;
    bool have_first = false;

    for (const auto& kp : req.key_shard_paths) {
        KeyShardFile ksf;
        Status st = read_key_shard_file(kp, ksf);
        if (!st) continue;
        if (seen_x[ksf.share_x]) continue;

        if (!have_first) {
            kk = ksf.kk_threshold;
            nk = ksf.nk_total;
            key_set_id = ksf.key_set_id;
            label = ksf.label_utf8;
            have_first = true;
        } else {
            if (ksf.key_set_id != key_set_id || ksf.kk_threshold != kk || ksf.nk_total != nk) {
                continue;
            }
        }

        seen_x[ksf.share_x] = true;
        res.used_share_xs.push_back(ksf.share_x);
        shares.push_back({ksf.share_x, ksf.y_share});
    }

    if (!have_first || shares.size() < kk) {
        for (auto& sh : shares) secure_zero(sh.y.data(), sh.y.size());
        return Status::Error(StatusCode::InsufficientShards,
                             "Need at least " + std::to_string(kk) + " valid key shards (found " +
                             std::to_string(shares.size()) + ")");
    }

    if (req.check_expected_key_set_id && key_set_id != req.expected_key_set_id) {
        for (auto& sh : shares) secure_zero(sh.y.data(), sh.y.size());
        return Status::Error(StatusCode::MismatchedShards, "Key shards do not match target archive key_set_id");
    }

    if (progress && !progress({L"Restoring Key", 0, 1, 0})) {
        for (auto& sh : shares) secure_zero(sh.y.data(), sh.y.size());
        return Status::Error(StatusCode::Cancelled, "Operation cancelled");
    }

    ScopedKeyGuard restored_key;
    Status st = shamir_restore_key(shares, kk, restored_key.key);
    for (auto& sh : shares) secure_zero(sh.y.data(), sh.y.size());
    if (!st) return st;

    SingleKeyFile kf;
    kf.key_set_id = key_set_id;
    kf.key = restored_key.key;
    kf.label_utf8 = label;

    st = write_single_key_file(req.output_key_path, kf);
    secure_zero(kf.key.data(), kf.key.size());
    if (!st) return st;

    res.output_key_path = req.output_key_path;
    res.key_set_id = key_set_id;
    res.label_utf8 = label;
    res.kk_used = kk;
    res.nk_total = nk;

    if (progress) progress({L"Restoring Key", 1, 1, 100});
    return Status::OK();
}

} // namespace sss
