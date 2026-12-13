// The menu's own picture (TECHNICAL 16 "The menu's own picture"): the player
// puts PNGs or JPEGs in background/ (next to roms/; on Android the app's own
// folder) or picks one in the menu (copied in there); the one chosen in the
// settings (menu_picture) is drawn behind the menus in place of the animated
// background. The copy of a picked picture into the folder: main.cpp
// (backdrop_copy_in; SDL reads Android's content:// addresses). Ours, MIT.
#pragma once
#include <string>
#include <vector>

namespace ui {

constexpr const char* BACKDROP_DIR = "background";

// the pictures in dir (*.png, *.jpg, *.jpeg, any case), by name
std::vector<std::string> backdrop_list(const std::string& dir);

// the setting to the file shown: "" the first picture there (none: the
// animated background), "none" the animated one, else that file (gone: the first)
std::string backdrop_pick(const std::string& setting, const std::vector<std::string>& list);

// a picture's file name a picker's answer ends in (content:// decoded), "" if not a picture
std::string backdrop_name_of(const std::string& from);

} // namespace ui
