// Cab603's linked play in its app::GameModule (stage 10, TECHNICAL 13): the
// lobby's news on the main thread, the link set up at the board's restart on
// the game thread. Moved out of main.cpp (core split step 6b; TECHNICAL 18).
// Our code (MIT).
#include "cab_module.h"
#include "../core/board/model3.h"
#include "../core/ui/frontend.h"
#include <cctype>

namespace cab {

// the host MASTER with its own settings; a joiner SLAVE with the host's,
// its car its cabinet's number (after the restart's EEPROM is loaded)
void Module::link_start(m3::Model3& board) {
    if (!link_starting) return;
    link_starting = false;
    std::string e;
    bool ok = true;
    if (link_host) {
        if (!m3::d2ee::valid(board.eeprom)) { ok = false; e = "this PC's arcade settings are not made yet"; }
        else {
            m3::d2ee::set_link_id(board.eeprom, 1);
            m3::d2ee::set_car_number(board.eeprom, 1);
            ok = lobby.link.start(m3::d2ee::record(board.eeprom), e);
        }
    } else {
        m3::d2ee::set_record(board.eeprom, lobby.link.settings);
        m3::d2ee::set_link_id(board.eeprom, 2);
        m3::d2ee::set_car_number(board.eeprom, lobby.link.own());
    }
    if (ok) {
        board.comm.link = true;
        board.comm.port = &lobby.link;
        link_phase = 2;
        printf("link: cabinet %d of %d\n", lobby.link.own(), lobby.link.count());
    } else {
        lobby.link.close_all();
        board.load_nvram(sh->save_dir(board.cfg.set));
        { std::lock_guard<std::mutex> l(arcade_mu); arcade_settings(board); }
        link_fail = e.rfind("link: ", 0) == 0 ? e.substr(6) : e;
        link_phase = 0;
        link_start_failed = true;
    }
}

// the lobby's news; the link lost or not started (false: back to the menu now)
bool Module::frame_link() {
    ui::FrontEnd& fe = sh->fe;
    if (link_phase == 0 && (fe.page_on() >= 0 || lobby.state != net::Lobby::IDLE)) {   // (Cab603's pages: Link play and its lobby)
        if (fe.page_on() >= 0) lobby.search(opts.link_port, sh->cur_set);
        lobby.step();
        LinkView& v = game_rows.link;
        v.hosts.clear();
        for (const auto& h : lobby.heard) v.hosts.push_back({h.f.address, h.f.port, h.f.joined, h.f.version, h.f.why_not()});
        v.joined = lobby.joined();
        switch (lobby.state) {
        case net::Lobby::HOSTING:
            v.role = 1;
            v.status = v.joined < 2 ? "Hosting: waiting for another PC to join…"
                                    : "Hosting: " + std::to_string(v.joined) + " PCs in the race (this one too).";
            break;
        case net::Lobby::CONNECTING: v.role = 2; v.status = "Joining " + lobby.address + "…"; break;
        case net::Lobby::JOINED: case net::Lobby::READY:
            v.role = 3;
            v.status = "Joined " + lobby.address + ": waiting for the host to start the race.";
            if (lobby.state == net::Lobby::READY && fe.page_on() == Rows::PAGE_LOBBY && !fe.closing()) {   // the host's start reached us: fade, then LinkStart
                asks.ask = Ask::LinkStart;
                fe.fade_out(ui::Request::Game);
            }
            break;
        case net::Lobby::FAILED: {
            std::string e = lobby.error.rfind("link: ", 0) == 0 ? lobby.error.substr(6) : lobby.error;
            lobby.state = net::Lobby::IDLE;
            lobby.leave();
            if (!e.empty()) e[0] = char(toupper((unsigned char)e[0]));
            game_rows.notice = e + ".";
            fe.show_page(Rows::PAGE_LINK);
            break;
        }
        default: v.role = 0; break;
        }
    }
    if (link_lost_seen || link_start_failed) {
        std::string why = link_lost_seen ? "The link was lost: another PC left or stopped answering."
                                         : "The race could not start: " + link_fail + ".";
        if (link_lost_seen) { link_phase = 3; sh->restart = true; }
        link_lost_seen = false;
        link_start_failed = false;
        sh->to_menu();
        game_rows.notice = why;
        fe.show_page(Rows::PAGE_LINK);
        return false;
    }
    return true;
}

} // namespace cab
