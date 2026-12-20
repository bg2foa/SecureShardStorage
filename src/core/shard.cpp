#include "shard.hpp"
#include "gf256.hpp"

#include <algorithm>
#include <cstring>
#include <thread>

namespace sss {

// ============================================================
// Cauchy Reed-Solomon K-of-N (GF(2^8), poly 0x11D)
// ============================================================

std::vector<std::vector<uint8_t>> build_rs_generator(uint8_t k, uint8_t n) {
    std::vector<std::vector<uint8_t>> g(n, std::vector<uint8_t>(k, 0));
    // Systematic identity block (rows 0 .. K-1)
    for (uint8_t r = 0; r < k; ++r) {
        g[r][r] = 1;
    }
    // Cauchy parity block (rows K .. N-1): C_{i,j} = 1 / (x_i XOR y_j)
    // Disjoint X = [0..K-1], Y = [K..N-1] -> guarantees every K x K submatrix is invertible!
    for (uint8_t r = k; r < n; ++r) {
        uint8_t x = r;
        for (uint8_t c = 0; c < k; ++c) {
            g[r][c] = Gf256Rs::inv(static_cast<uint8_t>(x ^ c));
        }
    }
    return g;
}

bool invert_matrix_gf256(std::vector<std::vector<uint8_t>> mat,
                         std::vector<std::vector<uint8_t>>& inv_out) {
    const size_t dim = mat.size();
    if (dim == 0) return false;

    inv_out.assign(dim, std::vector<uint8_t>(dim, 0));
    for (size_t i = 0; i < dim; ++i) inv_out[i][i] = 1;

    for (size_t col = 0; col < dim; ++col) {
        size_t pivot = col;
        while (pivot < dim && mat[pivot][col] == 0) ++pivot;
        if (pivot == dim) return false; // Singular

        if (pivot != col) {
            std::swap(mat[pivot], mat[col]);
            std::swap(inv_out[pivot], inv_out[col]);
        }

        uint8_t inv_piv = Gf256Rs::inv(mat[col][col]);
        for (size_t j = 0; j < dim; ++j) {
            mat[col][j] = Gf256Rs::mul(mat[col][j], inv_piv);
            inv_out[col][j] = Gf256Rs::mul(inv_out[col][j], inv_piv);
        }

        for (size_t row = 0; row < dim; ++row) {
            if (row == col) continue;
            uint8_t factor = mat[row][col];
            if (factor == 0) continue;
            for (size_t j = col; j < dim; ++j) {
                mat[row][j] ^= Gf256Rs::mul(factor, mat[col][j]);
            }
            for (size_t j = 0; j < dim; ++j) {
                inv_out[row][j] ^= Gf256Rs::mul(factor, inv_out[col][j]);
            }
        }
    }
    return true;
}

Status rs_encode(
    const uint8_t* input, size_t len,
    uint8_t k, uint8_t n,
    std::vector<std::vector<uint8_t>>& shards_out,
    const ProgressCallback& progress) {

    if (k < kMinShards || n < k || n > kMaxShards) {
        return Status::Error(StatusCode::InvalidArgument, "Invalid K/N parameters (require 2 <= K <= N <= 255)");
    }

    const size_t shard_size = (len + k - 1) / k;

    shards_out.assign(n, std::vector<uint8_t>(shard_size, 0));

    // Systematic data shards 0 .. K-1
    for (uint8_t r = 0; r < k; ++r) {
        size_t offset = static_cast<size_t>(r) * shard_size;
        if (offset < len) {
            size_t copy_len = std::min(shard_size, len - offset);
            std::memcpy(shards_out[r].data(), input + offset, copy_len);
        }
    }

    if (progress && !progress({L"RS Encoding", k, n, -1})) {
        return Status::Error(StatusCode::Cancelled, "Operation cancelled");
    }

    // Parity shards K .. N-1 in parallel
    const auto gen = build_rs_generator(k, n);
    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    const size_t parity_count = n - k;
    const size_t num_threads = std::min<size_t>(hw, parity_count);

    auto encode_parity = [&](size_t start, size_t step) {
        for (size_t p = start; p < parity_count; p += step) {
            uint8_t row_idx = static_cast<uint8_t>(k + p);
            uint8_t* dst = shards_out[row_idx].data();
            std::memset(dst, 0, shard_size);
            const auto& row = gen[row_idx];
            for (uint8_t c = 0; c < k; ++c) {
                if (row[c] == 0) continue;
                Gf256Rs::mul_add(row[c], shards_out[c].data(), dst, shard_size);
            }
        }
    };

    if (num_threads <= 1 || shard_size < 65536) {
        encode_parity(0, 1);
    } else {
        std::vector<std::thread> threads;
        threads.reserve(num_threads);
        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back(encode_parity, t, num_threads);
        }
        for (auto& th : threads) th.join();
    }

    if (progress && !progress({L"RS Encoding", n, n, -1})) {
        return Status::Error(StatusCode::Cancelled, "Operation cancelled");
    }
    return Status::OK();
}

Status rs_decode(
    const std::vector<RsShard>& available_shards,
    uint8_t k, uint8_t n,
    size_t orig_len,
    std::vector<uint8_t>& output,
    const ProgressCallback& progress) {

    if (k < kMinShards || n < k || n > kMaxShards) {
        return Status::Error(StatusCode::InvalidArgument, "Invalid K/N parameters");
    }

    // Deduplicate and validate indices
    std::vector<bool> seen(n, false);
    std::vector<RsShard> selected;
    selected.reserve(k);

    for (const auto& s : available_shards) {
        if (s.index >= n) continue;
        if (seen[s.index]) continue;
        seen[s.index] = true;
        selected.push_back(s);
        if (selected.size() == k) break;
    }

    if (selected.size() < k) {
        return Status::Error(StatusCode::InsufficientShards,
                             "Need at least " + std::to_string(k) + " valid shards (got " +
                             std::to_string(selected.size()) + ")");
    }

    const size_t shard_size = selected[0].data.size();
    for (const auto& s : selected) {
        if (s.data.size() != shard_size) {
            return Status::Error(StatusCode::CorruptedShard, "Shard payload sizes do not match");
        }
    }

    const size_t expected_shard_size = (orig_len + k - 1) / k;
    if (shard_size != expected_shard_size) {
        return Status::Error(StatusCode::MismatchedShards,
                             "Shard size mismatch: expected " + std::to_string(expected_shard_size) +
                             ", got " + std::to_string(shard_size));
    }

    if (orig_len == 0) {
        output.clear();
        return Status::OK();
    }

    // Build K x K submatrix corresponding to selected shard indices
    const auto gen = build_rs_generator(k, n);
    std::vector<std::vector<uint8_t>> submat(k, std::vector<uint8_t>(k, 0));
    for (size_t r = 0; r < k; ++r) {
        submat[r] = gen[selected[r].index];
    }

    std::vector<std::vector<uint8_t>> inv_mat;
    if (!invert_matrix_gf256(std::move(submat), inv_mat)) {
        return Status::Error(StatusCode::RsError, "RS decoding matrix is singular");
    }

    output.resize(shard_size * k, 0);

    auto worker = [&](size_t tid) {
        for (size_t r = tid; r < k; r += 1) {
            const auto& row = inv_mat[r];
            // Fast check for single 1 at column c
            int non_zero_cnt = 0;
            int single_col = -1;
            for (size_t c = 0; c < k; ++c) {
                if (row[c] != 0) {
                    ++non_zero_cnt;
                    single_col = static_cast<int>(c);
                }
            }
            uint8_t* dst = output.data() + r * shard_size;
            if (non_zero_cnt == 1 && row[single_col] == 1) {
                std::memcpy(dst, selected[single_col].data.data(), shard_size);
            } else {
                std::memset(dst, 0, shard_size);
                for (size_t c = 0; c < k; ++c) {
                    if (row[c] == 0) continue;
                    Gf256Rs::mul_add(row[c], selected[c].data.data(), dst, shard_size);
                }
            }
        }
    };

    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    const size_t num_threads = std::min<size_t>(hw, k);

    if (num_threads <= 1 || shard_size < 65536) {
        for (size_t r = 0; r < k; ++r) worker(r);
    } else {
        // Partition rows across threads
        std::vector<std::thread> threads;
        threads.reserve(num_threads);
        for (size_t t = 0; t < num_threads; ++t) {
            threads.emplace_back([&, t]() {
                for (size_t r = t; r < k; r += num_threads) {
                    const auto& row = inv_mat[r];
                    int non_zero_cnt = 0;
                    int single_col = -1;
                    for (size_t c = 0; c < k; ++c) {
                        if (row[c] != 0) {
                            ++non_zero_cnt;
                            single_col = static_cast<int>(c);
                        }
                    }
                    uint8_t* dst = output.data() + r * shard_size;
                    if (non_zero_cnt == 1 && row[single_col] == 1) {
                        std::memcpy(dst, selected[single_col].data.data(), shard_size);
                    } else {
                        std::memset(dst, 0, shard_size);
                        for (size_t c = 0; c < k; ++c) {
                            if (row[c] == 0) continue;
                            Gf256Rs::mul_add(row[c], selected[c].data.data(), dst, shard_size);
                        }
                    }
                }
            });
        }
        for (auto& th : threads) th.join();
    }

    output.resize(orig_len);

    if (progress && !progress({L"RS Decoding", k, k, -1})) {
        return Status::Error(StatusCode::Cancelled, "Operation cancelled");
    }
    return Status::OK();
}

// ============================================================
// Shamir's Secret Sharing over GF(2^8) (poly 0x11B)
// ============================================================

Status shamir_split_key(
    const AesKey256& key,
    uint8_t kk, uint8_t nk,
    std::vector<ShamirKeyShare>& shares_out) {

    if (kk < 1 || nk < kk || nk > kMaxShards) {
        return Status::Error(StatusCode::InvalidArgument, "Invalid key Shamir Kk/Nk (require 1 <= Kk <= Nk <= 255)");
    }

    shares_out.resize(nk);
    for (uint8_t i = 0; i < nk; ++i) {
        shares_out[i].x = static_cast<uint8_t>(i + 1); // x = 1 .. Nk (never 0!)
        shares_out[i].y.fill(0);
    }

    std::vector<uint8_t> coeffs(kk, 0);

    for (size_t b = 0; b < kKeySize; ++b) {
        coeffs[0] = key[b];
        if (kk > 1) {
            random_bytes(coeffs.data() + 1, kk - 1);
        }

        for (uint8_t i = 0; i < nk; ++i) {
            uint8_t x = shares_out[i].x;
            // Horner evaluation of f(x) = a0 + a1*x + ... + a_{kk-1}*x^{kk-1}
            uint8_t acc = coeffs[kk - 1];
            for (int d = static_cast<int>(kk) - 2; d >= 0; --d) {
                acc = static_cast<uint8_t>(Gf256Shamir::mul(acc, x) ^ coeffs[d]);
            }
            shares_out[i].y[b] = acc;
        }

        secure_zero(coeffs.data(), coeffs.size());
    }

    secure_zero(coeffs);
    return Status::OK();
}

Status shamir_restore_key(
    const std::vector<ShamirKeyShare>& shares,
    uint8_t kk,
    AesKey256& key_out) {

    if (kk < 1) {
        return Status::Error(StatusCode::InvalidArgument, "Key threshold Kk must be >= 1");
    }

    std::vector<bool> seen_x(256, false);
    std::vector<ShamirKeyShare> selected;
    selected.reserve(kk);

    for (const auto& s : shares) {
        if (s.x == 0 || seen_x[s.x]) continue;
        seen_x[s.x] = true;
        selected.push_back(s);
        if (selected.size() == kk) break;
    }

    if (selected.size() < kk) {
        return Status::Error(StatusCode::InsufficientShards,
                             "Need at least " + std::to_string(kk) + " key shards (got " +
                             std::to_string(selected.size()) + ")");
    }

    // Precompute Lagrange basis coefficients L_i(0) for each selected share
    std::vector<uint8_t> lagrange0(kk, 0);
    for (uint8_t i = 0; i < kk; ++i) {
        uint8_t xi = selected[i].x;
        uint8_t num = 1;
        uint8_t den = 1;
        for (uint8_t j = 0; j < kk; ++j) {
            if (i == j) continue;
            uint8_t xj = selected[j].x;
            num = Gf256Shamir::mul(num, xj);
            den = Gf256Shamir::mul(den, static_cast<uint8_t>(xi ^ xj));
        }
        lagrange0[i] = Gf256Shamir::div(num, den);
    }

    for (size_t b = 0; b < kKeySize; ++b) {
        uint8_t val = 0;
        for (uint8_t i = 0; i < kk; ++i) {
            val ^= Gf256Shamir::mul(selected[i].y[b], lagrange0[i]);
        }
        key_out[b] = val;
    }

    return Status::OK();
}

} // namespace sss
