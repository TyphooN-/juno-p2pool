# JunoCash P2Pool

Decentralized mining pool implementation for JunoCash cryptocurrency.

## Overview

JunoCash P2Pool is a decentralized mining pool that uses JunoCash's native RPC methods:
- `getminerdata` - Lightweight blockchain state queries
- `calc_pow` - RandomX proof-of-work calculation
- `submitblock` - Block submission

Unlike traditional pools, P2Pool has no central server that can be shut down or attack miners.

## Features

- **Decentralized**: No central point of failure
- **Non-custodial**: Miners maintain control of their coins
- **PPLNS Payouts**: Pay-per-last-N-shares fair reward distribution
- **Low Variance**: Share-based mining reduces payout variance
- **Native Integration**: Uses JunoCash daemon RPC directly

## Quick Start

### Requirements

- JunoCash daemon (v0.9.7+)
- Python 3.8+ (for prototype) or C++ compiler (for full version)
- Unified JunoCash address (j1... or jtest1...)

### Running the Python Prototype

```bash
# Start JunoCash daemon
junocashd --testnet --gen=0 --rpcuser=user --rpcpassword=pass

# Run P2Pool
python3 juno-p2pool.py --wallet jtest1your_address_here
```

### Configuration

P2Pool connects to your local JunoCash daemon by default. Options:

```bash
python3 juno-p2pool.py \
  --wallet jtest1your_unified_address \
  --daemon http://127.0.0.1:8232 \
  --rpc-user user \
  --rpc-password pass
```

## Architecture

```
┌─────────────────────┐
│   Stratum Server    │ ← External miners (XMRig, etc)
└──────────┬──────────┘
           │
┌──────────▼──────────┐
│  P2Pool Sidechain   │ ← Share tracking & PPLNS
└──────────┬──────────┘
           │
┌──────────▼──────────┐
│ JunoCash RPC Client │ ← Poll getminerdata, submit blocks
└──────────┬──────────┘
           │
┌──────────▼──────────┐
│   junocashd daemon  │ ← Full node
└─────────────────────┘
```

## Development Status

- [x] RPC client (getminerdata, calc_pow, submitblock)
- [x] Sidechain share tracking
- [x] PPLNS payout calculation
- [ ] Stratum server
- [ ] P2P share propagation
- [ ] Block assembly & submission
- [ ] C++ production implementation

## Project Structure

```
juno-p2pool/
├── juno-p2pool.py          # Python prototype (functional)
├── src/                     # C++ implementation (TODO)
│   ├── rpc_client.cpp
│   ├── sidechain.cpp
│   ├── stratum_server.cpp
│   └── main.cpp
├── tests/                   # Unit tests
└── docs/                    # Documentation
```

## How It Works

### Sidechain Shares

P2Pool maintains a mini-blockchain ("sidechain") that tracks miner shares:

1. Miners work on sidechain blocks (easier difficulty than mainchain)
2. Sidechain shares prove work contribution
3. When a share meets mainchain difficulty, it becomes a real block
4. Block rewards distributed based on recent shares (PPLNS)

### PPLNS (Pay Per Last N Shares)

- Tracks last 2160 shares (configurable)
- Rewards distributed proportionally to share count
- Prevents pool-hopping
- Fair to consistent miners

## Mining to P2Pool

### External Miners (XMRig)

```bash
# Install XMRig
git clone https://github.com/xmrig/xmrig.git
cd xmrig && mkdir build && cd build
cmake .. -DWITH_RANDOMX=ON
make -j$(nproc)

# Configure for P2Pool
./xmrig -o 127.0.0.1:37888 -u YOUR_JUNO_ADDRESS
```

### Built-in Miner (Future)

```bash
junocashd --gen=1 --genproclimit=4 \
  --p2poolurl=http://localhost:37889 \
  --p2pooladdress=j1your_address
```

## Contributing

Contributions welcome! Priority areas:

1. **Stratum Server** - Allow external miners to connect
2. **Block Assembly** - Build proper mainchain blocks
3. **P2P Network** - Share propagation between P2Pool nodes
4. **C++ Port** - Production-ready implementation

## Resources

- [JunoCash P2Pool Design](docs/DESIGN.md)
- [RPC Methods Documentation](https://github.com/juno-cash/junocash/blob/master/doc/p2pool.md)
- [Monero P2Pool](https://github.com/SChernykh/p2pool) - Inspiration

## License

GPL-3.0

## Support

- GitHub Issues: https://github.com/TyphooN-/juno-p2pool/issues
- Discord: #p2pool-dev channel
