# rah

Small C++20 libraries extracted from rAh:

- **rah::json**: owning JSON value, strict parser, Python-compatible canonical `dump()`, sha256, file helpers.
  `#include <rah/json/json.hpp>` (namespace `rah::json`), or `rah/json/ana_opportunity_compat.hpp` for old `ana::opportunity` code.
- **rah::net**: blocking TCP / TLS (OpenSSL, verified) client sockets `Tcpsock_` and `TlsSocket_`.
  `#include <tls_socket.h>` or `<rah/net/tls_socket.h>`.

## Build and install

    cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr/local   # or $HOME/.local
    cmake --build build -j && ctest --test-dir build
    sudo cmake --install build

## Use

CMake:

    find_package(rah REQUIRED)
    target_link_libraries(app PRIVATE rah::rah)   # or rah::json / rah::net

pkg-config:

    g++ -std=c++20 main.cpp $(pkg-config --cflags --libs --static rah)

Note: this source tree was rebuilt on 2026-12-01 after the original was deleted. Headers are the
installed originals; sources were rewritten from rAh (rAh_1/support/json.cpp, legacy/ana_1/network).
