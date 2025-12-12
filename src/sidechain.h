/*
 * JunoCash P2Pool - Sidechain
 *
 * Mini-blockchain for tracking miner shares
 * Based on Monero P2Pool design with adaptations for JunoCash
 */

#pragma once

#include "common.h"
#include "wallet.h"
#include <vector>
#include <memory>
#include <unordered_map>

namespace p2pool {

/**
 * Uncle block reference (orphaned but valid share)
 */
struct UncleBlock {
    Hash block_id;
    uint64_t height;
};

/**
 * Sidechain share/block
 */
struct Share {
    // Block identification
    Hash block_id;
    Hash prev_id;
    uint64_t height;
    uint64_t timestamp;

    // Mining data
    Hash mainchain_block_hash;      // Which mainchain block this references
    uint64_t mainchain_height;
    UnifiedAddress miner_wallet;
    uint32_t nonce;

    // Difficulty and uncles
    Difficulty difficulty;
    std::vector<UncleBlock> uncles;

    // Calculated fields
    Hash pow_hash;                   // Result of RandomX hash

    /**
     * Calculate block ID (hash of share data)
     */
    Hash calculate_id() const;

    /**
     * Validate share
     */
    bool validate() const;

    /**
     * Check if meets difficulty target
     */
    bool meets_difficulty(const Difficulty& target) const;
};

/**
 * Sidechain state manager
 */
class Sidechain {
public:
    Sidechain();
    ~Sidechain();

    /**
     * Initialize sidechain from genesis
     */
    void initialize();

    /**
     * Add share to sidechain
     * Returns true if added, false if rejected
     */
    bool add_share(const Share& share);

    /**
     * Get current tip (highest valid share)
     */
    const Share* get_tip() const;

    /**
     * Get share by block ID
     */
    const Share* get_share(const Hash& block_id) const;

    /**
     * Get current difficulty target
     */
    Difficulty get_difficulty() const;

    /**
     * Get next difficulty after adding share
     * Uses sliding window like Monero P2Pool
     */
    Difficulty calculate_next_difficulty() const;

    /**
     * Get shares in PPLNS window
     */
    std::vector<const Share*> get_pplns_window() const;

    /**
     * Verify chain from genesis
     */
    bool verify_chain() const;

private:
    // Chain data
    Share genesis_share_;
    std::unordered_map<Hash, std::unique_ptr<Share>> shares_;
    Hash tip_block_id_;

    // Difficulty calculation
    struct DifficultyData {
        uint64_t timestamp;
        Difficulty cumulative_difficulty;
    };
    std::vector<DifficultyData> difficulty_window_;

    /**
     * Update tip if new share has higher work
     */
    void update_tip(const Hash& block_id);

    /**
     * Verify share connects to chain
     */
    bool verify_connectivity(const Share& share) const;

    /**
     * Verify uncle blocks are valid
     */
    bool verify_uncles(const Share& share) const;
};

} // namespace p2pool
