// The link's lobby (see lobby.h).
#include "lobby.h"
#include "../core/platform/threads.h"
#include "../core/platform/sock.h"
#include <cstdio>
#include <random>

namespace net {

using clk = std::chrono::steady_clock;

void Lobby::search(int p, const std::string& set) {
    set_ = set;
    if (listen_port == p) return;
    listen_port = beacon_in.open_listen(p) ? p : -1;
    if (listen_port < 0 && !listen_failed_logged) {   // said once: search() tries again every frame
        fprintf(stderr, "link: cannot hear races on UDP port %d: %s\n", p + 1, plat::sock_error_text(plat::sock_error()).c_str());
        listen_failed_logged = true;
    }
    heard.clear();
}

bool Lobby::host(int p, const std::string& set) {
    leave();
    port = p;
    set_ = set;
    if (!link.host(p, set, error)) { link.close_all(); state = FAILED; return false; }
    beacon_out.open_send(p);
    id_ = std::random_device{}();
    last_beacon = {};
    state = HOSTING;
    return true;
}

void Lobby::join(const std::string& a, int p, const std::string& set) {
    leave();
    address = a;
    port = p;
    set_ = set;
    join_done = 0;
    state = CONNECTING;
    joiner = std::thread([this, a, p, set]() {
        plat::name_thread("lobby join");
        std::string e;
        bool ok = link.join(a, p, set, e);
        join_err = e;
        join_done = ok ? 1 : 2;
    });
}

void Lobby::step() {
    auto now = clk::now();
    // the races heard (a host on this PC is heard twice: by its LAN address and by loopback)
    if (listen_port >= 0) {
        Found f;
        while (beacon_in.poll(f)) {
            bool known = false;
            for (Heard& h : heard)
                if (h.f.id == f.id) {
                    if (f.address != "127.0.0.1") h.f.address = f.address;
                    h.f.port = f.port; h.f.joined = f.joined;
                    h.at = now;
                    known = true;
                }
            if (!known && f.set == set_) heard.push_back({f, now});
        }
        for (size_t i = 0; i < heard.size();)
            if (now - heard[i].at > std::chrono::seconds(3) || (state == HOSTING && heard[i].f.id == id_)) heard.erase(heard.begin() + long(i));
            else i++;
    }
    switch (state) {
    case HOSTING: {
        std::string e;
        while (link.take(0, e) || !e.empty())
            if (!e.empty()) { fprintf(stderr, "%s\n", e.c_str()); e.clear(); }   // a PC turned away (another version or game)
        link.prune();
        if (now - last_beacon > std::chrono::seconds(1)) {
            beacon_out.send(port, link.joined(), set_, id_);
            last_beacon = now;
        }
        break;
    }
    case CONNECTING:
        if (join_done) {
            joiner.join();
            if (join_done == 1) state = JOINED;
            else { error = join_err; link.close_all(); state = FAILED; }
        }
        break;
    case JOINED: {
        std::string e;
        if (link.wait_start(0, e)) state = READY;
        else if (!e.empty()) { error = e; link.close_all(); state = FAILED; }
        break;
    }
    default: break;
    }
}

void Lobby::leave() {
    if (joiner.joinable()) joiner.join();   // at most the connection's wait and the hello's
    link.close_all();
    beacon_out.close();
    if (state != FAILED) error.clear();
    state = IDLE;
}

} // namespace net
