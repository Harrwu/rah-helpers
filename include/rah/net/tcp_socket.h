#pragma once
// rah::net: small blocking TCP / TLS client sockets (POSIX + OpenSSL).
// Extracted from rAh legacy/ana_1/network. Class names are kept for drop-in compatibility.
#include <sys/types.h>
// Kept for drop-in compatibility: the original header exposed these to its users.
#include <cerrno>
#include <cstring>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#include <string>

class Tcpsock_ {
protected:
    int sockfd{-1};
    bool isConnected{false};
    int timeoutMs_{10000};

public:
    enum class rType { SOCKET_E, SERV_E, CONNECT_E, CONNECT_, HOSTN_E };

    static constexpr int kDefaultTimeoutMs = 10000;

    Tcpsock_() = default;
    virtual ~Tcpsock_();

    // A socket owns its file descriptor: no copies (they would double-close), moves are fine.
    Tcpsock_(const Tcpsock_&) = delete;
    Tcpsock_& operator=(const Tcpsock_&) = delete;
    Tcpsock_(Tcpsock_&& other) noexcept;
    Tcpsock_& operator=(Tcpsock_&& other) noexcept;

    // Connect with the default 10 s timeout, then apply it as send/receive timeout.
    virtual rType connect(const std::string& hostname, int portno);
    // Connect with a custom timeout (also used as the send/receive timeout).
    virtual rType connectWithTimeout(const std::string& hostname, int portno, int timeout_ms);
    virtual void Close();

    bool connected() const { return isConnected; }
    int fd() const { return sockfd; }
    bool finishWrite();                         // half-close: shutdown(SHUT_WR)
    virtual bool setTimeoutMs(int timeout_ms);  // send and receive timeouts on a connected socket

    // Sends the whole packet (retries short writes and EINTR). CONNECT_ on success.
    virtual rType send(const std::string& packet);
    // Returns bytes read, 0 on orderly close, -1 on error/timeout (errno set). Retries EINTR.
    virtual ssize_t recv(char* buffer, size_t max_size);

protected:
    rType tcpConnect(const std::string& hostname, int portno, int timeout_ms);
};
