/*
 * JunoCash P2Pool - Utilities Implementation
 */

#include "util.h"
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <cstring>

namespace p2pool {

std::string Hash::to_string() const {
    return util::hash_to_hex(*this);
}

Hash Hash::from_string(const std::string& hex) {
    return util::hex_to_hash(hex);
}

Hash Hash::zero() {
    return Hash();
}

Difficulty& Difficulty::operator+=(const Difficulty& other) {
    uint64_t old_low = low;
    low += other.low;
    high += other.high;

    // Handle overflow
    if (low < old_low) {
        high++;
    }

    return *this;
}

std::string Difficulty::to_string() const {
    std::ostringstream oss;
    if (high > 0) {
        oss << high << std::setfill('0') << std::setw(16) << low;
    } else {
        oss << low;
    }
    return oss.str();
}

namespace util {

std::vector<uint8_t> hex_to_bytes(const std::string& hex) {
    if (hex.length() % 2 != 0) {
        throw P2PoolException("Invalid hex string length");
    }

    std::vector<uint8_t> bytes;
    bytes.reserve(hex.length() / 2);

    for (size_t i = 0; i < hex.length(); i += 2) {
        std::string byte_str = hex.substr(i, 2);
        uint8_t byte = static_cast<uint8_t>(std::stoul(byte_str, nullptr, 16));
        bytes.push_back(byte);
    }

    return bytes;
}

std::string bytes_to_hex(const uint8_t* data, size_t len) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');

    for (size_t i = 0; i < len; ++i) {
        oss << std::setw(2) << static_cast<unsigned int>(data[i]);
    }

    return oss.str();
}

std::string bytes_to_hex(const std::vector<uint8_t>& data) {
    return bytes_to_hex(data.data(), data.size());
}

Hash hex_to_hash(const std::string& hex) {
    Hash hash;

    if (hex.length() != 64) {
        throw P2PoolException("Invalid hash hex string length: " + std::to_string(hex.length()));
    }

    auto bytes = hex_to_bytes(hex);
    std::copy(bytes.begin(), bytes.end(), hash.data.begin());

    return hash;
}

std::string hash_to_hex(const Hash& hash) {
    return bytes_to_hex(hash.data.data(), hash.data.size());
}

void reverse_bytes(uint8_t* data, size_t len) {
    std::reverse(data, data + len);
}

} // namespace util

} // namespace p2pool
