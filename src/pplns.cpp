/*
 * JunoCash P2Pool - PPLNS Implementation
 */

#include "pplns.h"
#include "log.h"
#include <algorithm>

namespace p2pool {

PPLNS::PPLNS() {
}

std::vector<Payout> PPLNS::calculate_payouts(
    const std::vector<const Share*>& shares,
    uint64_t block_reward
) const {
    if (shares.empty() || block_reward == 0) {
        return {};
    }

    // Calculate weights for each miner
    auto weights = calculate_weights(shares);

    // Calculate total weight
    uint64_t total_weight = 0;
    for (const auto& [wallet, weight] : weights) {
        total_weight += weight;
    }

    if (total_weight == 0) {
        LOG_WARNING("Total weight is zero, cannot calculate payouts");
        return {};
    }

    // Calculate payouts proportional to weight
    std::vector<Payout> payouts;
    payouts.reserve(weights.size());

    for (const auto& [wallet_str, weight] : weights) {
        Payout payout;
        payout.wallet = UnifiedAddress::from_string(wallet_str).value();
        payout.weight = weight;

        // Calculate proportional share: (weight / total_weight) * block_reward
        // Use 128-bit arithmetic to avoid overflow
        __uint128_t amount128 = static_cast<__uint128_t>(block_reward) * weight / total_weight;
        payout.amount = static_cast<uint64_t>(amount128);

        payouts.push_back(payout);
    }

    // Sort by amount descending
    std::sort(payouts.begin(), payouts.end(),
        [](const Payout& a, const Payout& b) {
            return a.amount > b.amount;
        });

    LOG_INFO("Calculated " + std::to_string(payouts.size()) +
             " payouts for " + std::to_string(shares.size()) + " shares");

    return payouts;
}

std::map<std::string, uint64_t> PPLNS::calculate_weights(
    const std::vector<const Share*>& shares
) const {
    std::map<std::string, uint64_t> weights;

    for (const Share* share : shares) {
        if (!share) continue;

        // Calculate weight for main share
        uint64_t weight = calculate_share_weight(*share, false);
        weights[share->miner_wallet.to_string()] += weight;

        // TODO: Handle uncle blocks
        // Uncle blocks should be included with penalty applied
    }

    return weights;
}

uint64_t PPLNS::calculate_share_weight(
    const Share& share,
    bool is_uncle
) const {
    // Weight is based on difficulty
    uint64_t weight = share.difficulty.low;

    // Apply uncle penalty if this is an uncle block
    if (is_uncle) {
        weight = weight * (100 - constants::UNCLE_PENALTY) / 100;
    }

    return weight;
}

Difficulty PPLNS::apply_uncle_penalty(const Difficulty& diff) const {
    Difficulty result = diff;

    // Apply penalty: multiply by (100 - UNCLE_PENALTY) / 100
    // This is a simplified version - production should handle 128-bit properly
    result.low = result.low * (100 - constants::UNCLE_PENALTY) / 100;

    return result;
}

} // namespace p2pool
