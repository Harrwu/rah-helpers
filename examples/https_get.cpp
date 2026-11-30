// Usage: example_https [host]  - fetches / over HTTPS and prints the status line.
#include <tls_socket.h>
#include "rah/json/json.hpp"
#include <iostream>
int main(int argc, char** argv) {
    std::string host = argc > 1 ? argv[1] : "example.com";
    TlsSocket_ s;
    if (s.connect(host, 443) != Tcpsock_::rType::CONNECT_) return 1;
    s.send("GET / HTTP/1.1\r\nHost: " + host + "\r\nConnection: close\r\n\r\n");
    char buf[4096];
    ssize_t n = s.recv(buf, sizeof buf);
    if (n <= 0) return 1;
    std::string r(buf, n);
    std::cout << r.substr(0, r.find("\r\n")) << "\n";
    std::cout << rah::json::Json::object({{"host", host}, {"bytes", n}}).dump() << "\n";
}
