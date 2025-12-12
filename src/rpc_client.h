/*
 * JunoCash P2Pool - RPC Client
 * Copyright (c) 2025 JunoCash P2Pool Contributors
 *
 * RPC client for communicating with junocashd daemon
 * Uses JSON-RPC 1.0 protocol
 */

#pragma once

#include "common.h"
#include <nlohmann/json.hpp>
#include <string>
#include <vector>
#include <functional>
#include <memory>

namespace p2pool {

using json = nlohmann::json;

// Miner data from getminerdata RPC
struct MinerData {
    uint32_t version;
    uint64_t height;
    Hash prev_hash;
    uint64_t randomx_seed_height;
    Hash randomx_seed_hash;
    std::string bits;
    double difficulty;
    uint64_t median_time;
    std::vector<json> tx_backlog;

    // Helper to get difficulty target
    Hash get_target() const;
};

// RPC client configuration
struct RPCConfig {
    std::string host;
    uint16_t port;
    std::string username;
    std::string password;
    uint32_t timeout_seconds;
    bool use_ssl;

    RPCConfig()
        : host("127.0.0.1")
        , port(8232)
        , username("user")
        , password("pass")
        , timeout_seconds(30)
        , use_ssl(false)
    {}
};

/**
 * JunoCash RPC Client
 *
 * Provides interface to junocashd daemon RPC methods:
 * - getminerdata: Get blockchain state for mining
 * - calc_pow: Calculate RandomX proof-of-work
 * - submitblock: Submit block to mainchain
 */
class RPCClient {
public:
    explicit RPCClient(const RPCConfig& config);
    ~RPCClient();

    // Prevent copying
    RPCClient(const RPCClient&) = delete;
    RPCClient& operator=(const RPCClient&) = delete;

    /**
     * Get miner data (blockchain state)
     * Calls: getminerdata
     */
    MinerData get_miner_data();

    /**
     * Calculate proof-of-work hash
     * Calls: calc_pow
     *
     * @param header_hex Block header as hex string
     * @param seed_hash RandomX seed hash
     * @return Proof-of-work hash
     */
    Hash calc_pow(const std::string& header_hex, const Hash& seed_hash);

    /**
     * Submit block to mainchain
     * Calls: submitblock
     *
     * @param block_hex Complete block as hex string
     * @return Empty string on success, error message on failure
     */
    std::string submit_block(const std::string& block_hex);

    /**
     * Test daemon connection
     * @return true if daemon is reachable and responsive
     */
    bool test_connection();

    /**
     * Get daemon info (for diagnostics)
     */
    json get_info();

private:
    /**
     * Make generic JSON-RPC call
     *
     * @param method RPC method name
     * @param params Parameters array
     * @return JSON result
     */
    json rpc_call(const std::string& method, const json& params = json::array());

    /**
     * Build RPC URL
     */
    std::string build_url() const;

    RPCConfig config_;
    uint64_t request_id_;
    std::unique_ptr<class CurlHandle> curl_;
};

} // namespace p2pool
