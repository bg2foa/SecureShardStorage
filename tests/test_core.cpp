#include "core/compress.hpp"
#include "core/crypto.hpp"
#include "core/format.hpp"
#include "core/gf256.hpp"
#include "core/pipeline.hpp"
#include "core/shard.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace sss;

static int g_failures = 0;

#define CHECK(cond, msg) do { \
    if (!(cond)) { \
        std::cerr << "[FAIL] " << __FILE__ << ":" << __LINE__ << " - " << (msg) << "\n"; \
        ++g_failures; \
    } \
} while (0)

static void test_sha256() {
    auto d = sha256("abc", 3);
    std::string hex = bytes_to_hex(d.data(), d.size());
    CHECK(hex == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "SHA-256('abc') mismatch: " + hex);
}

static void test_argon2id_rfc9106() {
    std::vector<uint8_t> pwd(32, 0x01);
    std::vector<uint8_t> salt(16, 0x02);
    std::vector<uint8_t> secret(8, 0x03);
    std::vector<uint8_t> ad(12, 0x04);
    uint8_t tag[32]{};

    Status st = argon2id_raw(
        pwd.data(), pwd.size(),
        salt.data(), salt.size(),
        secret.data(), secret.size(),
        ad.data(), ad.size(),
        3, 32, 4,
        tag, sizeof(tag));

    CHECK(st.ok(), "Argon2id failed: " + st.message);
    std::string hex = bytes_to_hex(tag, sizeof(tag));
    const std::string expected =
        "0d640df58d78766c08c037a34a8b53c9d01ef0452d75b65eb52520e96b01e659";
    CHECK(hex == expected, "RFC 9106 Argon2id mismatch!\n  got: " + hex + "\n  exp: " + expected);
}

static void test_aes256_gcm() {
    AesKey256 key{};
    AesNonce96 nonce{};
    random_bytes(key.data(), key.size());
    random_bytes(nonce.data(), nonce.size());

    const std::string aad = "SSStorage-AAD-Test";
    const std::string msg = "Hello SecureShardStorage! 0123456789 敏感数据加密测试";
    std::vector<uint8_t> ct, pt;
    AesTag128 tag{};

    Status st = aes256_gcm_encrypt(
        key, nonce,
        aad.data(), aad.size(),
        reinterpret_cast<const uint8_t*>(msg.data()), msg.size(),
        ct, tag);
    CHECK(st.ok(), "AES-GCM encrypt failed");

    st = aes256_gcm_decrypt(
        key, nonce,
        aad.data(), aad.size(),
        ct.data(), ct.size(),
        tag, pt);
    CHECK(st.ok(), "AES-GCM decrypt failed: " + st.message);
    CHECK(std::string(pt.begin(), pt.end()) == msg, "AES-GCM plaintext mismatch");

    ct[0] ^= 0x01;
    st = aes256_gcm_decrypt(key, nonce, aad.data(), aad.size(), ct.data(), ct.size(), tag, pt);
    CHECK(!st.ok() && st.code == StatusCode::AuthTagMismatch, "AES-GCM must reject tampered ciphertext");
}

static void test_aont() {
    for (size_t sz : {size_t(0), size_t(1), size_t(15), size_t(16), size_t(17), size_t(1023), size_t(100000)}) {
        std::vector<uint8_t> orig(sz);
        for (size_t i = 0; i < sz; ++i) orig[i] = static_cast<uint8_t>((i * 31 + 7) & 0xFF);

        std::vector<uint8_t> enc, dec;
        Status st = aont_transform(orig.data(), orig.size(), enc);
        CHECK(st.ok(), "AONT transform failed");
        st = aont_invert(enc.data(), enc.size(), ((sz + 15) / 16) * 16, dec);
        CHECK(st.ok(), "AONT invert failed");
        if (sz > 0) {
            CHECK(std::memcmp(orig.data(), dec.data(), sz) == 0,
                  "AONT roundtrip mismatch for size " + std::to_string(sz));
        }
    }

    std::vector<uint8_t> orig(4096, 0x42);
    std::vector<uint8_t> enc, dec;
    CHECK(aont_transform(orig.data(), orig.size(), enc).ok(), "AONT transform failed");
    enc[123] ^= 0x01;
    CHECK(aont_invert(enc.data(), enc.size(), 4096, dec).ok(), "AONT invert after bitflip");
    size_t diff_bytes = 0;
    for (size_t i = 0; i < orig.size(); ++i) {
        if (orig[i] != dec[i]) ++diff_bytes;
    }
    CHECK(diff_bytes > 4000, "AONT bit flip did not avalanche!");
}

static void test_gf256() {
    for (int a = 1; a < 256; ++a) {
        CHECK(Gf256Rs::mul(static_cast<uint8_t>(a), Gf256Rs::inv(static_cast<uint8_t>(a))) == 1,
              "GF(2^8) RS inverse failed");
        CHECK(Gf256Shamir::mul(static_cast<uint8_t>(a), Gf256Shamir::inv(static_cast<uint8_t>(a))) == 1,
              "GF(2^8) Shamir inverse failed");
    }
}

static void test_rs_and_shamir() {
    struct Case { uint8_t k; uint8_t n; size_t len; };
    std::vector<Case> cases = {
        {2, 2, 0}, {2, 2, 1}, {2, 3, 13}, {2, 5, 1024},
        {3, 5, 65536 + 7}, {5, 9, 200000}, {16, 32, 10000},
        {100, 255, 4096}, {200, 255, 8192},
    };

    for (const auto& tc : cases) {
        std::vector<uint8_t> data(tc.len);
        for (size_t i = 0; i < tc.len; ++i) data[i] = static_cast<uint8_t>((i * 73 + tc.k) & 0xFF);

        std::vector<std::vector<uint8_t>> shards;
        Status st = rs_encode(data.data(), data.size(), tc.k, tc.n, shards);
        CHECK(st.ok(), "rs_encode failed");

        std::mt19937 rng(42 + tc.k * 1000 + tc.n);
        std::vector<uint8_t> idx(tc.n);
        for (uint8_t i = 0; i < tc.n; ++i) idx[i] = i;
        std::shuffle(idx.begin(), idx.end(), rng);

        std::vector<RsShard> subset;
        for (size_t i = 0; i < tc.k; ++i) subset.push_back({idx[i], shards[idx[i]]});

        std::vector<uint8_t> restored;
        st = rs_decode(subset, tc.k, tc.n, tc.len, restored);
        CHECK(st.ok(), "rs_decode failed for " + std::to_string(tc.k) + "/" + std::to_string(tc.n));
        CHECK(restored == data, "rs_decode mismatch");
    }

    for (auto [kk, nk] : std::vector<std::pair<uint8_t, uint8_t>>{{1, 1}, {2, 3}, {3, 5}, {5, 9}, {100, 255}}) {
        AesKey256 key{};
        random_bytes(key.data(), key.size());
        std::vector<ShamirKeyShare> shares;
        CHECK(shamir_split_key(key, kk, nk, shares).ok(), "shamir_split_key failed");

        std::vector<ShamirKeyShare> subset(shares.end() - kk, shares.end());
        AesKey256 restored{};
        CHECK(shamir_restore_key(subset, kk, restored).ok(), "shamir_restore_key failed");
        CHECK(restored == key, "shamir_restore_key mismatch");

        if (kk >= 2) {
            std::vector<ShamirKeyShare> fewer(shares.begin(), shares.begin() + (kk - 1));
            AesKey256 bad_key{};
            Status st = shamir_restore_key(fewer, kk, bad_key);
            CHECK(!st.ok() && st.code == StatusCode::InsufficientShards, "shamir must reject < Kk shares");
        }
    }
}

static void test_compress_and_tar() {
    std::vector<uint8_t> payload;
    const std::string phrase = "SecureShardStorage flat minimal black and white test line! 0123456789\n";
    while (payload.size() < 100000) {
        payload.insert(payload.end(), phrase.begin(), phrase.end());
    }

    for (CompressMode mode : {CompressMode::Store, CompressMode::XpressFast, CompressMode::MszipStd, CompressMode::LzmsMax}) {
        std::vector<uint8_t> comp, decomp;
        Status st = compress_buffer(payload.data(), payload.size(), mode, comp);
        CHECK(st.ok(), "compress_buffer failed for mode " + std::to_string(int(mode)) + ": " + st.message);
        if (!st.ok()) continue;

        st = decompress_buffer(comp.data(), comp.size(), mode, decomp);
        CHECK(st.ok(), "decompress_buffer failed for mode " + std::to_string(int(mode)) + ": " + st.message);
        CHECK(decomp == payload, "decompress mismatch for mode " + std::to_string(int(mode)));
    }

    fs::path tmp_in = fs::temp_directory_path() / "sss_test_tar_in";
    fs::path tmp_out = fs::temp_directory_path() / "sss_test_tar_out";
    fs::remove_all(tmp_in);
    fs::remove_all(tmp_out);
    fs::create_directories(tmp_in / utf8_to_wide("子目录"));
    {
        std::ofstream f1(tmp_in / L"hello.txt", std::ios::binary);
        f1 << "Hello SSStorage!";
        std::ofstream f2(tmp_in / utf8_to_wide("子目录") / utf8_to_wide("数据.bin"), std::ios::binary);
        std::vector<uint8_t> bin(5000);
        for (size_t i = 0; i < bin.size(); ++i) bin[i] = static_cast<uint8_t>(i & 0xFF);
        f2.write(reinterpret_cast<const char*>(bin.data()), bin.size());
    }

    std::vector<uint8_t> tar_buf;
    CHECK(pack_paths_to_tar({tmp_in.wstring()}, tar_buf).ok(), "pack_paths_to_tar failed");
    CHECK(unpack_tar_to_dir(tar_buf.data(), tar_buf.size(), tmp_out.wstring()).ok(), "unpack_tar_to_dir failed");
    CHECK(fs::exists(tmp_out / L"sss_test_tar_in" / L"hello.txt"), "Extracted hello.txt missing");
    CHECK(fs::exists(tmp_out / L"sss_test_tar_in" / utf8_to_wide("子目录") / utf8_to_wide("数据.bin")), "Extracted unicode file missing");
    CHECK(fs::file_size(tmp_out / L"sss_test_tar_in" / utf8_to_wide("子目录") / utf8_to_wide("数据.bin")) == 5000, "Extracted file size mismatch");

    // Zip-Slip path traversal protection check
    std::vector<uint8_t> evil_tar(2048, 0);
    std::memcpy(evil_tar.data(), "../../evil.txt", 14);
    {
        std::memset(evil_tar.data() + 100, '0', 8);
        std::memset(evil_tar.data() + 124, '0', 11);
        evil_tar[135] = '\0';
        std::memset(evil_tar.data() + 136, '0', 11);
        evil_tar[147] = '\0';
        std::memset(evil_tar.data() + 148, ' ', 8);
        evil_tar[156] = '0';
        std::memcpy(evil_tar.data() + 257, "ustar", 5);
        evil_tar[262] = '\0';
        evil_tar[263] = '0';
        evil_tar[264] = '0';
        uint32_t sum = 0;
        for (int i = 0; i < 512; ++i) sum += evil_tar[i];
        char chk[8]{};
        std::snprintf(chk, sizeof(chk), "%06o ", sum);
        std::memcpy(evil_tar.data() + 148, chk, 7);
    }
    Status st = unpack_tar_to_dir(evil_tar.data(), evil_tar.size(), tmp_out.wstring());
    CHECK(!st.ok() && st.code == StatusCode::SecurityViolation, "Zip-Slip was NOT blocked!");

    fs::remove_all(tmp_in);
    fs::remove_all(tmp_out);
}

static bool read_file_eq(const fs::path& a, const fs::path& b) {
    std::ifstream fa(a, std::ios::binary), fb(b, std::ios::binary);
    if (!fa || !fb) return false;
    std::string sa((std::istreambuf_iterator<char>(fa)), {});
    std::string sb((std::istreambuf_iterator<char>(fb)), {});
    return sa == sb;
}

static void test_full_pipeline() {
    std::cout << "Running End-to-End Pipeline Tests...\n";
    fs::path root = fs::temp_directory_path() / "sss_e2e_suite";
    fs::remove_all(root);
    fs::create_directories(root / "src_dir" / "nested");
    fs::create_directories(root / "src_dir" / "empty_sub");

    // Create test files including Unicode + binary
    {
        std::ofstream f(root / "src_dir" / "readme.txt", std::ios::binary);
        f << "SSStorage End-to-End Test Content!\n中文文件名与内容测试。\n";
        std::ofstream f2(root / "src_dir" / "nested" / "blob.bin", std::ios::binary);
        std::mt19937 rng(12345);
        std::vector<uint8_t> blob(150000);
        for (auto& b : blob) b = static_cast<uint8_t>(rng() & 0xFF);
        f2.write(reinterpret_cast<const char*>(blob.data()), blob.size());
    }

    // --- Case 1: Unencrypted 3-of-5, delete 2 shards, rename 1 shard, auto-discover & restore ---
    {
        fs::path shards_dir = root / "case1_shards";
        fs::path out_dir = root / "case1_out";
        SplitRequest sreq;
        sreq.input_paths = {(root / "src_dir").wstring()};
        sreq.output_dir = shards_dir.wstring();
        sreq.archive_base_name = L"MyBackup";
        sreq.k = 3;
        sreq.n = 5;
        sreq.compress_mode = CompressMode::MszipStd;
        sreq.encrypt_mode = EncryptMode::None;

        SplitResult sres;
        Status st = split_archive(sreq, sres);
        CHECK(st.ok(), "Case1 split failed: " + st.message);
        CHECK(sres.shard_files.size() == 5, "Case1 expected 5 shard files");

        // Delete shard 0 and 1, rename shard 3 -> renamed_usb.sss.004
        fs::remove(sres.shard_files[0]);
        fs::remove(sres.shard_files[1]);
        fs::path renamed = shards_dir / "renamed_usb.sss.004";
        fs::rename(sres.shard_files[3], renamed);

        // Auto-discover from remaining shard 2
        std::vector<DiscoveredArchiveGroup> groups;
        st = discover_shards_in_path(sres.shard_files[2], groups);
        CHECK(st.ok() && groups.size() == 1, "Case1 auto-discover failed");
        CHECK(groups[0].valid_indices.size() == 3 && groups[0].can_restore(), "Case1 should have 3 valid shards");

        // Non-existent output dir must be rejected without creating it
        fs::path missing_out = root / "case1_missing_out";
        RestoreRequest miss_req;
        miss_req.shard_paths = {sres.shard_files[2]};
        miss_req.output_dir = missing_out.wstring();
        RestoreResult miss_res;
        st = restore_archive(miss_req, miss_res);
        CHECK(!st.ok() && st.code == StatusCode::FileNotFound && !fs::exists(missing_out), "Case1 missing output dir should be rejected");

        fs::create_directories(out_dir);
        RestoreRequest rreq;
        rreq.shard_paths = {sres.shard_files[2]}; // Only pass 1 file -> pipeline must find siblings!
        rreq.output_dir = out_dir.wstring();
        RestoreResult rres;
        st = restore_archive(rreq, rres);
        CHECK(st.ok(), "Case1 restore failed: " + st.message);
        CHECK(read_file_eq(root / "src_dir" / "readme.txt", out_dir / "src_dir" / "readme.txt"), "Case1 readme mismatch");
        CHECK(read_file_eq(root / "src_dir" / "nested" / "blob.bin", out_dir / "src_dir" / "nested" / "blob.bin"), "Case1 blob mismatch");
        CHECK(fs::is_directory(out_dir / "src_dir" / "empty_sub"), "Case1 empty_sub dir not restored");
    }

    // --- Case 2: Password Encryption 4-of-7 (Argon2id + AES-256-GCM + LZMS + AONT + RS) ---
    {
        fs::path shards_dir = root / "case2_shards";
        fs::path out_dir = root / "case2_out";
        SplitRequest sreq;
        sreq.input_paths = {(root / "src_dir" / "nested" / "blob.bin").wstring()};
        sreq.output_dir = shards_dir.wstring();
        sreq.archive_base_name = L"secret_blob";
        sreq.k = 4;
        sreq.n = 7;
        sreq.compress_mode = CompressMode::LzmsMax;
        sreq.encrypt_mode = EncryptMode::Password;
        sreq.password_utf8 = "StrongP@ssw0rd!2026";
        sreq.argon2 = {16384, 2, 2}; // fast test cost

        SplitResult sres;
        Status st = split_archive(sreq, sres);
        CHECK(st.ok(), "Case2 split failed: " + st.message);

        // Corrupt 2 shards -> 5 valid left (>= 4), restore should skip corrupted shards and succeed!
        for (int idx : {1, 5}) {
            std::fstream f(fs::path(sres.shard_files[idx]), std::ios::in | std::ios::out | std::ios::binary);
            f.seekp(200);
            char c = 0x5A;
            f.write(&c, 1);
        }

        // Wrong password must fail
        fs::create_directories(out_dir);
        RestoreRequest bad_req;
        bad_req.shard_paths = {sres.shard_files[0]};
        bad_req.output_dir = out_dir.wstring();
        bad_req.password_utf8 = "WrongPassword";
        RestoreResult rres;
        st = restore_archive(bad_req, rres);
        CHECK(!st.ok() && st.code == StatusCode::AuthTagMismatch, "Case2 wrong password should fail with AuthTagMismatch");

        // Correct password must succeed and report 2 skipped corrupted shards
        RestoreRequest good_req = bad_req;
        good_req.password_utf8 = "StrongP@ssw0rd!2026";
        st = restore_archive(good_req, rres);
        CHECK(st.ok(), "Case2 restore failed: " + st.message);
        CHECK(rres.skipped_corrupted_indices.size() == 2, "Case2 should have skipped 2 corrupted shards");
        CHECK(read_file_eq(root / "src_dir" / "nested" / "blob.bin", out_dir / "blob.bin"), "Case2 blob mismatch");

        // Corrupt 2 more shards -> only 3 valid (< 4) -> must fail with InsufficientShards
        for (int idx : {2, 3}) {
            std::fstream f(fs::path(sres.shard_files[idx]), std::ios::in | std::ios::out | std::ios::binary);
            f.seekp(200);
            char c = 0x5A;
            f.write(&c, 1);
        }
        st = restore_archive(good_req, rres);
        CHECK(!st.ok() && st.code == StatusCode::InsufficientShards, "Case2 < K valid shards must fail");
    }

    // --- Case 3: Single Key File (.ssskey) 3-of-5 ---
    {
        fs::path shards_dir = root / "case3_shards";
        fs::path out_dir = root / "case3_out";
        SplitRequest sreq;
        sreq.input_paths = {(root / "src_dir" / "readme.txt").wstring()};
        sreq.output_dir = shards_dir.wstring();
        sreq.archive_base_name = L"doc_singlekey";
        sreq.k = 3;
        sreq.n = 5;
        sreq.compress_mode = CompressMode::XpressFast;
        sreq.encrypt_mode = EncryptMode::SingleKeyFile;

        SplitResult sres;
        Status st = split_archive(sreq, sres);
        CHECK(st.ok() && !sres.single_key_file.empty(), "Case3 split failed: " + st.message);

        // Auto-restore if .ssskey is in same folder? No, verify explicit key_file_path works
        fs::create_directories(out_dir);
        RestoreRequest rreq;
        rreq.shard_paths = {sres.shard_files[0]};
        rreq.output_dir = out_dir.wstring();
        rreq.key_file_path = sres.single_key_file;
        RestoreResult rres;
        st = restore_archive(rreq, rres);
        CHECK(st.ok(), "Case3 restore failed: " + st.message);
        CHECK(read_file_eq(root / "src_dir" / "readme.txt", out_dir / "readme.txt"), "Case3 readme mismatch");
    }

    // --- Case 4: Sharded Key File (Data 4-of-7 + Independent Key 2-of-5) + Standalone Key Restore ---
    {
        fs::path shards_dir = root / "case4_shards";
        fs::path key_dir = root / "case4_keys";
        fs::path out_dir = root / "case4_out";
        fs::path restored_key_dir = root / "case4_restored_key";

        SplitRequest sreq;
        sreq.input_paths = {(root / "src_dir").wstring()};
        sreq.output_dir = shards_dir.wstring();
        sreq.archive_base_name = L"vault";
        sreq.k = 4;
        sreq.n = 7;
        sreq.compress_mode = CompressMode::MszipStd;
        sreq.encrypt_mode = EncryptMode::ShardedKeyFile;
        sreq.key_kk = 2;
        sreq.key_nk = 5;
        sreq.key_shards_dir = key_dir.wstring();

        SplitResult sres;
        Status st = split_archive(sreq, sres);
        CHECK(st.ok(), "Case4 split failed: " + st.message);
        CHECK(sres.shard_files.size() == 7, "Case4 expected 7 data shards");
        CHECK(sres.key_shard_files.size() == 5, "Case4 expected 5 key shards");

        // 4a. Standalone key reconstruction using key shards 002 and 005
        std::vector<DiscoveredKeyGroup> kgroups;
        st = discover_key_shards_in_path(sres.key_shard_files[0], kgroups);
        CHECK(st.ok() && kgroups.size() == 1 && kgroups[0].can_restore(), "Case4 key shard auto-discover failed");

        // Non-existent output directory must be rejected without creating it
        KeyRestoreRequest bad_krreq;
        bad_krreq.key_shard_paths = {sres.key_shard_files[1], sres.key_shard_files[4]};
        bad_krreq.output_key_path = (restored_key_dir / "missing_parent" / "bad.ssskey").wstring();
        KeyRestoreResult bad_krres;
        st = restore_key_shards(bad_krreq, bad_krres);
        CHECK(!st.ok() && st.code == StatusCode::FileNotFound && !fs::exists(restored_key_dir / "missing_parent"),
              "Case4 key restore with missing output dir should fail without creating dir");

        fs::create_directories(restored_key_dir);
        KeyRestoreRequest krreq;
        krreq.key_shard_paths = {sres.key_shard_files[1], sres.key_shard_files[4]};
        krreq.output_key_path = (restored_key_dir / "vault_restored.ssskey").wstring();
        KeyRestoreResult krres;
        st = restore_key_shards(krreq, krres);
        CHECK(st.ok(), "Case4 standalone key restore failed: " + st.message);

        // 4b. Restore data using standalone reconstructed .ssskey
        fs::create_directories(out_dir);
        RestoreRequest rreq1;
        rreq1.shard_paths = {sres.shard_files[0]};
        rreq1.output_dir = out_dir.wstring();
        rreq1.key_file_path = krreq.output_key_path;
        rreq1.also_restore_key = true;
        RestoreResult rres;
        st = restore_archive(rreq1, rres);
        CHECK(st.ok(), "Case4 restore with standalone key failed: " + st.message);
        CHECK(rres.auto_restored_key_path.empty(), "Case4 existing .ssskey restore should not report auto-restored key");
        CHECK(read_file_eq(root / "src_dir" / "readme.txt", out_dir / "src_dir" / "readme.txt"), "Case4 readme mismatch");

        // 4c. One-step direct restore using raw key shards directly + auto-persist .ssskey
        fs::path out_dir2 = root / "case4_out2";
        fs::create_directories(out_dir2);
        RestoreRequest rreq2;
        rreq2.shard_paths = {sres.shard_files[0]};
        rreq2.output_dir = out_dir2.wstring();
        rreq2.key_shard_paths = {sres.key_shard_files[0], sres.key_shard_files[3]};
        rreq2.also_restore_key = true;
        st = restore_archive(rreq2, rres);
        CHECK(st.ok(), "Case4 one-step restore with raw key shards failed: " + st.message);
        CHECK(read_file_eq(root / "src_dir" / "readme.txt", out_dir2 / "src_dir" / "readme.txt"), "Case4_2 readme mismatch");
        CHECK(!rres.auto_restored_key_path.empty() && fs::is_regular_file(rres.auto_restored_key_path),
              "Case4 one-step restore should persist auto-restored .ssskey into output_dir");

        // 4d. Verify the auto-restored .ssskey can independently decrypt into out_dir3
        fs::path out_dir3 = root / "case4_out3";
        fs::create_directories(out_dir3);
        RestoreRequest rreq3;
        rreq3.shard_paths = {sres.shard_files[0]};
        rreq3.output_dir = out_dir3.wstring();
        rreq3.key_file_path = rres.auto_restored_key_path;
        RestoreResult rres3;
        st = restore_archive(rreq3, rres3);
        CHECK(st.ok(), "Case4 restore using auto-restored .ssskey failed: " + st.message);
        CHECK(read_file_eq(root / "src_dir" / "readme.txt", out_dir3 / "src_dir" / "readme.txt"), "Case4_3 readme mismatch");
    }

    // --- Case 5: Multiple archives coexisting in one directory ---
    {
        fs::path mixed = root / "case5_mixed";
        for (const wchar_t* name : {L"Alpha", L"Beta"}) {
            SplitRequest sreq;
            sreq.input_paths = {(root / "src_dir" / "readme.txt").wstring()};
            sreq.output_dir = mixed.wstring();
            sreq.archive_base_name = name;
            sreq.k = 2;
            sreq.n = 3;
            sreq.encrypt_mode = EncryptMode::None;
            SplitResult sres;
            CHECK(split_archive(sreq, sres).ok(), "Case5 split failed");
        }
        std::vector<DiscoveredArchiveGroup> groups;
        Status st = discover_shards_in_path(mixed.wstring(), groups);
        CHECK(st.ok() && groups.size() == 2, "Case5 expected 2 distinct archive groups in mixed dir");
    }

    fs::remove_all(root);
}

static void test_large_shard_threshold() {
    CHECK(!exceeds_large_shard_limit(0), "0 bytes must not trigger 4 GB warning");
    CHECK(!exceeds_large_shard_limit(kLargeShardWarnBytes - 1), "4 GB - 1 must not trigger warning");
    CHECK(!exceeds_large_shard_limit(kLargeShardWarnBytes), "exact 4 GB must not trigger warning");
    CHECK(exceeds_large_shard_limit(kLargeShardWarnBytes + 1), "4 GB + 1 must trigger warning");
    CHECK(exceeds_large_shard_limit(5ULL << 30), "5 GB must trigger warning");
}

int main() {
    std::cout << "Running SecureShardStorage Full Test Suite...\n";
    test_sha256();
    test_argon2id_rfc9106();
    test_aes256_gcm();
    test_aont();
    test_gf256();
    test_rs_and_shamir();
    test_compress_and_tar();
    test_full_pipeline();
    test_large_shard_threshold();

    if (g_failures == 0) {
        std::cout << "ALL UNIT & END-TO-END TESTS PASSED!\n";
        return 0;
    }
    std::cerr << g_failures << " test(s) failed.\n";
    return 1;
}
