// (0.91.31, owner 2026-12-14: "playing across the internet without an app like tailscale") the router part of --online-test: a
// pretend home router on this computer (answers the "where is the router?" search, describes itself, takes the port-opening and
// address questions) and a pretend STUN server. Four homes:
//   1. the router opens the port - but only "for good" (it refuses a lease: error 725, so asked again without one); closed again
//      when the host closes;
//   2. the router says an address shared among many homes (100.72.x.x: carrier-grade NAT) - not reachable;
//   3. the router won't open ports (error 606) but says the address - the host opens the port by hand;
//   4. no router answers - the STUN server says the address (by hand again).
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "net/net.h"
#include "net/upnp.h"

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
using TSock = SOCKET;
using TLen = int;
static const TSock kNoSock = INVALID_SOCKET;
static void tclose(TSock s) { closesocket(s); }
static void tsetenv(const char* k, const char* v) { _putenv_s(k, v); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using TSock = int;
using TLen = socklen_t;
static const TSock kNoSock = -1;
static void tclose(TSock s) { ::close(s); }
static void tsetenv(const char* k, const char* v) { setenv(k, v, 1); }
#endif

namespace {

bool readable(TSock s, int ms) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(s, &set);
    timeval tv{ms / 1000, (ms % 1000) * 1000};
    return select(int(s) + 1, &set, nullptr, nullptr, &tv) > 0;
}

TSock bound(int type, int port) {
    TSock s = socket(AF_INET, type, 0);
    if (s == kNoSock) return s;
    int one = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&one), sizeof one);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(uint16_t(port));
    inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
    if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0) {
        tclose(s);
        return kNoSock;
    }
    if (type == SOCK_STREAM) listen(s, 8);
    return s;
}

struct FakeHome {
    int ssdpPort, httpPort, stunPort;
    std::string externalIp = "203.0.113.7";
    int refuseLease = 725;  // AddPortMapping with a lease: this error (0: taken)
    int refuseAll = 0;      // AddPortMapping at all: this error (0: taken)
    // what the router was asked
    std::mutex m;
    std::vector<std::string> added, deleted;
    int searches = 0;
    std::atomic<bool> stop{false};
    std::thread th;
    TSock udp = kNoSock, tcp = kNoSock, stunSock = kNoSock;

    void start() {
        udp = bound(SOCK_DGRAM, ssdpPort);
        tcp = bound(SOCK_STREAM, httpPort);
        stunSock = bound(SOCK_DGRAM, stunPort);
        th = std::thread([this] { loop(); });
    }
    ~FakeHome() {
        stop = true;
        if (th.joinable()) th.join();
        for (TSock s : {udp, tcp, stunSock})
            if (s != kNoSock) tclose(s);
    }
    static std::string tag(const std::string& x, const char* t) { return upnp::tagText(x, t); }
    void loop() {
        char buf[4096];
        while (!stop) {
            if (udp != kNoSock && readable(udp, 20)) {
                sockaddr_in from{};
                TLen fl = sizeof from;
                const int n = int(recvfrom(udp, buf, sizeof buf - 1, 0, reinterpret_cast<sockaddr*>(&from), &fl));
                if (n > 0 && std::string(buf, size_t(n)).find("M-SEARCH") == 0) {
                    std::lock_guard<std::mutex> lk(m);
                    ++searches;
                    const std::string r = "HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=120\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n"
                                          "Location: http://127.0.0.1:" + std::to_string(httpPort) + "/rootDesc.xml\r\nSERVER: Pretend/1.0 UPnP/1.1\r\n\r\n";
                    sendto(udp, r.data(), int(r.size()), 0, reinterpret_cast<sockaddr*>(&from), fl);
                }
            }
            if (stunSock != kNoSock && readable(stunSock, 5)) {
                sockaddr_in from{};
                TLen fl = sizeof from;
                unsigned char q[512];
                const int n = int(recvfrom(stunSock, reinterpret_cast<char*>(q), sizeof q, 0, reinterpret_cast<sockaddr*>(&from), &fl));
                if (n >= 20 && q[0] == 0 && q[1] == 1) {  // a binding request: XOR-MAPPED-ADDRESS 198.51.100.9:40000
                    unsigned char r[32] = {0x01, 0x01, 0x00, 0x0C};
                    std::memcpy(r + 4, q + 4, 16);
                    const unsigned char ip[4] = {198, 51, 100, 9};
                    unsigned char a[12] = {0x00, 0x20, 0x00, 0x08, 0x00, 0x01, uint8_t((40000 >> 8) ^ 0x21), uint8_t((40000 & 255) ^ 0x12)};
                    for (int i = 0; i < 4; ++i) a[8 + i] = ip[i] ^ q[4 + i];
                    std::memcpy(r + 20, a, 12);
                    sendto(stunSock, reinterpret_cast<const char*>(r), 32, 0, reinterpret_cast<sockaddr*>(&from), fl);
                }
            }
            if (tcp != kNoSock && readable(tcp, 5)) {
                TSock c = accept(tcp, nullptr, nullptr);
                if (c == kNoSock) continue;
                std::string in;
                while (readable(c, 300)) {
                    const int n = int(recv(c, buf, sizeof buf, 0));
                    if (n <= 0) break;
                    in.append(buf, size_t(n));
                    const size_t head = in.find("\r\n\r\n");
                    if (head != std::string::npos) {
                        const std::string cl = upnp::headerValue(in.substr(0, head + 2), "content-length");
                        if (in.size() >= head + 4 + size_t(std::atoi(cl.c_str()))) break;
                    }
                }
                std::string body, status = "200 OK";
                if (in.find("GET /rootDesc.xml") == 0) {
                    body = "<?xml version=\"1.0\"?><root xmlns=\"urn:schemas-upnp-org:device-1-0\"><device><friendlyName>Pretend Router</friendlyName>"
                           "<deviceList><device><deviceList><device><serviceList>"
                           "<service><serviceType>urn:schemas-upnp-org:service:WANCommonInterfaceConfig:1</serviceType><controlURL>/ctl/CmnIfCfg</controlURL></service>"
                           "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><controlURL>/ctl/IPConn</controlURL></service>"
                           "</serviceList></device></deviceList></device></deviceList></device></root>";
                } else if (in.find("POST /ctl/IPConn") == 0) {
                    const std::string action = upnp::headerValue(in, "soapaction");
                    auto fault = [&](int code) {
                        status = "500 Internal Server Error";
                        body = "<s:Envelope><s:Body><s:Fault><detail><UPnPError><errorCode>" + std::to_string(code) +
                               "</errorCode></UPnPError></detail></s:Fault></s:Body></s:Envelope>";
                    };
                    if (action.find("#GetExternalIPAddress") != std::string::npos)
                        body = "<s:Envelope><s:Body><u:GetExternalIPAddressResponse><NewExternalIPAddress>" + externalIp +
                               "</NewExternalIPAddress></u:GetExternalIPAddressResponse></s:Body></s:Envelope>";
                    else if (action.find("#AddPortMapping") != std::string::npos) {
                        const std::string lease = tag(in, "NewLeaseDuration");
                        if (refuseAll) fault(refuseAll);
                        else if (refuseLease && lease != "0") fault(refuseLease);
                        else {
                            std::lock_guard<std::mutex> lk(m);
                            added.push_back(tag(in, "NewProtocol") + " " + tag(in, "NewExternalPort") + " -> " + tag(in, "NewInternalClient") + ":" +
                                            tag(in, "NewInternalPort") + " lease " + lease);
                            body = "<s:Envelope><s:Body><u:AddPortMappingResponse/></s:Body></s:Envelope>";
                        }
                    } else if (action.find("#DeletePortMapping") != std::string::npos) {
                        std::lock_guard<std::mutex> lk(m);
                        deleted.push_back(tag(in, "NewProtocol") + " " + tag(in, "NewExternalPort"));
                        body = "<s:Envelope><s:Body><u:DeletePortMappingResponse/></s:Body></s:Envelope>";
                    } else
                        fault(401);
                } else
                    status = "404 Not Found";
                const std::string out = "HTTP/1.1 " + status + "\r\nContent-Type: text/xml\r\nContent-Length: " + std::to_string(body.size()) +
                                        "\r\nConnection: close\r\n\r\n" + body;
                send(c, out.data(), int(out.size()), 0);
                tclose(c);
            }
        }
    }
};

upnp::Result waitDone(upnp::Opener& op) {
    for (int i = 0; i < 400 && !op.done(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(25));
    return op.result();
}

const char* kindName(upnp::Result::Kind k) {
    switch (k) {
        case upnp::Result::Kind::Working: return "still asking";
        case upnp::Result::Kind::Opened: return "opened";
        case upnp::Result::Kind::ByHand: return "by hand";
        case upnp::Result::Kind::SharedAddress: return "shared address";
        default: return "none";
    }
}

}  // namespace

namespace ti {

// (the online screens test) a pretend router that opens the port, for the lobby's internet code; the environment points at it
std::shared_ptr<void> pretendRouter(int base) {
    net::init();
    std::shared_ptr<FakeHome> home(new FakeHome());
    home->ssdpPort = base, home->httpPort = base + 1, home->stunPort = base + 2;
    home->refuseLease = 0;
    home->start();
    tsetenv("TI4_UPNP", "on");
    tsetenv("TI4_UPNP_SSDP", ("127.0.0.1:" + std::to_string(home->ssdpPort)).c_str());
    tsetenv("TI4_STUN", ("127.0.0.1:" + std::to_string(home->stunPort)).c_str());
    return home;
}

int routerTest() {
    net::init();
    int bad = 0;
    auto check = [&](bool ok, const std::string& what) {
        std::printf("online: router: %s: %s\n", what.c_str(), ok ? "OK" : "WRONG");
        if (!ok) ++bad;
    };
    const int base = 27900;
    tsetenv("TI4_UPNP", "on");
    // 1. it opens the port, for good only
    {
        FakeHome home;
        home.ssdpPort = base + 1, home.httpPort = base + 2, home.stunPort = base + 3;
        home.start();
        tsetenv("TI4_UPNP_SSDP", ("127.0.0.1:" + std::to_string(home.ssdpPort)).c_str());
        tsetenv("TI4_STUN", ("127.0.0.1:" + std::to_string(home.stunPort)).c_str());
        {
            upnp::Opener op(27360);
            const upnp::Result r = waitDone(op);
            std::string added;
            {
                std::lock_guard<std::mutex> lk(home.m);
                added = home.added.empty() ? "" : home.added[0];
            }
            check(r.kind == upnp::Result::Kind::Opened && r.publicIp == "203.0.113.7" && r.externalPort == 27360 && r.router == "Pretend Router",
                  std::string("1. the router opens the port - ") + kindName(r.kind) + ", " + r.publicIp + ":" + std::to_string(r.externalPort) +
                      " (" + r.router + ")");
            check(added == "TCP 27360 -> 127.0.0.1:27360 lease 0", "1. asked for good after the lease was refused (725) - \"" + added + "\"");
        }
        std::lock_guard<std::mutex> lk(home.m);
        check(home.deleted.size() == 1 && home.deleted[0] == "TCP 27360", "1. closed again when the host closes");
    }
    // 2. an address shared among homes
    {
        FakeHome home;
        home.ssdpPort = base + 11, home.httpPort = base + 12, home.stunPort = base + 13;
        home.externalIp = "100.72.1.2";
        home.refuseLease = 0;
        home.start();
        tsetenv("TI4_UPNP_SSDP", ("127.0.0.1:" + std::to_string(home.ssdpPort)).c_str());
        upnp::Opener op(27360);
        const upnp::Result r = waitDone(op);
        check(r.kind == upnp::Result::Kind::SharedAddress, std::string("2. a shared address (100.72.1.2) - ") + kindName(r.kind));
    }
    // 3. the router won't open ports, but says the address
    {
        FakeHome home;
        home.ssdpPort = base + 21, home.httpPort = base + 22, home.stunPort = base + 23;
        home.refuseAll = 606;
        home.start();
        tsetenv("TI4_UPNP_SSDP", ("127.0.0.1:" + std::to_string(home.ssdpPort)).c_str());
        upnp::Opener op(27361);
        const upnp::Result r = waitDone(op);
        check(r.kind == upnp::Result::Kind::ByHand && r.publicIp == "203.0.113.7" && r.externalPort == 27361,
              std::string("3. the router refuses (606): open it by hand - ") + kindName(r.kind) + ", " + r.publicIp + ":" + std::to_string(r.externalPort));
    }
    // 4. no router: the STUN server says the address
    {
        FakeHome home;
        home.ssdpPort = base + 31, home.httpPort = base + 32, home.stunPort = base + 33;
        home.start();
        tsetenv("TI4_UPNP_SSDP", "127.0.0.1:9");  // (nobody there)
        tsetenv("TI4_STUN", ("127.0.0.1:" + std::to_string(home.stunPort)).c_str());
        upnp::Opener op(27360);
        const upnp::Result r = waitDone(op);
        check(r.kind == upnp::Result::Kind::ByHand && r.publicIp == "198.51.100.9",
              std::string("4. no router answers: the STUN server says the address - ") + kindName(r.kind) + ", " + r.publicIp);
    }
    // the pieces: addresses, headers, a description with an absolute control URL and URLBase
    check(upnp::privateAddress("100.64.0.1") && upnp::privateAddress("172.20.3.4") && upnp::privateAddress("192.168.1.9") &&
              !upnp::privateAddress("203.0.113.7") && !upnp::privateAddress("172.32.0.1") && !upnp::privateAddress("100.128.0.1"),
          "home and shared addresses told from internet ones");
    std::string ctl, type;
    const bool parsed = upnp::parseDescription(
        "<root><URLBase>http://192.168.1.1:5000</URLBase><service><serviceType>urn:schemas-upnp-org:service:WANPPPConnection:1</serviceType>"
        "<controlURL>ctl/PPP</controlURL></service></root>",
        "http://192.168.1.1:1900/desc.xml", ctl, type);
    check(parsed && ctl == "http://192.168.1.1:5000/ctl/PPP" && type == "urn:schemas-upnp-org:service:WANPPPConnection:1",
          "a PPP router's description (URLBase, a relative control URL) - " + ctl);
    tsetenv("TI4_UPNP_SSDP", "");
    tsetenv("TI4_STUN", "off");  // (the tests after: no real internet)
    tsetenv("TI4_UPNP", "off");
    return bad;
}

}  // namespace ti
