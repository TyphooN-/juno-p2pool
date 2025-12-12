/*
 * JunoCash P2Pool - P2P Server Implementation
 */

#include "p2p_server.h"
#include "log.h"
#include <random>
#include <cstring>

namespace p2pool {

std::vector<uint8_t> P2PMessage::serialize() const {
    std::vector<uint8_t> result;

    // Format: [type:1][payload_len:4][payload:N]
    result.push_back(static_cast<uint8_t>(type));

    uint32_t len = static_cast<uint32_t>(payload.size());
    result.push_back((len >> 24) & 0xFF);
    result.push_back((len >> 16) & 0xFF);
    result.push_back((len >> 8) & 0xFF);
    result.push_back(len & 0xFF);

    result.insert(result.end(), payload.begin(), payload.end());

    return result;
}

std::optional<P2PMessage> P2PMessage::deserialize(const uint8_t* data, size_t len) {
    if (len < 5) {
        return std::nullopt;
    }

    P2PMessage msg;
    msg.type = static_cast<P2PMessageType>(data[0]);

    uint32_t payload_len = (data[1] << 24) | (data[2] << 16) | (data[3] << 8) | data[4];

    if (len < 5 + payload_len) {
        return std::nullopt;
    }

    msg.payload.assign(data + 5, data + 5 + payload_len);

    return msg;
}

P2PServer::P2PServer(uint16_t listen_port)
    : listen_port_(listen_port)
    , loop_(nullptr)
    , running_(false)
    , my_peer_id_(generate_peer_id()) {
}

P2PServer::~P2PServer() {
    stop();
}

bool P2PServer::start() {
    LOG_INFO("Starting P2P server on port " + std::to_string(listen_port_));

    // Create event loop
    loop_ = uv_default_loop();

    // Initialize TCP server
    uv_tcp_init(loop_, &server_);
    server_.data = this;

    // Bind to port
    struct sockaddr_in addr;
    uv_ip4_addr("0.0.0.0", listen_port_, &addr);

    int result = uv_tcp_bind(&server_, (const struct sockaddr*)&addr, 0);
    if (result != 0) {
        LOG_ERROR("Failed to bind P2P server: " + std::string(uv_strerror(result)));
        return false;
    }

    // Start listening
    result = uv_listen((uv_stream_t*)&server_, 128, nullptr);
    if (result != 0) {
        LOG_ERROR("Failed to listen on P2P server: " + std::string(uv_strerror(result)));
        return false;
    }

    running_ = true;

    // Connect to seed peers
    for (const auto& [address, port] : seed_peers_) {
        connect_to_peer(address, port);
    }

    LOG_INFO("P2P server started with peer ID: " + std::to_string(my_peer_id_));

    return true;
}

void P2PServer::stop() {
    if (!running_) {
        return;
    }

    LOG_INFO("Stopping P2P server");

    // Disconnect all peers
    for (auto& peer : peers_) {
        disconnect_peer(peer.get());
    }
    peers_.clear();

    // Close server
    uv_close((uv_handle_t*)&server_, nullptr);

    running_ = false;
    LOG_INFO("P2P server stopped");
}

void P2PServer::add_seed_peer(const std::string& address, uint16_t port) {
    seed_peers_.push_back({address, port});
    LOG_INFO("Added seed peer: " + address + ":" + std::to_string(port));
}

bool P2PServer::connect_to_peer(const std::string& address, uint16_t port) {
    LOG_INFO("Connecting to peer: " + address + ":" + std::to_string(port));

    // Create peer object
    auto peer = std::make_unique<Peer>();
    peer->address = address;
    peer->port = port;
    peer->connected = false;
    peer->handshake_complete = false;
    peer->last_activity = static_cast<uint64_t>(std::time(nullptr));
    peer->shares_received = 0;
    peer->shares_sent = 0;

    // TODO: Implement async connection
    // For now, just add to list
    peers_.push_back(std::move(peer));

    return true;
}

void P2PServer::broadcast_share(const Share& share) {
    LOG_INFO("Broadcasting share: " + share.block_id.to_string());

    // TODO: Serialize share to P2P message
    P2PMessage msg;
    msg.type = P2PMessageType::SHARE_ANNOUNCE;
    // msg.payload = serialize_share(share);

    // Send to all connected peers
    for (auto& peer : peers_) {
        if (peer->connected && peer->handshake_complete) {
            send_message(peer.get(), msg);
        }
    }
}

void P2PServer::set_share_callback(ShareReceivedCallback callback) {
    share_callback_ = callback;
}

size_t P2PServer::get_peer_count() const {
    return peers_.size();
}

std::vector<std::string> P2PServer::get_peer_list() const {
    std::vector<std::string> result;
    result.reserve(peers_.size());

    for (const auto& peer : peers_) {
        result.push_back(peer->address + ":" + std::to_string(peer->port));
    }

    return result;
}

void P2PServer::handle_connection(uv_tcp_t* client) {
    LOG_INFO("New P2P connection");

    // Create peer object
    auto peer = std::make_unique<Peer>();
    peer->socket = client;
    peer->connected = true;
    peer->handshake_complete = false;
    peer->last_activity = static_cast<uint64_t>(std::time(nullptr));

    client->data = peer.get();

    // Start reading
    // uv_read_start((uv_stream_t*)client, alloc_buffer, on_peer_data);

    peers_.push_back(std::move(peer));
}

void P2PServer::handle_peer_data(Peer* peer, const uint8_t* data, size_t len) {
    peer->last_activity = static_cast<uint64_t>(std::time(nullptr));
    peer->bytes_received += len;

    // TODO: Buffer partial messages
    auto message = P2PMessage::deserialize(data, len);
    if (message.has_value()) {
        process_message(peer, message.value());
    }
}

void P2PServer::process_message(Peer* peer, const P2PMessage& message) {
    switch (message.type) {
        case P2PMessageType::HANDSHAKE:
            handle_handshake(peer, message.payload);
            break;

        case P2PMessageType::SHARE_ANNOUNCE:
            handle_share_announce(peer, message.payload);
            break;

        case P2PMessageType::SHARE_REQUEST:
            handle_share_request(peer, message.payload);
            break;

        case P2PMessageType::PEER_LIST_REQUEST:
            handle_peer_list_request(peer);
            break;

        case P2PMessageType::PING:
            // Send pong
            {
                P2PMessage pong;
                pong.type = P2PMessageType::PONG;
                send_message(peer, pong);
            }
            break;

        default:
            LOG_WARNING("Unknown P2P message type");
            break;
    }
}

void P2PServer::handle_handshake(Peer* peer, const std::vector<uint8_t>& payload) {
    // TODO: Parse handshake payload
    // Should contain: peer_id, version, capabilities
    (void)payload;  // Suppress unused parameter warning

    peer->handshake_complete = true;
    LOG_INFO("Handshake complete with peer");

    // Send our handshake back
    send_handshake(peer);
}

void P2PServer::handle_share_announce(Peer* peer, const std::vector<uint8_t>& payload) {
    // TODO: Deserialize share from payload
    // For now, just log
    (void)payload;  // Suppress unused parameter warning
    LOG_INFO("Received share announcement from peer");

    peer->shares_received++;

    // Call share callback
    if (share_callback_) {
        // share_callback_(deserialized_share);
    }
}

void P2PServer::handle_share_request(Peer* peer, const std::vector<uint8_t>& payload) {
    // TODO: Parse requested share ID and send response
    (void)peer;     // Suppress unused parameter warning
    (void)payload;  // Suppress unused parameter warning
    LOG_DEBUG("Received share request from peer");
}

void P2PServer::handle_peer_list_request(Peer* peer) {
    LOG_DEBUG("Received peer list request");

    // TODO: Send peer list response
    P2PMessage response;
    response.type = P2PMessageType::PEER_LIST_RESPONSE;
    // Serialize peer list to payload

    send_message(peer, response);
}

void P2PServer::send_handshake(Peer* peer) {
    P2PMessage msg;
    msg.type = P2PMessageType::HANDSHAKE;

    // TODO: Serialize handshake data
    // For now, just send peer ID
    uint64_t peer_id = my_peer_id_;
    msg.payload.resize(8);
    std::memcpy(msg.payload.data(), &peer_id, 8);

    send_message(peer, msg);
}

void P2PServer::send_message(Peer* peer, const P2PMessage& message) {
    if (!peer->connected || !peer->socket) {
        return;
    }

    std::vector<uint8_t> data = message.serialize();
    peer->bytes_sent += data.size();

    // TODO: Actually send via uv_write
    // For now, just log
    LOG_DEBUG("Sending P2P message type " + std::to_string(static_cast<int>(message.type)));
}

void P2PServer::disconnect_peer(Peer* peer) {
    if (peer->socket) {
        uv_close((uv_handle_t*)peer->socket, nullptr);
        peer->socket = nullptr;
    }
    peer->connected = false;

    LOG_INFO("Disconnected from peer: " + peer->address);
}

uint64_t P2PServer::generate_peer_id() {
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<uint64_t> dis;
    return dis(gen);
}

} // namespace p2pool
