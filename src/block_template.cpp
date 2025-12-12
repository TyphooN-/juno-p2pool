/*
 * JunoCash P2Pool - Block Template Implementation
 */

#include "block_template.h"
#include "log.h"
#include "util.h"

namespace p2pool {

std::string BlockTemplate::serialize() const {
    // TODO: Implement proper block serialization
    // Format: version | prev_hash | merkle_root | timestamp | bits | nonce | transactions
    return block_hex;
}

std::string BlockTemplate::get_header() const {
    // TODO: Implement header extraction
    // Header is first 80 bytes of block
    return header_hex;
}

BlockTemplateBuilder::BlockTemplateBuilder(RPCClient& rpc)
    : rpc_(rpc) {
}

BlockTemplate BlockTemplateBuilder::create_template(const std::vector<Payout>& payouts) {
    BlockTemplate tmpl;

    // Get miner data from daemon
    MinerData miner_data = rpc_.get_miner_data();

    tmpl.version = miner_data.version;
    tmpl.height = miner_data.height;
    tmpl.prev_hash = miner_data.prev_hash;
    tmpl.timestamp = static_cast<uint64_t>(std::time(nullptr));
    tmpl.bits = miner_data.bits;
    tmpl.randomx_seed_hash = miner_data.randomx_seed_hash;
    tmpl.randomx_seed_height = miner_data.randomx_seed_height;

    // Calculate block reward
    tmpl.total_reward = calculate_block_reward(tmpl.height);

    // Convert payouts to coinbase outputs
    tmpl.coinbase_outputs.reserve(payouts.size());
    for (const auto& payout : payouts) {
        if (payout.amount > 0) {
            CoinbaseOutput output;
            output.address = payout.wallet.to_string();
            output.amount = payout.amount;
            tmpl.coinbase_outputs.push_back(output);
        }
    }

    // Build coinbase transaction
    std::string coinbase_tx = build_coinbase_tx(tmpl.height, tmpl.coinbase_outputs);

    // TODO: Add transactions from mempool (from miner_data.tx_backlog)
    // For now, just coinbase
    tmpl.transactions.push_back(coinbase_tx);

    // Serialize block
    tmpl.header_hex = serialize_header(tmpl);
    tmpl.block_hex = tmpl.header_hex; // + transactions

    LOG_INFO("Created block template at height " + std::to_string(tmpl.height) +
             " with " + std::to_string(tmpl.coinbase_outputs.size()) + " outputs");

    return tmpl;
}

void BlockTemplateBuilder::update_nonce(BlockTemplate& tmpl, uint32_t nonce) {
    // TODO: Update nonce in header
    // Nonce is bytes 76-79 in 80-byte header
    (void)tmpl;
    (void)nonce;
}

uint64_t BlockTemplateBuilder::calculate_block_reward(uint64_t height) const {
    // JunoCash block reward calculation
    // TODO: Implement proper halving schedule
    // For now, use a fixed reward

    // Initial reward: 12.5 JUNO = 1,250,000,000 zatoshis
    constexpr uint64_t INITIAL_REWARD = 1250000000ULL;

    // Halving every 840,000 blocks (like Zcash)
    constexpr uint64_t HALVING_INTERVAL = 840000;

    uint64_t halvings = height / HALVING_INTERVAL;

    // Reward after halvings
    uint64_t reward = INITIAL_REWARD >> halvings;

    return reward;
}

std::string BlockTemplateBuilder::build_coinbase_tx(
    uint64_t height,
    const std::vector<CoinbaseOutput>& outputs
) const {
    // TODO: Implement proper coinbase transaction construction
    // This is a complex process that requires:
    // 1. Creating transaction inputs (coinbase input with height)
    // 2. Creating outputs for each payout
    // 3. Adding P2Pool signature/extra data
    // 4. Serializing to hex

    (void)height;
    (void)outputs;

    // Placeholder
    return "coinbase_tx_placeholder";
}

std::string BlockTemplateBuilder::serialize_header(const BlockTemplate& tmpl) const {
    // TODO: Implement proper header serialization
    // JunoCash header format (80 bytes):
    // - version (4 bytes)
    // - prev_hash (32 bytes)
    // - merkle_root (32 bytes)
    // - timestamp (4 bytes)
    // - bits (4 bytes)
    // - nonce (4 bytes)

    (void)tmpl;

    // Placeholder
    return "header_placeholder";
}

} // namespace p2pool
