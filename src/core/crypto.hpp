#pragma once

#include "types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace sss {

using Sha256Digest = std::array<uint8_t, kSha256Size>;
using AesKey256 = std::array<uint8_t, kKeySize>;
using AesNonce96 = std::array<uint8_t, kAesNonceSize>;
using AesTag128 = std::array<uint8_t, kAesTagSize>;
using Uuid128 = std::array<uint8_t, kUuidSize>;

void secure_zero(void* ptr, size_t len);
void secure_zero(std::vector<uint8_t>& buf);

void random_bytes(uint8_t* out, size_t len);
Uuid128 generate_uuid();
std::string bytes_to_hex(const uint8_t* data, size_t len);

// SHA-256 via Windows CNG (hardware SHA-NI accelerated)
Sha256Digest sha256(const void* data, size_t len);
Sha256Digest sha256(const std::vector<uint8_t>& data);

class Sha256Hasher {
public:
    Sha256Hasher();
    ~Sha256Hasher();
    Sha256Hasher(const Sha256Hasher&) = delete;
    Sha256Hasher& operator=(const Sha256Hasher&) = delete;

    bool init();
    bool update(const void* data, size_t len);
    Sha256Digest finish();

private:
    void* alg_handle_ = nullptr;
    void* hash_handle_ = nullptr;
    bool initialized_ = false;
};

// AES-256-GCM via Windows CNG (hardware AES-NI accelerated)
Status aes256_gcm_encrypt(
    const AesKey256& key,
    const AesNonce96& nonce,
    const void* aad, size_t aad_len,
    const uint8_t* plaintext, size_t len,
    std::vector<uint8_t>& ciphertext_out,
    AesTag128& tag_out);

Status aes256_gcm_decrypt(
    const AesKey256& key,
    const AesNonce96& nonce,
    const void* aad, size_t aad_len,
    const uint8_t* ciphertext, size_t len,
    const AesTag128& tag,
    std::vector<uint8_t>& plaintext_out);

// AES-256-ECB multi-block raw block encrypt (used internally by CSX-AONT; len must be multiple of 16)
Status aes256_ecb_encrypt_blocks(
    const AesKey256& key,
    const uint8_t* input_blocks,
    uint8_t* output_blocks,
    size_t len_bytes);

// RFC 9106 compliant Argon2id KDF
Status derive_key_argon2id(
    const std::string& password_utf8,
    const uint8_t* salt, size_t salt_len,
    const Argon2Params& params,
    AesKey256& key_out);

// Low-level Argon2id (used by RFC 9106 test vector verification)
Status argon2id_raw(
    const uint8_t* pwd, size_t pwd_len,
    const uint8_t* salt, size_t salt_len,
    const uint8_t* secret, size_t secret_len,
    const uint8_t* ad, size_t ad_len,
    uint32_t t_cost, uint32_t m_cost_kib, uint32_t parallelism,
    uint8_t* out, size_t out_len);

// Chen-Son-Xu-Rabin (1995) All-Or-Nothing Transform (CSX-AONT)
// Forward: pads to 16B blocks, outputs s*16 + 32 bytes (final 32 bytes = canary)
Status aont_transform(
    const uint8_t* input, size_t len,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress = nullptr);

Status aont_invert(
    const uint8_t* input, size_t len,
    size_t orig_padded_len,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress = nullptr);

} // namespace sss
