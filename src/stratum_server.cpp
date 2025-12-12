/*
 * JunoCash P2Pool - Stratum Server Implementation
 */

#include "stratum_server.h"
#include "log.h"
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace p2pool {

// libuv callbacks
static void on_new_connection(uv_stream_t* server, int status);
static void on_client_data(uv_stream_t* client, ssize_t nread, const uv_buf_t* buf);
static void alloc_buffer(uv_handle_t* handle, size_t suggested_size, uv_buf_t* buf);

StratumServer::StratumServer(const std::string& bind_address, uint16_t port)
    : bind_address_(bind_address)
    , port_(port)
    , loop_(nullptr)
    , running_(false) {
}

StratumServer::~StratumServer() {
    stop();
}

bool StratumServer::start() {
    LOG_INFO("Starting Stratum server on " + bind_address_ + ":" + std::to_string(port_));

    // Create event loop
    loop_ = uv_default_loop();

    // Initialize TCP server
    uv_tcp_init(loop_, &server_);
    server_.data = this;

    // Bind to address
    struct sockaddr_in addr;
    uv_ip4_addr(bind_address_.c_str(), port_, &addr);

    int result = uv_tcp_bind(&server_, (const struct sockaddr*)&addr, 0);
    if (result != 0) {
        LOG_ERROR("Failed to bind Stratum server: " + std::string(uv_strerror(result)));
        return false;
    }

    // Start listening
    result = uv_listen((uv_stream_t*)&server_, 128, on_new_connection);
    if (result != 0) {
        LOG_ERROR("Failed to listen on Stratum server: " + std::string(uv_strerror(result)));
        return false;
    }

    running_ = true;
    LOG_INFO("Stratum server started successfully");

    return true;
}

void StratumServer::stop() {
    if (!running_) {
        return;
    }

    LOG_INFO("Stopping Stratum server");

    // Disconnect all clients
    for (auto& client : clients_) {
        disconnect_client(client.get());
    }
    clients_.clear();

    // Close server
    uv_close((uv_handle_t*)&server_, nullptr);

    running_ = false;
    LOG_INFO("Stratum server stopped");
}

void StratumServer::broadcast_job(const StratumJob& job) {
    LOG_INFO("Broadcasting new job: " + job.job_id);

    // Store job
    active_jobs_[job.job_id] = job;

    // Send to all connected and authorized clients
    for (auto& client : clients_) {
        if (client->authorized) {
            send_job(client.get(), job);
        }
    }
}

void StratumServer::set_share_callback(ShareCallback callback) {
    share_callback_ = callback;
}

size_t StratumServer::get_miner_count() const {
    return clients_.size();
}

double StratumServer::get_hashrate() const {
    // TODO: Calculate based on share submissions
    return 0.0;
}

void StratumServer::handle_connection(uv_tcp_t* client) {
    LOG_INFO("New Stratum connection");

    // Create client object
    auto stratum_client = std::make_unique<StratumClient>();
    stratum_client->socket = client;
    stratum_client->subscribed = false;
    stratum_client->authorized = false;
    stratum_client->difficulty = 1;
    stratum_client->shares_submitted = 0;
    stratum_client->shares_accepted = 0;
    stratum_client->last_activity = static_cast<uint64_t>(std::time(nullptr));

    client->data = stratum_client.get();

    // Start reading from client
    uv_read_start((uv_stream_t*)client, alloc_buffer, on_client_data);

    clients_.push_back(std::move(stratum_client));
}

void StratumServer::handle_data(StratumClient* client, const char* data, ssize_t len) {
    // TODO: Buffer partial messages
    std::string message(data, len);

    client->last_activity = static_cast<uint64_t>(std::time(nullptr));

    // Process each line (stratum is line-based JSON-RPC)
    size_t pos = 0;
    while (pos < message.length()) {
        size_t end = message.find('\n', pos);
        if (end == std::string::npos) {
            break;
        }

        std::string line = message.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        if (!line.empty()) {
            process_message(client, line);
        }

        pos = end + 1;
    }
}

void StratumServer::process_message(StratumClient* client, const std::string& message) {
    try {
        json request = json::parse(message);

        std::string method = request.value("method", "");
        json params = request.value("params", json::array());
        json id = request.value("id", nullptr);

        if (method == "mining.subscribe") {
            handle_subscribe(client, params, id);
        }
        else if (method == "mining.authorize") {
            handle_authorize(client, params, id);
        }
        else if (method == "mining.submit") {
            handle_submit(client, params, id);
        }
        else {
            LOG_WARNING("Unknown Stratum method: " + method);
        }

    } catch (const std::exception& e) {
        LOG_WARNING("Failed to parse Stratum message: " + std::string(e.what()));
    }
}

void StratumServer::handle_subscribe(StratumClient* client, const json& params, const json& id) {
    (void)params;

    client->subscribed = true;

    json response = {
        {"id", id},
        {"result", json::array({
            json::array({"mining.notify", "subscription_id"}),
            "extranonce1",
            4  // extranonce2_size
        })},
        {"error", nullptr}
    };

    send_response(client, response);
    LOG_INFO("Client subscribed");
}

void StratumServer::handle_authorize(StratumClient* client, const json& params, const json& id) {
    if (params.size() < 1) {
        json response = {
            {"id", id},
            {"result", false},
            {"error", "Invalid params"}
        };
        send_response(client, response);
        return;
    }

    std::string worker = params[0];
    client->worker_name = worker;
    client->authorized = true;

    json response = {
        {"id", id},
        {"result", true},
        {"error", nullptr}
    };

    send_response(client, response);
    LOG_INFO("Client authorized: " + worker);
}

void StratumServer::handle_submit(StratumClient* client, const json& params, const json& id) {
    if (params.size() < 5) {
        json response = {
            {"id", id},
            {"result", false},
            {"error", "Invalid params"}
        };
        send_response(client, response);
        return;
    }

    std::string worker = params[0];
    std::string job_id = params[1];
    std::string extranonce2 = params[2];
    std::string ntime = params[3];
    std::string nonce = params[4];

    client->shares_submitted++;

    // TODO: Validate share
    bool valid = true;

    if (valid) {
        client->shares_accepted++;

        // Call share callback
        if (share_callback_) {
            share_callback_(worker, job_id, nonce, "result_hash");
        }

        json response = {
            {"id", id},
            {"result", true},
            {"error", nullptr}
        };
        send_response(client, response);

        LOG_INFO("Share accepted from " + worker);
    } else {
        json response = {
            {"id", id},
            {"result", false},
            {"error", "Invalid share"}
        };
        send_response(client, response);

        LOG_WARNING("Share rejected from " + worker);
    }
}

void StratumServer::send_job(StratumClient* client, const StratumJob& job) {
    json notification = {
        {"id", nullptr},
        {"method", "mining.notify"},
        {"params", json::array({
            job.job_id,
            "prevhash",
            "coinb1",
            "coinb2",
            json::array(),  // merkle branches
            "version",
            "nbits",
            "ntime",
            true  // clean_jobs
        })}
    };

    send_response(client, notification);
}

void StratumServer::send_response(StratumClient* client, const json& response) {
    std::string message = response.dump() + "\n";

    uv_buf_t buf = uv_buf_init(const_cast<char*>(message.c_str()), message.length());
    uv_write_t* req = new uv_write_t;

    uv_write(req, (uv_stream_t*)client->socket, &buf, 1, nullptr);
}

void StratumServer::disconnect_client(StratumClient* client) {
    if (client->socket) {
        uv_close((uv_handle_t*)client->socket, nullptr);
        client->socket = nullptr;
    }
}

uint32_t StratumServer::calculate_difficulty(const std::string& target_hex) const {
    // TODO: Implement difficulty calculation from target
    (void)target_hex;
    return 1;
}

// libuv callback implementations
static void on_new_connection(uv_stream_t* server, int status) {
    if (status < 0) {
        LOG_ERROR("New connection error: " + std::string(uv_strerror(status)));
        return;
    }

    StratumServer* stratum = static_cast<StratumServer*>(server->data);

    uv_tcp_t* client = new uv_tcp_t;
    uv_tcp_init(server->loop, client);

    if (uv_accept(server, (uv_stream_t*)client) == 0) {
        stratum->handle_connection(client);
    } else {
        uv_close((uv_handle_t*)client, nullptr);
    }
}

static void on_client_data(uv_stream_t* client, ssize_t nread, const uv_buf_t* buf) {
    StratumClient* stratum_client = static_cast<StratumClient*>(client->data);
    (void)stratum_client;  // Suppress unused variable warning

    if (nread > 0) {
        // TODO: Get StratumServer instance and call handle_data
        // For now, just log
        LOG_DEBUG("Received " + std::to_string(nread) + " bytes from client");
    } else if (nread < 0) {
        LOG_INFO("Client disconnected");
        uv_close((uv_handle_t*)client, nullptr);
    }

    if (buf->base) {
        free(buf->base);
    }
}

static void alloc_buffer(uv_handle_t* handle, size_t suggested_size, uv_buf_t* buf) {
    (void)handle;
    buf->base = (char*)malloc(suggested_size);
    buf->len = suggested_size;
}

} // namespace p2pool
