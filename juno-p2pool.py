#!/usr/bin/env python3
"""
JunoCash P2Pool - Decentralized Mining Pool
Based on Monero P2Pool design with PPLNS reward distribution

Architecture follows Monero P2Pool specifications:
- PPLNS (Pay Per Last N Shares) reward distribution
- Sidechain with uncle blocks
- Share difficulty adjustment
- Decentralized consensus
"""

import requests
import time
import hashlib
import json
import struct
import random
from typing import Dict, List, Optional, Tuple
from collections import defaultdict, deque
from dataclasses import dataclass, field
import threading
import logging

# Configure logging
logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s [%(levelname)s] %(message)s',
    datefmt='%Y-%m-%d %H:%M:%S'
)
logger = logging.getLogger('JunoP2Pool')

# P2Pool Constants (from Monero P2Pool)
PPLNS_WINDOW = 2160  # Number of shares in PPLNS window
UNCLE_PENALTY = 20   # Penalty for uncle blocks (%)
BLOCK_TIME = 75      # JunoCash block time in seconds
SIDECHAIN_BLOCK_TIME = 10  # Target time between shares
MIN_DIFFICULTY = 100000  # Minimum share difficulty

@dataclass
class MinerData:
    """Response from getminerdata RPC"""
    version: int
    height: int
    prevhash: str
    randomxseedheight: int
    randomxseedhash: str
    bits: str
    difficulty: float
    mediantime: int
    tx_backlog: List[Dict] = field(default_factory=list)

    @property
    def target(self) -> int:
        """Calculate difficulty target"""
        return int((2**256 - 1) / self.difficulty)

@dataclass
class SidechainBlock:
    """
    Sidechain block structure (similar to Monero P2Pool)

    Each sidechain block represents miner work and tracks:
    - Miner wallet for rewards
    - Link to previous sidechain block
    - Reference to mainchain block
    - Uncle blocks for PPLNS fairness
    """
    # Block identification
    height: int
    timestamp: int
    nonce: int = 0

    # Chain links
    prev_id: str = ""  # Previous sidechain block hash
    mainchain_height: int = 0
    mainchain_ref: str = ""  # Mainchain block hash

    # Mining data
    miner_wallet: str = ""
    difficulty: int = MIN_DIFFICULTY
    cumulative_difficulty: int = 0

    # Uncle blocks (orphaned but valid shares)
    uncles: List[str] = field(default_factory=list)

    # Computed fields
    hash: str = ""

    def calculate_id(self) -> str:
        """Calculate block ID (hash)"""
        data = (
            f"{self.height}"
            f"{self.timestamp}"
            f"{self.nonce}"
            f"{self.prev_id}"
            f"{self.mainchain_ref}"
            f"{self.miner_wallet}"
            f"{self.difficulty}"
            f"{''.join(self.uncles)}"
        ).encode()

        return hashlib.sha256(hashlib.sha256(data).digest()).hexdigest()

@dataclass
class ShareWindow:
    """
    PPLNS share window tracker

    Maintains the last N shares for fair reward distribution.
    Includes uncle blocks with penalty applied.
    """
    shares: deque = field(default_factory=lambda: deque(maxlen=PPLNS_WINDOW))
    total_weight: int = 0

    def add_share(self, block: SidechainBlock, is_uncle: bool = False):
        """Add share to window with weight calculation"""
        weight = block.difficulty

        # Apply uncle penalty
        if is_uncle:
            weight = weight * (100 - UNCLE_PENALTY) // 100
            logger.debug(f"Uncle block penalty applied: {block.difficulty} -> {weight}")

        self.shares.append({
            'block': block,
            'weight': weight,
            'is_uncle': is_uncle
        })

        # Recalculate total weight
        self.total_weight = sum(s['weight'] for s in self.shares)

        logger.info(f"Share window: {len(self.shares)} shares, total weight: {self.total_weight}")

    def calculate_payouts(self, block_reward: int) -> Dict[str, int]:
        """
        Calculate PPLNS payouts for all miners in window

        Returns: Dict mapping wallet address to reward amount
        """
        if not self.shares or self.total_weight == 0:
            return {}

        # Aggregate weights per miner
        miner_weights = defaultdict(int)
        for share in self.shares:
            miner_weights[share['block'].miner_wallet] += share['weight']

        # Calculate proportional payouts
        payouts = {}
        for wallet, weight in miner_weights.items():
            payout = (block_reward * weight) // self.total_weight
            if payout > 0:
                payouts[wallet] = payout

        return payouts

class JunoCashRPC:
    """JunoCash daemon RPC client"""

    def __init__(self, url: str, user: str = "user", password: str = "pass", timeout: int = 30):
        self.url = url
        self.auth = (user, password)
        self.timeout = timeout
        self._request_id = 0

    def call(self, method: str, params: list = []) -> dict:
        """Make RPC call to daemon"""
        self._request_id += 1
        payload = {
            "jsonrpc": "1.0",
            "id": str(self._request_id),
            "method": method,
            "params": params
        }

        try:
            response = requests.post(
                self.url,
                json=payload,
                auth=self.auth,
                timeout=self.timeout
            )
            response.raise_for_status()
            result = response.json()

            if 'error' in result and result['error']:
                raise Exception(f"RPC error: {result['error']}")

            return result.get('result', {})
        except requests.exceptions.Timeout:
            raise Exception(f"RPC timeout after {self.timeout}s")
        except requests.exceptions.ConnectionError:
            raise Exception("Cannot connect to daemon")
        except Exception as e:
            logger.error(f"RPC call failed: {e}")
            raise

    def get_miner_data(self) -> MinerData:
        """Get blockchain state for mining"""
        data = self.call('getminerdata')
        return MinerData(
            version=data['version'],
            height=data['height'],
            prevhash=data['prevhash'],
            randomxseedheight=data['randomxseedheight'],
            randomxseedhash=data['randomxseedhash'],
            bits=data['bits'],
            difficulty=data['difficulty'],
            mediantime=data['mediantime'],
            tx_backlog=data.get('tx_backlog', [])
        )

    def calc_pow(self, header_hex: str, seed_hash: str) -> str:
        """Calculate RandomX proof of work"""
        return self.call('calc_pow', [header_hex, seed_hash])

    def submit_block(self, block_hex: str) -> Optional[str]:
        """Submit block to mainchain"""
        return self.call('submitblock', [block_hex])

class Sidechain:
    """
    P2Pool sidechain manager

    Maintains sidechain state and implements consensus rules
    similar to Monero P2Pool.
    """

    def __init__(self, wallet_address: str):
        self.wallet = wallet_address
        self.blocks: Dict[str, SidechainBlock] = {}
        self.chain_tip: Optional[SidechainBlock] = None
        self.share_window = ShareWindow()
        self.uncles: Dict[str, SidechainBlock] = {}

        # Difficulty adjustment
        self.current_difficulty = MIN_DIFFICULTY
        self.last_adjustment_time = time.time()

        logger.info(f"Sidechain initialized for wallet: {wallet_address}")

    def add_block(self, block: SidechainBlock, is_uncle: bool = False):
        """Add block to sidechain"""
        block.hash = block.calculate_id()

        if is_uncle:
            self.uncles[block.hash] = block
            logger.info(f"Uncle block added: {block.hash[:16]}...")
        else:
            self.blocks[block.hash] = block
            self.chain_tip = block
            logger.info(f"Sidechain block added at height {block.height}: {block.hash[:16]}...")

        # Add to PPLNS window
        self.share_window.add_share(block, is_uncle)

        # Adjust difficulty if needed
        self.adjust_difficulty()

    def adjust_difficulty(self):
        """
        Adjust share difficulty to maintain target block time

        Similar to Monero P2Pool difficulty adjustment algorithm
        """
        if len(self.share_window.shares) < 10:
            return  # Need more shares for adjustment

        # Calculate average time between last N shares
        recent_shares = list(self.share_window.shares)[-10:]
        if len(recent_shares) < 2:
            return

        time_span = recent_shares[-1]['block'].timestamp - recent_shares[0]['block'].timestamp
        avg_time = time_span / len(recent_shares)

        # Adjust difficulty if deviation is significant
        if avg_time > 0:
            ratio = SIDECHAIN_BLOCK_TIME / avg_time

            # Limit adjustment rate (max 10% per adjustment)
            ratio = max(0.9, min(1.1, ratio))

            old_diff = self.current_difficulty
            self.current_difficulty = int(self.current_difficulty * ratio)
            self.current_difficulty = max(MIN_DIFFICULTY, self.current_difficulty)

            if old_diff != self.current_difficulty:
                logger.info(f"Difficulty adjusted: {old_diff} -> {self.current_difficulty} "
                          f"(avg time: {avg_time:.1f}s)")

    def create_block_template(self, mainchain_data: MinerData) -> SidechainBlock:
        """Create new sidechain block template"""
        prev_id = self.chain_tip.hash if self.chain_tip else "0" * 64
        height = (self.chain_tip.height + 1) if self.chain_tip else 0

        # Collect recent uncles
        uncle_hashes = []
        if self.uncles:
            # Include up to 3 most recent uncles
            recent_uncles = sorted(
                self.uncles.items(),
                key=lambda x: x[1].timestamp,
                reverse=True
            )[:3]
            uncle_hashes = [h for h, _ in recent_uncles]

        block = SidechainBlock(
            height=height,
            timestamp=int(time.time()),
            prev_id=prev_id,
            mainchain_height=mainchain_data.height,
            mainchain_ref=mainchain_data.prevhash,
            miner_wallet=self.wallet,
            difficulty=self.current_difficulty,
            cumulative_difficulty=(self.chain_tip.cumulative_difficulty + self.current_difficulty)
                                  if self.chain_tip else self.current_difficulty,
            uncles=uncle_hashes
        )

        return block

    def get_payouts(self, block_reward: int) -> Dict[str, int]:
        """Get PPLNS payouts for current window"""
        return self.share_window.calculate_payouts(block_reward)

class JunoP2Pool:
    """
    Main P2Pool implementation

    Coordinates mining, sidechain management, and block submission
    """

    def __init__(self,
                 daemon_url: str,
                 wallet_address: str,
                 rpc_user: str = "user",
                 rpc_password: str = "pass"):

        self.rpc = JunoCashRPC(daemon_url, rpc_user, rpc_password)
        self.wallet = wallet_address
        self.sidechain = Sidechain(wallet_address)

        self.current_height = 0
        self.last_share_time = 0
        self.shares_found = 0
        self.blocks_found = 0

        self.running = False
        self.lock = threading.Lock()

        logger.info("=" * 70)
        logger.info("JunoCash P2Pool Starting")
        logger.info("=" * 70)
        logger.info(f"Wallet: {wallet_address}")
        logger.info(f"Daemon: {daemon_url}")
        logger.info(f"PPLNS Window: {PPLNS_WINDOW} shares")
        logger.info(f"Uncle Penalty: {UNCLE_PENALTY}%")
        logger.info("=" * 70)

    def run(self):
        """Main P2Pool loop"""
        self.running = True

        try:
            # Test connection
            data = self.rpc.get_miner_data()
            logger.info(f"✓ Connected to daemon at height {data.height}")
            logger.info(f"✓ Network difficulty: {data.difficulty:.2f}")
            self.current_height = data.height
        except Exception as e:
            logger.error(f"✗ Failed to connect to daemon: {e}")
            return

        logger.info("\n" + "=" * 70)
        logger.info("Mining started - Press Ctrl+C to stop")
        logger.info("=" * 70 + "\n")

        while self.running:
            try:
                self.mine_iteration()
                time.sleep(2)  # Poll every 2 seconds
            except KeyboardInterrupt:
                logger.info("\nShutting down gracefully...")
                self.running = False
                break
            except Exception as e:
                logger.error(f"Error in mining loop: {e}", exc_info=True)
                time.sleep(5)

        self.print_statistics()

    def mine_iteration(self):
        """Single mining iteration"""
        # Get current blockchain state
        miner_data = self.rpc.get_miner_data()

        # Check for new block
        if miner_data.height != self.current_height:
            logger.info("\n" + "=" * 70)
            logger.info(f"NEW BLOCK: Height {miner_data.height}")
            logger.info(f"Difficulty: {miner_data.difficulty:.2f}")
            logger.info(f"Mempool: {len(miner_data.tx_backlog)} transactions")
            logger.info("=" * 70 + "\n")
            self.current_height = miner_data.height

        # Create sidechain block template
        share_template = self.sidechain.create_block_template(miner_data)

        # Mine share
        result = self.mine_share(share_template, miner_data)

        if result:
            self.shares_found += 1
            self.sidechain.add_block(share_template, is_uncle=False)

            # Show current payout estimate
            self.show_payout_estimate()

    def mine_share(self, share: SidechainBlock, miner_data: MinerData) -> bool:
        """
        Mine a sidechain share

        Tries multiple nonces to find valid share.
        Returns True if share found.
        """
        max_nonces = 10000  # Limit nonces per iteration
        share_target = (2**256 - 1) // share.difficulty
        mainchain_target = miner_data.target

        for nonce in range(max_nonces):
            share.nonce = nonce

            # Serialize share header
            header_hex = self.serialize_share_header(share)

            try:
                # Calculate RandomX hash via daemon
                hash_hex = self.rpc.calc_pow(header_hex, miner_data.randomxseedhash)
                hash_int = int(hash_hex, 16)

                # Check if meets sidechain difficulty
                if hash_int < share_target:
                    current_time = time.time()
                    time_since_last = current_time - self.last_share_time if self.last_share_time else 0
                    self.last_share_time = current_time

                    logger.info(f"✓ SHARE FOUND!")
                    logger.info(f"  Hash: {hash_hex[:32]}...")
                    logger.info(f"  Time since last: {time_since_last:.1f}s")
                    logger.info(f"  Difficulty: {share.difficulty}")

                    # Check if also meets mainchain difficulty
                    if hash_int < mainchain_target:
                        self.blocks_found += 1
                        logger.info("\n" + "🎉" * 35)
                        logger.info(f"BLOCK FOUND! Height {miner_data.height}")
                        logger.info(f"Hash: {hash_hex}")
                        logger.info("🎉" * 35 + "\n")
                        # TODO: Build and submit actual mainchain block

                    return True

            except Exception as e:
                logger.debug(f"Error calculating hash: {e}")
                continue

        return False

    def serialize_share_header(self, share: SidechainBlock) -> str:
        """
        Serialize share header for hashing

        TODO: This needs to match actual JunoCash block header format (140 bytes)
        For now, using simplified serialization
        """
        data = (
            f"{share.height}"
            f"{share.timestamp}"
            f"{share.nonce}"
            f"{share.prev_id}"
            f"{share.mainchain_ref}"
            f"{share.miner_wallet}"
            f"{share.difficulty}"
            f"{''.join(share.uncles)}"
        ).encode()

        # Return as hex (padded to simulate block header)
        hash_data = hashlib.sha256(data).hexdigest()
        return hash_data + "00" * 100  # Pad to ~140 bytes

    def show_payout_estimate(self):
        """Show estimated payout for current miner"""
        block_reward = 625000000  # 6.25 JUNO in zatoshis
        payouts = self.sidechain.get_payouts(block_reward)

        if self.wallet in payouts:
            payout_juno = payouts[self.wallet] / 100000000
            total_distributed = sum(payouts.values()) / 100000000
            miner_percentage = (payouts[self.wallet] / sum(payouts.values())) * 100 if payouts else 0

            logger.info(f"\nPayout Estimate (if block found now):")
            logger.info(f"  Your share: {payout_juno:.8f} JUNO ({miner_percentage:.2f}%)")
            logger.info(f"  Total distributed: {total_distributed:.8f} JUNO")
            logger.info(f"  Miners in window: {len(payouts)}")

    def print_statistics(self):
        """Print final statistics"""
        logger.info("\n" + "=" * 70)
        logger.info("Session Statistics")
        logger.info("=" * 70)
        logger.info(f"Shares found: {self.shares_found}")
        logger.info(f"Blocks found: {self.blocks_found}")
        logger.info(f"Sidechain height: {self.sidechain.chain_tip.height if self.sidechain.chain_tip else 0}")
        logger.info(f"Share window: {len(self.sidechain.share_window.shares)} shares")
        logger.info("=" * 70)

def main():
    """Main entry point"""
    import argparse

    parser = argparse.ArgumentParser(
        description='JunoCash P2Pool - Decentralized Mining Pool',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  # Mine on testnet
  %(prog)s --wallet jtest1your_address_here

  # Mine with custom daemon
  %(prog)s --wallet j1your_address --daemon http://127.0.0.1:8232

  # With custom RPC credentials
  %(prog)s --wallet j1addr --rpc-user myuser --rpc-password mypass
        """
    )

    parser.add_argument('--wallet', required=True,
                       help='JunoCash wallet address (j1... or jtest1...)')
    parser.add_argument('--daemon', default='http://127.0.0.1:8232',
                       help='Daemon RPC URL (default: http://127.0.0.1:8232)')
    parser.add_argument('--rpc-user', default='user',
                       help='RPC username (default: user)')
    parser.add_argument('--rpc-password', default='pass',
                       help='RPC password (default: pass)')
    parser.add_argument('--verbose', '-v', action='store_true',
                       help='Enable verbose debug logging')

    args = parser.parse_args()

    # Set log level
    if args.verbose:
        logger.setLevel(logging.DEBUG)

    # Validate wallet address format
    if not (args.wallet.startswith('j1') or args.wallet.startswith('jtest1')):
        logger.error("Invalid wallet address format")
        logger.error("Expected j1... (mainnet) or jtest1... (testnet)")
        return 1

    # Create and run P2Pool
    p2pool = JunoP2Pool(
        daemon_url=args.daemon,
        wallet_address=args.wallet,
        rpc_user=args.rpc_user,
        rpc_password=args.rpc_password
    )

    p2pool.run()
    return 0

if __name__ == '__main__':
    exit(main())
