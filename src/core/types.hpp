#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sss {

constexpr const char* kProductFullName = "SecureShardStorage";
constexpr const char* kProductShortName = "SSStorage";
constexpr const char* kVersionString = "0.2.2";

constexpr uint8_t kFormatVersion = 1;
constexpr uint8_t kMinShards = 2;
constexpr uint8_t kMaxShards = 255;
constexpr uint64_t kLargeShardWarnBytes = 4ULL << 30; // 4 GiB (displayed as 4.00 GB)

constexpr bool exceeds_large_shard_limit(uint64_t single_shard_bytes) {
    return single_shard_bytes > kLargeShardWarnBytes;
}

constexpr uint8_t kShardHeaderSizeFixed = 128;
constexpr uint8_t kKeyHeaderSizeFixed = 64;
constexpr uint8_t kTrailerSize = 32;
constexpr size_t kKeySize = 32;       // AES-256 key size (bytes)
constexpr size_t kAesNonceSize = 12;  // AES-GCM 96-bit nonce
constexpr size_t kAesTagSize = 16;    // AES-GCM 128-bit tag
constexpr size_t kSha256Size = 32;
constexpr size_t kUuidSize = 16;

enum class EncryptMode : uint8_t {
    None = 0,
    Password = 1,
    SingleKeyFile = 2,
    ShardedKeyFile = 3,
};

enum class CompressMode : uint8_t {
    Store = 0,       // No compression (TAR only)
    XpressFast = 1,  // Windows XPRESS-Huffman (fast)
    MszipStd = 2,    // Windows MSZIP / DEFLATE (balanced)
    LzmsMax = 3,     // Windows LZMS (max compression)
};

struct Argon2Params {
    uint32_t m_cost_kib = 65536; // 64 MiB
    uint32_t t_cost = 3;
    uint32_t p_cost = 2;
};

enum class StatusCode {
    Ok = 0,
    InvalidArgument,
    FileNotFound,
    IoError,
    InsufficientShards,
    CorruptedShard,
    MismatchedShards,
    WrongPasswordOrKey,
    AuthTagMismatch,
    DecompressError,
    AontError,
    RsError,
    Cancelled,
    SecurityViolation,
    CryptoError,
    FormatError,
    AlreadyExists,
    InternalError,
};

struct Status {
    StatusCode code = StatusCode::Ok;
    std::string message;

    bool ok() const { return code == StatusCode::Ok; }
    explicit operator bool() const { return ok(); }

    static Status OK() { return {StatusCode::Ok, ""}; }
    static Status Error(StatusCode c, std::string msg) { return {c, std::move(msg)}; }
};

struct ProgressInfo {
    std::wstring stage;
    uint64_t current = 0;
    uint64_t total = 0;
    int percent = -1; // 0..100, or -1 if indeterminate
};

// Return false from callback to request cancellation.
using ProgressCallback = std::function<bool(const ProgressInfo&)>;

} // namespace sss
