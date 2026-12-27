// Cab603's Link play pages in the core's menus (see cab_rows.h; core split
// step 5c3): Link play (host a race, the races heard, join by address) and
// the lobby (hosting or joined: Start the race, Leave). Their texts as
// before the split. Our code (MIT).
#include "cab_rows.h"
#include "../version.h"

namespace cab {

namespace {
using ui::GameRow;
using ui::Request;
// (from cab_rows.cpp's LINK_IDS = 100 on; LINK_PLAY there opens Link play)
enum LinkId { LINK_PLAY = 100, LINK_HOST, LINK_FOUND, LINK_ADDRESS, LINK_JOIN, LINK_START, LINK_LEAVE };
const int BACK = -1, NOTE = 0;
}

ui::GamePage Rows::page(int p) const {
    if (p == PAGE_SOUND) return {"Sound test", "SOUND TEST", -1, SOUND_TEST, false};
    if (p == PAGE_LOBBY) return {"Linked race", "LINKED RACE", PAGE_LINK, LINK_HOST, false};
    return {"Link play", "LINK PLAY", -1, LINK_PLAY, true};
}

void Rows::page_shown(int p) {
    if (p == PAGE_LINK) notice.clear();   // opened (from the main menu or its tab): no old news
}

Request Rows::page_back(int p) {
    if (p != PAGE_LOBBY) return Request::None;
    asks.ask = Ask::LinkLeave;   // out of the lobby
    return Request::Game;
}

std::string* Rows::edit_text(int id) { return id == LINK_ADDRESS ? &opt.link_address : nullptr; }

void Rows::page_rows(int p, std::vector<GameRow>& v) {
    v.clear();
    if (p == PAGE_SOUND) { sound_page(v); return; }
    if (p == PAGE_LINK) {
        if (!notice.empty()) v.push_back({notice, "", GameRow::NOTE, NOTE});
        v.push_back({"This PC: Cab603 " + std::string(cab603_version()), "Every PC in a race needs the same Cab603 version.", GameRow::NOTE, NOTE});
        v.front().lit = true;   // the first line: what goes on
        v.push_back({"Host a race", "This PC is the main cabinet: the others join it, and its Game options are everyone's.", GameRow::BUTTON, LINK_HOST});
        v.push_back({"Races on your network", "", GameRow::SECTION, NOTE});
        for (size_t i = 0; i < link.hosts.size(); i++) {
            const LinkView::Host& h = link.hosts[i];
            if (!h.why_not.empty())   // another Cab603: listed, not joinable (TECHNICAL 13)
                v.push_back({h.address + "   ·   " + (h.version.empty() ? "" : h.version + "   ·   ") + h.why_not, "", GameRow::NOTE, NOTE});
            else
                v.push_back({h.address + "   ·   " + std::to_string(h.joined) + (h.joined == 1 ? " PC" : " PCs"), "Join this race.", GameRow::BUTTON, LINK_FOUND, int(i)});
        }
        if (link.hosts.empty()) v.push_back({"Looking for races…", "", GameRow::NOTE, NOTE});
        v.push_back({"By address", "", GameRow::SECTION, NOTE});
        v.push_back({"Host's address", "Select and type the host PC's address (192.168.1.20, or name:port); Enter when done.", GameRow::EDIT, LINK_ADDRESS});
        v.push_back({"Join this address", "When the race is not heard above (another network, a firewall).", GameRow::BUTTON, LINK_JOIN});
        v.push_back({"", "", GameRow::SECTION, NOTE});
        v.push_back({"Back", "", GameRow::BUTTON, BACK});
        return;
    }
    v.push_back({link.status, "", GameRow::NOTE, NOTE});
    if (link.role == 1)
        v.push_back({"Start the race", link.joined >= 2 ? "Every PC powers on its board together; each player then puts in a coin and starts."
                                                        : "Needs another PC: on it, Link play, then this race.", GameRow::BUTTON, LINK_START});
    v.push_back({"Leave", "", GameRow::BUTTON, LINK_LEAVE});
}

Request Rows::link_activate(int id, int action, ui::PageMove& move) {
    switch (id) {
    case LINK_PLAY: move.open = PAGE_LINK; return Request::None;   // (page_shown clears the notice)
    case LINK_HOST:   // the lobby's rows from the start (Start selected)
        notice.clear(); link = LinkView{}; link.role = 1;
        move.open = PAGE_LOBBY;
        asks.ask = Ask::LinkHost;
        return Request::Game;
    case LINK_FOUND:
        if (action < 0 || action >= int(link.hosts.size())) return Request::None;
        join_address = link.hosts[size_t(action)].address;
        join_port = link.hosts[size_t(action)].port;
        notice.clear(); link = LinkView{};
        move.open = PAGE_LOBBY;
        asks.ask = Ask::LinkJoin;
        return Request::Game;
    case LINK_ADDRESS: move.edit = LINK_ADDRESS; return Request::None;
    case LINK_JOIN: {
        std::string a = opt.link_address;
        if (a.empty()) { move.edit = LINK_ADDRESS; return Request::None; }
        join_port = opt.link_port;
        const size_t colon = a.rfind(':');
        if (colon != std::string::npos) { join_port = atoi(a.c_str() + colon + 1); a = a.substr(0, colon); }
        join_address = a;
        notice.clear(); link = LinkView{};
        move.open = PAGE_LOBBY;
        asks.ask = Ask::LinkJoin;
        return Request::Game;
    }
    case LINK_START:
        if (link.role != 1 || link.joined < 2) return Request::None;
        move.fade = true;
        asks.ask = Ask::LinkStart;
        return Request::Game;
    case LINK_LEAVE: move.back = true; return Request::None;   // (page_back: LinkLeave)
    default: return Request::None;
    }
}

} // namespace cab
