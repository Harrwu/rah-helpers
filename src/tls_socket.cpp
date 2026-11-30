// rah::net TLS client. Based on rAh legacy/ana_1/network/tls_socket.cpp.
#include "tls_socket.h"

#include <algorithm>
#include <climits>
#include <iostream>
#include <openssl/err.h>
#include <openssl/ssl.h>
#include <utility>

TlsSocket_::TlsSocket_() {
    OPENSSL_init_ssl(0, nullptr);
    ctx = SSL_CTX_new(TLS_client_method());
    if (!ctx) {
        std::cerr << "rah::net: unable to create SSL context\n";
        return;
    }
    // Credentials must never be sent over an unauthenticated TLS socket.
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER, nullptr);
    SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
    if (SSL_CTX_set_default_verify_paths(ctx) != 1) {
        std::cerr << "rah::net: unable to load TLS trust store\n";
        SSL_CTX_free(ctx);
        ctx = nullptr;
    }
}

TlsSocket_::~TlsSocket_() {
    TlsSocket_::Close();
    if (ctx) SSL_CTX_free(ctx);
}

TlsSocket_::TlsSocket_(TlsSocket_&& other) noexcept
    : Tcpsock_(std::move(other)), ctx(std::exchange(other.ctx, nullptr)), ssl(std::exchange(other.ssl, nullptr)) {}

TlsSocket_& TlsSocket_::operator=(TlsSocket_&& other) noexcept {
    if (this != &other) {
        TlsSocket_::Close();
        if (ctx) SSL_CTX_free(ctx);
        Tcpsock_::operator=(std::move(other));
        ctx = std::exchange(other.ctx, nullptr);
        ssl = std::exchange(other.ssl, nullptr);
    }
    return *this;
}

Tcpsock_::rType TlsSocket_::connect(const std::string& hostname, int portno) {
    return connectWithTimeout(hostname, portno, kDefaultTimeoutMs);
}

Tcpsock_::rType TlsSocket_::connectWithTimeout(const std::string& hostname, int portno, int timeout_ms) {
    TlsSocket_::Close();
    if (!ctx || hostname.empty()) return rType::CONNECT_E;
    // Base connect also applies the send/receive timeout, which bounds the handshake.
    const rType base = Tcpsock_::connectWithTimeout(hostname, portno, timeout_ms);
    if (base != rType::CONNECT_) return base;

    ERR_clear_error();
    ssl = SSL_new(ctx);
    bool ok = ssl && SSL_set_tlsext_host_name(ssl, hostname.c_str()) == 1 &&
              SSL_set1_host(ssl, hostname.c_str()) == 1 && SSL_set_fd(ssl, sockfd) == 1 &&
              SSL_connect(ssl) == 1;
    if (ok) {
        X509* peer = SSL_get1_peer_certificate(ssl);
        ok = peer && SSL_get_verify_result(ssl) == X509_V_OK;
        X509_free(peer);
    }
    if (!ok) {
        std::cerr << "rah::net: TLS handshake or peer verification failed for " << hostname << "\n";
        TlsSocket_::Close();
        return rType::CONNECT_E;
    }
    return rType::CONNECT_;
}

Tcpsock_::rType TlsSocket_::send(const std::string& packet) {
    if (!isConnected || !ssl) return rType::CONNECT_E;
    std::size_t sent = 0;
    while (sent < packet.size()) {
        const int chunk = static_cast<int>(std::min<std::size_t>(packet.size() - sent, INT_MAX));
        const int n = SSL_write(ssl, packet.data() + sent, chunk);
        if (n <= 0) {
            if (SSL_get_error(ssl, n) == SSL_ERROR_SYSCALL && errno == EINTR) continue;
            return rType::CONNECT_E;
        }
        sent += static_cast<std::size_t>(n);
    }
    return rType::CONNECT_;
}

ssize_t TlsSocket_::recv(char* buffer, size_t max_size) {
    if (!isConnected || !ssl) {
        errno = ENOTCONN;
        return -1;
    }
    const int want = static_cast<int>(std::min<std::size_t>(max_size, INT_MAX));
    for (;;) {
        const int n = SSL_read(ssl, buffer, want);
        if (n > 0) return n;
        const int err = SSL_get_error(ssl, n);
        if (err == SSL_ERROR_ZERO_RETURN) return 0;
        if (err == SSL_ERROR_SYSCALL && errno == EINTR) continue;
        return -1;
    }
}

void TlsSocket_::Close() {
    if (ssl) {
        if (isConnected) SSL_shutdown(ssl);
        SSL_free(ssl);
        ssl = nullptr;
    }
    Tcpsock_::Close();
}
