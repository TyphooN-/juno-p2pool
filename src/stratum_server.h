/*
 * JunoCash P2Pool - Stratum Server
 *
 * Stratum mining protocol server for external miners
 * Implements stratum v1 protocol
 */

#pragma once

#include "common.h"
#include "block_template.h"
#include <string>
#include <memory>
#include <functional>
#include <uv.h>

namespace p2pool {

/**
 * Connected miner client
 */
struct StratumClient {
    uv_tcp_t* socket;
    std::string worker_name;
    std::string client_ip;
    uint64_t last_activity;
    bool subscribed;
    bool authorized;
    uint32_t difficulty;
    uint64_t shares_submitted;
    uint64_t shares_accepted;
};

/**
 * Stratum job (mining work)
 */
struct StratumJob {
    std::string job_id;
    BlockTemplate block_template;
    uint64_t target_difficulty;
    uint64_t created_at;
};

/**
 * Callback for when a valid share is found
 */
using ShareCallback = std::function<void(
    const std::string& worker,
    const std::string& job_id,
    const std::string& nonce_hex,
    const std::string& result_hex
)>;

/**
 * Stratum mining server
 */
class StratumServer {
public:
    StratumServer(const std::string& bind_address, uint16_t port);
    ~StratumServer();

    /**
     * Start server
     */
    bool start();

    /**
     * Stop server
     */
    void stop();

    /**
     * Broadcast new job to all miners
     */
    void broadcast_job(const StratumJob& job);

    /**
     * Set callback for share submission
     */
    void set_share_callback(ShareCallback callback);

    /**
     * Get connected miner count
     */
    size_t get_miner_count() const;

    /**
     * Get total hashrate estimate
     */
    double get_hashrate() const;

    /**
     * Handle new connection (public for libuv callback)
     */
    void handle_connection(uv_tcp_t* client);

private:
    std::string bind_address_;
    uint16_t port_;
    uv_loop_t* loop_;
    uv_tcp_t server_;
    bool running_;

    std::vector<std::unique_ptr<StratumClient>> clients_;
    std::map<std::string, StratumJob> active_jobs_;
    ShareCallback share_callback_;

    /**
     * Handle client data
     */
    void handle_data(StratumClient* client, const char* data, ssize_t len);

    /**
     * Process stratum message
     */
    void process_message(StratumClient* client, const std::string& message);

    /**
     * Handle mining.subscribe
     */
    void handle_subscribe(StratumClient* client, const json& params, const json& id);

    /**
     * Handle mining.authorize
     */
    void handle_authorize(StratumClient* client, const json& params, const json& id);

    /**
     * Handle mining.submit
     */
    void handle_submit(StratumClient* client, const json& params, const json& id);

    /**
     * Send job to client
     */
    void send_job(StratumClient* client, const StratumJob& job);

    /**
     * Send response to client
     */
    void send_response(StratumClient* client, const json& response);

    /**
     * Disconnect client
     */
    void disconnect_client(StratumClient* client);

    /**
     * Calculate difficulty from target
     */
    uint32_t calculate_difficulty(const std::string& target_hex) const;
};

} // namespace p2pool
