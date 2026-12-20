#include "gf256.hpp"

#include <array>
#include <cstring>
#include <stdexcept>

namespace sss {

namespace {

struct GfTables {
    uint8_t exp_tbl[512]{};
    uint8_t log_tbl[256]{};
    uint8_t mul_tbl[256][256]{};

    explicit GfTables(uint16_t poly, uint8_t gen) {
        // Build using primitive generator gen (2 for 0x11D, 3 for 0x11B)
        auto mul_poly = [&](int aa, int bb) -> int {
            int p = 0;
            for (int i = 0; i < 8; ++i) {
                if (bb & 1) p ^= aa;
                bool hi = (aa & 0x80) != 0;
                aa = (aa << 1) & 0xFF;
                if (hi) aa ^= (poly & 0xFFu);
                bb >>= 1;
            }
            return p;
        };

        int x = 1;
        for (int i = 0; i < 255; ++i) {
            exp_tbl[i] = static_cast<uint8_t>(x);
            exp_tbl[i + 255] = static_cast<uint8_t>(x);
            log_tbl[x] = static_cast<uint8_t>(i);
            x = mul_poly(x, gen);
        }
        log_tbl[0] = 0; // sentinel

        for (int a = 1; a < 256; ++a) {
            for (int b = 1; b < 256; ++b) {
                mul_tbl[a][b] = exp_tbl[log_tbl[a] + log_tbl[b]];
            }
        }
    }
};

const GfTables& rs_tables() {
    static const GfTables t(Gf256Rs::kPoly, 2);
    return t;
}

const GfTables& shamir_tables() {
    static const GfTables t(Gf256Shamir::kPoly, 3);
    return t;
}

} // namespace

// ---------- Gf256Rs (0x11D) ----------

uint8_t Gf256Rs::mul(uint8_t a, uint8_t b) {
    return rs_tables().mul_tbl[a][b];
}

uint8_t Gf256Rs::inv(uint8_t a) {
    if (a == 0) throw std::invalid_argument("Division by zero in GF(2^8) RS");
    // a^254 in GF(2^8)
    return rs_tables().exp_tbl[255 - rs_tables().log_tbl[a]];
}

uint8_t Gf256Rs::div(uint8_t a, uint8_t b) {
    if (b == 0) throw std::invalid_argument("Division by zero in GF(2^8) RS");
    if (a == 0) return 0;
    int diff = static_cast<int>(rs_tables().log_tbl[a]) - static_cast<int>(rs_tables().log_tbl[b]);
    if (diff < 0) diff += 255;
    return rs_tables().exp_tbl[diff];
}

void Gf256Rs::mul_add(uint8_t scalar, const uint8_t* src, uint8_t* dst, size_t len) {
    if (scalar == 0) return;
    if (scalar == 1) {
        size_t i = 0;
        for (; i + 8 <= len; i += 8) {
            uint64_t a, b;
            std::memcpy(&a, dst + i, 8);
            std::memcpy(&b, src + i, 8);
            a ^= b;
            std::memcpy(dst + i, &a, 8);
        }
        for (; i < len; ++i) {
            dst[i] ^= src[i];
        }
        return;
    }

    // 4-bit split tables (16 bytes each, fits entirely in L1 cache!)
    uint8_t lo_tbl[16];
    uint8_t hi_tbl[16];
    const auto& mul_t = rs_tables().mul_tbl;
    for (int x = 0; x < 16; ++x) {
        lo_tbl[x] = mul_t[scalar][x];
        hi_tbl[x] = mul_t[scalar][x << 4];
    }

    size_t i = 0;
    for (; i + 8 <= len; i += 8) {
        uint64_t w;
        std::memcpy(&w, src + i, 8);
        for (int k = 0; k < 8; ++k) {
            uint8_t v = static_cast<uint8_t>((w >> (k * 8)) & 0xFFu);
            dst[i + k] ^= static_cast<uint8_t>(lo_tbl[v & 0x0Fu] ^ hi_tbl[v >> 4]);
        }
    }
    for (; i < len; ++i) {
        uint8_t v = src[i];
        dst[i] ^= static_cast<uint8_t>(lo_tbl[v & 0x0Fu] ^ hi_tbl[v >> 4]);
    }
}

// ---------- Gf256Shamir (0x11B) ----------

uint8_t Gf256Shamir::mul(uint8_t a, uint8_t b) {
    return shamir_tables().mul_tbl[a][b];
}

uint8_t Gf256Shamir::pow(uint8_t base, uint8_t exp) {
    if (exp == 0) return 1;
    if (base == 0) return 0;
    return shamir_tables().exp_tbl[(int(shamir_tables().log_tbl[base]) * int(exp)) % 255];
}

uint8_t Gf256Shamir::inv(uint8_t a) {
    if (a == 0) throw std::invalid_argument("Division by zero in GF(2^8) Shamir");
    return shamir_tables().exp_tbl[255 - shamir_tables().log_tbl[a]];
}

uint8_t Gf256Shamir::div(uint8_t a, uint8_t b) {
    if (b == 0) throw std::invalid_argument("Division by zero in GF(2^8) Shamir");
    if (a == 0) return 0;
    int diff = static_cast<int>(shamir_tables().log_tbl[a]) - static_cast<int>(shamir_tables().log_tbl[b]);
    if (diff < 0) diff += 255;
    return shamir_tables().exp_tbl[diff];
}

} // namespace sss
