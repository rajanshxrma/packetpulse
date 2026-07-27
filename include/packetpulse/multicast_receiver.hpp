#pragma once

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

namespace packetpulse {

// A non-blocking UDP multicast socket registered with a single-fd epoll instance. Linux-only
// on purpose - IP_ADD_MEMBERSHIP + epoll is the real kernel-level fast path this project is
// about; a portable abstraction over kqueue/IOCP would hide exactly the part that matters.
class MulticastReceiver {
public:
    MulticastReceiver(const std::string& group_ip, uint16_t port) {
        sock_ = ::socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
        if (sock_ < 0) throw std::runtime_error("socket() failed: " + std::string(std::strerror(errno)));

        int reuse = 1;
        ::setsockopt(sock_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        addr.sin_port = htons(port);
        if (::bind(sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
            ::close(sock_);
            throw std::runtime_error("bind() failed: " + std::string(std::strerror(errno)));
        }

        ip_mreq mreq{};
        mreq.imr_multiaddr.s_addr = ::inet_addr(group_ip.c_str());
        mreq.imr_interface.s_addr = htonl(INADDR_ANY);
        if (::setsockopt(sock_, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) < 0) {
            ::close(sock_);
            throw std::runtime_error("IP_ADD_MEMBERSHIP failed: " + std::string(std::strerror(errno)));
        }

        epoll_fd_ = ::epoll_create1(0);
        if (epoll_fd_ < 0) {
            ::close(sock_);
            throw std::runtime_error("epoll_create1() failed: " + std::string(std::strerror(errno)));
        }
        epoll_event ev{};
        ev.events = EPOLLIN;
        ev.data.fd = sock_;
        ::epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, sock_, &ev);
    }

    ~MulticastReceiver() {
        if (epoll_fd_ >= 0) ::close(epoll_fd_);
        if (sock_ >= 0) ::close(sock_);
    }

    MulticastReceiver(const MulticastReceiver&) = delete;
    MulticastReceiver& operator=(const MulticastReceiver&) = delete;

    // Blocks (via epoll_wait) until a datagram is ready or timeout_ms elapses, then reads it
    // into buf. Returns the number of bytes read, or -1 on timeout with no data.
    ssize_t receive(void* buf, size_t buf_len, int timeout_ms = -1) {
        epoll_event ev{};
        const int n = ::epoll_wait(epoll_fd_, &ev, 1, timeout_ms);
        if (n <= 0) return -1;
        return ::recv(sock_, buf, buf_len, 0);
    }

    int fd() const noexcept { return sock_; }

private:
    int sock_ = -1;
    int epoll_fd_ = -1;
};

}  // namespace packetpulse
