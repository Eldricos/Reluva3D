// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/crypto.h"

#include "common/bytes.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <random>

namespace reluva::crypto {

namespace {

// --- GF(2^255 - 19) ---------------------------------------------------------
// A number as sixteen 16-bit limbs, least first, held in 64 bits so sums
// and products need no carry until the end; limbs may go negative between
// carries. 2^256 = 2 * (2^255 - 19) + 38, so what carries out of the top
// comes back in at the bottom times 38.
using Fe = std::array<int64_t, 16>;

void carry(Fe &a) {
    for (size_t i = 0; i < 16; ++i) {
        const int64_t c = a[i] >> 16; // floor, negative limbs included
        a[i] -= c * 65536;
        if (i < 15)
            a[i + 1] += c;
        else
            a[0] += 38 * c;
    }
}

Fe add(const Fe &a, const Fe &b) {
    Fe out;
    for (size_t i = 0; i < 16; ++i)
        out[i] = a[i] + b[i];
    return out;
}

Fe sub(const Fe &a, const Fe &b) {
    Fe out;
    for (size_t i = 0; i < 16; ++i)
        out[i] = a[i] - b[i];
    return out;
}

Fe mul(const Fe &a, const Fe &b) {
    // Limbs within about 2^17 either way: products of 2^34, 31 sums of up
    // to 16, the top half times 38: all well inside 63 bits.
    std::array<int64_t, 31> t{};
    for (size_t i = 0; i < 16; ++i)
        for (size_t j = 0; j < 16; ++j)
            t[i + j] += a[i] * b[j];
    Fe out;
    for (size_t i = 0; i < 15; ++i)
        t[i] += 38 * t[i + 16];
    for (size_t i = 0; i < 16; ++i)
        out[i] = t[i];
    carry(out);
    carry(out);
    return out;
}

// a^(p - 2) = 1/a; p - 2 = 2^255 - 21, every bit set but 2 and 4.
Fe invert(const Fe &a) {
    Fe r = a;
    for (int bit = 253; bit >= 0; --bit) {
        r = mul(r, r);
        if (bit != 2 && bit != 4)
            r = mul(r, a);
    }
    return r;
}

Fe unpack(const Key &in) {
    Fe out;
    for (size_t i = 0; i < 16; ++i)
        out[i] = int64_t(in[2 * i]) | (int64_t(in[2 * i + 1]) << 8);
    out[15] &= 0x7FFF; // the top bit is ignored (RFC 7748, section 5)
    return out;
}

Key pack(Fe a) {
    carry(a);
    carry(a);
    carry(a);
    // Now 0 <= a < 2^256; take p off while that leaves it non-negative
    // (at most twice).
    for (int pass = 0; pass < 2; ++pass) {
        Fe m;
        int64_t borrow = 0;
        for (size_t i = 0; i < 16; ++i) {
            const int64_t p = i == 0 ? 0xFFED : i == 15 ? 0x7FFF : 0xFFFF;
            const int64_t v = a[i] - p - borrow;
            borrow = v < 0 ? 1 : 0;
            m[i] = v + borrow * 65536;
        }
        if (!borrow)
            a = m;
    }
    Key out;
    for (size_t i = 0; i < 16; ++i) {
        out[2 * i] = uint8_t(a[i]);
        out[2 * i + 1] = uint8_t(a[i] >> 8);
    }
    return out;
}

// Swaps a and b if `swap`, the same steps either way.
void cswap(Fe &a, Fe &b, int64_t swap) {
    const int64_t mask = -swap;
    for (size_t i = 0; i < 16; ++i) {
        const int64_t t = mask & (a[i] ^ b[i]);
        a[i] ^= t;
        b[i] ^= t;
    }
}

// --- ChaCha20 ---------------------------------------------------------------

uint32_t le32(const uint8_t *p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

void putLe32(uint8_t *p, uint32_t v) {
    p[0] = uint8_t(v);
    p[1] = uint8_t(v >> 8);
    p[2] = uint8_t(v >> 16);
    p[3] = uint8_t(v >> 24);
}

uint32_t rotl(uint32_t v, int n) {
    return (v << n) | (v >> (32 - n));
}

void quarterRound(std::array<uint32_t, 16> &x, size_t a, size_t b, size_t c, size_t d) {
    x[a] += x[b];
    x[d] = rotl(x[d] ^ x[a], 16);
    x[c] += x[d];
    x[b] = rotl(x[b] ^ x[c], 12);
    x[a] += x[b];
    x[d] = rotl(x[d] ^ x[a], 8);
    x[c] += x[d];
    x[b] = rotl(x[b] ^ x[c], 7);
}

} // namespace

Key x25519(const Key &scalar, const Key &point) {
    Key k = scalar;
    k[0] &= 248;
    k[31] &= 127;
    k[31] |= 64;
    const Fe x1 = unpack(point);
    Fe x2{};
    x2[0] = 1;
    Fe z2{};
    Fe x3 = x1;
    Fe z3{};
    z3[0] = 1;
    Fe a24{}; // (486662 - 2) / 4 = 121665
    a24[0] = 0xDB41;
    a24[1] = 1;
    int64_t swap = 0;
    // The Montgomery ladder, as RFC 7748 section 5 writes it.
    for (int t = 254; t >= 0; --t) {
        const int64_t bit = (k[size_t(t) / 8] >> (t % 8)) & 1;
        swap ^= bit;
        cswap(x2, x3, swap);
        cswap(z2, z3, swap);
        swap = bit;
        const Fe a = add(x2, z2);
        const Fe aa = mul(a, a);
        const Fe b = sub(x2, z2);
        const Fe bb = mul(b, b);
        const Fe e = sub(aa, bb);
        const Fe c = add(x3, z3);
        const Fe d = sub(x3, z3);
        const Fe da = mul(d, a);
        const Fe cb = mul(c, b);
        const Fe sum = add(da, cb);
        x3 = mul(sum, sum);
        const Fe diff = sub(da, cb);
        z3 = mul(x1, mul(diff, diff));
        x2 = mul(aa, bb);
        z2 = mul(e, add(aa, mul(a24, e)));
    }
    cswap(x2, x3, swap);
    cswap(z2, z3, swap);
    return pack(mul(x2, invert(z2)));
}

Key x25519Public(const Key &secret) {
    Key base{};
    base[0] = 9;
    return x25519(secret, base);
}

Key randomKey() {
    std::random_device random;
    Key k;
    for (size_t i = 0; i < k.size(); i += 4) {
        const uint32_t v = random();
        putLe32(&k[i], v);
    }
    return k;
}

std::array<uint8_t, 64> chacha20Block(const Key &key, const Nonce &nonce, uint32_t counter) {
    std::array<uint32_t, 16> state = {0x61707865, 0x3320646e, 0x79622d32, 0x6b206574}; // "expand 32-byte k"
    for (size_t i = 0; i < 8; ++i)
        state[4 + i] = le32(&key[4 * i]);
    state[12] = counter;
    for (size_t i = 0; i < 3; ++i)
        state[13 + i] = le32(&nonce[4 * i]);
    std::array<uint32_t, 16> x = state;
    for (int round = 0; round < 10; ++round) {
        quarterRound(x, 0, 4, 8, 12);
        quarterRound(x, 1, 5, 9, 13);
        quarterRound(x, 2, 6, 10, 14);
        quarterRound(x, 3, 7, 11, 15);
        quarterRound(x, 0, 5, 10, 15);
        quarterRound(x, 1, 6, 11, 12);
        quarterRound(x, 2, 7, 8, 13);
        quarterRound(x, 3, 4, 9, 14);
    }
    std::array<uint8_t, 64> out;
    for (size_t i = 0; i < 16; ++i)
        putLe32(&out[4 * i], x[i] + state[i]);
    return out;
}

void chacha20(const Key &key, const Nonce &nonce, uint32_t counter, uint8_t *data, size_t size) {
    for (size_t at = 0; at < size; at += 64, ++counter) {
        const std::array<uint8_t, 64> stream = chacha20Block(key, nonce, counter);
        for (size_t i = 0; i < 64 && at + i < size; ++i)
            data[at + i] ^= stream[i];
    }
}

Tag poly1305(const Key &key, const uint8_t *data, size_t size) {
    // The accumulator and r as five 26-bit limbs; 2^130 = 5 mod
    // (2^130 - 5), so what's over 2^130 comes back in times 5.
    constexpr uint64_t kMask = (1u << 26) - 1;
    const uint32_t t0 = le32(&key[0]) & 0x0FFFFFFF; // r, clamped
    const uint32_t t1 = le32(&key[4]) & 0x0FFFFFFC;
    const uint32_t t2 = le32(&key[8]) & 0x0FFFFFFC;
    const uint32_t t3 = le32(&key[12]) & 0x0FFFFFFC;
    const uint64_t r0 = t0 & kMask;
    const uint64_t r1 = ((t0 >> 26) | (uint64_t(t1) << 6)) & kMask;
    const uint64_t r2 = ((t1 >> 20) | (uint64_t(t2) << 12)) & kMask;
    const uint64_t r3 = ((t2 >> 14) | (uint64_t(t3) << 18)) & kMask;
    const uint64_t r4 = t3 >> 8;
    const uint64_t s1 = r1 * 5;
    const uint64_t s2 = r2 * 5;
    const uint64_t s3 = r3 * 5;
    const uint64_t s4 = r4 * 5;
    uint64_t h0 = 0;
    uint64_t h1 = 0;
    uint64_t h2 = 0;
    uint64_t h3 = 0;
    uint64_t h4 = 0;
    for (size_t at = 0; at < size; at += 16) {
        // A block with a 1 after its last byte (RFC 8439, section 2.5.1).
        uint8_t block[17] = {};
        const size_t n = size - at < 16 ? size - at : 16;
        std::memcpy(block, data + at, n);
        block[n] = 1;
        const uint32_t m0 = le32(block);
        const uint32_t m1 = le32(block + 4);
        const uint32_t m2 = le32(block + 8);
        const uint32_t m3 = le32(block + 12);
        h0 += m0 & kMask;
        h1 += ((m0 >> 26) | (uint64_t(m1) << 6)) & kMask;
        h2 += ((m1 >> 20) | (uint64_t(m2) << 12)) & kMask;
        h3 += ((m2 >> 14) | (uint64_t(m3) << 18)) & kMask;
        h4 += (m3 >> 8) | (uint64_t(block[16]) << 24);
        const uint64_t d0 = h0 * r0 + h1 * s4 + h2 * s3 + h3 * s2 + h4 * s1;
        uint64_t d1 = h0 * r1 + h1 * r0 + h2 * s4 + h3 * s3 + h4 * s2;
        uint64_t d2 = h0 * r2 + h1 * r1 + h2 * r0 + h3 * s4 + h4 * s3;
        uint64_t d3 = h0 * r3 + h1 * r2 + h2 * r1 + h3 * r0 + h4 * s4;
        uint64_t d4 = h0 * r4 + h1 * r3 + h2 * r2 + h3 * r1 + h4 * r0;
        h0 = d0 & kMask;
        d1 += d0 >> 26;
        h1 = d1 & kMask;
        d2 += d1 >> 26;
        h2 = d2 & kMask;
        d3 += d2 >> 26;
        h3 = d3 & kMask;
        d4 += d3 >> 26;
        h4 = d4 & kMask;
        h0 += (d4 >> 26) * 5;
        h1 += h0 >> 26;
        h0 &= kMask;
    }
    // Fully carried, then less p if that's not negative.
    h2 += h1 >> 26;
    h1 &= kMask;
    h3 += h2 >> 26;
    h2 &= kMask;
    h4 += h3 >> 26;
    h3 &= kMask;
    h0 += (h4 >> 26) * 5;
    h4 &= kMask;
    h1 += h0 >> 26;
    h0 &= kMask;
    uint64_t g0 = h0 + 5;
    uint64_t g1 = h1 + (g0 >> 26);
    g0 &= kMask;
    uint64_t g2 = h2 + (g1 >> 26);
    g1 &= kMask;
    uint64_t g3 = h3 + (g2 >> 26);
    g2 &= kMask;
    const uint64_t g4 = h4 + (g3 >> 26) - (uint64_t(1) << 26);
    g3 &= kMask;
    if (!(g4 >> 63)) { // h + 5 reached 2^130: h was at least p
        h0 = g0;
        h1 = g1;
        h2 = g2;
        h3 = g3;
        h4 = g4;
    }
    // Plus s, mod 2^128.
    const uint32_t w[4] = {uint32_t(h0 | (h1 << 26)), uint32_t((h1 >> 6) | (h2 << 20)),
                           uint32_t((h2 >> 12) | (h3 << 14)), uint32_t((h3 >> 18) | (h4 << 8))};
    Tag tag;
    uint64_t c = 0;
    for (size_t i = 0; i < 4; ++i) {
        c += uint64_t(w[i]) + le32(&key[16 + 4 * i]);
        putLe32(&tag[4 * i], uint32_t(c));
        c >>= 32;
    }
    return tag;
}

namespace {

// The data Poly1305 signs for the sealed box: the AAD and the ciphertext,
// each padded to 16, then their lengths.
Tag aeadTag(const Key &key, const Nonce &nonce, const uint8_t *aad, size_t aadSize, const uint8_t *cipher,
            size_t size) {
    const std::array<uint8_t, 64> first = chacha20Block(key, nonce, 0);
    Key oneTime;
    std::memcpy(oneTime.data(), first.data(), 32);
    std::vector<uint8_t> mac;
    mac.reserve(aadSize + size + 48);
    mac.insert(mac.end(), aad, aad + aadSize);
    mac.resize((mac.size() + 15) / 16 * 16, 0);
    mac.insert(mac.end(), cipher, cipher + size);
    mac.resize((mac.size() + 15) / 16 * 16, 0);
    for (const uint64_t n : {uint64_t(aadSize), uint64_t(size)})
        for (int i = 0; i < 8; ++i)
            mac.push_back(uint8_t(n >> (8 * i)));
    return poly1305(oneTime, mac.data(), mac.size());
}

} // namespace

std::vector<uint8_t> seal(const Key &key, const Nonce &nonce, const uint8_t *aad, size_t aadSize, const uint8_t *plain,
                          size_t size) {
    std::vector<uint8_t> out(plain, plain + size);
    chacha20(key, nonce, 1, out.data(), out.size());
    const Tag tag = aeadTag(key, nonce, aad, aadSize, out.data(), out.size());
    out.insert(out.end(), tag.begin(), tag.end());
    return out;
}

bool open(const Key &key, const Nonce &nonce, const uint8_t *aad, size_t aadSize, const uint8_t *sealed, size_t size,
          std::vector<uint8_t> &plain) {
    if (size < 16)
        return false;
    const size_t n = size - 16;
    const Tag tag = aeadTag(key, nonce, aad, aadSize, sealed, n);
    uint8_t diff = 0; // compared in full, whatever differs first
    for (size_t i = 0; i < 16; ++i)
        diff |= uint8_t(tag[i] ^ sealed[n + i]);
    if (diff)
        return false;
    plain.assign(sealed, sealed + n);
    chacha20(key, nonce, 1, plain.data(), plain.size());
    return true;
}

namespace {

// --- SHA-256 ----------------------------------------------------------------
constexpr std::array<uint32_t, 64> kShaConstants = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

void addShaBlock(std::array<uint32_t, 8> &hash, const uint8_t *block) {
    std::array<uint32_t, 64> w;
    for (size_t i = 0; i < 16; ++i)
        w[i] = readBE32(block + 4 * i);
    for (size_t i = 16; i < 64; ++i) {
        const uint32_t s0 = std::rotr(w[i - 15], 7) ^ std::rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const uint32_t s1 = std::rotr(w[i - 2], 17) ^ std::rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    auto [a, b, c, d, e, f, g, h] = hash;
    for (size_t i = 0; i < 64; ++i) {
        const uint32_t s1 = std::rotr(e, 6) ^ std::rotr(e, 11) ^ std::rotr(e, 25);
        const uint32_t t1 = h + s1 + ((e & f) ^ (~e & g)) + kShaConstants[i] + w[i];
        const uint32_t s0 = std::rotr(a, 2) ^ std::rotr(a, 13) ^ std::rotr(a, 22);
        const uint32_t t2 = s0 + ((a & b) ^ (a & c) ^ (b & c));
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    const std::array<uint32_t, 8> after = {a, b, c, d, e, f, g, h};
    for (size_t i = 0; i < 8; ++i)
        hash[i] += after[i];
}

} // namespace

Key sha256(const uint8_t *data, size_t size) {
    std::array<uint32_t, 8> hash = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    size_t at = 0;
    for (; size - at >= 64; at += 64)
        addShaBlock(hash, data + at);
    // What's left, a bit set after it, and the size in bits at the end of a block.
    std::array<uint8_t, 128> last{};
    const size_t left = size - at;
    std::copy_n(data + at, left, last.begin());
    last[left] = 0x80;
    const size_t end = left + 9 <= 64 ? 64 : 128;
    writeBE32(&last[end - 8], uint32_t(uint64_t(size) >> 29));
    writeBE32(&last[end - 4], uint32_t(uint64_t(size) << 3));
    for (size_t i = 0; i < end; i += 64)
        addShaBlock(hash, &last[i]);
    Key digest;
    for (size_t i = 0; i < 8; ++i)
        writeBE32(&digest[4 * i], hash[i]);
    return digest;
}

namespace {

// --- AES-256 ----------------------------------------------------------------
// The block is four columns of four bytes, each held as a word with the top
// byte first. A round's steps on a column are looked up together: what each
// byte turns into, times what the mixing makes of it in each of the four.

constexpr uint8_t timesTwo(uint8_t a) {
    return uint8_t(a << 1 ^ (a & 0x80 ? 0x1b : 0));
}

/** The product in AES's field of 256 numbers. */
constexpr uint8_t times(uint8_t a, uint8_t b) {
    uint8_t product = 0;
    for (; b; b >>= 1, a = timesTwo(a))
        if (b & 1)
            product ^= a;
    return product;
}

/** A byte times each of four numbers, given as a word. */
constexpr uint32_t timesEach(uint8_t a, uint32_t by) {
    return uint32_t(times(a, uint8_t(by >> 24))) << 24 | uint32_t(times(a, uint8_t(by >> 16))) << 16 |
           uint32_t(times(a, uint8_t(by >> 8))) << 8 | times(a, uint8_t(by));
}

constexpr uint32_t kMix = 0x02010103;
constexpr uint32_t kUnmix = 0x0e090d0b;

/** What a byte turns into, alone and mixed; one table each way. */
struct AesTable {
    std::array<uint8_t, 256> bytes{};
    std::array<uint32_t, 256> mixed{};
};

struct AesTables {
    AesTable encrypt;
    AesTable decrypt;

    constexpr AesTables() {
        set(0, 0);
        // Every other number is a power of 3, and its inverse that of 0xf6.
        uint8_t power = 1;
        uint8_t inverse = 1;
        for (int i = 0; i < 255; ++i) {
            set(power, inverse);
            power = times(power, 3);
            inverse = times(inverse, 0xf6);
        }
    }

private:
    constexpr void set(uint8_t from, uint8_t inverse) {
        const auto to = uint8_t(inverse ^ std::rotl(inverse, 1) ^ std::rotl(inverse, 2) ^ std::rotl(inverse, 3) ^
                                std::rotl(inverse, 4) ^ 0x63);
        encrypt.bytes[from] = to;
        encrypt.mixed[from] = timesEach(to, kMix);
        decrypt.bytes[to] = from;
        decrypt.mixed[to] = timesEach(from, kUnmix);
    }
};

constexpr AesTables kAes;

using Columns = std::array<uint32_t, 4>;
constexpr size_t kAesRounds = 14;
using RoundKeys = std::array<Columns, kAesRounds + 1>;

constexpr uint8_t byteOf(uint32_t word, size_t i) {
    return uint8_t(word >> (24 - 8 * i));
}

uint32_t substituteEach(uint32_t word) {
    uint32_t out = 0;
    for (size_t i = 0; i < 4; ++i)
        out = out << 8 | kAes.encrypt.bytes[byteOf(word, i)];
    return out;
}

RoundKeys encryptingKeys(const Key &key) {
    std::array<uint32_t, 4 * (kAesRounds + 1)> words;
    for (size_t i = 0; i < 8; ++i)
        words[i] = readBE32(&key[4 * i]);
    uint8_t constant = 1;
    for (size_t i = 8; i < words.size(); ++i) {
        uint32_t word = words[i - 1];
        if (i % 8 == 0) {
            word = substituteEach(std::rotl(word, 8)) ^ uint32_t(constant) << 24;
            constant = timesTwo(constant);
        } else if (i % 8 == 4) {
            word = substituteEach(word);
        }
        words[i] = words[i - 8] ^ word;
    }
    RoundKeys keys;
    for (size_t i = 0; i < words.size(); ++i)
        keys[i / 4][i % 4] = words[i];
    return keys;
}

/** The same, for the rounds the other way (FIPS 197, section 5.3.5). */
RoundKeys decryptingKeys(const Key &key) {
    RoundKeys keys = encryptingKeys(key);
    std::reverse(keys.begin(), keys.end());
    for (size_t round = 1; round < kAesRounds; ++round)
        for (uint32_t &column : keys[round]) {
            uint32_t unmixed = 0;
            for (size_t i = 0; i < 4; ++i)
                unmixed ^= std::rotr(timesEach(byteOf(column, i), kUnmix), int(8 * i));
            column = unmixed;
        }
    return keys;
}

/**
 * One block, either way: a column's byte `i` comes from the column `i`
 * times `step` further on, which is 1 to encrypt and 3 (or 1 back) to
 * decrypt.
 */
void applyAes(const RoundKeys &keys, const AesTable &table, size_t step, uint8_t *block) {
    Columns columns;
    for (size_t c = 0; c < 4; ++c)
        columns[c] = readBE32(block + 4 * c) ^ keys[0][c];
    for (size_t round = 1; round < kAesRounds; ++round) {
        Columns next = keys[round];
        for (size_t c = 0; c < 4; ++c)
            for (size_t i = 0; i < 4; ++i)
                next[c] ^= std::rotr(table.mixed[byteOf(columns[(c + i * step) % 4], i)], int(8 * i));
        columns = next;
    }
    for (size_t c = 0; c < 4; ++c) {
        uint32_t last = 0;
        for (size_t i = 0; i < 4; ++i)
            last = last << 8 | table.bytes[byteOf(columns[(c + i * step) % 4], i)];
        writeBE32(block + 4 * c, last ^ keys[kAesRounds][c]);
    }
}

} // namespace

bool encryptAes256Cbc(const Key &key, const Block &start, uint8_t *data, size_t size) {
    if (size % 16 != 0)
        return false;
    const RoundKeys keys = encryptingKeys(key);
    const uint8_t *before = start.data();
    for (size_t at = 0; at < size; at += 16) {
        for (size_t i = 0; i < 16; ++i)
            data[at + i] ^= before[i];
        applyAes(keys, kAes.encrypt, 1, data + at);
        before = data + at;
    }
    return true;
}

bool decryptAes256Cbc(const Key &key, const Block &start, uint8_t *data, size_t size) {
    if (size % 16 != 0)
        return false;
    const RoundKeys keys = decryptingKeys(key);
    Block before = start;
    for (size_t at = 0; at < size; at += 16) {
        Block sealed;
        std::copy_n(data + at, 16, sealed.begin());
        applyAes(keys, kAes.decrypt, 3, data + at);
        for (size_t i = 0; i < 16; ++i)
            data[at + i] ^= before[i];
        before = sealed;
    }
    return true;
}

} // namespace reluva::crypto
