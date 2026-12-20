// Linked play over the LAN (see link.h).
#include "link.h"
#include "../core/platform/sock.h"
#include "../version.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace net {

namespace {
constexpr uint32_t MAGIC = 0x44324c4b;   // "D2LK"
constexpr uint16_t VERSION = 4;   // 2: the beacon carries the host's id; 3: blocks of 0x400 (Scud's); 4: Cab603's version in the hello and beacon
constexpr int BLOCK = m3::LinkPort::BLOCK, MAX = m3::LinkPort::MAX;

void put32(uint8_t* p, uint32_t v) { p[0] = uint8_t(v >> 24); p[1] = uint8_t(v >> 16); p[2] = uint8_t(v >> 8); p[3] = uint8_t(v); }
uint32_t get32(const uint8_t* p) { return uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

// the whole of n bytes, or false (closed, error or no data within wait_ms)
bool send_all(int fd, const uint8_t* p, size_t n) {
    while (n) {
        long r = plat::sock_send(fd, p, n);
        if (r < 0 && plat::sock_interrupted(plat::sock_error())) continue;
        if (r <= 0) return false;
        p += r; n -= size_t(r);
    }
    return true;
}
bool recv_all(int fd, uint8_t* p, size_t n, int wait_ms) {
    while (n) {
        int r = plat::sock_poll(fd, POLLIN, wait_ms);
        if (r < 0 && plat::sock_interrupted(plat::sock_error())) continue;
        if (r <= 0) return false;
        long got = plat::sock_recv(fd, p, n);
        if (got < 0 && plat::sock_interrupted(plat::sock_error())) continue;
        if (got <= 0) return false;
        p += got; n -= size_t(got);
    }
    return true;
}
void no_delay(int fd) { plat::sock_set_int(fd, IPPROTO_TCP, TCP_NODELAY, 1); }
std::string set_field(const std::string& s) { std::string r = s.substr(0, 15); r.resize(16, '\0'); return r; }
// a version on the wire: length (1), then at most 32 bytes
void put_text(std::vector<uint8_t>& m, const std::string& t) {
    const size_t n = std::min<size_t>(t.size(), 32);
    m.push_back(uint8_t(n));
    m.insert(m.end(), t.begin(), t.begin() + long(n));
}
} // namespace

const std::string& link_version() {
    static const std::string v = [] {   // M3_LINK_VERSION: claim another version (tests); read once
        const char* e = getenv("M3_LINK_VERSION");
        return std::string(e && *e ? e : cab603_version()).substr(0, 32);
    }();
    return v;
}

std::string Found::why_not() const {
    if (protocol < VERSION) return "an older Cab603";
    if (protocol > VERSION) return "a newer Cab603";
    if (version != link_version()) return "needs the same version";
    return "";
}

NetLink::~NetLink() { close_all(); }

void NetLink::close_all() {
    for (int fd : peers) plat::sock_close(fd);
    peers.clear();
    if (listen_fd >= 0) plat::sock_close(listen_fd);
    if (host_fd >= 0) plat::sock_close(host_fd);
    listen_fd = host_fd = -1;
}

bool NetLink::host(int port, const std::string& set, std::string& err) {
    set_ = set;
    listen_fd = plat::sock_open(AF_INET, SOCK_STREAM);
    if (listen_fd < 0) { err = "link: no network (" + plat::sock_error_text(plat::sock_error()) + ")"; return false; }
    if (plat::reuse_tcp_port) plat::sock_set_int(listen_fd, SOL_SOCKET, SO_REUSEADDR, 1);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(uint16_t(port));
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (plat::sock_bind(listen_fd, (sockaddr*)&a, sizeof a) < 0 || plat::sock_listen(listen_fd, MAX) < 0) {
        err = "link: cannot listen on port " + std::to_string(port) + ": " + plat::sock_error_text(plat::sock_error());
        return false;
    }
    return true;
}

// hello (joiner -> host): MAGIC, VERSION (2), set[16], Cab603's version (length 1, text);
// answer: MAGIC, 0 = refused / 1 = waiting, reason (1: Refused), the host's version (length 1, text).
// Another protocol (older or newer) gets protocol 3's answer, MAGIC and 0, then the close: a
// protocol 3 PC reads exactly that, and a protocol 4 joiner that gets nothing after it knows the
// host is older (TECHNICAL 13 "The same Cab603 on every PC").
bool NetLink::take(int wait_ms, std::string& err) {
    if (plat::sock_poll(listen_fd, POLLIN, wait_ms) <= 0) return false;
    int fd = plat::sock_accept(listen_fd);
    if (fd < 0) return false;
    no_delay(fd);
    uint8_t h[4 + 2 + 16 + 1];
    if (!recv_all(fd, h, 6, 2000) || get32(h) != MAGIC) { plat::sock_close(fd); return false; }
    const int proto = h[4] << 8 | h[5];
    if (proto != VERSION) {
        recv_all(fd, h + 6, 16, 2000);   // protocol 3's hello is 22 bytes: read it all before closing
        uint8_t ans[5];
        put32(ans, MAGIC);
        ans[4] = 0;
        send_all(fd, ans, sizeof ans);
        plat::sock_close(fd);
        err = std::string("link: a PC with ") + (proto < VERSION ? "an older" : "a newer") + " Cab603 was turned away (this PC has " + link_version() + ")";
        return false;
    }
    char v[33] = {};
    if (!recv_all(fd, h + 6, 17, 2000) || (h[22] && !recv_all(fd, (uint8_t*)v, std::min<size_t>(h[22], 32), 2000))) { plat::sock_close(fd); return false; }
    const std::string theirs(v, strnlen(v, 32));
    Refused why = theirs != link_version() ? Refused::Version
                : std::string((const char*)h + 6, 16) != set_field(set_) ? Refused::Game
                : int(peers.size()) + 1 >= MAX ? Refused::Full : Refused::None;
    std::vector<uint8_t> ans(4);
    put32(ans.data(), MAGIC);
    ans.push_back(why == Refused::None);
    ans.push_back(uint8_t(why));
    put_text(ans, link_version());
    send_all(fd, ans.data(), ans.size());
    if (why != Refused::None) {
        plat::sock_close(fd);
        err = why == Refused::Version ? "link: a PC with Cab603 " + theirs + " was turned away (this PC has " + link_version() + ")"
            : why == Refused::Game ? "link: a PC with another game was turned away"
            : "link: a PC was turned away: the race is full";
        return false;
    }
    peers.push_back(fd);
    return true;
}

// start (host -> joiner): MAGIC, own, count, settings length (2), settings
bool NetLink::start(const std::vector<uint8_t>& s, std::string& err) {
    own_ = 1;
    count_ = joined();
    if (listen_fd >= 0) { plat::sock_close(listen_fd); listen_fd = -1; }
    for (size_t i = 0; i < peers.size(); i++) {
        std::vector<uint8_t> m(8 + s.size());
        put32(m.data(), MAGIC);
        m[4] = uint8_t(i + 2); m[5] = uint8_t(count_);
        m[6] = uint8_t(s.size() >> 8); m[7] = uint8_t(s.size());
        if (!s.empty()) memcpy(m.data() + 8, s.data(), s.size());
        if (!send_all(peers[i], m.data(), m.size())) { err = "link: cabinet " + std::to_string(i + 2) + " left"; return false; }
    }
    return true;
}

bool NetLink::join(const std::string& address, int port, const std::string& set, std::string& err) {
    set_ = set;
    addrinfo hints{}, *res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(address.c_str(), std::to_string(port).c_str(), &hints, &res) != 0 || !res) {
        err = "link: no such host: " + address;
        return false;
    }
    host_fd = plat::sock_open(AF_INET, SOCK_STREAM);
    if (host_fd < 0) { freeaddrinfo(res); err = "link: no network (" + plat::sock_error_text(plat::sock_error()) + ")"; return false; }
    // at most connect_ms for the connection (a wrong address would otherwise wait minutes)
    plat::sock_nonblocking(host_fd, true);
    int r = plat::sock_connect(host_fd, res->ai_addr, plat::sock_len(res->ai_addrlen));
    int e = r < 0 ? plat::sock_error() : 0;
    freeaddrinfo(res);
    if (r < 0 && plat::sock_in_progress(e)) {
        short rev = 0;
        if (plat::sock_poll(host_fd, POLLOUT, connect_ms, &rev) <= 0) e = plat::sock_timed_out();
        else e = plat::sock_get_error(host_fd);
        r = e ? -1 : 0;
    }
    plat::sock_nonblocking(host_fd, false);
    if (r < 0) {
        err = "link: cannot reach " + address + ":" + std::to_string(port) + ": " + plat::sock_error_text(e);
        plat::sock_close(host_fd); host_fd = -1;
        return false;
    }
    no_delay(host_fd);
    std::vector<uint8_t> h(6);
    put32(h.data(), MAGIC);
    h[4] = VERSION >> 8; h[5] = VERSION & 0xff;
    const std::string sf = set_field(set);
    h.insert(h.end(), sf.begin(), sf.end());
    put_text(h, link_version());
    uint8_t ans[4 + 1 + 1 + 1];
    if (!send_all(host_fd, h.data(), h.size()) || !recv_all(host_fd, ans, 5, 5000) || get32(ans) != MAGIC) {
        err = "link: the host did not answer";
        return false;
    }
    // an older host answers MAGIC and 0, then closes (see take)
    if (!recv_all(host_fd, ans + 5, 2, 2000)) {
        err = ans[4] ? "link: the host did not answer" : "link: the host runs an older Cab603: both need the same version (you have " + link_version() + ")";
        return false;
    }
    char v[33] = {};
    if (ans[6] && !recv_all(host_fd, (uint8_t*)v, std::min<size_t>(ans[6], 32), 2000)) { err = "link: the host did not answer"; return false; }
    const std::string theirs(v, strnlen(v, 32));
    if (ans[4]) return true;
    switch (Refused(ans[5])) {
    case Refused::Version: err = "link: the host runs Cab603 " + theirs + ", you have " + link_version() + ": both need the same version"; break;
    case Refused::Game: err = "link: the host plays another game"; break;
    case Refused::Full: err = "link: the race is full"; break;
    default: err = "link: the host turned this PC away"; break;
    }
    return false;
}

// joiners send nothing before the start: a peer that can be read has gone
int NetLink::prune() {
    int gone = 0;
    for (size_t i = 0; i < peers.size();) {
        uint8_t b;
        short rev = 0;
        if (plat::sock_poll(peers[i], POLLIN, 0, &rev) > 0 && (rev & (POLLHUP | POLLERR) || plat::sock_recv(peers[i], &b, 1, MSG_PEEK) <= 0)) {
            plat::sock_close(peers[i]);
            peers.erase(peers.begin() + long(i));
            gone++;
        } else {
            i++;
        }
    }
    return gone;
}

bool NetLink::wait_start(int wait_ms, std::string& err) {
    if (plat::sock_poll(host_fd, POLLIN, wait_ms) <= 0) return false;
    uint8_t m[8];
    if (!recv_all(host_fd, m, 8, 5000) || get32(m) != MAGIC) { err = "link: the host left"; return false; }
    own_ = m[4]; count_ = m[5];
    settings.resize(size_t(m[6] << 8 | m[7]));
    if (!settings.empty() && !recv_all(host_fd, settings.data(), settings.size(), 5000)) { err = "link: the host left"; return false; }
    if (own_ < 2 || own_ > MAX || count_ < own_ || count_ > MAX) { err = "link: a bad start from the host"; return false; }
    return true;
}

// a frame (joiner -> host): frame (4), state (1), block; (host -> all): frame (4), count states, count blocks
bool NetLink::exchange(uint32_t frame, uint8_t state, const uint8_t* block, uint8_t* states, uint8_t* blocks) {
    const size_t up = 5 + BLOCK, down = 4 + size_t(count_) * (1 + BLOCK);
    buf.resize(std::max(up, down));
    if (own_ == 1) {
        states[0] = state;
        memcpy(blocks, block, BLOCK);
        for (size_t i = 0; i < peers.size(); i++) {
            if (!recv_all(peers[i], buf.data(), up, timeout_ms) || get32(buf.data()) != frame) return false;
            states[i + 1] = buf[4];
            memcpy(blocks + (i + 1) * BLOCK, buf.data() + 5, BLOCK);
        }
        put32(buf.data(), frame);
        memcpy(buf.data() + 4, states, size_t(count_));
        memcpy(buf.data() + 4 + count_, blocks, size_t(count_) * BLOCK);
        for (int fd : peers)
            if (!send_all(fd, buf.data(), down)) return false;
        return true;
    }
    put32(buf.data(), frame);
    buf[4] = state;
    memcpy(buf.data() + 5, block, BLOCK);
    if (!send_all(host_fd, buf.data(), up)) return false;
    if (!recv_all(host_fd, buf.data(), down, timeout_ms) || get32(buf.data()) != frame) return false;
    memcpy(states, buf.data() + 4, size_t(count_));
    memcpy(blocks, buf.data() + 4 + count_, size_t(count_) * BLOCK);
    return true;
}

// ---- the beacon: "D2LK" VERSION port(2) joined(1) set[16] id(4) (protocol 3 ends here: 29 bytes),
// Cab603's version (length 1, text); broadcast once a second by the host. Protocol 3 PCs take only
// 29-byte beacons of protocol 3, so they never list a newer host; we list theirs, marked.

void Beacon::close() { if (fd >= 0) plat::sock_close(fd); fd = -1; }

bool Beacon::open_send(int) {
    close();
    fd = plat::sock_open(AF_INET, SOCK_DGRAM);
    return fd >= 0 && plat::sock_set_int(fd, SOL_SOCKET, SO_BROADCAST, 1) == 0;
}

void Beacon::send(int port, int joined, const std::string& set, uint32_t id) {
    std::vector<uint8_t> v(4 + 2 + 2 + 1 + 16 + 4);
    uint8_t* m = v.data();
    put32(m, MAGIC);
    m[4] = VERSION >> 8; m[5] = VERSION & 0xff;
    m[6] = uint8_t(port >> 8); m[7] = uint8_t(port);
    m[8] = uint8_t(joined);
    memcpy(m + 9, set_field(set).data(), 16);
    put32(m + 25, id);
    put_text(v, link_version());
    m = v.data();
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(uint16_t(port + 1));
    a.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    plat::sock_sendto(fd, m, v.size(), (sockaddr*)&a, sizeof a);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   // a host and a joiner on the same PC
    plat::sock_sendto(fd, m, v.size(), (sockaddr*)&a, sizeof a);
}

bool Beacon::open_listen(int port) {
    close();
    fd = plat::sock_open(AF_INET, SOCK_DGRAM);
    if (fd < 0) return false;
    plat::sock_set_int(fd, SOL_SOCKET, SO_REUSEADDR, 1);   // a host and a joiner on the same PC
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(uint16_t(port + 1));
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    const bool ok = plat::sock_bind(fd, (sockaddr*)&a, sizeof a) == 0;
    if (getenv("M3_LOG_BEACON")) fprintf(stderr, "beacon: listening on UDP %d: %s\n", port + 1, ok ? "yes" : "no");
    return ok;
}

bool Beacon::poll(Found& f) {
    while (plat::sock_poll(fd, POLLIN, 0) > 0) {
        uint8_t m[64];
        sockaddr_in from{};
        plat::sock_len fl = sizeof from;
        long n = plat::sock_recvfrom(fd, m, sizeof m, (sockaddr*)&from, &fl);
        static const bool log_beacon = getenv("M3_LOG_BEACON") != nullptr;   // debug: every packet on the beacon's port
        if (log_beacon) fprintf(stderr, "beacon: %ld bytes from %s\n", n, inet_ntoa(from.sin_addr));
        if (n < 29 || get32(m) != MAGIC) continue;
        f.protocol = m[4] << 8 | m[5];
        f.version.clear();
        if (f.protocol >= 4 && n >= 30 && n >= 30 + m[29]) f.version.assign((const char*)m + 30, std::min<size_t>(m[29], 32));
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip);
        f.address = ip;
        f.port = m[6] << 8 | m[7];
        f.joined = m[8];
        f.set.assign((const char*)m + 9, strnlen((const char*)m + 9, 16));
        f.id = get32(m + 25);
        return true;
    }
    return false;
}

} // namespace net
