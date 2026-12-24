// Scud Race's course pictures from its own course select (see the header).
// Our code. TECHNICAL.md 15.
#include "course_pictures.h"
#include "../daytona/d2_board.h"
#include "core/board/model3.h"
#include "../daytona/d2_eeprom.h"
#include "core/video/tilegen.h"
#include "core/tools/image.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <sys/stat.h>

namespace ui {

namespace {
constexpr uint32_t SCUD_COURSE = 0x10FAA4;   // Scud's highlighted course (work RAM; TECHNICAL 14)
constexpr uint64_t COIN = 1300, START = 1400, FIRST = 1500, HOLD = 60, SETTLE = 10;
constexpr int LIT = 4000;   // white pixels of a lit card (its map field: ~9400; unlit ones under 100)
// the select's cards left to right (Scud's index) and the wheel position
// that highlights each (TECHNICAL 14)
constexpr int ORDER[5] = {4, 0, 2, 1, 3};   // SUPER BEGINNER, BEGINNER DAY, BEGINNER NIGHT, MEDIUM, EXPERT
constexpr uint8_t WHEEL[5] = {0x20, 0x80, 0xac, 0xc0, 0xe8};
constexpr int W = m3::TileGen::W, H = m3::TileGen::H;

bool exists(const std::string& p) { struct stat st; return stat(p.c_str(), &st) == 0; }

// the five cards in layer 0: column runs of drawn pixels across the cards'
// rows; each card's box from its drawn pixels. false unless five are found
struct Box { int x0, y0, x1, y1; };
bool find_cards(const std::vector<uint32_t>& l0, Box box[5]) {
    constexpr int TOP = 58, BOT = 280;   // the cards lie in rows ~62..250 of 384 (title above, the instructions below)
    std::vector<int> col(W, 0);
    for (int y = TOP; y < BOT; y++)
        for (int x = 0; x < W; x++)
            if (l0[size_t(y) * W + x] >> 24) col[x]++;
    int n = 0;
    for (int x = 0; x < W && n <= 5;) {
        if (col[x] < 100) { x++; continue; }
        int e = x;
        while (e < W && col[e] >= 100) e++;
        if (e - x >= 60) {
            if (n == 5) return false;
            box[n++] = {x, H, e, 0};
        }
        x = e;
    }
    if (n != 5) return false;
    for (int c = 0; c < 5; c++) {
        Box& b = box[c];
        for (int y = TOP; y < BOT; y++)
            for (int x = b.x0; x < b.x1; x++)
                if (l0[size_t(y) * W + x] >> 24) { b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y + 1); }
        if (b.y1 - b.y0 < 120) return false;
    }
    return true;
}

// how white a card is (the highlighted one's map field is white)
int white_count(const std::vector<uint32_t>& l0, const Box& b) {
    int n = 0;
    for (int y = b.y0; y < b.y1; y++)
        for (int x = b.x0; x < b.x1; x++)
            if ((l0[size_t(y) * W + x] & 0xf0f0f0u) == 0xf0f0f0u) n++;
    return n;
}
} // namespace

bool course_pictures_made(const std::string& data) {
    for (int n = 0; n < 5; n++)
        if (!exists(course_photo_path(data, n)) || !exists(course_card_path(data, n))) return false;
    return true;
}

bool make_course_pictures(const std::string& data, CoursePicture out[5], std::string& err) {
    auto board = std::make_unique<m3::Model3>();
    m3::d2_attach(*board);   // Cab603's hooks (d2_board.h)
    if (!board->load(data, err)) return false;
    board->sound_enabled = false;
    // a new EEPROM: the game writes its settings (LINK ID MASTER), then LINK
    // ID SINGLE and power on again (as make_scenery_pack)
    board->power_on();
    board->enable_recompiler();
    for (int i = 0; i < 400; i++) board->run_frame();
    if (!m3::d2ee::valid(board->eeprom)) { err = data + ": its settings were not written"; return false; }
    m3::d2ee::set_link_id(board->eeprom, 0);
    if (const char* c = getenv("M3_SCUD_COUNTRY")) m3::d2ee::set(board->eeprom, m3::d2ee::COUNTRY, uint8_t(atoi(c)));   // debug: 2 export, the cards in English
    board->power_on();
    std::vector<uint32_t> l0(size_t(W) * H), l2(size_t(W) * H);
    for (int k = 0; k < 5; k++) {
        const uint64_t from = k ? FIRST + HOLD * k : 0, until = FIRST + HOLD * (k + 1);
        const int n = ORDER[k];
        Box box[5];
        bool got = false;   // the lit card blinks (about every 25 frames): taken on a frame it is lit
        for (uint64_t f = from; f < until; f++) {
            m3::Inputs idle;
            board->inputs = idle;
            if (f >= COIN && f < COIN + 5) board->inputs.in0 &= uint8_t(~0x01);
            if (f >= START && f < START + 5) board->inputs.in0 &= uint8_t(~0x10);
            if (f >= FIRST) board->inputs.analog[0] = WHEEL[k];
            board->run_frame();
            if (got || f < FIRST + HOLD * k + SETTLE || board->ram[SCUD_COURSE] != n) continue;
            std::fill(l0.begin(), l0.end(), 0u);
            m3::TileGen::draw_one(*board, 0, l0.data(), W, 0);
            if (!find_cards(l0, box)) continue;
            // the lit card: the only white one, the one under the wheel
            int lit = -1, whites = 0;
            for (int c = 0; c < 5; c++)
                if (white_count(l0, box[c]) >= LIT) { lit = c; whites++; }
            if (whites != 1 || lit != k) continue;
            std::fill(l2.begin(), l2.end(), 0u);
            m3::TileGen::draw_one(*board, 2, l2.data(), W, 0);
            got = true;
        }
        if (!got) {
            err = "Scud's course select: course " + std::to_string(n) + " not seen lit (the select shows " +
                  std::to_string(board->ram[SCUD_COURSE]) + ")";
            return false;
        }
        CoursePicture& p = out[n];
        p.photo_w = W; p.photo_h = H;
        p.photo.resize(size_t(W) * H);
        int drawn = 0;
        for (size_t i = 0; i < p.photo.size(); i++) { drawn += (l2[i] >> 24) != 0; p.photo[i] = l2[i] | 0xff000000u; }
        if (drawn < W * H * 9 / 10) { err = "Scud's course select: no photo in layer 2"; return false; }
        const Box& b = box[k];
        p.card_w = b.x1 - b.x0; p.card_h = b.y1 - b.y0;
        p.card.resize(size_t(p.card_w) * p.card_h);
        for (int y = 0; y < p.card_h; y++)
            for (int x = 0; x < p.card_w; x++) p.card[size_t(y) * p.card_w + x] = l0[size_t(b.y0 + y) * W + b.x0 + x];
    }
    return true;
}

bool write_course_pictures(const std::string& data, const std::string& dir, std::string& err) {
    CoursePicture pic[5];
    if (!make_course_pictures(data, pic, err)) return false;
    for (int n = 0; n < 5; n++) {
        const std::string ph = course_photo_path(dir, n), cd = course_card_path(dir, n);
        if (!write_png(ph.c_str(), pic[n].photo.data(), pic[n].photo_w, pic[n].photo_h) ||
            !write_png(cd.c_str(), pic[n].card.data(), pic[n].card_w, pic[n].card_h, true)) {
            err = "cannot write " + ph;
            return false;
        }
    }
    return true;
}

} // namespace ui
