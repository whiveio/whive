Whive Core 31.4 Release Notes (draft)
=====================================

Whive Core 31.4 has not been released yet. No binaries have been published;
build it from source as described in the [README](/README.md).

This version rebuilds Whive on Bitcoin Core 31.4. The previous Whive release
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

Whive Core 31.4 follows the same chain as the deployed 22.x and 29.x nodes. The
mainnet and testnet values are taken from the 22.2.2 source and recorded in
`whive/golden.json`.

Bitcoin Core 31.4 supports Linux kernel 3.17, macOS 14 and Windows 10 (version
1903) or newer. Whive Core has so far been tested on Linux and macOS only.

Notable changes
===============

Consensus
---------

- The block subsidy is defined as zero from the 64th halving (height
  13,440,000). 22.2.2 used the 100th, which left the result undefined in
  between. The subsidy already reaches zero at height 7,350,000, so the schedule
  up to height 13,440,000 is unchanged.

- The 11 mainnet checkpoints that Whive 29.x nodes enforce (up to height
  250,000) are kept, although Bitcoin Core removed checkpoints in 30.0. A fork
  that branches off below the last checkpoint is rejected, as on 29.x.

- A new checkpoint at height 354,000 is added. Once a node has that block, it
  rejects any reorg that forks off below it. The checkpoint is on the chain all
  nodes already follow, so this is not a hard fork.

- The minimum chain work and the default `-assumevalid` block are raised to
  block 354,000. A new node will not leave initial block download on a chain
  with less work than the real chain had at that height.

P2P
---

- Header synchronization checks DarkGravityWave difficulty before headers are
  stored, so Bitcoin Core's protection against low-work header floods also works
  on Whive.

- The yespower hash cache (`<datadir>/hashes`) stores only hashes that meet
  their header's proof-of-work target, so peers cannot fill the disk with junk
  headers. A cache written by an earlier release is rebuilt once, on the first
  start; it refills as blocks are read.

- Includes the fix for CVE-2026-117348 from Bitcoin Core 31.3.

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

Everything in Bitcoin Core 23.0 to 31.4 that does not conflict with the above is
included. See Bitcoin Core's release notes for
[31.4](release-notes/bitcoin-core-31.4.md),
[31.3](release-notes/bitcoin-core-31.3.md) and
[31.2](release-notes/bitcoin-core-31.2.md), and the older files in
[doc/release-notes](release-notes).

Credits
=======

Thanks to everyone who contributed to Whive Core, and to the Bitcoin Core
developers, whose work this release is built on.
