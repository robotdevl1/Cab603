// Linked play over the LAN (stage 10; ours). A star over TCP: the host (the
// MASTER cabinet) takes the joining PCs (SLAVEs) before the boards power on,
// gives each its cabinet number and the host's settings record, then every
// video frame gathers each cabinet's state and block and sends everyone the
// whole set (TECHNICAL 13). Sockets through src/platform/sock.h (POSIX, Winsock).
#pragma once
#include "../core/board/comm.h"
#include <cstdint>
#include <string>
#include <vector>

namespace net {

constexpr int DEFAULT_PORT = 9178;   // TCP; the host's beacon goes out on DEFAULT_PORT + 1 (UDP)

// The version this PC gives in the hello and the beacon: cab603_version(), or M3_LINK_VERSION (tests).
// Every PC in a race must give the same one (TECHNICAL 13).
const std::string& link_version();
enum class Refused : uint8_t { None, Protocol, Version, Game, Full };   // the host's answer

class NetLink : public m3::LinkPort {
public:
    ~NetLink() override;
    // host: listen; then take() joiners until start()
    bool host(int port, const std::string& set, std::string& err);
    bool take(int wait_ms, std::string& err);       // one joiner, if one comes within wait_ms
    bool start(const std::vector<uint8_t>& settings, std::string& err);   // the cabinets are fixed
    int joined() const { return int(peers.size()) + 1; }
    // joiner: connect, then wait for the host's start
    bool join(const std::string& address, int port, const std::string& set, std::string& err);
    bool wait_start(int wait_ms, std::string& err);  // false with err empty: not yet
    int prune();                                     // host, before the start: drop joiners that left; how many
    std::vector<uint8_t> settings;                   // the host's settings record (joiner, after start)

    int own() const override { return own_; }
    int count() const override { return count_; }
    bool exchange(uint32_t frame, uint8_t state, const uint8_t* block, uint8_t* states, uint8_t* blocks) override;

    int connect_ms = 3000;                           // join: the connection's wait
    int timeout_ms = 5000;                           // a frame's wait for the others before the link is lost
    void close_all();

private:
    int listen_fd = -1, host_fd = -1;
    std::vector<int> peers;                          // host: the joiners, cabinet 2..
    int own_ = 1, count_ = 1;
    std::string set_;
    std::vector<uint8_t> buf;
};

// The host's beacon on the LAN and the joiners' search for it
struct Found {
    std::string address; int port = 0, joined = 0; std::string set; uint32_t id = 0;
    int protocol = 0; std::string version;           // the host's
    std::string why_not() const;                     // empty: can be joined; else why not ("needs the same version")
};
class Beacon {
public:
    Beacon() = default;
    Beacon(const Beacon&) = delete;
    Beacon& operator=(const Beacon&) = delete;
    ~Beacon() { close(); }
    void close();
    bool open_send(int port);                        // host: broadcast to port + 1
    void send(int port, int joined, const std::string& set, uint32_t id);   // id: this hosting (a host heard twice, LAN and loopback)
    bool open_listen(int port);                      // joiner
    bool poll(Found& f);                             // one beacon heard, without waiting
private:
    int fd = -1;
};

} // namespace net
