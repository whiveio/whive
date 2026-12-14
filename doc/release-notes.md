Whive Core 31.2 Release Notes (draft)
=====================================

Whive Core 31.2 has not been released yet. No binaries have been published;
build it from source as described in the [README](/README.md).

This version rebuilds Whive on Bitcoin Core 31.2. The previous Whive release
line was 22.2.2.

Please report bugs using the issue tracker at GitHub:

  <https://github.com/whiveio/whive/issues>

How to Upgrade
==============

Back up your wallets and `whive.conf` first. Shut down the older version and
wait until it has completely stopped, then install the new programs. Whive Core
keeps using the same data directory.

Wallets
-------

Legacy (Berkeley DB) wallets can no longer be loaded. Wallets created by 22.x
are of this type unless they were created as descriptor wallets. Convert them
with the `migratewallet` RPC, after making a backup.

Compatibility
=============

Whive Core 31.2 follows the same chain as the deployed 22.x and 29.x nodes. The
mainnet and testnet values are taken from the 22.2.2 source and recorded in
`whive/golden.json`.

Bitcoin Core 31.2 supports Linux kernel 3.17, macOS 14 and Windows 10 (version
1903) or newer. Whive Core has so far been tested on Linux and macOS only.

Notable changes
===============

Consensus
---------

- The block subsidy is defined as zero from the 64th halving (height
  13,440,000). 22.2.2 used the 100th, which left the result undefined in
  between. The subsidy already reaches zero at height 7,350,000, so the schedule
  up to height 13,440,000 is unchanged.

P2P
---

- Header synchronization checks DarkGravityWave difficulty before headers are
  stored, so Bitcoin Core's protection against low-work header floods also works
  on Whive.

Mining
------

- `whive-node` provides Bitcoin Core's IPC mining interface (`-ipcbind=unix`),
  which Stratum V2 template providers use. Pool and miner software must hash with
  yespower.

Test networks
-------------

- A Whive testnet4 is defined with its own genesis, network magic and ports. It
  has no seed nodes.

Changes from Bitcoin Core
=========================

Everything in Bitcoin Core 23.0 to 31.2 that does not conflict with the above is
included. See [Bitcoin Core's 31.2 release notes](release-notes/bitcoin-core-31.2.md)
and the older files in [doc/release-notes](release-notes).

Credits
=======

Thanks to everyone who contributed to Whive Core, and to the Bitcoin Core
developers, whose work this release is built on.
