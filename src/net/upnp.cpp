// Fallen Imperium - opening the way for friends over the internet (0.91.31). See upnp.h.
#include "net/upnp.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <random>
#include <vector>

#include "core/log.h"
#include "net/net.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
using Sock = SOCKET;
using SockLen = int;
static const Sock kBad = INVALID_SOCKET;
static void closeSock(Sock s) { closesocket(s); }
static bool inProgress() {
    const int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
}
static void nonBlocking(Sock s, bool on) {
    u_long v = on ? 1 : 0;
    ioctlsocket(s, FIONBIO, &v);
}
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using Sock = int;
using SockLen = socklen_t;
static const Sock kBad = -1;
static void closeSock(Sock s) { ::close(s); }
static bool inProgress() { return errno == EINPROGRESS || errno == EWOULDBLOCK || errno == EAGAIN; }
static void nonBlocking(Sock s, bool on) {
    const int fl = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, on ? (fl | O_NONBLOCK) : (fl & ~O_NONBLOCK));
}
#endif

namespace upnp {
namespace {

using Clock = std::chrono::steady_clock;

int msLeft(Clock::time_point until) {
    return int(std::max<long long>(0, std::chrono::duration_cast<std::chrono::milliseconds>(until - Clock::now()).count()));
}

// ready to read (or write) within ms
bool waitFor(Sock s, bool write, int ms) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(s, &set);
    timeval tv;
    tv.tv_sec = ms / 1000;
    tv.tv_usec = (ms % 1000) * 1000;
    return select(int(s) + 1, write ? nullptr : &set, write ? &set : nullptr, nullptr, &tv) > 0;
}

bool lowerStarts(const std::string& s, const char* prefix) {
    for (size_t i = 0; prefix[i]; ++i)
        if (i >= s.size() || std::tolower(static_cast<unsigned char>(s[i])) != prefix[i]) return false;
    return true;
}

struct Url {
    std::string host;
    int port = 80;
    std::string path = "/";
};
bool parseUrl(const std::string& u, Url& out) {
    if (!lowerStarts(u, "http://")) return false;
    const size_t slash = u.find('/', 7);
    const std::string hp = u.substr(7, slash == std::string::npos ? std::string::npos : slash - 7);
    out.path = slash == std::string::npos ? "/" : u.substr(slash);
    const size_t colon = hp.rfind(':');
    out.host = colon == std::string::npos ? hp : hp.substr(0, colon);
    out.port = colon == std::string::npos ? 80 : std::atoi(hp.substr(colon + 1).c_str());
    return !out.host.empty() && out.port > 0 && out.port < 65536;
}

bool resolve(const std::string& host, int port, int type, sockaddr_in& out) {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = type;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0 || !res) return false;
    std::memcpy(&out, res->ai_addr, sizeof out);
    freeaddrinfo(res);
    return true;
}

std::string ipText(const in_addr& a) {
    char buf[INET_ADDRSTRLEN] = {};
    inet_ntop(AF_INET, const_cast<in_addr*>(&a), buf, sizeof buf);
    return buf;
}

Sock tcpConnect(const std::string& host, int port, int ms, std::string* localIp) {
    sockaddr_in to{};
    if (!resolve(host, port, SOCK_STREAM, to)) return kBad;
    Sock s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == kBad) return kBad;
    nonBlocking(s, true);
    if (connect(s, reinterpret_cast<sockaddr*>(&to), sizeof to) != 0) {
        if (!inProgress() || !waitFor(s, true, ms)) {
            closeSock(s);
            return kBad;
        }
        int e = 0;
        SockLen len = sizeof e;
        getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&e), &len);
        if (e != 0) {
            closeSock(s);
            return kBad;
        }
    }
    if (localIp) {
        sockaddr_in me{};
        SockLen len = sizeof me;
        if (getsockname(s, reinterpret_cast<sockaddr*>(&me), &len) == 0) *localIp = ipText(me.sin_addr);
    }
    return s;
}

std::string dechunk(const std::string& b) {
    std::string out;
    size_t p = 0;
    while (p < b.size()) {
        const size_t eol = b.find("\r\n", p);
        if (eol == std::string::npos) break;
        const size_t n = std::strtoul(b.substr(p, eol - p).c_str(), nullptr, 16);
        if (n == 0) break;
        out += b.substr(eol + 2, n);
        p = eol + 2 + n + 2;
    }
    return out;
}

// one HTTP request (the connection closes after it): the status and the body
bool http(const std::string& url, const std::string& method, const std::string& extra, const std::string& body, int ms, int& status,
          std::string& reply, std::string* localIp) {
    Url u;
    if (!parseUrl(url, u)) return false;
    const Clock::time_point until = Clock::now() + std::chrono::milliseconds(ms);
    Sock s = tcpConnect(u.host, u.port, ms, localIp);
    if (s == kBad) return false;
    std::string req = method + " " + u.path + " HTTP/1.1\r\nHost: " + u.host + ":" + std::to_string(u.port) +
                      "\r\nUser-Agent: FallenImperium UPnP/1.1\r\n" + extra;
    if (!body.empty() || method == "POST") req += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    req += "Connection: close\r\n\r\n" + body;
    size_t sent = 0;
    while (sent < req.size()) {
        if (!waitFor(s, true, msLeft(until))) {
            closeSock(s);
            return false;
        }
        const int n = int(::send(s, req.data() + sent, int(req.size() - sent), 0));
        if (n <= 0 && !inProgress()) {
            closeSock(s);
            return false;
        }
        if (n > 0) sent += size_t(n);
    }
    std::string in;
    char buf[4096];
    while (in.size() < (size_t(1) << 20) && waitFor(s, false, msLeft(until))) {
        const int n = int(::recv(s, buf, sizeof buf, 0));
        if (n > 0) in.append(buf, size_t(n));
        else if (n == 0 || !inProgress()) break;
    }
    closeSock(s);
    const size_t head = in.find("\r\n\r\n");
    if (!lowerStarts(in, "http/") || head == std::string::npos) return false;
    status = std::atoi(in.c_str() + in.find(' ') + 1);
    const std::string headers = in.substr(0, head + 2);
    reply = in.substr(head + 4);
    std::string te = headerValue(headers, "transfer-encoding");
    std::transform(te.begin(), te.end(), te.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (te.find("chunked") != std::string::npos) reply = dechunk(reply);
    const std::string cl = headerValue(headers, "content-length");
    if (!cl.empty() && size_t(std::atol(cl.c_str())) < reply.size()) reply.resize(size_t(std::atol(cl.c_str())));
    return true;
}

// a SOAP action on the router's connection service: true when it answered 200; else its UPnP error code (718 a conflict, 725
// permanent leases only, ...) or -1
bool soap(const std::string& control, const std::string& service, const char* action, const std::string& args, int ms,
          std::string& reply, int& upnpError) {
    upnpError = -1;
    const std::string body = std::string("<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
                                         "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:") +
                             action + " xmlns:u=\"" + service + "\">" + args + "</u:" + action + "></s:Body></s:Envelope>\r\n";
    const std::string extra = "Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"" + service + "#" + action + "\"\r\n";
    int status = 0;
    if (!http(control, "POST", extra, body, ms, status, reply, nullptr)) return false;
    if (status == 200) return true;
    const std::string code = tagText(reply, "errorCode");
    upnpError = code.empty() ? status : std::atoi(code.c_str());
    return false;
}

// SSDP: every router on the home network that answers "where is your description?"
std::vector<std::string> discover(int ms, const std::function<bool()>& stopping) {
    std::vector<std::string> found;
    Sock s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == kBad) return found;
    sockaddr_in any{};
    any.sin_family = AF_INET;
    bind(s, reinterpret_cast<sockaddr*>(&any), sizeof any);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    bool multicast = true;
    const char* over = std::getenv("TI4_UPNP_SSDP");  // (tests: "ip:port", one answerer instead of the home network)
    if (over && *over) {
        const std::string o = over;
        const size_t colon = o.rfind(':');
        inet_pton(AF_INET, o.substr(0, colon).c_str(), &to.sin_addr);
        to.sin_port = htons(uint16_t(std::atoi(o.substr(colon + 1).c_str())));
        multicast = false;
    } else {
        inet_pton(AF_INET, "239.255.255.250", &to.sin_addr);
        to.sin_port = htons(1900);
        const unsigned char ttl = 2;
        setsockopt(s, IPPROTO_IP, IP_MULTICAST_TTL, reinterpret_cast<const char*>(&ttl), sizeof ttl);
    }
    static const char* kTargets[] = {"urn:schemas-upnp-org:device:InternetGatewayDevice:1", "urn:schemas-upnp-org:device:InternetGatewayDevice:2",
                                     "urn:schemas-upnp-org:service:WANIPConnection:1", "urn:schemas-upnp-org:service:WANPPPConnection:1"};
    auto sendAll = [&]() {
        std::vector<std::string> ifaces;
        if (multicast) ifaces = net::localAddresses();
        ifaces.insert(ifaces.begin(), std::string());  // (the default way out, then each network this computer is on)
        for (const std::string& ifc : ifaces) {
            if (!ifc.empty()) {
                in_addr a{};
                inet_pton(AF_INET, ifc.c_str(), &a);
                setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char*>(&a), sizeof a);
            }
            for (const char* st : kTargets) {
                const std::string msg = std::string("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nST: ") + st +
                                        "\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\n\r\n";
                sendto(s, msg.data(), int(msg.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof to);
            }
        }
    };
    const Clock::time_point start = Clock::now(), until = start + std::chrono::milliseconds(ms);
    sendAll();
    bool again = false;
    char buf[2048];
    while (msLeft(until) > 0 && !stopping()) {
        if (!again && msLeft(until) < ms / 2) {  // (UDP: once more, in case the first went missing)
            again = true;
            sendAll();
        }
        if (!waitFor(s, false, std::min(msLeft(until), 200))) continue;
        sockaddr_in from{};
        SockLen fl = sizeof from;
        const int n = int(recvfrom(s, buf, sizeof buf - 1, 0, reinterpret_cast<sockaddr*>(&from), &fl));
        if (n <= 0) continue;
        const std::string loc = headerValue(std::string(buf, size_t(n)), "location");
        if (!loc.empty() && std::find(found.begin(), found.end(), loc) == found.end()) found.push_back(loc);
        if (!found.empty() && Clock::now() - start > std::chrono::milliseconds(800)) break;  // (the routers have answered by now)
    }
    closeSock(s);
    return found;
}

// STUN (RFC 5389): a server on the internet says the address this home's packets come from
bool stun(const std::string& server, int ms, std::string& ip) {
    const size_t colon = server.rfind(':');
    sockaddr_in to{};
    if (colon == std::string::npos || !resolve(server.substr(0, colon), std::atoi(server.substr(colon + 1).c_str()), SOCK_DGRAM, to)) return false;
    Sock s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s == kBad) return false;
    unsigned char req[20] = {0x00, 0x01, 0x00, 0x00, 0x21, 0x12, 0xA4, 0x42};
    std::random_device rd;
    for (int i = 8; i < 20; ++i) req[i] = static_cast<unsigned char>(rd());
    const Clock::time_point until = Clock::now() + std::chrono::milliseconds(ms);
    bool ok = false;
    for (int tries = 0; tries < 2 && !ok && msLeft(until) > 0; ++tries) {
        sendto(s, reinterpret_cast<const char*>(req), sizeof req, 0, reinterpret_cast<sockaddr*>(&to), sizeof to);
        unsigned char buf[512];
        while (!ok && waitFor(s, false, std::min(msLeft(until), ms / 2))) {
            const int n = int(recvfrom(s, reinterpret_cast<char*>(buf), sizeof buf, 0, nullptr, nullptr));
            if (n < 20 || buf[0] != 0x01 || buf[1] != 0x01 || std::memcmp(buf + 8, req + 8, 12) != 0) continue;
            const int len = std::min(n - 20, (buf[2] << 8) | buf[3]);
            for (int p = 20; p + 4 <= 20 + len;) {
                const int type = (buf[p] << 8) | buf[p + 1], alen = (buf[p + 2] << 8) | buf[p + 3];
                const unsigned char* v = buf + p + 4;
                if (p + 4 + alen > n) break;
                if ((type == 0x0020 || type == 0x0001) && alen >= 8 && v[1] == 0x01) {  // (XOR-)MAPPED-ADDRESS, IPv4
                    in_addr a{};
                    unsigned char b[4] = {v[4], v[5], v[6], v[7]};
                    if (type == 0x0020)
                        for (int i = 0; i < 4; ++i) b[i] ^= req[4 + i];
                    std::memcpy(&a, b, 4);
                    ip = ipText(a);
                    ok = true;
                    if (type == 0x0020) break;
                }
                p += 4 + ((alen + 3) & ~3);
            }
        }
    }
    closeSock(s);
    return ok;
}

std::string mappingArgs(int external, int internal, const std::string& client, int lease) {
    return "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(external) +
           "</NewExternalPort><NewProtocol>TCP</NewProtocol><NewInternalPort>" + std::to_string(internal) + "</NewInternalPort><NewInternalClient>" +
           client + "</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>Fallen Imperium</NewPortMappingDescription>"
           "<NewLeaseDuration>" + std::to_string(lease) + "</NewLeaseDuration>";
}

bool ipv4(const std::string& ip) {
    in_addr a{};
    return !ip.empty() && inet_pton(AF_INET, ip.c_str(), &a) == 1 && a.s_addr != 0;
}

}  // namespace

bool privateAddress(const std::string& ip) {
    in_addr a{};
    if (inet_pton(AF_INET, ip.c_str(), &a) != 1) return true;
    const uint32_t v = ntohl(a.s_addr);
    return (v >> 24) == 10 || (v >> 20) == 0xAC1 || (v >> 16) == 0xC0A8 || (v >> 22) == (100u << 2 | 1) || (v >> 16) == 0xA9FE ||
           (v >> 24) == 127 || v == 0;
}

std::string headerValue(const std::string& reply, const char* name) {
    size_t p = 0;
    const size_t nl = std::strlen(name);
    while (p < reply.size()) {
        size_t eol = reply.find('\n', p);
        if (eol == std::string::npos) eol = reply.size();
        const std::string line = reply.substr(p, eol - p);
        if (line.size() > nl && line[nl] == ':' && lowerStarts(line, name)) {
            size_t a = nl + 1, b = line.size();
            while (a < b && (line[a] == ' ' || line[a] == '\t')) ++a;
            while (b > a && (line[b - 1] == '\r' || line[b - 1] == ' ')) --b;
            return line.substr(a, b - a);
        }
        p = eol + 1;
    }
    return std::string();
}

std::string tagText(const std::string& xml, const char* tag) {
    const std::string t = std::string(tag) + ">";
    size_t p = 0;
    while ((p = xml.find(t, p)) != std::string::npos) {
        // the opening tag: '<' + optional "prefix:" right before the name
        size_t lt = p;
        while (lt > 0 && xml[lt - 1] != '<' && xml[lt - 1] != '>' && xml[lt - 1] != '/' && xml[lt - 1] != ' ') --lt;
        if (lt > 0 && xml[lt - 1] == '<') {
            const size_t start = p + t.size(), end = xml.find('<', start);
            std::string v = xml.substr(start, end == std::string::npos ? std::string::npos : end - start);
            while (!v.empty() && std::isspace(static_cast<unsigned char>(v.back()))) v.pop_back();
            while (!v.empty() && std::isspace(static_cast<unsigned char>(v.front()))) v.erase(v.begin());
            return v;
        }
        p += t.size();
    }
    return std::string();
}

bool parseDescription(const std::string& xml, const std::string& location, std::string& controlUrl, std::string& serviceType,
                      std::string* friendlyName) {
    if (friendlyName) *friendlyName = tagText(xml, "friendlyName");
    std::string chosenType, chosenControl;
    int best = 0;
    size_t p = 0;
    while ((p = xml.find("<service>", p)) != std::string::npos) {
        const size_t end = xml.find("</service>", p);
        if (end == std::string::npos) break;
        const std::string block = xml.substr(p, end - p);
        const std::string type = tagText(block, "serviceType"), control = tagText(block, "controlURL");
        const int rank = type.find(":WANIPConnection:2") != std::string::npos   ? 3
                         : type.find(":WANIPConnection:1") != std::string::npos ? 2
                         : type.find(":WANPPPConnection:1") != std::string::npos ? 1
                                                                                 : 0;
        if (rank > best && !control.empty()) best = rank, chosenType = type, chosenControl = control;
        p = end;
    }
    if (!best) return false;
    serviceType = chosenType;
    if (lowerStarts(chosenControl, "http://")) {
        controlUrl = chosenControl;
        return true;
    }
    std::string base = tagText(xml, "URLBase");
    if (base.empty()) base = location;
    Url u;
    if (!parseUrl(base, u)) return false;
    controlUrl = "http://" + u.host + ":" + std::to_string(u.port) + (chosenControl[0] == '/' ? "" : "/") + chosenControl;
    return true;
}

Opener::Opener(int port) : port_(port) {
    th_ = std::thread([this] { run(); });
}

Opener::~Opener() {
    {
        std::lock_guard<std::mutex> lk(m_);
        stop_ = true;
    }
    cv_.notify_all();
    if (th_.joinable()) th_.join();
}

Result Opener::result() const {
    std::lock_guard<std::mutex> lk(m_);
    return res_;
}

void Opener::run() {
    net::init();
    Result r;
    auto stopping = [&] {
        std::lock_guard<std::mutex> lk(m_);
        return stop_;
    };
    std::string control, service, friendly;
    bool mapped = false;
    int lease = 0, ext = port_, err = -1;
    const char* off = std::getenv("TI4_UPNP");
    if (!(off && !std::strcmp(off, "off"))) {
        for (const std::string& loc : discover(2500, stopping)) {
            if (stopping()) return;
            int status = 0;
            std::string xml, local;
            if (!http(loc, "GET", "", "", 2500, status, xml, &local) || status != 200) continue;
            if (!parseDescription(xml, loc, control, service, &friendly)) continue;
            r.localIp = local;
            r.router = friendly;
            break;
        }
    }
    if (!control.empty() && !stopping()) {
        std::string reply;
        if (soap(control, service, "GetExternalIPAddress", "", 3000, reply, err)) r.publicIp = tagText(reply, "NewExternalIPAddress");
        // the game's port, else the next ones (another computer here has it already); a lease, renewed while the game is open,
        // or none where the router only takes permanent mappings (error 725)
        for (int k = 0; k < 8 && !mapped && !stopping(); ++k) {
            ext = port_ + k;
            for (int l : {3600, 0}) {
                if (soap(control, service, "AddPortMapping", mappingArgs(ext, port_, r.localIp, l), 3000, reply, err)) {
                    mapped = true;
                    lease = l;
                    break;
                }
                if (err != 725) break;
            }
            if (!mapped && err != 718) break;  // (only a port already taken tries another)
        }
        r.detail = mapped ? "the router opened TCP " + std::to_string(ext) + " to " + r.localIp
                          : "the router didn't open the port (UPnP error " + std::to_string(err) + ")";
    } else
        r.detail = "no router answered (UPnP off, or none on this network)";
    if (!ipv4(r.publicIp) && !stopping()) {  // (no router said it: a STUN server says the address)
        r.publicIp.clear();
        const char* env = std::getenv("TI4_STUN");
        std::vector<std::string> servers = {"stun.l.google.com:19302", "stun.cloudflare.com:3478"};
        if (env && *env) servers = {env};
        if (env && !std::strcmp(env, "off")) servers.clear();
        for (const std::string& sv : servers)
            if (stun(sv, 2000, r.publicIp)) break;
    }
    if (r.localIp.empty()) {
        const std::vector<std::string> mine = net::localAddresses();
        for (const std::string& a : mine)
            if (privateAddress(a) && r.localIp.empty()) r.localIp = a;
    }
    r.externalPort = mapped ? ext : port_;
    if (!ipv4(r.publicIp)) r.kind = Result::Kind::None, r.publicIp.clear();
    else if (privateAddress(r.publicIp)) r.kind = Result::Kind::SharedAddress;
    else r.kind = mapped ? Result::Kind::Opened : Result::Kind::ByHand;
    LOG("online: the internet - %s; address %s, port %d (%s)",
        r.kind == Result::Kind::Opened ? "opened" : r.kind == Result::Kind::ByHand ? "by hand" : r.kind == Result::Kind::SharedAddress ? "shared address" : "none",
        r.publicIp.empty() ? "?" : r.publicIp.c_str(), r.externalPort, r.detail.c_str());
    {
        std::lock_guard<std::mutex> lk(m_);
        res_ = r;
    }
    // while the game is open: the lease renewed; then the mapping closed
    for (;;) {
        std::unique_lock<std::mutex> lk(m_);
        if (cv_.wait_for(lk, std::chrono::minutes(25), [this] { return stop_; })) break;
        lk.unlock();
        std::string reply;
        if (mapped && lease > 0) soap(control, service, "AddPortMapping", mappingArgs(ext, port_, r.localIp, lease), 3000, reply, err);
    }
    if (mapped) {
        std::string reply;
        soap(control, service, "DeletePortMapping",
             "<NewRemoteHost></NewRemoteHost><NewExternalPort>" + std::to_string(ext) + "</NewExternalPort><NewProtocol>TCP</NewProtocol>", 1500,
             reply, err);
    }
}

}  // namespace upnp
