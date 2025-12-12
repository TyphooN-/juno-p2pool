/*
 * JunoCash P2Pool - Wallet Address Handling
 *
 * Handles JunoCash unified addresses (Bech32m format)
 * Format: j1... (mainnet) or jtest1... (testnet)
 */

#pragma once

#include "common.h"
#include <string>
#include <vector>
#include <optional>

namespace p2pool {

/**
 * JunoCash unified address
 */
struct UnifiedAddress {
    std::string address;        // Full Bech32m encoded address
    bool is_testnet;            // true if testnet address

    /**
     * Validate address format
     */
    bool is_valid() const;

    /**
     * Parse address from string
     */
    static std::optional<UnifiedAddress> from_string(const std::string& addr);

    /**
     * Get address string
     */
    std::string to_string() const { return address; }
};

/**
 * Bech32m codec for JunoCash addresses
 */
namespace bech32m {

    /**
     * Decode Bech32m encoded string
     * Returns (hrp, data) or nullopt on failure
     */
    std::optional<std::pair<std::string, std::vector<uint8_t>>>
        decode(const std::string& str);

    /**
     * Encode data to Bech32m string
     */
    std::string encode(const std::string& hrp, const std::vector<uint8_t>& data);

    /**
     * Verify checksum
     */
    bool verify_checksum(const std::string& hrp, const std::vector<uint8_t>& data);

} // namespace bech32m

} // namespace p2pool
