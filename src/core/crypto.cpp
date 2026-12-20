#include "crypto.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstring>
#include <sstream>
#include <iomanip>

namespace sss {

namespace {

class AlgoHandle {
public:
    AlgoHandle(LPCWSTR alg_id, ULONG flags = 0) {
        BCRYPT_ALG_HANDLE h = nullptr;
        if (BCryptOpenAlgorithmProvider(&h, alg_id, nullptr, flags) == 0) {
            h_ = h;
        }
    }
    ~AlgoHandle() {
        if (h_) BCryptCloseAlgorithmProvider(h_, 0);
    }
    AlgoHandle(const AlgoHandle&) = delete;
    AlgoHandle& operator=(const AlgoHandle&) = delete;

    BCRYPT_ALG_HANDLE get() const { return h_; }
    bool valid() const { return h_ != nullptr; }

private:
    BCRYPT_ALG_HANDLE h_ = nullptr;
};

class KeyHandle {
public:
    KeyHandle() = default;
    ~KeyHandle() {
        if (h_) BCryptDestroyKey(h_);
    }
    KeyHandle(const KeyHandle&) = delete;
    KeyHandle& operator=(const KeyHandle&) = delete;

    BCRYPT_KEY_HANDLE* ptr() { return &h_; }
    BCRYPT_KEY_HANDLE get() const { return h_; }
    bool valid() const { return h_ != nullptr; }

private:
    BCRYPT_KEY_HANDLE h_ = nullptr;
};

} // namespace

void secure_zero(void* ptr, size_t len) {
    if (ptr && len > 0) {
        SecureZeroMemory(ptr, len);
    }
}

void secure_zero(std::vector<uint8_t>& buf) {
    if (!buf.empty()) {
        SecureZeroMemory(buf.data(), buf.size());
    }
}

void random_bytes(uint8_t* out, size_t len) {
    if (len == 0) return;
    BCryptGenRandom(nullptr, out, static_cast<ULONG>(len), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
}

Uuid128 generate_uuid() {
    Uuid128 id{};
    random_bytes(id.data(), id.size());
    id[6] = static_cast<uint8_t>((id[6] & 0x0F) | 0x40); // UUID v4
    id[8] = static_cast<uint8_t>((id[8] & 0x3F) | 0x80);
    return id;
}

std::string bytes_to_hex(const uint8_t* data, size_t len) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (size_t i = 0; i < len; ++i) {
        oss << std::setw(2) << static_cast<unsigned>(data[i]);
    }
    return oss.str();
}

// ============================================================
// SHA-256 (Windows CNG)
// ============================================================

Sha256Digest sha256(const void* data, size_t len) {
    Sha256Digest digest{};
    Sha256Hasher h;
    if (!h.init()) return digest;
    if (len > 0) h.update(data, len);
    return h.finish();
}

Sha256Digest sha256(const std::vector<uint8_t>& data) {
    return sha256(data.data(), data.size());
}

Sha256Hasher::Sha256Hasher() = default;

Sha256Hasher::~Sha256Hasher() {
    if (hash_handle_) {
        BCryptDestroyHash(static_cast<BCRYPT_HASH_HANDLE>(hash_handle_));
    }
    if (alg_handle_) {
        BCryptCloseAlgorithmProvider(static_cast<BCRYPT_ALG_HANDLE>(alg_handle_), 0);
    }
}

bool Sha256Hasher::init() {
    if (initialized_) return true;
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
        return false;
    }
    BCRYPT_HASH_HANDLE hash = nullptr;
    if (BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) != 0) {
        BCryptCloseAlgorithmProvider(alg, 0);
        return false;
    }
    alg_handle_ = alg;
    hash_handle_ = hash;
    initialized_ = true;
    return true;
}

bool Sha256Hasher::update(const void* data, size_t len) {
    if (!initialized_ || !data || len == 0) return initialized_;
    const uint8_t* ptr = static_cast<const uint8_t*>(data);
    while (len > 0) {
        ULONG chunk = static_cast<ULONG>(std::min<size_t>(len, 1u << 28));
        if (BCryptHashData(static_cast<BCRYPT_HASH_HANDLE>(hash_handle_),
                           const_cast<PUCHAR>(ptr), chunk, 0) != 0) {
            return false;
        }
        ptr += chunk;
        len -= chunk;
    }
    return true;
}

Sha256Digest Sha256Hasher::finish() {
    Sha256Digest digest{};
    if (initialized_ && hash_handle_) {
        BCryptFinishHash(static_cast<BCRYPT_HASH_HANDLE>(hash_handle_),
                         digest.data(), static_cast<ULONG>(digest.size()), 0);
        BCryptDestroyHash(static_cast<BCRYPT_HASH_HANDLE>(hash_handle_));
        hash_handle_ = nullptr;
    }
    return digest;
}

// ============================================================
// AES-256-GCM & AES-256-ECB (Windows CNG)
// ============================================================

Status aes256_gcm_encrypt(
    const AesKey256& key,
    const AesNonce96& nonce,
    const void* aad, size_t aad_len,
    const uint8_t* plaintext, size_t len,
    std::vector<uint8_t>& ciphertext_out,
    AesTag128& tag_out) {

    AlgoHandle alg(BCRYPT_AES_ALGORITHM);
    if (!alg.valid()) {
        return Status::Error(StatusCode::CryptoError, "Failed to open Windows AES provider");
    }

    if (BCryptSetProperty(alg.get(), BCRYPT_CHAINING_MODE,
                          reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),
                          sizeof(BCRYPT_CHAIN_MODE_GCM), 0) != 0) {
        return Status::Error(StatusCode::CryptoError, "Failed to set AES-GCM chaining mode");
    }

    KeyHandle hKey;
    if (BCryptGenerateSymmetricKey(alg.get(), hKey.ptr(), nullptr, 0,
                                   const_cast<PUCHAR>(key.data()),
                                   static_cast<ULONG>(key.size()), 0) != 0) {
        return Status::Error(StatusCode::CryptoError, "Failed to create AES-256 key");
    }

    ciphertext_out.resize(len);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
    BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
    authInfo.pbNonce = const_cast<PUCHAR>(nonce.data());
    authInfo.cbNonce = static_cast<ULONG>(nonce.size());
    authInfo.pbAuthData = const_cast<PUCHAR>(static_cast<const uint8_t*>(aad));
    authInfo.cbAuthData = static_cast<ULONG>(aad_len);
    authInfo.pbTag = tag_out.data();
    authInfo.cbTag = static_cast<ULONG>(tag_out.size());

    ULONG out_len = 0;
    NTSTATUS st = BCryptEncrypt(
        hKey.get(),
        const_cast<PUCHAR>(plaintext),
        static_cast<ULONG>(len),
        &authInfo,
        nullptr, 0,
        ciphertext_out.data(),
        static_cast<ULONG>(ciphertext_out.size()),
        &out_len,
        0);

    if (st != 0) {
        secure_zero(ciphertext_out);
        return Status::Error(StatusCode::CryptoError, "AES-256-GCM encryption failed");
    }

    ciphertext_out.resize(out_len);
    return Status::OK();
}

Status aes256_gcm_decrypt(
    const AesKey256& key,
    const AesNonce96& nonce,
    const void* aad, size_t aad_len,
    const uint8_t* ciphertext, size_t len,
    const AesTag128& tag,
    std::vector<uint8_t>& plaintext_out) {

    AlgoHandle alg(BCRYPT_AES_ALGORITHM);
    if (!alg.valid()) {
        return Status::Error(StatusCode::CryptoError, "Failed to open Windows AES provider");
    }

    if (BCryptSetProperty(alg.get(), BCRYPT_CHAINING_MODE,
                          reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),
                          sizeof(BCRYPT_CHAIN_MODE_GCM), 0) != 0) {
        return Status::Error(StatusCode::CryptoError, "Failed to set AES-GCM chaining mode");
    }

    KeyHandle hKey;
    if (BCryptGenerateSymmetricKey(alg.get(), hKey.ptr(), nullptr, 0,
                                   const_cast<PUCHAR>(key.data()),
                                   static_cast<ULONG>(key.size()), 0) != 0) {
        return Status::Error(StatusCode::CryptoError, "Failed to create AES-256 key");
    }

    plaintext_out.resize(len);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO authInfo;
    BCRYPT_INIT_AUTH_MODE_INFO(authInfo);
    authInfo.pbNonce = const_cast<PUCHAR>(nonce.data());
    authInfo.cbNonce = static_cast<ULONG>(nonce.size());
    authInfo.pbAuthData = const_cast<PUCHAR>(static_cast<const uint8_t*>(aad));
    authInfo.cbAuthData = static_cast<ULONG>(aad_len);
    authInfo.pbTag = const_cast<PUCHAR>(tag.data());
    authInfo.cbTag = static_cast<ULONG>(tag.size());

    ULONG out_len = 0;
    NTSTATUS st = BCryptDecrypt(
        hKey.get(),
        const_cast<PUCHAR>(ciphertext),
        static_cast<ULONG>(len),
        &authInfo,
        nullptr, 0,
        plaintext_out.data(),
        static_cast<ULONG>(plaintext_out.size()),
        &out_len,
        0);

    if (st == static_cast<NTSTATUS>(0xC000A002L) /* STATUS_AUTH_TAG_MISMATCH */) {
        secure_zero(plaintext_out);
        plaintext_out.clear();
        return Status::Error(StatusCode::AuthTagMismatch, "Authentication tag mismatch (wrong password/key or corrupted data)");
    }
    if (st != 0) {
        secure_zero(plaintext_out);
        plaintext_out.clear();
        return Status::Error(StatusCode::CryptoError, "AES-256-GCM decryption failed");
    }

    plaintext_out.resize(out_len);
    return Status::OK();
}

Status aes256_ecb_encrypt_blocks(
    const AesKey256& key,
    const uint8_t* input_blocks,
    uint8_t* output_blocks,
    size_t len_bytes) {

    if (len_bytes == 0) return Status::OK();
    if ((len_bytes % 16) != 0) {
        return Status::Error(StatusCode::InvalidArgument, "ECB block buffer length must be a multiple of 16");
    }

    AlgoHandle alg(BCRYPT_AES_ALGORITHM);
    if (!alg.valid()) {
        return Status::Error(StatusCode::CryptoError, "Failed to open AES provider");
    }

    if (BCryptSetProperty(alg.get(), BCRYPT_CHAINING_MODE,
                          reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_ECB)),
                          sizeof(BCRYPT_CHAIN_MODE_ECB), 0) != 0) {
        return Status::Error(StatusCode::CryptoError, "Failed to set AES-ECB mode");
    }

    KeyHandle hKey;
    if (BCryptGenerateSymmetricKey(alg.get(), hKey.ptr(), nullptr, 0,
                                   const_cast<PUCHAR>(key.data()),
                                   static_cast<ULONG>(key.size()), 0) != 0) {
        return Status::Error(StatusCode::CryptoError, "Failed to create AES-256-ECB key");
    }

    size_t offset = 0;
    while (offset < len_bytes) {
        ULONG chunk = static_cast<ULONG>(std::min<size_t>(len_bytes - offset, 1u << 26));
        ULONG out_len = 0;
        NTSTATUS st = BCryptEncrypt(
            hKey.get(),
            const_cast<PUCHAR>(input_blocks + offset),
            chunk,
            nullptr,
            nullptr, 0,
            output_blocks + offset,
            chunk,
            &out_len,
            0);
        if (st != 0 || out_len != chunk) {
            return Status::Error(StatusCode::CryptoError, "AES-256-ECB block encryption failed");
        }
        offset += chunk;
    }
    return Status::OK();
}

// ============================================================
// RFC 9106 Argon2id Implementation (Self-Contained C++17)
// ============================================================

namespace {

inline uint64_t rotr64(uint64_t x, uint32_t n) {
    return (x >> n) | (x << (64u - n));
}

inline uint32_t load_le32(const uint8_t* p) {
    return uint32_t(p[0]) |
           (uint32_t(p[1]) << 8) |
           (uint32_t(p[2]) << 16) |
           (uint32_t(p[3]) << 24);
}

inline uint64_t load_le64(const uint8_t* p) {
    return uint64_t(load_le32(p)) | (uint64_t(load_le32(p + 4)) << 32);
}

inline void store_le32(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFFu);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
    p[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}

inline void store_le64(uint8_t* p, uint64_t v) {
    store_le32(p, static_cast<uint32_t>(v & 0xFFFFFFFFull));
    store_le32(p + 4, static_cast<uint32_t>(v >> 32));
}

// ---------- Blake2b (RFC 7693) ----------
constexpr uint64_t kBlake2bIV[8] = {
    0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL,
    0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
    0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL,
    0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
};

constexpr uint8_t kBlake2bSigma[12][16] = {
    { 0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15},
    {14, 10,  4,  8,  9, 15, 13,  6,  1, 12,  0,  2, 11,  7,  5,  3},
    {11,  8, 12,  0,  5,  2, 15, 13, 10, 14,  3,  6,  7,  1,  9,  4},
    { 7,  9,  3,  1, 13, 12, 11, 14,  2,  6,  5, 10,  4,  0, 15,  8},
    { 9,  0,  5,  7,  2,  4, 10, 15, 14,  1, 11, 12,  6,  8,  3, 13},
    { 2, 12,  6, 10,  0, 11,  8,  3,  4, 13,  7,  5, 15, 14,  1,  9},
    {12,  5,  1, 15, 14, 13,  4, 10,  0,  7,  6,  3,  9,  2,  8, 11},
    {13, 11,  7, 14, 12,  1,  3,  9,  5,  0, 15,  4,  8,  6,  2, 10},
    { 6, 15, 14,  9, 11,  3,  0,  8, 12,  2, 13,  7,  1,  4, 10,  5},
    {10,  2,  8,  4,  7,  6,  1,  5, 15, 11,  9, 14,  3, 12, 13,  0},
    { 0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15},
    {14, 10,  4,  8,  9, 15, 13,  6,  1, 12,  0,  2, 11,  7,  5,  3}
};

struct Blake2bState {
    uint64_t h[8]{};
    uint64_t t[2]{};
    uint8_t buf[128]{};
    size_t buf_len = 0;
    size_t out_len = 64;

    void init(size_t digest_len, const uint8_t* key = nullptr, size_t key_len = 0) {
        out_len = digest_len;
        for (int i = 0; i < 8; ++i) h[i] = kBlake2bIV[i];
        h[0] ^= 0x01010000ULL ^ (uint64_t(key_len) << 8) ^ uint64_t(digest_len);
        t[0] = t[1] = 0;
        buf_len = 0;
        if (key && key_len > 0) {
            uint8_t block[128]{};
            std::memcpy(block, key, key_len);
            update(block, 128);
            secure_zero(block, sizeof(block));
        }
    }

    static void compress(uint64_t h[8], const uint8_t block[128], uint64_t t0, uint64_t t1, bool last) {
        uint64_t v[16];
        uint64_t m[16];
        for (int i = 0; i < 8; ++i) v[i] = h[i];
        for (int i = 0; i < 8; ++i) v[i + 8] = kBlake2bIV[i];
        v[12] ^= t0;
        v[13] ^= t1;
        if (last) v[14] = ~v[14];
        for (int i = 0; i < 16; ++i) m[i] = load_le64(block + i * 8);

        auto G = [&](int a, int b, int c, int d, uint64_t x, uint64_t y) {
            v[a] = v[a] + v[b] + x;
            v[d] = rotr64(v[d] ^ v[a], 32);
            v[c] = v[c] + v[d];
            v[b] = rotr64(v[b] ^ v[c], 24);
            v[a] = v[a] + v[b] + y;
            v[d] = rotr64(v[d] ^ v[a], 16);
            v[c] = v[c] + v[d];
            v[b] = rotr64(v[b] ^ v[c], 63);
        };

        for (int r = 0; r < 12; ++r) {
            const uint8_t* s = kBlake2bSigma[r];
            G(0, 4,  8, 12, m[s[0]],  m[s[1]]);
            G(1, 5,  9, 13, m[s[2]],  m[s[3]]);
            G(2, 6, 10, 14, m[s[4]],  m[s[5]]);
            G(3, 7, 11, 15, m[s[6]],  m[s[7]]);
            G(0, 5, 10, 15, m[s[8]],  m[s[9]]);
            G(1, 6, 11, 12, m[s[10]], m[s[11]]);
            G(2, 7,  8, 13, m[s[12]], m[s[13]]);
            G(3, 4,  9, 14, m[s[14]], m[s[15]]);
        }

        for (int i = 0; i < 8; ++i) {
            h[i] ^= v[i] ^ v[i + 8];
        }
    }

    void update(const uint8_t* data, size_t len) {
        while (len > 0) {
            if (buf_len == 128) {
                t[0] += 128;
                if (t[0] < 128) t[1] += 1;
                compress(h, buf, t[0], t[1], false);
                buf_len = 0;
            }
            size_t take = std::min(len, 128 - buf_len);
            std::memcpy(buf + buf_len, data, take);
            buf_len += take;
            data += take;
            len -= take;
        }
    }

    void finish(uint8_t* out, size_t len) {
        t[0] += buf_len;
        if (t[0] < buf_len) t[1] += 1;
        std::memset(buf + buf_len, 0, 128 - buf_len);
        compress(h, buf, t[0], t[1], true);
        uint8_t full[64];
        for (int i = 0; i < 8; ++i) store_le64(full + i * 8, h[i]);
        std::memcpy(out, full, std::min(len, out_len));
        secure_zero(full, sizeof(full));
    }
};

void blake2b_multi(const uint8_t* const* parts, const size_t* lens, size_t count, uint8_t* out, size_t out_len) {
    Blake2bState st;
    st.init(out_len);
    for (size_t i = 0; i < count; ++i) {
        if (lens[i] > 0) st.update(parts[i], lens[i]);
    }
    st.finish(out, out_len);
}

void blake2b_one(const uint8_t* data, size_t len, uint8_t* out, size_t out_len) {
    Blake2bState st;
    st.init(out_len);
    if (len > 0) st.update(data, len);
    st.finish(out, out_len);
}

void argon2_h_prime(const uint8_t* input, size_t input_len, uint8_t* out, size_t out_len) {
    uint8_t le_len[4];
    store_le32(le_len, static_cast<uint32_t>(out_len));

    if (out_len <= 64) {
        const uint8_t* parts[2] = { le_len, input };
        size_t lens[2] = { 4, input_len };
        blake2b_multi(parts, lens, 2, out, out_len);
        return;
    }

    size_t r = (out_len + 31) / 32 - 2;
    uint8_t v[64];
    {
        const uint8_t* parts[2] = { le_len, input };
        size_t lens[2] = { 4, input_len };
        blake2b_multi(parts, lens, 2, v, 64);
    }
    std::memcpy(out, v, 32);
    out += 32;

    for (size_t i = 2; i <= r; ++i) {
        blake2b_one(v, 64, v, 64);
        std::memcpy(out, v, 32);
        out += 32;
    }

    size_t last_len = out_len - 32 * r;
    blake2b_one(v, 64, out, last_len);
    secure_zero(v, sizeof(v));
}

// ---------- Argon2 1024-byte Block & Compression G ----------
struct alignas(64) Argon2Block {
    uint64_t v[128];

    void xor_with(const Argon2Block& o) {
        for (int i = 0; i < 128; ++i) v[i] ^= o.v[i];
    }
};

inline uint64_t blamka(uint64_t x, uint64_t y) {
    uint64_t m = (x & 0xFFFFFFFFULL) * (y & 0xFFFFFFFFULL);
    return x + y + 2ULL * m;
}

inline void argon2_g_round(uint64_t& a, uint64_t& b, uint64_t& c, uint64_t& d) {
    a = blamka(a, b);
    d = rotr64(d ^ a, 32);
    c = blamka(c, d);
    b = rotr64(b ^ c, 24);
    a = blamka(a, b);
    d = rotr64(d ^ a, 16);
    c = blamka(c, d);
    b = rotr64(b ^ c, 63);
}

inline void argon2_perm_p(
    uint64_t& v0, uint64_t& v1, uint64_t& v2,  uint64_t& v3,
    uint64_t& v4, uint64_t& v5, uint64_t& v6,  uint64_t& v7,
    uint64_t& v8, uint64_t& v9, uint64_t& v10, uint64_t& v11,
    uint64_t& v12, uint64_t& v13, uint64_t& v14, uint64_t& v15) {
    argon2_g_round(v0, v4, v8,  v12);
    argon2_g_round(v1, v5, v9,  v13);
    argon2_g_round(v2, v6, v10, v14);
    argon2_g_round(v3, v7, v11, v15);
    argon2_g_round(v0, v5, v10, v15);
    argon2_g_round(v1, v6, v11, v12);
    argon2_g_round(v2, v7, v8,  v13);
    argon2_g_round(v3, v4, v9,  v14);
}

void argon2_compress(const Argon2Block& x, const Argon2Block& y, Argon2Block& out, bool with_xor) {
    Argon2Block r, z;
    for (int i = 0; i < 128; ++i) {
        r.v[i] = x.v[i] ^ y.v[i];
        z.v[i] = r.v[i];
    }

    for (int i = 0; i < 8; ++i) {
        int off = i * 16;
        argon2_perm_p(
            z.v[off + 0],  z.v[off + 1],  z.v[off + 2],  z.v[off + 3],
            z.v[off + 4],  z.v[off + 5],  z.v[off + 6],  z.v[off + 7],
            z.v[off + 8],  z.v[off + 9],  z.v[off + 10], z.v[off + 11],
            z.v[off + 12], z.v[off + 13], z.v[off + 14], z.v[off + 15]);
    }

    for (int i = 0; i < 8; ++i) {
        int o = i * 2;
        argon2_perm_p(
            z.v[o + 0],   z.v[o + 1],   z.v[o + 16],  z.v[o + 17],
            z.v[o + 32],  z.v[o + 33],  z.v[o + 48],  z.v[o + 49],
            z.v[o + 64],  z.v[o + 65],  z.v[o + 80],  z.v[o + 81],
            z.v[o + 96],  z.v[o + 97],  z.v[o + 112], z.v[o + 113]);
    }

    if (with_xor) {
        for (int i = 0; i < 128; ++i) {
            out.v[i] ^= (z.v[i] ^ r.v[i]);
        }
    } else {
        for (int i = 0; i < 128; ++i) {
            out.v[i] = z.v[i] ^ r.v[i];
        }
    }
}

} // namespace

Status argon2id_raw(
    const uint8_t* pwd, size_t pwd_len,
    const uint8_t* salt, size_t salt_len,
    const uint8_t* secret, size_t secret_len,
    const uint8_t* ad, size_t ad_len,
    uint32_t t_cost, uint32_t m_cost_kib, uint32_t parallelism,
    uint8_t* out, size_t out_len) {

    if (parallelism == 0 || t_cost == 0 || out_len < 4) {
        return Status::Error(StatusCode::InvalidArgument, "Invalid Argon2id parameters");
    }
    if (m_cost_kib < 8u * parallelism) {
        return Status::Error(StatusCode::InvalidArgument, "Argon2id memory cost too small for parallelism");
    }

    const uint32_t version = 0x13; // RFC 9106 v1.3
    const uint32_t type_id = 2;    // Argon2id

    // Build H_0
    std::vector<uint8_t> h0_in;
    h0_in.reserve(40 + pwd_len + salt_len + secret_len + ad_len);
    auto append_u32 = [&](uint32_t x) {
        uint8_t b[4];
        store_le32(b, x);
        h0_in.insert(h0_in.end(), b, b + 4);
    };

    append_u32(parallelism);
    append_u32(static_cast<uint32_t>(out_len));
    append_u32(m_cost_kib);
    append_u32(t_cost);
    append_u32(version);
    append_u32(type_id);

    append_u32(static_cast<uint32_t>(pwd_len));
    if (pwd_len > 0) h0_in.insert(h0_in.end(), pwd, pwd + pwd_len);

    append_u32(static_cast<uint32_t>(salt_len));
    if (salt_len > 0) h0_in.insert(h0_in.end(), salt, salt + salt_len);

    append_u32(static_cast<uint32_t>(secret_len));
    if (secret_len > 0) h0_in.insert(h0_in.end(), secret, secret + secret_len);

    append_u32(static_cast<uint32_t>(ad_len));
    if (ad_len > 0) h0_in.insert(h0_in.end(), ad, ad + ad_len);

    uint8_t h0[64];
    blake2b_one(h0_in.data(), h0_in.size(), h0, 64);
    secure_zero(h0_in);

    const uint32_t m_blocks = (m_cost_kib / (4u * parallelism)) * (4u * parallelism);
    const uint32_t lane_length = m_blocks / parallelism;
    const uint32_t seg_len = lane_length / 4u;

    std::vector<Argon2Block> memory(size_t(parallelism) * size_t(lane_length));

    // Initialize first two blocks of each lane
    uint8_t seed[72];
    std::memcpy(seed, h0, 64);
    uint8_t block_bytes[1024];
    for (uint32_t lane = 0; lane < parallelism; ++lane) {
        store_le32(seed + 64, 0);
        store_le32(seed + 68, lane);
        argon2_h_prime(seed, sizeof(seed), block_bytes, 1024);
        for (int w = 0; w < 128; ++w) {
            memory[size_t(lane) * lane_length + 0].v[w] = load_le64(block_bytes + w * 8);
        }

        store_le32(seed + 64, 1);
        store_le32(seed + 68, lane);
        argon2_h_prime(seed, sizeof(seed), block_bytes, 1024);
        for (int w = 0; w < 128; ++w) {
            memory[size_t(lane) * lane_length + 1].v[w] = load_le64(block_bytes + w * 8);
        }
    }
    secure_zero(seed, sizeof(seed));
    secure_zero(block_bytes, sizeof(block_bytes));

    Argon2Block zero_blk{};
    const uint32_t sync_points = 4;

    for (uint32_t pass = 0; pass < t_cost; ++pass) {
        for (uint32_t slice = 0; slice < sync_points; ++slice) {
            uint32_t start_idx = (pass == 0 && slice == 0) ? 2u : 0u;
            bool data_indep = (pass == 0 && slice < (sync_points / 2));

            for (uint32_t lane = 0; lane < parallelism; ++lane) {
                Argon2Block addr_blk{};
                Argon2Block input_blk{};
                if (data_indep) {
                    input_blk.v[0] = pass;
                    input_blk.v[1] = lane;
                    input_blk.v[2] = slice;
                    input_blk.v[3] = m_blocks;
                    input_blk.v[4] = t_cost;
                    input_blk.v[5] = type_id;
                }

                for (uint32_t idx = start_idx; idx < seg_len; ++idx) {
                    uint32_t cur_col = slice * seg_len + idx;
                    uint32_t prev_col = (cur_col == 0) ? (lane_length - 1) : (cur_col - 1);

                    uint64_t pseudo_rand = 0;
                    if (data_indep) {
                        if ((idx % 128u) == 0) {
                            input_blk.v[6] += 1;
                            Argon2Block tmp;
                            argon2_compress(zero_blk, input_blk, tmp, false);
                            argon2_compress(zero_blk, tmp, addr_blk, false);
                        }
                        pseudo_rand = addr_blk.v[idx % 128u];
                    } else {
                        pseudo_rand = memory[size_t(lane) * lane_length + prev_col].v[0];
                    }

                    uint32_t ref_lane = lane;
                    if (!(pass == 0 && slice == 0)) {
                        ref_lane = static_cast<uint32_t>((pseudo_rand >> 32) % parallelism);
                    }

                    // Exact RFC 9106 Section 3.4.1 reference_area_size
                    uint32_t ref_area_size = 0;
                    if (pass == 0) {
                        if (slice == 0) {
                            ref_area_size = idx - 1;
                        } else if (ref_lane == lane) {
                            ref_area_size = slice * seg_len + idx - 1;
                        } else {
                            ref_area_size = slice * seg_len - (idx == 0 ? 1u : 0u);
                        }
                    } else {
                        if (ref_lane == lane) {
                            ref_area_size = lane_length - seg_len + idx - 1;
                        } else {
                            ref_area_size = lane_length - seg_len - (idx == 0 ? 1u : 0u);
                        }
                    }

                    uint64_t x = pseudo_rand & 0xFFFFFFFFULL;
                    uint64_t y_map = (x * x) >> 32;
                    uint64_t z_map = (y_map * uint64_t(ref_area_size)) >> 32;
                    uint32_t rel_pos = ref_area_size - 1u - static_cast<uint32_t>(z_map);

                    uint32_t start_pos = (pass == 0) ? 0u : (((slice + 1u) % sync_points) * seg_len);
                    uint32_t ref_col = static_cast<uint32_t>((uint64_t(start_pos) + uint64_t(rel_pos)) % lane_length);

                    const Argon2Block& prev_blk = memory[size_t(lane) * lane_length + prev_col];
                    const Argon2Block& ref_blk = memory[size_t(ref_lane) * lane_length + ref_col];
                    Argon2Block& cur_blk = memory[size_t(lane) * lane_length + cur_col];

                    argon2_compress(prev_blk, ref_blk, cur_blk, pass > 0);
                }
            }
        }
    }

    Argon2Block final_blk = memory[size_t(0) * lane_length + (lane_length - 1)];
    for (uint32_t lane = 1; lane < parallelism; ++lane) {
        final_blk.xor_with(memory[size_t(lane) * lane_length + (lane_length - 1)]);
    }

    std::memset(block_bytes, 0, sizeof(block_bytes));
    for (int w = 0; w < 128; ++w) {
        store_le64(block_bytes + w * 8, final_blk.v[w]);
    }
    argon2_h_prime(block_bytes, sizeof(block_bytes), out, out_len);

    secure_zero(h0, sizeof(h0));
    secure_zero(block_bytes, sizeof(block_bytes));
    secure_zero(&final_blk, sizeof(final_blk));
    secure_zero(memory.data(), memory.size() * sizeof(Argon2Block));
    return Status::OK();
}

Status derive_key_argon2id(
    const std::string& password_utf8,
    const uint8_t* salt, size_t salt_len,
    const Argon2Params& params,
    AesKey256& key_out) {
    if (password_utf8.empty()) {
        return Status::Error(StatusCode::InvalidArgument, "Password cannot be empty");
    }
    return argon2id_raw(
        reinterpret_cast<const uint8_t*>(password_utf8.data()), password_utf8.size(),
        salt, salt_len,
        nullptr, 0,
        nullptr, 0,
        params.t_cost, params.m_cost_kib, params.p_cost,
        key_out.data(), key_out.size());
}

// ============================================================
// CSX-AONT (Chen-Son-Xu-Rabin 1995 All-Or-Nothing Transform)
// ============================================================

namespace {

constexpr uint8_t kAontDomain[12] = {
    'S', 'S', 'S', '-', 'A', 'O', 'N', 'T', 'V', '1', 0, 0
};

inline void build_counter_block(uint8_t out[16], uint64_t idx) {
    store_le64(out, idx);
    // 8-byte domain constant "SSSAONT1"
    static constexpr uint8_t kTag[8] = {'S','S','S','A','O','N','T','1'};
    std::memcpy(out + 8, kTag, 8);
}

} // namespace

Status aont_transform(
    const uint8_t* input, size_t len,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress) {

    const uint64_t num_blocks = (len + 15) / 16;
    const size_t padded_len = static_cast<size_t>(num_blocks) * 16;

    AesKey256 kr{};
    random_bytes(kr.data(), kr.size());

    output.assign(padded_len + 32, 0);
    if (len > 0) {
        std::memcpy(output.data(), input, len);
    }
    // Zero-pad trailing bytes already initialized by assign(..., 0)

    Sha256Hasher hasher;
    if (!hasher.init()) {
        secure_zero(kr.data(), kr.size());
        return Status::Error(StatusCode::CryptoError, "Failed to initialize SHA-256 for AONT");
    }

    hasher.update(kAontDomain, sizeof(kAontDomain));
    uint8_t count_le[8];
    store_le64(count_le, num_blocks);
    hasher.update(count_le, 8);

    constexpr size_t kBatchBlocks = 4096; // 64 KiB batch
    std::vector<uint8_t> ctr_buf(kBatchBlocks * 16);
    std::vector<uint8_t> ks_buf(kBatchBlocks * 16);

    for (uint64_t blk = 0; blk < num_blocks; ) {
        size_t batch = static_cast<size_t>(std::min<uint64_t>(kBatchBlocks, num_blocks - blk));
        for (size_t i = 0; i < batch; ++i) {
            build_counter_block(ctr_buf.data() + i * 16, blk + i);
        }

        Status st = aes256_ecb_encrypt_blocks(kr, ctr_buf.data(), ks_buf.data(), batch * 16);
        if (!st) {
            secure_zero(kr.data(), kr.size());
            secure_zero(ks_buf);
            return st;
        }

        uint8_t* dst = output.data() + blk * 16;
        const uint8_t* src = ks_buf.data();
        const size_t byte_len = batch * 16;
        for (size_t i = 0; i < byte_len; ++i) {
            dst[i] ^= src[i];
        }

        hasher.update(dst, byte_len);
        blk += batch;

        if (progress) {
            ProgressInfo pi{L"AONT Transform", blk, num_blocks, -1};
            if (!progress(pi)) {
                secure_zero(kr.data(), kr.size());
                secure_zero(ks_buf);
                return Status::Error(StatusCode::Cancelled, "Operation cancelled by user");
            }
        }
    }

    Sha256Digest h_digest = hasher.finish();
    for (size_t i = 0; i < 32; ++i) {
        output[padded_len + i] = kr[i] ^ h_digest[i];
    }

    secure_zero(kr.data(), kr.size());
    secure_zero(ks_buf);
    return Status::OK();
}

Status aont_invert(
    const uint8_t* input, size_t len,
    size_t orig_padded_len,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress) {

    if (len < 32 || ((len - 32) % 16) != 0) {
        return Status::Error(StatusCode::AontError, "Invalid AONT package length");
    }
    const uint64_t num_blocks = (len - 32) / 16;
    const size_t expected_padded_len = static_cast<size_t>(num_blocks) * 16;
    if (orig_padded_len != expected_padded_len) {
        return Status::Error(StatusCode::AontError, "AONT length mismatch with shard header");
    }

    Sha256Hasher hasher;
    if (!hasher.init()) {
        return Status::Error(StatusCode::CryptoError, "Failed to initialize SHA-256 for AONT inversion");
    }
    hasher.update(kAontDomain, sizeof(kAontDomain));
    uint8_t count_le[8];
    store_le64(count_le, num_blocks);
    hasher.update(count_le, 8);
    if (expected_padded_len > 0) {
        hasher.update(input, expected_padded_len);
    }

    Sha256Digest h_digest = hasher.finish();
    AesKey256 kr{};
    const uint8_t* canary = input + expected_padded_len;
    for (size_t i = 0; i < 32; ++i) {
        kr[i] = canary[i] ^ h_digest[i];
    }

    output.resize(expected_padded_len);
    constexpr size_t kBatchBlocks = 4096;
    std::vector<uint8_t> ctr_buf(kBatchBlocks * 16);
    std::vector<uint8_t> ks_buf(kBatchBlocks * 16);

    for (uint64_t blk = 0; blk < num_blocks; ) {
        size_t batch = static_cast<size_t>(std::min<uint64_t>(kBatchBlocks, num_blocks - blk));
        for (size_t i = 0; i < batch; ++i) {
            build_counter_block(ctr_buf.data() + i * 16, blk + i);
        }

        Status st = aes256_ecb_encrypt_blocks(kr, ctr_buf.data(), ks_buf.data(), batch * 16);
        if (!st) {
            secure_zero(kr.data(), kr.size());
            secure_zero(ks_buf);
            return st;
        }

        const uint8_t* src = input + blk * 16;
        uint8_t* dst = output.data() + blk * 16;
        const uint8_t* ks = ks_buf.data();
        const size_t byte_len = batch * 16;
        for (size_t i = 0; i < byte_len; ++i) {
            dst[i] = src[i] ^ ks[i];
        }

        blk += batch;
        if (progress) {
            ProgressInfo pi{L"AONT Invert", blk, num_blocks, -1};
            if (!progress(pi)) {
                secure_zero(kr.data(), kr.size());
                secure_zero(ks_buf);
                return Status::Error(StatusCode::Cancelled, "Operation cancelled by user");
            }
        }
    }

    secure_zero(kr.data(), kr.size());
    secure_zero(ks_buf);
    return Status::OK();
}

} // namespace sss
