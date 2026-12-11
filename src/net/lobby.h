// The link's lobby, for the window's menus (stage 10; ours): hosting (the
// beacon, joiners taken and dropped), joining (on a thread, so a slow or
// wrong address never stops the menus) and the races heard on the LAN.
// step() once a menu frame; nothing waits. When the race starts, the game
// thread takes over `link` (TECHNICAL 13).
#pragma once
#include "link.h"
#include <atomic>
#include <chrono>
#include <string>
#include <thread>
#include <vector>

namespace net {

class Lobby {
public:
    enum State { IDLE, HOSTING, CONNECTING, JOINED, READY, FAILED };
    ~Lobby() { leave(); }

    void search(int port, const std::string& set);                        // listen for hosts' beacons (from the Link play screen on)
    bool host(int port, const std::string& set);     // false: error says why
    void join(const std::string& address, int port, const std::string& set);
    void step();                                     // HOSTING / CONNECTING / JOINED: the network's news
    void leave();                                    // back to IDLE, the sockets closed
    void handed_over() { state = IDLE; beacon_out.close(); }   // the race started: `link` is the game thread's now

    State state = IDLE;
    std::string error;                               // FAILED: why
    std::string address;                             // joining / joined: the host's
    int port = DEFAULT_PORT;
    int joined() const { return link.joined(); }
    struct Heard { Found f; std::chrono::steady_clock::time_point at; };
    std::vector<Heard> heard;                        // races on the LAN (one per host; heard in the last 3 s)
    NetLink link;

private:
    Beacon beacon_out, beacon_in;
    int listen_port = -1;
    bool listen_failed_logged = false;
    std::string set_;
    uint32_t id_ = 0;
    std::chrono::steady_clock::time_point last_beacon{};
    std::thread joiner;
    std::atomic<int> join_done{0};                   // 1 joined, 2 failed
    std::string join_err;
};

} // namespace net
