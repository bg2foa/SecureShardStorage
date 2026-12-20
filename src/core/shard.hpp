#pragma once

#include "crypto.hpp"
#include "types.hpp"

#include <cstdint>
#include <vector>

namespace sss {

// ============================================================
// Cauchy Reed-Solomon K-of-N Erasure Coding over GF(2^8) (0x11D)
// Supports 2 <= K <= N <= 255
// ============================================================

struct RsShard {
    uint8_t index = 0;              // 0 .. N-1
    std::vector<uint8_t> data;
};

// Build N x K systematic Cauchy generator matrix G = [I_K | C]
std::vector<std::vector<uint8_t>> build_rs_generator(uint8_t k, uint8_t n);

// Invert a K x K matrix over GF(2^8) (0x11D). Returns false if singular.
bool invert_matrix_gf256(std::vector<std::vector<uint8_t>> mat,
                         std::vector<std::vector<uint8_t>>& inv_out);

// Encode arbitrary-length data into N shards (first K are systematic slices, last N-K are RS parity)
Status rs_encode(
    const uint8_t* input, size_t len,
    uint8_t k, uint8_t n,
    std::vector<std::vector<uint8_t>>& shards_out,
    const ProgressCallback& progress = nullptr);

// Reconstruct original data of exact length orig_len from ANY K distinct shards
Status rs_decode(
    const std::vector<RsShard>& available_shards,
    uint8_t k, uint8_t n,
    size_t orig_len,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress = nullptr);

// ============================================================
// Shamir's Secret Sharing over GF(2^8) (0x11B)
// Supports 1 <= Kk <= Nk <= 255 (x in 1..Nk)
// ============================================================

struct ShamirKeyShare {
    uint8_t x = 0;                  // Evaluation point: 1 .. Nk
    AesKey256 y{};                  // 32-byte share
};

Status shamir_split_key(
    const AesKey256& key,
    uint8_t kk, uint8_t nk,
    std::vector<ShamirKeyShare>& shares_out);

Status shamir_restore_key(
    const std::vector<ShamirKeyShare>& shares,
    uint8_t kk,
    AesKey256& key_out);

} // namespace sss
