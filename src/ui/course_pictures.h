// Scud Race's five course pictures for our course select (Scud courses in
// Daytona 2), made on the player's machine from Scud's own course select:
// a board of its own runs scudplus to its select, the wheel is held at each
// course in turn and the tile layers are taken. Layer 2 holds the course's
// full-screen photo (one per course), layer 0 the five course cards (name,
// map, length), the highlighted one lit white. Kept as
// data/scudplus/course<N>.png (photo, 496x384) and course<N>_card.png (the
// lit card, alpha), N in Scud's course index (0 BEGINNER DAY, 1 MEDIUM,
// 2 BEGINNER NIGHT, 3 EXPERT, 4 SUPER BEGINNER), the index scud_graft uses.
// Our code. TECHNICAL.md 15.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ui {

struct CoursePicture {
    std::vector<uint32_t> photo;   // 0xAABBGGRR, photo_w x photo_h
    int photo_w = 0, photo_h = 0;
    std::vector<uint32_t> card;    // 0xAABBGGRR with alpha, card_w x card_h
    int card_w = 0, card_h = 0;
};

// the files of course n under a set's data folder
inline std::string course_photo_path(const std::string& data, int n) { return data + "/course" + std::to_string(n) + ".png"; }
inline std::string course_card_path(const std::string& data, int n) { return data + "/course" + std::to_string(n) + "_card.png"; }
// all ten files there
bool course_pictures_made(const std::string& data);
// run scudplus (data: its data folder) to its course select and take the five
// courses' pictures (Scud's index order); false with err when the select did
// not look as expected
bool make_course_pictures(const std::string& data, CoursePicture out[5], std::string& err);
// make them (from data) and write them into dir; false with err
bool write_course_pictures(const std::string& data, const std::string& dir, std::string& err);

} // namespace ui
