#pragma once
#include "tcp_socket.h"

struct ssl_ctx_st;
struct ssl_st;

// TLS client with mandatory peer verification (system trust store) and hostname checking.
class TlsSocket_ : public Tcpsock_ {
    ssl_ctx_st* ctx{};
    ssl_st* ssl{};

public:
    TlsSocket_();
    ~TlsSocket_() override;
    TlsSocket_(TlsSocket_&& other) noexcept;
    TlsSocket_& operator=(TlsSocket_&& other) noexcept;

    bool ready() const { return ctx != nullptr; }   // false if the trust store could not be loaded

    rType connect(const std::string& hostname, int portno) override;
    rType connectWithTimeout(const std::string& hostname, int portno, int timeout_ms) override;
    void Close() override;
    rType send(const std::string& packet) override;
    ssize_t recv(char* buffer, size_t max_size) override;
};
