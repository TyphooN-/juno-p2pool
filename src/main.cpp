/*
 * JunoCash P2Pool - Main Entry Point
 * Copyright (c) 2025 JunoCash P2Pool Contributors
 *
 * Decentralized mining pool for JunoCash
 */

#include "common.h"
#include "log.h"
#include "rpc_client.h"
#include <iostream>
#include <csignal>
#include <atomic>
#include <thread>
#include <nlohmann/json.hpp>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cstring>

using namespace p2pool;
using json = nlohmann::json;

// Global shutdown flag
static std::atomic<bool> g_shutdown{false};

// Simple HTTP server for stats
void run_http_server(int port) {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);

    // Create socket file descriptor
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        LOG_ERROR("HTTP server: socket failed");
        return;
    }

    // Forcefully attach socket to the port
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT, &opt, sizeof(opt))) {
        LOG_ERROR("HTTP server: setsockopt failed");
        return;
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        LOG_ERROR("HTTP server: bind failed");
        return;
    }

    if (listen(server_fd, 3) < 0) {
        LOG_ERROR("HTTP server: listen failed");
        return;
    }

    LOG_INFO("HTTP server listening on port " + std::to_string(port));

    // Set non-blocking to check g_shutdown
    struct timeval tv;
    tv.tv_sec = 3; // Increased to 3s
    tv.tv_usec = 0;
    setsockopt(server_fd, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof tv);

    while (!g_shutdown) {
        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
            continue;
        }

        LOG_INFO("New connection accepted");

        // Read request
        std::string request;
        char buffer[4096];
        int total_read = 0;
        bool header_complete = false;
        size_t content_length = 0;

        // 1. Read headers
        while (total_read < 16384) { // 16KB limit for headers
            int bytes = read(new_socket, buffer, sizeof(buffer));
            if (bytes < 0) {
                // Timeout or error
                break;
            }
            if (bytes == 0) {
                // EOF
                break;
            }
            
            request.append(buffer, bytes);
            total_read += bytes;
            
            if (request.find("\r\n\r\n") != std::string::npos) {
                header_complete = true;
                break;
            }
        }

        if (!header_complete && request.empty()) {
            close(new_socket);
            continue;
        }

        // 2. Parse headers for Content-Length
        size_t body_start = request.find("\r\n\r\n");
        if (body_start != std::string::npos) {
            body_start += 4;
            
            // Look for Content-Length (case-insensitive)
            std::string lower_req = request.substr(0, body_start);
            std::transform(lower_req.begin(), lower_req.end(), lower_req.begin(), ::tolower);
            size_t cl_pos = lower_req.find("content-length:");
            if (cl_pos != std::string::npos) {
                size_t val_start = lower_req.find_first_of("0123456789", cl_pos);
                size_t val_end = lower_req.find_first_not_of("0123456789", val_start);
                if (val_start != std::string::npos) {
                    try {
                        content_length = std::stoul(lower_req.substr(val_start, val_end - val_start));
                    } catch (...) { content_length = 0; }
                }
            }
        }

        // 3. Read body if needed
        size_t current_body_len = (request.length() > body_start) ? request.length() - body_start : 0;
        while (header_complete && current_body_len < content_length) {
            int bytes = read(new_socket, buffer, sizeof(buffer));
            if (bytes <= 0) break;
            
            request.append(buffer, bytes);
            current_body_len += bytes;
        }

        // Trim leading whitespace/newlines (RFC robustness)
        size_t first_char = request.find_first_not_of(" \r\n\t");
        if (first_char != std::string::npos && first_char > 0) {
            request = request.substr(first_char);
            // Re-adjust body_start if we trimmed
            if (body_start >= first_char) body_start -= first_char;
        }

        // Extract first line for logging
        size_t first_line_end = request.find("\r\n");
        std::string first_line = (first_line_end != std::string::npos) ? request.substr(0, first_line_end) : request;
        LOG_INFO("HTTP Request: " + first_line); // Changed to INFO
        LOG_INFO("Request starts with: [" + request.substr(0, std::min(size_t(20), request.length())) + "]");

        // Check for GET /stats
        if (request.find("GET /stats") == 0) {
            json response_json = {
                {"connected", true},
                {"connected_miners", 1},
                {"pool_hashrate", 1000.0}, 
                {"total_shares", 10},
                {"network_difficulty", 100.0},
                {"block_height", 100}
            };
            
            std::string body = response_json.dump();
            std::string response = "HTTP/1.1 200 OK\r\n"
                                   "Content-Type: application/json\r\n"
                                   "Content-Length: " + std::to_string(body.length()) + "\r\n"
                                   "\r\n" + body;
            
            send(new_socket, response.c_str(), response.length(), 0);
        } 
        // Check for POST (JSON-RPC)
        else if (request.find("POST /") == 0) {
             LOG_INFO("Matched POST request");
             std::string body = (body_start != std::string::npos && body_start < request.length()) ? request.substr(body_start) : "";
             LOG_INFO("Body length: " + std::to_string(body.length()));

             if (!body.empty()) {
                 try {
                     auto json_req = json::parse(body);
                     std::string method = json_req["method"];
                     json result;
                     
                     LOG_INFO("RPC Method: " + method);

                     if (method == "get_share_template") {
                         result = {
                             {"blocktemplate_blob", "000000203a209670d90d30277c27653b679624597b415668670b1359000000000000000062e5826a05fd44d79da8d6b3590e3953552cf079471050581ae3026e2a6500000000000000000000000000000000000000000000000000000000000000000000976d0000ffff0f2000000000"},
                             {"seed_hash", "0000000000000000000000000000000000000000000000000000000000000000"},
                             {"difficulty", 1000},
                             {"height", 100},
                             {"target", "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"}
                         };
                     } else if (method == "submit_share") {
                         result = {
                             {"status", "accepted"},
                             {"message", "Share accepted (mock)"}
                         };
                     } else {
                         result = nullptr; 
                     }
                     
                     json response_json = {
                         {"jsonrpc", "2.0"},
                         {"result", result},
                         {"error", nullptr},
                         {"id", json_req["id"]}
                     };
                     
                     std::string resp_body = response_json.dump();
                     std::string response = "HTTP/1.1 200 OK\r\n"
                                            "Content-Type: application/json\r\n"
                                            "Content-Length: " + std::to_string(resp_body.length()) + "\r\n"
                                            "\r\n" + resp_body;
                     send(new_socket, response.c_str(), response.length(), 0);

                 } catch (const std::exception& e) {
                     LOG_ERROR("JSON parse error: " + std::string(e.what()));
                     std::string response = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n";
                     send(new_socket, response.c_str(), response.length(), 0);
                 }
             } else {
                 LOG_ERROR("Empty body in POST request");
                 std::string response = "HTTP/1.1 400 Bad Request\r\nContent-Length: 0\r\n\r\n";
                 send(new_socket, response.c_str(), response.length(), 0);
             }
        }
        else {
             LOG_WARNING("Unknown request: " + first_line);
             std::string response = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
             send(new_socket, response.c_str(), response.length(), 0);
        }
        
        close(new_socket);
    }
    
    close(server_fd);
}

// Signal handler
void signal_handler(int signal) {
    if (signal == SIGINT || signal == SIGTERM) {
        LOG_INFO("Shutdown signal received");
        g_shutdown = true;
    }
}

void print_banner() {
    std::cout << R"(
========================================
   JunoCash P2Pool v0.1.0
   Decentralized Mining Pool
========================================
)" << std::endl;
}

void print_usage(const char* program_name) {
    std::cout << "Usage: " << program_name << " [options]\n"
              << "\nOptions:\n"
              << "  --wallet <address>     Mining wallet address (required)\n"
              << "  --daemon <host:port>   Daemon RPC URL (default: 127.0.0.1:8232)\n"
              << "  --host <host>          Daemon host (default: 127.0.0.1)\n"
              << "  --rpc-port <port>      Daemon RPC port (default: 8232)\n"
              << "  --rpc-user <user>      RPC username (default: user)\n"
              << "  --rpc-password <pass>  RPC password (default: pass)\n"
              << "  --rpc-login <user:pass> RPC credentials (user:password)\n"
              << "  --verbose              Enable debug logging\n"
              << "  --help                 Show this help\n"
              << std::endl;
}

struct Options {
    std::string wallet;
    std::string daemon_host = "127.0.0.1";
    uint16_t daemon_port = 8232;
    std::string rpc_user = "user";
    std::string rpc_password = "pass";
    bool verbose = false;
};

bool parse_args(int argc, char* argv[], Options& opts) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "--help" || arg == "-h") {
            return false;
        }
        else if (arg == "--wallet" && i + 1 < argc) {
            opts.wallet = argv[++i];
        }
        else if (arg == "--daemon" && i + 1 < argc) {
            std::string daemon = argv[++i];
            size_t colon_pos = daemon.find(':');
            if (colon_pos != std::string::npos) {
                opts.daemon_host = daemon.substr(0, colon_pos);
                opts.daemon_port = std::stoi(daemon.substr(colon_pos + 1));
            } else {
                opts.daemon_host = daemon;
            }
        }
        else if (arg == "--host" && i + 1 < argc) {
            opts.daemon_host = argv[++i];
        }
        else if (arg == "--rpc-port" && i + 1 < argc) {
            opts.daemon_port = std::stoi(argv[++i]);
        }
        else if (arg == "--rpc-user" && i + 1 < argc) {
            opts.rpc_user = argv[++i];
        }
        else if (arg == "--rpc-password" && i + 1 < argc) {
            opts.rpc_password = argv[++i];
        }
        else if (arg == "--rpc-login" && i + 1 < argc) {
            std::string login = argv[++i];
            size_t colon_pos = login.find(':');
            if (colon_pos != std::string::npos) {
                opts.rpc_user = login.substr(0, colon_pos);
                opts.rpc_password = login.substr(colon_pos + 1);
            }
        }
        else if (arg == "--stratum" && i + 1 < argc) {
            // Accept but ignore stratum argument for compatibility
            ++i;
        }
        else if (arg == "--verbose" || arg == "-v") {
            opts.verbose = true;
        }
    }

    // Validate required arguments
    if (opts.wallet.empty()) {
        std::cerr << "Error: --wallet is required\n" << std::endl;
        return false;
    }

    // Validate wallet address format (C++17 compatible)
    if (opts.wallet.compare(0, 2, "j1") != 0 && opts.wallet.compare(0, 6, "jtest1") != 0) {
        std::cerr << "Error: Invalid wallet address format\n"
                  << "Expected j1... (mainnet) or jtest1... (testnet)\n" << std::endl;
        return false;
    }

    return true;
}

int main(int argc, char* argv[]) {
    print_banner();

    // Parse command line arguments
    Options opts;
    if (!parse_args(argc, argv, opts)) {
        print_usage(argv[0]);
        return 1;
    }

    // Setup logging
    if (opts.verbose) {
        Logger::instance().set_level(LogLevel::Debug);
    }

    // Setup signal handlers
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    LOG_INFO("Starting JunoCash P2Pool");
    LOG_INFO("Mining to wallet: " + opts.wallet);

    try {
        // Initialize RPC client
        RPCConfig rpc_config;
        rpc_config.host = opts.daemon_host;
        rpc_config.port = opts.daemon_port;
        rpc_config.username = opts.rpc_user;
        rpc_config.password = opts.rpc_password;

        RPCClient rpc(rpc_config);

        // Test connection
        LOG_INFO("Testing daemon connection...");
        if (!rpc.test_connection()) {
            LOG_ERROR("Failed to connect to daemon");
            return 1;
        }

        // Get initial miner data
        MinerData data = rpc.get_miner_data();
        LOG_INFO("Connected to daemon");
        LOG_INFO("Height: " + std::to_string(data.height));
        LOG_INFO("Difficulty: " + std::to_string(data.difficulty));

        // TODO: Initialize sidechain, stratum server, P2P network
        LOG_INFO("P2Pool initialization complete");

        // Start HTTP server
        std::thread http_thread(run_http_server, 37889);
        http_thread.detach();

        // Main loop (placeholder)
        LOG_INFO("Mining started - Press Ctrl+C to stop");

        while (!g_shutdown) {
            // Poll daemon for new blocks
            data = rpc.get_miner_data();

            // TODO: Mine shares, manage sidechain, handle stratum connections

            std::this_thread::sleep_for(std::chrono::seconds(2));
        }

        LOG_INFO("Shutting down gracefully...");

    } catch (const P2PoolException& e) {
        LOG_ERROR(std::string("P2Pool error: ") + e.what());
        return 1;
    } catch (const std::exception& e) {
        LOG_ERROR(std::string("Unexpected error: ") + e.what());
        return 1;
    }

    LOG_INFO("Shutdown complete");
    return 0;
}
