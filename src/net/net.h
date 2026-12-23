// (0.91.19) Online play, the connection layer: plain TCP between the players' computers, the same on Windows (Winsock) and
// Linux / the Steam Deck (sockets). Nothing here blocks: a connection is driven by poll() once a frame, which sends what is
// queued and hands over every whole message that has arrived.
//
// A message on the wire: 'F' 'I', its type (one byte), 0, then its length (4 bytes, little-endian), then its body. A message
// over kMaxMessage, or one that doesn't start with 'F' 'I', closes the connection ("bad data"), so nothing a stranger sends can
// make the game hold more than that.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace net {

constexpr int kDefaultPort = 27360;
constexpr size_t kMaxMessage = size_t(32) << 20;  // 32 MB: a whole saved game fits many times over

bool init();  // once, before anything else here (Windows: WSAStartup); true when sockets work

struct Message {
    uint8_t type = 0;
    std::string body;
};

class Conn {
public:
    ~Conn();
    Conn(const Conn&) = delete;
    Conn& operator=(const Conn&) = delete;

    // Starts connecting to host (an address such as 192.168.1.20, or a name) and port; poll() finishes it. nullptr (and err)
    // when the address can't be read or no socket can be made.
    static std::unique_ptr<Conn> connect(const std::string& host, int port, std::string* err);

    enum class State { Connecting, Open, Closed };
    State state() const { return state_; }
    bool open() const { return state_ == State::Open; }
    bool closed() const { return state_ == State::Closed; }
    const std::string& error() const { return error_; }  // why it closed ("" when closed on purpose)
    const std::string& peer() const { return peer_; }    // the other computer's address

    // Queues a message (sent as the socket allows, by poll). Ignored once closed.
    void send(uint8_t type, const std::string& body);
    // Moves bytes both ways; every whole message that arrived is added to out. Never blocks.
    void poll(std::vector<Message>& out);
    // Sends what is queued, as far as the socket takes it right now (no reading).
    void pump() {
        if (state_ == State::Open) flush();
    }
    // Sends what is queued (as far as the socket takes it right now), then closes.
    void close(const std::string& why = "");
    size_t queuedBytes() const { return out_.size() - outPos_; }
    void sendRawForTest(const std::string& bytes) { out_ += bytes; }  // (the online test: bytes that aren't a message)

private:
    friend class Listener;
    Conn(intptr_t fd, State st, std::string peer);
    void fail(const std::string& why);
    void flush();
    intptr_t fd_;
    State state_;
    std::string peer_, error_;
    std::string in_, out_;
    size_t outPos_ = 0;
};

class Listener {
public:
    ~Listener();
    Listener(const Listener&) = delete;
    Listener& operator=(const Listener&) = delete;
    // Listens on every IPv4 address of this computer. nullptr (and err) if the port is taken.
    static std::unique_ptr<Listener> open(int port, std::string* err);
    std::unique_ptr<Conn> accept();  // a computer that just connected, or nullptr
    int port() const { return port_; }

private:
    Listener(intptr_t fd, int port) : fd_(fd), port_(port) {}
    intptr_t fd_;
    int port_;
};

// This computer's IPv4 addresses (home network, virtual LAN apps such as Tailscale or ZeroTier; not 127.x or 169.254.x)
std::vector<std::string> localAddresses();

}  // namespace net
