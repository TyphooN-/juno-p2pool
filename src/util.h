/*
 * JunoCash P2Pool - Utilities
 */

#pragma once

#include "common.h"
#include <string>
#include <vector>

namespace p2pool {

namespace util {

/**
 * Convert hex string to bytes
 */
std::vector<uint8_t> hex_to_bytes(const std::string& hex);

/**
 * Convert bytes to hex string
 */
std::string bytes_to_hex(const uint8_t* data, size_t len);
std::string bytes_to_hex(const std::vector<uint8_t>& data);

/**
 * Convert hex string to Hash
 */
Hash hex_to_hash(const std::string& hex);

/**
 * Convert Hash to hex string
 */
std::string hash_to_hex(const Hash& hash);

/**
 * Reverse byte order (for endianness conversion)
 */
void reverse_bytes(uint8_t* data, size_t len);

} // namespace util

} // namespace p2pool
