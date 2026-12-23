// Fallen Imperium - opening the way for friends over the internet (0.91.31).
//
// Owner 2026-12-14: "playing across the internet without an app like tailscale". The host's router is asked to open the game's
// port (UPnP: the router's Internet Gateway Device service, found on the home network) and says the home's internet address; a
// router that won't (or none answers) - a STUN server on the internet says the address instead, and the host opens the port by
// hand in the router's settings. An address shared among many homes (carrier-grade NAT) can't be reached this way at all: then
// a virtual LAN app (Tailscale, ZeroTier) is the way.
//
// Everything here runs on its own thread (the router can take seconds): Opener starts it and says when it's done.
#pragma once
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

namespace upnp {

struct Result {
    enum class Kind {
        Working,        // still asking
        Opened,         // the router opened the port: friends anywhere can use the internet code
        ByHand,         // the address is known, the port isn't open: the host opens it in the router's settings
        SharedAddress,  // the home's address is shared (carrier-grade NAT / a router behind another): not reachable
        None            // no internet address found (no router answered, no STUN server reached)
    };
    Kind kind = Kind::Working;
    std::string publicIp;   // the home's internet address ("" when not known)
    int externalPort = 0;   // the port friends use (the router may give another one than the game's)
    std::string localIp;    // this computer's address on the home network (what the router forwards to)
    std::string router;     // the router's name, if it said one
    std::string detail;     // why, in a few words (the log; the lobby's small print)
};

class Opener {
public:
    explicit Opener(int port);  // the port the game listens on (TCP)
    ~Opener();                  // the router's mapping closed again (waits a moment for the router)
    Opener(const Opener&) = delete;
    Opener& operator=(const Opener&) = delete;
    Result result() const;
    bool done() const { return result().kind != Result::Kind::Working; }

private:
    void run();
    const int port_;
    mutable std::mutex m_;
    std::condition_variable cv_;
    bool stop_ = false;
    Result res_;
    std::thread th_;
};

// (the pieces, for the tests)
bool privateAddress(const std::string& ip);  // 10/8, 172.16/12, 192.168/16, 100.64/10 (shared), 169.254/16, 127/8
std::string headerValue(const std::string& reply, const char* name);  // an HTTP / SSDP header, any case ("" none)
// the device description: the WANIPConnection (else WANPPPConnection) service's control URL (absolute) and type
bool parseDescription(const std::string& xml, const std::string& location, std::string& controlUrl, std::string& serviceType,
                      std::string* friendlyName = nullptr);
std::string tagText(const std::string& xml, const char* tag);  // the text of the first <tag> (any namespace prefix)

}  // namespace upnp
