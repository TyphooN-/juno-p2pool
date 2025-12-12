/*
 * JunoCash P2Pool - Common Types and Utilities
 * Copyright (c) 2025 JunoCash P2Pool Contributors
 *
 * Based on Monero P2Pool architecture
 * Licensed under GPL-3.0
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <memory>
#include <optional>
#include <functional>
#include <chrono>
#include <stdexcept>
#include <cstring>

namespace p2pool {

// Network types
enum class NetworkType {
    Mainnet,
    Testnet,
    Regtest,
    Invalid
};

// Hash type (256-bit)
struct Hash {
    std::array<uint8_t, 32> data;

    Hash() { data.fill(0); }

    bool operator==(const Hash& other) const {
        return data == other.data;
    }

    bool operator!=(const Hash& other) const {
        return data != other.data;
    }

    bool operator<(const Hash& other) const {
        return data < other.data;
    }

    std::string to_string() const;
    static Hash from_string(const std::string& hex);
    static Hash zero();
};

// Difficulty type (256-bit)
struct Difficulty {
    uint64_t low;
    uint64_t high;

    Difficulty() : low(0), high(0) {}
    Difficulty(uint64_t l, uint64_t h = 0) : low(l), high(h) {}

    bool operator<(const Difficulty& other) const {
        if (high != other.high) return high < other.high;
        return low < other.low;
    }

    bool operator>(const Difficulty& other) const {
        return other < *this;
    }

    Difficulty& operator+=(const Difficulty& other);
    std::string to_string() const;
};

// Time utilities
using TimePoint = std::chrono::system_clock::time_point;
using Duration = std::chrono::seconds;

inline uint64_t current_timestamp() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

// P2Pool constants (from Monero P2Pool design)
namespace constants {
    constexpr size_t PPLNS_WINDOW = 2160;           // Shares in PPLNS window
    constexpr uint64_t UNCLE_PENALTY = 20;          // Uncle block penalty (%)
    constexpr uint64_t BLOCK_TIME = 75;             // JunoCash block time (seconds)
    constexpr uint64_t SIDECHAIN_BLOCK_TIME = 10;   // Target sidechain block time
    constexpr uint64_t MIN_DIFFICULTY = 100000;     // Minimum share difficulty
    constexpr size_t MAX_UNCLES = 3;                // Max uncles per block
}

// Error handling
class P2PoolException : public std::runtime_error {
public:
    explicit P2PoolException(const std::string& msg)
        : std::runtime_error(msg) {}
};

class RPCException : public P2PoolException {
public:
    explicit RPCException(const std::string& msg)
        : P2PoolException("RPC Error: " + msg) {}
};

class NetworkException : public P2PoolException {
public:
    explicit NetworkException(const std::string& msg)
        : P2PoolException("Network Error: " + msg) {}
};

// Logging levels
enum class LogLevel {
    Debug,
    Info,
    Warning,
    Error
};

} // namespace p2pool

// Hash function for Hash type to use with std::unordered_map
namespace std {
    template <>
    struct hash<p2pool::Hash> {
        size_t operator()(const p2pool::Hash& h) const noexcept {
            // Use first 8 bytes as hash
            size_t result;
            std::memcpy(&result, h.data.data(), sizeof(size_t));
            return result;
        }
    };
}
