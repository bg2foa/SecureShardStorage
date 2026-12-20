#pragma once

#include <cstdint>

namespace sss {

// GF(2^8) with primitive polynomial 0x11D (x^8 + x^4 + x^3 + x^2 + 1)
// Used for Cauchy Reed-Solomon K-of-N data sharding (2 <= K <= N <= 255)
class Gf256Rs {
public:
    static constexpr uint16_t kPoly = 0x11D;

    static uint8_t add(uint8_t a, uint8_t b) { return static_cast<uint8_t>(a ^ b); }
    static uint8_t sub(uint8_t a, uint8_t b) { return static_cast<uint8_t>(a ^ b); }
    static uint8_t mul(uint8_t a, uint8_t b);
    static uint8_t inv(uint8_t a);
    static uint8_t div(uint8_t a, uint8_t b);

    // Multiply src[0..len) by scalar in GF(2^8) and XOR-accumulate into dst[0..len)
    static void mul_add(uint8_t scalar, const uint8_t* src, uint8_t* dst, size_t len);
};

// GF(2^8) with irreducible polynomial 0x11B (x^8 + x^4 + x^3 + x + 1)
// Used for Shamir Secret Sharing of 256-bit encryption keys (domain-separated from RS 0x11D)
class Gf256Shamir {
public:
    static constexpr uint16_t kPoly = 0x11B;

    static uint8_t add(uint8_t a, uint8_t b) { return static_cast<uint8_t>(a ^ b); }
    static uint8_t mul(uint8_t a, uint8_t b);
    static uint8_t pow(uint8_t base, uint8_t exp);
    static uint8_t inv(uint8_t a);
    static uint8_t div(uint8_t a, uint8_t b);
};

} // namespace sss
