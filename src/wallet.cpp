/*
 * JunoCash P2Pool - Wallet Address Implementation
 */

#include "wallet.h"
#include <algorithm>
#include <cctype>

namespace p2pool {

bool UnifiedAddress::is_valid() const {
    if (address.empty()) {
        return false;
    }

    // Check prefix (C++17 compatible)
    if (address.compare(0, 2, "j1") != 0 && address.compare(0, 6, "jtest1") != 0) {
        return false;
    }

    // Verify Bech32m encoding
    auto decoded = bech32m::decode(address);
    if (!decoded.has_value()) {
        return false;
    }

    return true;
}

std::optional<UnifiedAddress> UnifiedAddress::from_string(const std::string& addr) {
    UnifiedAddress result;
    result.address = addr;
    result.is_testnet = (addr.compare(0, 6, "jtest1") == 0);

    if (!result.is_valid()) {
        return std::nullopt;
    }

    return result;
}

namespace bech32m {

// Bech32m character set
static const char* CHARSET = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";

// Generator values for Bech32m
static const uint32_t BECH32M_CONST = 0x2bc830a3;

/**
 * Polymod step for checksum
 */
static uint32_t polymod_step(uint32_t pre) {
    uint8_t b = pre >> 25;
    return ((pre & 0x1FFFFFF) << 5) ^
        (-((b >> 0) & 1) & 0x3b6a57b2UL) ^
        (-((b >> 1) & 1) & 0x26508e6dUL) ^
        (-((b >> 2) & 1) & 0x1ea119faUL) ^
        (-((b >> 3) & 1) & 0x3d4233ddUL) ^
        (-((b >> 4) & 1) & 0x2a1462b3UL);
}

/**
 * Calculate Bech32m checksum
 */
static uint32_t polymod(const std::string& hrp, const std::vector<uint8_t>& values) {
    uint32_t chk = 1;

    // Process HRP
    for (char c : hrp) {
        chk = polymod_step(chk) ^ (c >> 5);
    }
    chk = polymod_step(chk);
    for (char c : hrp) {
        chk = polymod_step(chk) ^ (c & 0x1f);
    }

    // Process data
    for (uint8_t v : values) {
        chk = polymod_step(chk) ^ v;
    }

    return chk;
}

bool verify_checksum(const std::string& hrp, const std::vector<uint8_t>& data) {
    return polymod(hrp, data) == BECH32M_CONST;
}

std::optional<std::pair<std::string, std::vector<uint8_t>>>
decode(const std::string& str) {
    // Find separator (last '1' character)
    size_t pos = str.rfind('1');
    if (pos == std::string::npos || pos == 0 || pos + 7 > str.length()) {
        return std::nullopt;
    }

    std::string hrp = str.substr(0, pos);
    std::string data_part = str.substr(pos + 1);

    // Validate characters
    for (char c : str) {
        if (c < 33 || c > 126) {
            return std::nullopt;
        }
    }

    // Decode data part
    std::vector<uint8_t> data;
    data.reserve(data_part.length());

    for (char c : data_part) {
        // Convert to lowercase
        c = std::tolower(c);

        // Find in charset
        const char* p = std::strchr(CHARSET, c);
        if (!p) {
            return std::nullopt;
        }

        data.push_back(static_cast<uint8_t>(p - CHARSET));
    }

    // Verify checksum
    if (!verify_checksum(hrp, data)) {
        return std::nullopt;
    }

    // Remove checksum (last 6 characters)
    data.resize(data.size() - 6);

    return std::make_pair(hrp, data);
}

std::string encode(const std::string& hrp, const std::vector<uint8_t>& data) {
    // Create data with checksum placeholder
    std::vector<uint8_t> values = data;
    values.resize(values.size() + 6, 0);

    // Calculate checksum
    uint32_t mod = polymod(hrp, values) ^ BECH32M_CONST;

    // Fill in checksum
    for (size_t i = 0; i < 6; ++i) {
        values[data.size() + i] = (mod >> (5 * (5 - i))) & 0x1f;
    }

    // Encode result
    std::string result = hrp + '1';
    for (uint8_t v : values) {
        result += CHARSET[v];
    }

    return result;
}

} // namespace bech32m

} // namespace p2pool
