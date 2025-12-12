/*
 * JunoCash P2Pool - P2P Network
 *
 * Peer-to-peer network for propagating shares between P2Pool nodes
 * Based on Monero P2Pool's P2P protocol
 */

#pragma once

#include "common.h"
#include "sidechain.h"
#include <string>
#include <vector>
#include <memory>
#include <functional>
#include <uv.h>

namespace p2pool {

/**
 * P2P message types
 */
enum class P2PMessageType : uint8_t {
    HANDSHAKE = 0,
    SHARE_ANNOUNCE = 1,
    SHARE_REQUEST = 2,
    SHARE_RESPONSE = 3,
    PEER_LIST_REQUEST = 4,
    PEER_LIST_RESPONSE = 5,
    PING = 6,
    PONG = 7
};

/**
 * Peer connection
 */
struct Peer {
    std::string address;
    uint16_t port;
    uv_tcp_t* socket;
    bool connected;
    bool handshake_complete;
    uint64_t last_activity;
    uint64_t peer_id;

    // Stats
    uint64_t shares_received;
    uint64_t shares_sent;
    uint64_t bytes_received;
    uint64_t bytes_sent;
};

/**
 * P2P message
 */
struct P2PMessage {
    P2PMessageType type;
    std::vector<uint8_t> payload;

    /**
     * Serialize message to bytes
     */
    std::vector<uint8_t> serialize() const;

    /**
     * Deserialize message from bytes
     */
    static std::optional<P2PMessage> deserialize(const uint8_t* data, size_t len);
};

/**
 * Callback for received shares
 */
using ShareReceivedCallback = std::function<void(const Share& share)>;

/**
 * P2P network manager
 */
class P2PServer {
public:
    P2PServer(uint16_t listen_port);
    ~P2PServer();

    /**
     * Start P2P server
     */
    bool start();

    /**
     * Stop P2P server
     */
    void stop();

    /**
     * Add seed peer
     */
    void add_seed_peer(const std::string& address, uint16_t port);

    /**
     * Connect to peer
     */
    bool connect_to_peer(const std::string& address, uint16_t port);

    /**
     * Broadcast share to all peers
     */
    void broadcast_share(const Share& share);

    /**
     * Set callback for received shares
     */
    void set_share_callback(ShareReceivedCallback callback);

    /**
     * Get connected peer count
     */
    size_t get_peer_count() const;

    /**
     * Get peer list
     */
    std::vector<std::string> get_peer_list() const;

private:
    uint16_t listen_port_;
    uv_loop_t* loop_;
    uv_tcp_t server_;
    bool running_;

    std::vector<std::unique_ptr<Peer>> peers_;
    std::vector<std::pair<std::string, uint16_t>> seed_peers_;
    ShareReceivedCallback share_callback_;

    uint64_t my_peer_id_;

    /**
     * Handle new incoming connection
     */
    void handle_connection(uv_tcp_t* client);

    /**
     * Handle data from peer
     */
    void handle_peer_data(Peer* peer, const uint8_t* data, size_t len);

    /**
     * Process P2P message
     */
    void process_message(Peer* peer, const P2PMessage& message);

    /**
     * Handle handshake message
     */
    void handle_handshake(Peer* peer, const std::vector<uint8_t>& payload);

    /**
     * Handle share announce
     */
    void handle_share_announce(Peer* peer, const std::vector<uint8_t>& payload);

    /**
     * Handle share request
     */
    void handle_share_request(Peer* peer, const std::vector<uint8_t>& payload);

    /**
     * Handle peer list request
     */
    void handle_peer_list_request(Peer* peer);

    /**
     * Send handshake to peer
     */
    void send_handshake(Peer* peer);

    /**
     * Send message to peer
     */
    void send_message(Peer* peer, const P2PMessage& message);

    /**
     * Disconnect peer
     */
    void disconnect_peer(Peer* peer);

    /**
     * Generate random peer ID
     */
    static uint64_t generate_peer_id();
};

} // namespace p2pool
