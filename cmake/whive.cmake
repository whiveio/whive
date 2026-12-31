# Copyright (c) 2026-present The Whive Core developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or https://opensource.org/license/mit/.

# Whive's installed file names. Upstream's CMake target names are kept, so
# upstream's build files merge cleanly; only the files written to disk are
# renamed. Included once, after every target is defined.

set(WHIVE_OUTPUT_NAMES
  bitcoind           whived
  bitcoin-node       whive-node
  bitcoin-cli        whive-cli
  bitcoin-tx         whive-tx
  bitcoin-util       whive-util
  bitcoin-wallet     whive-wallet
  bitcoin-qt         whive-qt
  bitcoin-gui        whive-gui
  bitcoin            whive
  bitcoin-chainstate whive-chainstate
  test_bitcoin       test_whive
  test_bitcoin-qt    test_whive-qt
  bench_bitcoin      bench_whive
)

list(LENGTH WHIVE_OUTPUT_NAMES _whive_n)
math(EXPR _whive_last "${_whive_n} - 1")
foreach(_whive_i RANGE 0 ${_whive_last} 2)
  math(EXPR _whive_j "${_whive_i} + 1")
  list(GET WHIVE_OUTPUT_NAMES ${_whive_i} _whive_target)
  list(GET WHIVE_OUTPUT_NAMES ${_whive_j} _whive_name)
  if(TARGET ${_whive_target})
    set_target_properties(${_whive_target} PROPERTIES OUTPUT_NAME ${_whive_name})
  endif()
endforeach()

# The functional test framework builds and solves blocks in Python. Whive's
# block hash is yespower, which is far too slow in pure Python, so expose the
# node's own yespower sources as a small shared library that
# test/functional/test_framework/whive.py loads with ctypes. Same three files
# as bitcoin_crypto, so Python-built blocks hash exactly as the node hashes them.
enable_language(C)
add_library(whive_yespower SHARED
  ${PROJECT_SOURCE_DIR}/src/crypto/yespower/sha256.c
  ${PROJECT_SOURCE_DIR}/src/crypto/yespower/yespower-opt.c
  ${PROJECT_SOURCE_DIR}/src/crypto/yespower/yespower.c
)
target_compile_options(whive_yespower PRIVATE $<IF:$<C_COMPILER_ID:MSVC>,/w,-w>)
# As in src/crypto: keep yespower optimized in Debug builds.
target_compile_options(whive_yespower PRIVATE $<$<AND:$<CONFIG:Debug>,$<NOT:$<C_COMPILER_ID:MSVC>>>:-O2>)
# Python cannot load a sanitizer-instrumented library.
target_compile_options(whive_yespower PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-fno-sanitize=all>)
target_link_options(whive_yespower PRIVATE $<$<NOT:$<C_COMPILER_ID:MSVC>>:-fno-sanitize=all>)
# A MinGW DLL otherwise imports libgcc_s_seh-1.dll, which Windows test machines lack.
if(MINGW)
  target_link_options(whive_yespower PRIVATE -static)
endif()
set_target_properties(whive_yespower PROPERTIES
  C_VISIBILITY_PRESET default
  WINDOWS_EXPORT_ALL_SYMBOLS ON
  # The generator expression stops Visual Studio appending the configuration.
  LIBRARY_OUTPUT_DIRECTORY $<1:${PROJECT_BINARY_DIR}/lib>
  RUNTIME_OUTPUT_DIRECTORY $<1:${PROJECT_BINARY_DIR}/lib>
)
