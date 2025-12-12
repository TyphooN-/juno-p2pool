/*
 * JunoCash P2Pool - RPC Client Implementation
 */

#include "rpc_client.h"
#include "log.h"
#include <curl/curl.h>
#include <sstream>
#include <cstring>

namespace p2pool {

// CURL helper class
class CurlHandle {
public:
    CurlHandle() {
        curl = curl_easy_init();
        if (!curl) {
            throw RPCException("Failed to initialize CURL");
        }
    }

    ~CurlHandle() {
        if (curl) {
            curl_easy_cleanup(curl);
        }
    }

    CURL* get() { return curl; }

private:
    CURL* curl;
};

// CURL write callback
static size_t curl_write_callback(void* contents, size_t size, size_t nmemb, void* userp) {
    size_t total_size = size * nmemb;
    auto* str = static_cast<std::string*>(userp);
    str->append(static_cast<char*>(contents), total_size);
    return total_size;
}

RPCClient::RPCClient(const RPCConfig& config)
    : config_(config)
    , request_id_(0)
    , curl_(std::make_unique<CurlHandle>())
{
    LOG_INFO("RPC client initialized: " + config_.host + ":" + std::to_string(config_.port));
}

RPCClient::~RPCClient() = default;

std::string RPCClient::build_url() const {
    std::ostringstream oss;
    oss << (config_.use_ssl ? "https://" : "http://")
        << config_.host << ":" << config_.port;
    return oss.str();
}

json RPCClient::rpc_call(const std::string& method, const json& params) {
    ++request_id_;

    // Build JSON-RPC request
    json request = {
        {"jsonrpc", "1.0"},
        {"id", std::to_string(request_id_)},
        {"method", method},
        {"params", params}
    };

    std::string request_str = request.dump();
    LOG_DEBUG("RPC call: " + method);

    // Setup CURL
    CURL* curl = curl_.get()->get();
    curl_easy_reset(curl);

    // Set URL
    std::string url = build_url();
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());

    // Set POST data
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request_str.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, request_str.size());

    // Set headers
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    // Set authentication
    if (!config_.username.empty()) {
        std::string auth = config_.username + ":" + config_.password;
        curl_easy_setopt(curl, CURLOPT_USERPWD, auth.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPAUTH, CURLAUTH_BASIC);
    }

    // Set timeout
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, config_.timeout_seconds);

    // Set write callback
    std::string response_str;
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_callback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_str);

    // Perform request
    CURLcode res = curl_easy_perform(curl);
    curl_slist_free_all(headers);

    if (res != CURLE_OK) {
        std::string error = "CURL error: ";
        error += curl_easy_strerror(res);
        throw RPCException(error);
    }

    // Check HTTP status
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    if (http_code != 200) {
        throw RPCException("HTTP error: " + std::to_string(http_code));
    }

    // Parse response
    json response;
    try {
        response = json::parse(response_str);
    } catch (const json::exception& e) {
        throw RPCException("JSON parse error: " + std::string(e.what()));
    }

    // Check for RPC error
    if (response.contains("error") && !response["error"].is_null()) {
        std::string error_msg = response["error"].dump();
        throw RPCException(error_msg);
    }

    // Return result
    if (!response.contains("result")) {
        throw RPCException("Missing result in RPC response");
    }

    return response["result"];
}

MinerData RPCClient::get_miner_data() {
    json result = rpc_call("getminerdata");

    MinerData data;
    data.version = result["version"].get<uint32_t>();
    data.height = result["height"].get<uint64_t>();
    data.prev_hash = Hash::from_string(result["prevhash"].get<std::string>());
    data.randomx_seed_height = result["randomxseedheight"].get<uint64_t>();
    data.randomx_seed_hash = Hash::from_string(result["randomxseedhash"].get<std::string>());
    data.bits = result["bits"].get<std::string>();
    data.difficulty = result["difficulty"].get<double>();
    data.median_time = result["mediantime"].get<uint64_t>();

    if (result.contains("tx_backlog")) {
        data.tx_backlog = result["tx_backlog"].get<std::vector<json>>();
    }

    return data;
}

Hash RPCClient::calc_pow(const std::string& header_hex, const Hash& seed_hash) {
    json params = json::array();
    params.push_back(header_hex);
    params.push_back(seed_hash.to_string());

    json result = rpc_call("calc_pow", params);
    std::string hash_hex = result.get<std::string>();

    return Hash::from_string(hash_hex);
}

std::string RPCClient::submit_block(const std::string& block_hex) {
    json params = json::array();
    params.push_back(block_hex);

    try {
        json result = rpc_call("submitblock", params);

        // submitblock returns null on success
        if (result.is_null()) {
            return "";  // Success
        }

        // If not null, it's an error message
        return result.is_string() ? result.get<std::string>() : result.dump();

    } catch (const RPCException& e) {
        return std::string("RPC error: ") + e.what();
    }
}

bool RPCClient::test_connection() {
    try {
        get_info();
        return true;
    } catch (const RPCException&) {
        return false;
    }
}

json RPCClient::get_info() {
    return rpc_call("getinfo");
}

Hash MinerData::get_target() const {
    // Convert difficulty to target
    // target = (2^256 - 1) / difficulty
    // For now, simplified implementation
    Hash target;
    // TODO: Implement proper difficulty to target conversion
    return target;
}

} // namespace p2pool
