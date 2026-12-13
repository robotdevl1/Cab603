// The menu's own picture (see backdrop.h). Ours, MIT.
#include "backdrop.h"
#include <dirent.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace ui {

namespace {
bool is_picture(const std::string& n) {
    std::string l = n;
    for (char& c : l) c = char(std::tolower((unsigned char)c));
    auto ends = [&](const char* x) { std::string e = x; return l.size() > e.size() && l.compare(l.size() - e.size(), e.size(), e) == 0; };
    return ends(".png") || ends(".jpg") || ends(".jpeg");
}
}

std::vector<std::string> backdrop_list(const std::string& dir) {
    std::vector<std::string> r;
    if (DIR* d = opendir(dir.c_str())) {
        while (dirent* e = readdir(d)) {
            const std::string n = e->d_name;
            if (n[0] != '.' && is_picture(n) && n.find(".part") == std::string::npos) r.push_back(n);
        }
        closedir(d);
    }
    std::sort(r.begin(), r.end());
    return r;
}

std::string backdrop_pick(const std::string& setting, const std::vector<std::string>& list) {
    if (setting == "none") return "";
    if (!setting.empty() && std::find(list.begin(), list.end(), setting) != list.end()) return setting;
    return list.empty() ? "" : list.front();
}

std::string backdrop_name_of(const std::string& from) {
    std::string s;
    const size_t start = from.find_last_of("/\\");
    for (size_t i = start == std::string::npos ? 0 : start + 1; i < from.size(); i++) {
        if (from[i] == '%' && i + 2 < from.size()) { s += char(strtol(from.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2; }
        else s += from[i];
    }
    const size_t cut = s.find_last_of("/:\\");   // Android's "primary:Pictures/x.jpg"
    if (cut != std::string::npos) s = s.substr(cut + 1);
    for (char c : s) if (c < ' ' || c == '"' || c == '*' || c == '?' || c == '<' || c == '>' || c == '|') return "";
    return is_picture(s) ? s : "";
}

} // namespace ui
