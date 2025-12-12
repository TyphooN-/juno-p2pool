/*
 * JunoCash P2Pool - Block Template Builder
 *
 * Constructs JunoCash block templates with coinbase outputs
 * for PPLNS payouts
 */

#pragma once

#include "common.h"
#include "rpc_client.h"
#include "pplns.h"
#include <vector>
#include <string>

namespace p2pool {

/**
 * Coinbase output for a miner
 */
struct CoinbaseOutput {
    std::string address;
    uint64_t amount;
};

/**
 * Block template for mining
 */
struct BlockTemplate {
    // From getminerdata
    uint32_t version;
    uint64_t height;
    Hash prev_hash;
    uint64_t timestamp;
    std::string bits;
    Hash randomx_seed_hash;
    uint64_t randomx_seed_height;

    // Coinbase transaction
    std::vector<CoinbaseOutput> coinbase_outputs;
    uint64_t total_reward;

    // Transactions from mempool
    std::vector<std::string> transactions;

    // Serialized block data
    std::string block_hex;
    std::string header_hex;

    /**
     * Serialize block to hex for submission
     */
    std::string serialize() const;

    /**
     * Get block header for mining
     */
    std::string get_header() const;
};

/**
 * Block template builder
 */
class BlockTemplateBuilder {
public:
    BlockTemplateBuilder(RPCClient& rpc);

    /**
     * Create block template with PPLNS payouts
     * @param payouts PPLNS payout distribution
     * @return Block template ready for mining
     */
    BlockTemplate create_template(const std::vector<Payout>& payouts);

    /**
     * Update template with new nonce
     * @param tmpl Template to update
     * @param nonce New nonce value
     */
    void update_nonce(BlockTemplate& tmpl, uint32_t nonce);

    /**
     * Calculate block reward for height
     */
    uint64_t calculate_block_reward(uint64_t height) const;

private:
    RPCClient& rpc_;

    /**
     * Build coinbase transaction
     */
    std::string build_coinbase_tx(
        uint64_t height,
        const std::vector<CoinbaseOutput>& outputs
    ) const;

    /**
     * Serialize block header
     */
    std::string serialize_header(const BlockTemplate& tmpl) const;
};

} // namespace p2pool
