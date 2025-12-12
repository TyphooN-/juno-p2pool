/*
 * JunoCash P2Pool - PPLNS (Pay-Per-Last-N-Shares)
 *
 * Reward distribution system based on Monero P2Pool
 * - 2160 share window
 * - Uncle blocks included with 20% penalty
 * - Proportional to difficulty weight
 */

#pragma once

#include "common.h"
#include "wallet.h"
#include "sidechain.h"
#include <map>
#include <vector>

namespace p2pool {

/**
 * Miner payout entry
 */
struct Payout {
    UnifiedAddress wallet;
    uint64_t amount;        // In smallest unit (zatoshis)
    uint64_t weight;        // Total difficulty weight in window
};

/**
 * PPLNS calculator
 */
class PPLNS {
public:
    PPLNS();

    /**
     * Calculate payouts for current PPLNS window
     * @param shares Vector of shares in PPLNS window (up to 2160)
     * @param block_reward Total block reward to distribute
     * @return Map of wallet -> payout amount
     */
    std::vector<Payout> calculate_payouts(
        const std::vector<const Share*>& shares,
        uint64_t block_reward
    ) const;

    /**
     * Get miner weights in window
     * @param shares Vector of shares in PPLNS window
     * @return Map of wallet -> total weight
     */
    std::map<std::string, uint64_t> calculate_weights(
        const std::vector<const Share*>& shares
    ) const;

    /**
     * Calculate weight for a single share
     * Applies uncle penalty if needed
     */
    uint64_t calculate_share_weight(
        const Share& share,
        bool is_uncle = false
    ) const;

private:
    /**
     * Apply uncle penalty to difficulty
     */
    Difficulty apply_uncle_penalty(const Difficulty& diff) const;
};

} // namespace p2pool
