Whive Core integration/staging tree
=====================================

https://whive.io

What is Whive?
--------------

Whive is a blockchain protocol that extends the Bitcoin blockchain to enable
trustless rewards for engineering sustainable solutions.

Whive Core connects to the Whive peer-to-peer network to download and fully
validate blocks and transactions. It also includes a wallet and graphical user
interface, which can be optionally built. It is based on Bitcoin Core, and
differs from it mainly in its proof of work (yespower), its difficulty
adjustment (DarkGravityWave), its block reward and its network parameters.

Further information about Whive Core is available in the [doc folder](/doc).
Parts of that documentation still describe Bitcoin Core and use its program
names; see [Program and file names](#program-and-file-names).

Building
--------

```bash
cmake -B build
cmake --build build
cmake --install build   # optional
```

Add `-DBUILD_GUI=ON` to the first command to build the graphical interface,
`whive-qt`. See the build notes for the required packages and for options:

- [Dependencies](doc/dependencies.md)
- [macOS](doc/build-osx.md)
- [Unix](doc/build-unix.md)
- [Windows](doc/build-windows.md)
- [FreeBSD](doc/build-freebsd.md), [OpenBSD](doc/build-openbsd.md) and [NetBSD](doc/build-netbsd.md)

Program and file names
----------------------

| Bitcoin Core | Whive Core | |
| --- | --- | --- |
| `bitcoind` | `whived` | daemon |
| `bitcoin-node` | `whive-node` | daemon with the IPC mining interface |
| `bitcoin-cli` | `whive-cli` | RPC client |
| `bitcoin-qt` | `whive-qt` | graphical interface |
| `bitcoin-wallet`, `bitcoin-tx`, `bitcoin-util` | `whive-wallet`, `whive-tx`, `whive-util` | offline tools |
| `bitcoin` | `whive` | wrapper for the programs above |
| `bitcoin.conf` | `whive.conf` | configuration file |

CMake target names are unchanged from Bitcoin Core, so a single program is built
with, for example, `cmake --build build --target bitcoind`.

Default data directory, which also holds `whive.conf`:

| System | Data directory |
| --- | --- |
| Linux | `$HOME/.whive/` |
| macOS | `$HOME/Library/Application Support/Whive/` |
| Windows | `%LOCALAPPDATA%\Whive\`, or `%APPDATA%\Whive\` if it already exists |

On mainnet, Whive Core uses port 8372 for peers and port 1867 for RPC.

License
-------

Whive Core is released under the terms of the MIT license. See [COPYING](COPYING) for more
information or see https://opensource.org/license/MIT.

Development Process
-------------------

[Tags](https://github.com/whiveio/whive/tags) indicate official release
versions of Whive Core. Branches are not guaranteed to be stable.

Whive's own code is kept in [src/whive](/src/whive) where possible, so that new
Bitcoin Core releases can be adopted with few conflicts. Whive's consensus and
network values are recorded in [whive/golden.json](/whive/golden.json). After
any change or merge, check the tree against them:

```bash
test/lint/lint-whive.py
```

The contribution workflow is described in [CONTRIBUTING.md](CONTRIBUTING.md)
and useful hints for developers can be found in [doc/developer-notes.md](doc/developer-notes.md).

Testing
-------

Unit tests are built by default and can be run with `ctest --test-dir build`.
Further details can be found in [/src/test/README.md](/src/test/README.md).

There are also [regression and integration tests](/test), written in Python.
They can be run, if the [test dependencies](/test) are installed, with
`build/test/functional/test_runner.py`. These tests mine many yespower blocks:
on a slow or busy machine, add `--timeout-factor=4`.

Changes should be tested by somebody other than the developer who wrote the
code. This is especially important for large or high-risk changes.

Useful links
------------

* Website: https://whive.io
* Issues: https://github.com/whiveio/whive/issues
* Twitter: https://twitter.com/whiveio
* Telegram: https://t.me/whiveio
