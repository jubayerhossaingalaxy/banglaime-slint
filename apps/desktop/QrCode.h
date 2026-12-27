// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Suborno IME Authors

#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace suborno::app::qr {

// Compact ISO/IEC 18004 QR Code Version 2-L (25x25) encoder with GF(256) Reed-Solomon ECC
class QrVersion2Encoder {
public:
  static constexpr int kSize = 25;

  static std::array<uint8_t, kSize * kSize> Encode(const std::string &payload) {
    // Version 2-L capacity: 34 data codewords, 10 ECC codewords
    std::vector<uint8_t> bits;
    auto pushBits = [&](uint32_t val, int count) {
      for (int i = count - 1; i >= 0; --i) {
        bits.push_back(static_cast<uint8_t>((val >> i) & 1U));
      }
    };

    const size_t len = std::min<size_t>(payload.size(), 32);
    pushBits(0x4U, 4); // Byte mode
    pushBits(static_cast<uint32_t>(len), 8);
    for (size_t i = 0; i < len; ++i) {
      pushBits(static_cast<uint8_t>(payload[i]), 8);
    }
    const size_t totalDataBits = 34 * 8;
    const size_t term = std::min<size_t>(4, totalDataBits - bits.size());
    pushBits(0, static_cast<int>(term));
    while (bits.size() % 8 != 0)
      bits.push_back(0);

    std::vector<uint8_t> codewords(34, 0);
    for (size_t i = 0; i < bits.size() / 8; ++i) {
      uint8_t b = 0;
      for (int k = 0; k < 8; ++k) {
        b = static_cast<uint8_t>((b << 1) | bits[i * 8 + static_cast<size_t>(k)]);
      }
      codewords[i] = b;
    }
    const uint8_t pads[2] = {0xEC, 0x11};
    size_t padIdx = 0;
    for (size_t i = bits.size() / 8; i < 34; ++i) {
      codewords[i] = pads[padIdx++ & 1U];
    }

    // GF(256) RS ECC with 10 error-correction codewords (poly 0x11D)
    const uint8_t gen[11] = {1, 216, 194, 159, 111, 199, 94, 95, 113, 157, 193};
    std::array<uint8_t, 10> ecc{};
    auto gfMul = [](uint8_t a, uint8_t b) -> uint8_t {
      uint8_t res = 0;
      for (int i = 0; i < 8; ++i) {
        if (b & 1U)
          res ^= a;
        const bool hi = (a & 0x80U) != 0;
        a <<= 1;
        if (hi)
          a ^= 0x1DU;
        b >>= 1;
      }
      return res;
    };
    for (uint8_t d : codewords) {
      const uint8_t factor = static_cast<uint8_t>(d ^ ecc[0]);
      for (int i = 0; i < 9; ++i)
        ecc[static_cast<size_t>(i)] = ecc[static_cast<size_t>(i + 1)];
      ecc[9] = 0;
      for (int i = 0; i < 10; ++i) {
        ecc[static_cast<size_t>(i)] ^= gfMul(gen[i + 1], factor);
      }
    }
    for (uint8_t e : ecc)
      codewords.push_back(e);

    // Populate base function patterns
    std::array<uint8_t, kSize * kSize> mod{};
    std::array<uint8_t, kSize * kSize> isFunc{};
    auto setFunc = [&](int x, int y, bool dark) {
      if (x >= 0 && x < kSize && y >= 0 && y < kSize) {
        mod[static_cast<size_t>(y * kSize + x)] = dark ? 1 : 0;
        isFunc[static_cast<size_t>(y * kSize + x)] = 1;
      }
    };
    auto drawFinder = [&](int ox, int oy) {
      for (int dy = -1; dy <= 7; ++dy) {
        for (int dx = -1; dx <= 7; ++dx) {
          const bool sep = (dx == -1 || dx == 7 || dy == -1 || dy == 7);
          const bool border = (dx == 0 || dx == 6 || dy == 0 || dy == 6);
          const bool center = (dx >= 2 && dx <= 4 && dy >= 2 && dy <= 4);
          setFunc(ox + dx, oy + dy, !sep && (border || center));
        }
      }
    };
    drawFinder(0, 0);
    drawFinder(kSize - 7, 0);
    drawFinder(0, kSize - 7);

    // Alignment pattern at (18, 18) for Version 2
    for (int dy = -2; dy <= 2; ++dy) {
      for (int dx = -2; dx <= 2; ++dx) {
        const bool dark = (std::max(std::abs(dx), std::abs(dy)) != 1);
        setFunc(18 + dx, 18 + dy, dark);
      }
    }

    // Timing patterns
    for (int i = 8; i < kSize - 8; ++i) {
      setFunc(i, 6, (i % 2) == 0);
      setFunc(6, i, (i % 2) == 0);
    }
    setFunc(8, kSize - 8, true);

    // Format info placeholders (will be filled with mask 0, ECL L = 01 -> 0x77C4)
    auto applyFormat = [&](uint16_t fmt) {
      for (int i = 0; i <= 5; ++i)
        setFunc(8, i, ((fmt >> i) & 1U) != 0);
      setFunc(8, 7, ((fmt >> 6) & 1U) != 0);
      setFunc(8, 8, ((fmt >> 7) & 1U) != 0);
      setFunc(7, 8, ((fmt >> 8) & 1U) != 0);
      for (int i = 9; i < 15; ++i)
        setFunc(14 - i, 8, ((fmt >> i) & 1U) != 0);

      for (int i = 0; i <= 7; ++i)
        setFunc(kSize - 1 - i, 8, ((fmt >> i) & 1U) != 0);
      for (int i = 8; i < 15; ++i)
        setFunc(8, kSize - 15 + i, ((fmt >> i) & 1U) != 0);
    };
    applyFormat(0x77C4U); // ECL L (01), Mask 0 (000) -> BCH + XOR 0x5412 = 0x77C4

    // Zigzag placement with Mask 0: ((x + y) % 2 == 0)
    size_t bitIdx = 0;
    for (int right = kSize - 1; right >= 1; right -= 2) {
      if (right == 6)
        right = 5;
      for (int vert = 0; vert < kSize; ++vert) {
        for (int j = 0; j < 2; ++j) {
          const int x = right - j;
          const bool upward = (((right + 1) & 2) == 0);
          const int y = upward ? (kSize - 1 - vert) : vert;
          if (!isFunc[static_cast<size_t>(y * kSize + x)]) {
            bool bit = false;
            if (bitIdx < codewords.size() * 8) {
              bit = ((codewords[bitIdx / 8] >> (7 - (bitIdx % 8))) & 1U) != 0;
              ++bitIdx;
            }
            if (((x + y) % 2) == 0)
              bit = !bit;
            mod[static_cast<size_t>(y * kSize + x)] = bit ? 1 : 0;
          }
        }
      }
    }
    return mod;
  }
};

} // namespace suborno::app::qr
