// (0.91.19) Online play, the connection layer - see net.h.
#include "net/net.h"

#include <algorithm>
#include <cstring>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
using SockLen = int;
static const intptr_t kNoSocket = intptr_t(INVALID_SOCKET);
static int lastError() { return WSAGetLastError(); }
static bool wouldBlock(int e) { return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS || e == WSAEALREADY; }
static void closeSocket(intptr_t fd) { closesocket(SOCKET(fd)); }
static bool setNonBlocking(intptr_t fd) {
    u_long on = 1;
    return ioctlsocket(SOCKET(fd), FIONBIO, &on) == 0;
}
#define TI4_SENDFLAGS 0
#define SOCKET_CAST(fd) SOCKET(fd)
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using SockLen = socklen_t;
static const intptr_t kNoSocket = -1;
static int lastError() { return errno; }
static bool wouldBlock(int e) { return e == EWOULDBLOCK || e == EAGAIN || e == EINPROGRESS || e == EALREADY; }
static void closeSocket(intptr_t fd) { ::close(int(fd)); }
static bool setNonBlocking(intptr_t fd) {
    const int fl = fcntl(int(fd), F_GETFL, 0);
    return fl >= 0 && fcntl(int(fd), F_SETFL, fl | O_NONBLOCK) == 0;
}
#define TI4_SENDFLAGS MSG_NOSIGNAL
#define SOCKET_CAST(fd) int(fd)
#endif

namespace net {

namespace {
constexpr size_t kHeader = 8;

std::string addrText(const sockaddr* sa) {
    char buf[64] = {0};
    if (sa->sa_family == AF_INET) {
        const sockaddr_in* a = reinterpret_cast<const sockaddr_in*>(sa);
        inet_ntop(AF_INET, const_cast<in_addr*>(&a->sin_addr), buf, sizeof buf);
    } else if (sa->sa_family == AF_INET6) {
        const sockaddr_in6* a = reinterpret_cast<const sockaddr_in6*>(sa);
        inet_ntop(AF_INET6, const_cast<in6_addr*>(&a->sin6_addr), buf, sizeof buf);
    }
    return buf;
}

void tune(intptr_t fd) {
    int one = 1;
    setsockopt(SOCKET_CAST(fd), IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&one), sizeof one);
}
}  // namespace

bool init() {
#ifdef _WIN32
    static int done = 0;
    if (!done) {
        WSADATA w;
        done = WSAStartup(MAKEWORD(2, 2), &w) == 0 ? 1 : -1;
    }
    return done > 0;
#else
    return true;
#endif
}

// ------------------------------------------------------------------ Conn
Conn::Conn(intptr_t fd, State st, std::string peer) : fd_(fd), state_(st), peer_(std::move(peer)) {}

Conn::~Conn() {
    if (fd_ != kNoSocket) closeSocket(fd_);
}

std::unique_ptr<Conn> Conn::connect(const std::string& host, int port, std::string* err) {
    if (!init()) {
        if (err) *err = "The network can't be used on this computer.";
        return nullptr;
    }
    if (host.empty() || port <= 0 || port > 65535) {
        if (err) *err = "That isn't an address.";
        return nullptr;
    }
    addrinfo hints;
    std::memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    const std::string portText = std::to_string(port);
    if (getaddrinfo(host.c_str(), portText.c_str(), &hints, &res) != 0 || !res) {
        if (err) *err = "That address can't be found.";
        return nullptr;
    }
    const addrinfo* pick = res;  // IPv4 first when the name has both
    for (const addrinfo* r = res; r; r = r->ai_next)
        if (r->ai_family == AF_INET) {
            pick = r;
            break;
        }
    const intptr_t fd = intptr_t(socket(pick->ai_family, SOCK_STREAM, IPPROTO_TCP));
    if (fd == kNoSocket || !setNonBlocking(fd)) {
        if (fd != kNoSocket) closeSocket(fd);
        freeaddrinfo(res);
        if (err) *err = "No connection can be made on this computer.";
        return nullptr;
    }
    tune(fd);
    const std::string peer = addrText(pick->ai_addr);
    const int rc = ::connect(SOCKET_CAST(fd), pick->ai_addr, SockLen(pick->ai_addrlen));
    freeaddrinfo(res);
    State st = State::Open;
    if (rc != 0) {
        const int e = lastError();
        if (!wouldBlock(e)) {
            closeSocket(fd);
            if (err) *err = "The other computer can't be reached.";
            return nullptr;
        }
        st = State::Connecting;
    }
    return std::unique_ptr<Conn>(new Conn(fd, st, peer));
}

void Conn::fail(const std::string& why) {
    if (state_ == State::Closed) return;
    state_ = State::Closed;
    error_ = why;
    if (fd_ != kNoSocket) closeSocket(fd_);
    fd_ = kNoSocket;
}

void Conn::send(uint8_t type, const std::string& body) {
    if (state_ == State::Closed || body.size() > kMaxMessage) return;
    const uint32_t n = uint32_t(body.size());
    const char h[kHeader] = {'F', 'I', char(type), 0, char(n & 0xff), char((n >> 8) & 0xff), char((n >> 16) & 0xff), char((n >> 24) & 0xff)};
    if (outPos_ > 0 && outPos_ == out_.size()) out_.clear(), outPos_ = 0;
    out_.append(h, kHeader);
    out_.append(body);
}

void Conn::flush() {
    while (state_ == State::Open && outPos_ < out_.size()) {
        const size_t chunk = std::min<size_t>(out_.size() - outPos_, 1 << 16);
        const int n = int(::send(SOCKET_CAST(fd_), out_.data() + outPos_, int(chunk), TI4_SENDFLAGS));
        if (n > 0) {
            outPos_ += size_t(n);
            continue;
        }
        if (n < 0 && wouldBlock(lastError())) break;
        fail("The connection was lost.");
        return;
    }
    if (outPos_ == out_.size()) out_.clear(), outPos_ = 0;
    else if (outPos_ > (1u << 20)) out_.erase(0, outPos_), outPos_ = 0;
}

void Conn::poll(std::vector<Message>& out) {
    if (state_ == State::Connecting) {
        fd_set w, x;
        FD_ZERO(&w);
        FD_ZERO(&x);
        FD_SET(SOCKET_CAST(fd_), &w);
        FD_SET(SOCKET_CAST(fd_), &x);
        timeval tv = {0, 0};
        const int r = select(int(fd_ + 1), nullptr, &w, &x, &tv);
        if (r < 0) return fail("The other computer can't be reached.");
        if (r == 0) return;
        int soErr = 0;
        SockLen len = sizeof soErr;
        getsockopt(SOCKET_CAST(fd_), SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&soErr), &len);
        if (soErr != 0 || FD_ISSET(SOCKET_CAST(fd_), &x)) return fail("The other computer can't be reached.");
        state_ = State::Open;
    }
    if (state_ != State::Open) return;
    flush();
    char buf[1 << 16];
    for (int rounds = 0; rounds < 64 && state_ == State::Open; ++rounds) {
        const int n = int(::recv(SOCKET_CAST(fd_), buf, int(sizeof buf), 0));
        if (n > 0) {
            in_.append(buf, size_t(n));
            continue;
        }
        if (n == 0) {
            fail("The other computer closed the connection.");
            break;
        }
        if (wouldBlock(lastError())) break;
        fail("The connection was lost.");
        break;
    }
    size_t pos = 0;
    while (in_.size() - pos >= kHeader) {
        const unsigned char* h = reinterpret_cast<const unsigned char*>(in_.data() + pos);
        if (h[0] != 'F' || h[1] != 'I' || h[3] != 0) {
            in_.clear();
            fail("bad data");
            return;
        }
        const size_t n = size_t(h[4]) | size_t(h[5]) << 8 | size_t(h[6]) << 16 | size_t(h[7]) << 24;
        if (n > kMaxMessage) {
            in_.clear();
            fail("bad data");
            return;
        }
        if (in_.size() - pos - kHeader < n) break;
        Message m;
        m.type = h[2];
        m.body = in_.substr(pos + kHeader, n);
        out.push_back(std::move(m));
        pos += kHeader + n;
    }
    if (pos) in_.erase(0, pos);
}

void Conn::close(const std::string& why) {
    if (state_ == State::Open) flush();
    fail(why);
}

// -------------------------------------------------------------- Listener
Listener::~Listener() {
    if (fd_ != kNoSocket) closeSocket(fd_);
}

std::unique_ptr<Listener> Listener::open(int port, std::string* err) {
    if (!init()) {
        if (err) *err = "The network can't be used on this computer.";
        return nullptr;
    }
    const intptr_t fd = intptr_t(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (fd == kNoSocket) {
        if (err) *err = "No connection can be made on this computer.";
        return nullptr;
    }
#ifndef _WIN32
    int one = 1;  // (a game hosted again right away can have the port back; Windows' version of this would share it)
    setsockopt(int(fd), SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
#endif
    sockaddr_in a;
    std::memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    a.sin_port = htons(uint16_t(port));
    if (bind(SOCKET_CAST(fd), reinterpret_cast<sockaddr*>(&a), sizeof a) != 0 || listen(SOCKET_CAST(fd), 8) != 0 || !setNonBlocking(fd)) {
        closeSocket(fd);
        if (err) *err = "Port " + std::to_string(port) + " is already in use (is another game hosting?).";
        return nullptr;
    }
    return std::unique_ptr<Listener>(new Listener(fd, port));
}

std::unique_ptr<Conn> Listener::accept() {
    sockaddr_storage a;
    SockLen len = sizeof a;
    const intptr_t c = intptr_t(::accept(SOCKET_CAST(fd_), reinterpret_cast<sockaddr*>(&a), &len));
    if (c == kNoSocket) return nullptr;
    if (!setNonBlocking(c)) {
        closeSocket(c);
        return nullptr;
    }
    tune(c);
    return std::unique_ptr<Conn>(new Conn(c, Conn::State::Open, addrText(reinterpret_cast<sockaddr*>(&a))));
}

// ------------------------------------------------------------- addresses
std::vector<std::string> localAddresses() {
    std::vector<std::string> out;
    auto keep = [&](const sockaddr* sa) {
        if (!sa || sa->sa_family != AF_INET) return;
        const uint32_t ip = ntohl(reinterpret_cast<const sockaddr_in*>(sa)->sin_addr.s_addr);
        if ((ip >> 24) == 127 || (ip >> 16) == 0xa9fe || ip == 0) return;  // loopback, link-local (no address given)
        const std::string t = addrText(sa);
        for (const std::string& s : out)
            if (s == t) return;
        out.push_back(t);
    };
#ifdef _WIN32
    if (!init()) return out;
    ULONG size = 16 * 1024;
    std::vector<unsigned char> buf;
    for (int tries = 0; tries < 3; ++tries) {
        buf.resize(size);
        const ULONG r = GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr,
                                             reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data()), &size);
        if (r == ERROR_BUFFER_OVERFLOW) continue;
        if (r != NO_ERROR) return out;
        for (IP_ADAPTER_ADDRESSES* ad = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data()); ad; ad = ad->Next) {
            if (ad->OperStatus != IfOperStatusUp) continue;
            for (IP_ADAPTER_UNICAST_ADDRESS* u = ad->FirstUnicastAddress; u; u = u->Next) keep(u->Address.lpSockaddr);
        }
        break;
    }
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return out;
    for (ifaddrs* i = list; i; i = i->ifa_next) keep(i->ifa_addr);
    freeifaddrs(list);
#endif
    return out;
}

}  // namespace net
