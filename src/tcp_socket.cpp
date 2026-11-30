// rah::net TCP client. Based on rAh legacy/ana_1/network/tcp_socket.cpp.
#include "tcp_socket.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/time.h>
#include <utility>

Tcpsock_::~Tcpsock_() { Tcpsock_::Close(); }

Tcpsock_::Tcpsock_(Tcpsock_&& other) noexcept
    : sockfd(std::exchange(other.sockfd, -1)),
      isConnected(std::exchange(other.isConnected, false)),
      timeoutMs_(other.timeoutMs_) {}

Tcpsock_& Tcpsock_::operator=(Tcpsock_&& other) noexcept {
    if (this != &other) {
        Tcpsock_::Close();
        sockfd = std::exchange(other.sockfd, -1);
        isConnected = std::exchange(other.isConnected, false);
        timeoutMs_ = other.timeoutMs_;
    }
    return *this;
}

void Tcpsock_::Close() {
    if (sockfd >= 0) ::close(sockfd);
    sockfd = -1;
    isConnected = false;
}

bool Tcpsock_::finishWrite() { return isConnected && sockfd >= 0 && ::shutdown(sockfd, SHUT_WR) == 0; }

bool Tcpsock_::setTimeoutMs(int timeout_ms) {
    if (!isConnected || sockfd < 0 || timeout_ms < 1) return false;
    timeval tv{};
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;
    if (::setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) != 0 ||
        ::setsockopt(sockfd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) != 0)
        return false;
    timeoutMs_ = timeout_ms;
    return true;
}

Tcpsock_::rType Tcpsock_::connect(const std::string& hostname, int portno) {
    return connectWithTimeout(hostname, portno, kDefaultTimeoutMs);
}

Tcpsock_::rType Tcpsock_::connectWithTimeout(const std::string& hostname, int portno, int timeout_ms) {
    const rType status = tcpConnect(hostname, portno, timeout_ms);
    if (status == rType::CONNECT_ && !setTimeoutMs(timeout_ms)) {
        Close();
        return rType::SOCKET_E;
    }
    return status;
}

Tcpsock_::rType Tcpsock_::send(const std::string& packet) {
    if (!isConnected) return rType::CONNECT_E;
    std::size_t sent = 0;
    while (sent < packet.size()) {
        ssize_t n = ::send(sockfd, packet.data() + sent, packet.size() - sent, MSG_NOSIGNAL);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return rType::SOCKET_E;
        sent += static_cast<std::size_t>(n);
    }
    return rType::CONNECT_;
}

ssize_t Tcpsock_::recv(char* buffer, size_t max_size) {
    if (!isConnected) {
        errno = ENOTCONN;
        return -1;
    }
    for (;;) {
        ssize_t n = ::recv(sockfd, buffer, max_size, 0);
        if (n < 0 && errno == EINTR) continue;
        return n;
    }
}

Tcpsock_::rType Tcpsock_::tcpConnect(const std::string& hostname, int portno, int timeout_ms) {
    Close();
    if (timeout_ms < 1 || portno < 1 || portno > 65535) return rType::SOCKET_E;

    addrinfo hints{};
    addrinfo* res = nullptr;
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    const std::string port_str = std::to_string(portno);
    if (::getaddrinfo(hostname.c_str(), port_str.c_str(), &hints, &res) != 0) return rType::HOSTN_E;

    int last_error = ECONNREFUSED;
    for (addrinfo* a = res; a != nullptr; a = a->ai_next) {
        const int fd = ::socket(a->ai_family, a->ai_socktype | SOCK_CLOEXEC, a->ai_protocol);
        if (fd < 0) { last_error = errno; continue; }

        const int flags = ::fcntl(fd, F_GETFL, 0);
        if (flags < 0 || ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
            last_error = errno;
            ::close(fd);
            continue;
        }

        bool ok = ::connect(fd, a->ai_addr, a->ai_addrlen) == 0;
        if (!ok && errno == EINPROGRESS) {
            pollfd p{fd, POLLOUT, 0};
            int ready;
            do ready = ::poll(&p, 1, timeout_ms);
            while (ready < 0 && errno == EINTR);
            if (ready == 0) last_error = ETIMEDOUT;
            else if (ready < 0) last_error = errno;
            else {
                int err = 0;
                socklen_t len = sizeof(err);
                if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) == 0 && err == 0) ok = true;
                else last_error = err ? err : errno;
            }
        } else if (!ok) {
            last_error = errno;
        }

        if (ok && ::fcntl(fd, F_SETFL, flags) == 0) {
            sockfd = fd;
            isConnected = true;
            break;
        }
        if (ok) last_error = errno;
        ::close(fd);
    }
    ::freeaddrinfo(res);
    if (!isConnected) {
        errno = last_error;
        return rType::SERV_E;
    }
    return rType::CONNECT_;
}
