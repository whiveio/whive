// Copyright (c) 2018-present The Whive Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_WHIVE_CHAINPARAMSSEEDS_H
#define BITCOIN_WHIVE_CHAINPARAMSSEEDS_H

#include <cstdint>

/**
 * Fixed seed nodes for the Whive network, used only when DNS seeding fails.
 *
 * Each line is a BIP155 serialized (networkID, addr, port) tuple, the format
 * contrib/seeds/generate-seeds.py emits. Only publicly routable addresses
 * belong here: earlier releases also listed 192.168.0.11, .30 and .37, private
 * LAN addresses no other node can reach.
 *
 * Testnet, testnet4 and signet have no fixed seeds.
 */
static const uint8_t whive_seed_main[] = {
    0x01,0x04,0x44,0xb7,0x23,0xc0,0x20,0xb4, // 68.183.35.192:8372
};

#endif // BITCOIN_WHIVE_CHAINPARAMSSEEDS_H
