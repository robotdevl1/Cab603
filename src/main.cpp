// cab603: the game in a window (SDL3 + our Vulkan renderer), with its front end:
// a title screen and menus while the arcade board boots unseen behind them,
// the game, a pause menu over it. The board runs on a game thread, the
// picture on this one (TECHNICAL.md 5a, 10). Our code (MIT).
#include "games/daytona/d2_board.h"
#include "core/board/model3.h"
#include "version.h"
#include "core/platform/fs.h"
#include "core/platform/env.h"
#include "core/recomp/jit.h"
#include "core/video/scene.h"
#include "games/daytona/dome.h"
#include "games/daytona/race_extras.h"
#include "games/daytona/hud_spread.h"
#include "games/scud/scenery_packs.h"
#include "core/video/tilegen.h"
#include "core/video/vk_renderer.h"
#include "core/sound/sound_board.h"
#include "core/tools/image.h"
#include "core/tools/press.h"
#include "games/daytona/drive.h"
#include "core/ui/canvas.h"
#include "core/ui/controls.h"
#include "games/daytona/force.h"
#include "core/ui/pop.h"
#include "core/ui/frontend.h"
#include "core/ui/logo.h"
#include "core/ui/prepare.h"
#include "games/cab_prepare.h"
#include "games/scud/course_pictures.h"
#include "games/daytona/d2_eeprom.h"
#include "games/cab_settings.h"
#include "games/cab_rows.h"
#include "games/cab_asks.h"
#include "games/scud/course_select.h"
#include "games/scud/scud_graft.h"
#include "core/board/romset_import.h"
#include "core/ui/game_font.h"
#include "core/ui/title_picture.h"
#include "net/lobby.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include "core/platform/console.h"
#include "core/platform/threads.h"
#include "core/platform/gpu_driver.h"
#include "core/ui/state_dump.h"
#include <SDL3/SDL_main.h>   // Windows: WinMain calls our main; Android: SDL's activity calls it
#ifdef __ANDROID__
#include <unistd.h>
#include <jni.h>
#include <android/native_window_jni.h>
#include <vulkan/vulkan_android.h>
#endif
#include <algorithm>
#include <chrono>
#include <cctype>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <tuple>
#include <vector>
#include <sys/stat.h>
#include <dirent.h>

namespace {

void usage() {
    printf("cab603 [--data DIR] [--save DIR] [--size WxH] [--fullscreen] [--4:3] [--no-menu] [--frames N]\n"
           "   [--press SCRIPT] [--press-menu SCRIPT] [--shot-at F,F..] [--shot-dir DIR] [--drive F] [--unthrottled] [--controllers]\n"
           "   [--mame-tint]  (textures take their polygon's colour by MAME's rule, not Supermodel's: every textured polygon)\n"
           "   (--size: a window of that size; tests: --frames, --press and --shot-at start the game\n"
           "    without the menu, inputs as cab603_headless, frames as fast as they run;\n"
           "    --controllers: list the pads and wheels connected)\n"
           "  keys (change them in the menu's Controls, kept in SAVE/settings.ini): Left/Right steer,\n"
           "        Up accelerate, Down brake, A / Z shift up / down (4-speed lever), V change view\n"
           "        (F5-F8 views 1-4), 1 start, 5 coin, F2 test, F3 service; fixed: Esc pause menu,\n"
           "        F9 widescreen on/off, F10 state dump (SAVE/dumps/), F11 fullscreen, F12 picture. Pads: left stick, triggers,\n"
           "        shoulders shift, Y view, X special (START in a race), Back coin, both sticks pressed in\n"
           "        held 1 s state dump, Start tapped =\n"
           "        START, held = pause menu (in a Daytona 2 race: at once)\n");
}

// MENU: the front end over its own background, the board running unseen
// (its sound dropped); GAME: the board shown; PAUSED: the board stopped
// under the pause menu; COURSES: the board stopped at Daytona's course
// select under our own (Scud Race's courses, TECHNICAL 15)
enum Mode { MENU, GAME, PAUSED, COURSES };

// the pad's Start: a tap is the cabinet's START, held this long the pause menu
constexpr double START_HOLD_S = 0.5;
// both of a pad's sticks pressed in (L3 and R3) held this long: the state dump (F10's)
constexpr double DUMP_HOLD_S = 1.0;

// Zips chosen in Android's file picker come as content:// addresses, which
// only SDL can read: copied on a thread of their own into roms/picked-NAME.zip
// before the import (docs/ANDROID.md phase 4; TECHNICAL 17). The copies are
// removed once no game waits for another zip (ZipCopy::remove_copies).
class ZipCopy {
public:
    ~ZipCopy() { if (th.joinable()) th.join(); }
    static bool needs(const std::string& path) { return path.rfind("content://", 0) == 0; }
    bool busy() const { return running; }
    // false if one is running
    bool start(std::vector<std::string> uris, const std::string& dir) {
        if (running) return false;
        if (th.joinable()) th.join();
        running = true; done = false; mb = 0;
        th = std::thread([this, uris, dir] {
            std::vector<std::string> out;
            std::string e;
            for (size_t i = 0; i < uris.size(); i++) {
                std::string path = dir + "/picked-" + name_of(uris[i], int(i)), part = path + ".part";
                if (!copy_one(uris[i], part)) { e = "could not read " + name_of(uris[i], int(i)) + " (" + SDL_GetError() + ")"; remove(part.c_str()); continue; }
                if (!plat::replace_file(part, path)) { e = "could not write " + path; remove(part.c_str()); continue; }
                printf("zips: copied %s to %s\n", uris[i].c_str(), path.c_str());
                out.push_back(path);
            }
            std::lock_guard<std::mutex> l(mu);
            copied = out; error = e;
            done = true; running = false;
        });
        return true;
    }
    // a finished copy's news (once): the files made, what went wrong
    bool finished(std::vector<std::string>& files, std::string& err) {
        if (!done.exchange(false)) return false;
        std::lock_guard<std::mutex> l(mu);
        files = copied; err = error;
        return true;
    }
    int megabytes() const { return mb; }
    // the copies in dir (picked-*.zip, this run's and earlier runs') removed; none while copying
    void remove_copies(const std::string& dir) {
        if (running) return;
        std::vector<std::string> gone;
        if (DIR* d = opendir(dir.c_str())) {
            while (dirent* e = readdir(d)) if (strncmp(e->d_name, "picked-", 7) == 0) gone.push_back(dir + "/" + e->d_name);
            closedir(d);
        }
        for (auto& p : gone) if (remove(p.c_str()) == 0) printf("zips: removed the copy %s\n", p.c_str());
    }
private:
    // the zip's own name from the address's last part (Android's documents:
    // "primary%3ADownload%2Fdayto2pe.zip"), else a number
    static std::string name_of(const std::string& uri, int n) {
        std::string s;
        for (size_t i = uri.rfind('/') + 1; i < uri.size(); i++) {
            if (uri[i] == '%' && i + 2 < uri.size()) { s += char(strtol(uri.substr(i + 1, 2).c_str(), nullptr, 16)); i += 2; }
            else s += uri[i];
        }
        size_t cut = s.find_last_of("/:");
        if (cut != std::string::npos) s = s.substr(cut + 1);
        std::string low = s;
        for (char& c : low) c = char(std::tolower((unsigned char)c));
        bool ok = low.size() > 4 && low.compare(low.size() - 4, 4, ".zip") == 0;
        for (char c : s) ok &= c != '\\' && c >= ' ';
        return ok ? s : std::to_string(n + 1) + ".zip";
    }
    bool copy_one(const std::string& uri, const std::string& to) {
        SDL_IOStream* in = SDL_IOFromFile(uri.c_str(), "rb");
        if (!in) return false;
        FILE* f = fopen(to.c_str(), "wb");
        bool ok = f != nullptr;
        std::vector<char> buf(1 << 20);
        long long total = 0;
        while (ok) {
            size_t n = SDL_ReadIO(in, buf.data(), buf.size());
            if (n == 0) { ok = SDL_GetIOStatus(in) == SDL_IO_STATUS_EOF; break; }
            ok = fwrite(buf.data(), 1, n, f) == n;
            total += (long long)n;
            mb = int(total >> 20);
        }
        if (f && fclose(f) != 0) ok = false;
        SDL_CloseIO(in);
        return ok && total > 0;
    }
    std::thread th;
    std::atomic<bool> running{false}, done{false};
    std::atomic<int> mb{0};
    std::mutex mu;
    std::vector<std::string> copied;
    std::string error;
};

#ifdef __ANDROID__
// the app's native library folder (ApplicationInfo.nativeLibraryDir): libadrenotools'
// hooks are there (the APK's libraries unpacked: useLegacyPackaging)
std::string native_lib_dir() {
    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    jobject act = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!env || !act) return "";
    std::string out;
    jclass cls = env->GetObjectClass(act);
    jmethodID m = env->GetMethodID(cls, "getApplicationInfo", "()Landroid/content/pm/ApplicationInfo;");
    jobject ai = m ? env->CallObjectMethod(act, m) : nullptr;
    if (ai && !env->ExceptionCheck()) {
        jclass aic = env->GetObjectClass(ai);
        jfieldID f = env->GetFieldID(aic, "nativeLibraryDir", "Ljava/lang/String;");
        jstring js = f ? static_cast<jstring>(env->GetObjectField(ai, f)) : nullptr;
        if (js) {
            const char* c = env->GetStringUTFChars(js, nullptr);
            if (c) { out = c; env->ReleaseStringUTFChars(js, c); }
            env->DeleteLocalRef(js);
        }
        env->DeleteLocalRef(aic);
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (ai) env->DeleteLocalRef(ai);
    env->DeleteLocalRef(cls);
    env->DeleteLocalRef(act);
    return out;
}
#endif

} // namespace

int main(int argc, char** argv) {
    plat::attach_parent_console();   // Windows: print into the command prompt it was started from
    cab::register_arcade_looks();    // the sets' logo, font and title picture frames (arcade_look.h)
#ifdef __ANDROID__
    // the app (docs/ANDROID.md phase 3): everything in its own files folder
    // (Android/data/<app id>/files: roms/, data/, save/, cache/), which adb can
    // reach; what the program prints goes to log.txt there
    if (const char* home = SDL_GetAndroidExternalStoragePath()) {
        if (chdir(home) != 0) return 1;
        for (const char* d : {"roms", "data", "save", "cache"}) plat::make_dir(d);
        if (freopen("log.txt", "w", stdout)) { setvbuf(stdout, nullptr, _IOLBF, 0); dup2(fileno(stdout), 2); }
    }
#endif
    std::string data = "data/dayto2pe", save = "save";
    bool data_given = false;   // --data: that set for this run (the menu's Game not used)
    bool force_window = false, force_full = false, force_43 = false, no_menu = false;
    int win_w = 1280, win_h = 720;
    long long max_frames = -1;
    bool list_pads = false;
    bool unthrottled = false;   // tests: game frames as fast as they run (no sound pacing)
    std::vector<m3::Press> script;
    std::set<uint64_t> shot_at;
    std::string shot_dir;
    uint64_t drive_from = 0;   // --drive F (tests): m3::drive steers player 1 from frame F
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--version") { printf("Cab603 %s\n", cab603_version()); return 0; }
        else if (a == "--data") { data = next(); data_given = true; }
        else if (a == "--save") save = next();
        else if (a == "--size") { sscanf(next().c_str(), "%dx%d", &win_w, &win_h); force_window = true; }
        else if (a == "--fullscreen") force_full = true;
        else if (a == "--4:3") force_43 = true;
        else if (a == "--no-menu") no_menu = true;
        else if (a == "--frames") { max_frames = atoll(next().c_str()); no_menu = true; }
        else if (a == "--env") {   // NAME=VALUE: a debug switch (M3_*) where the environment can't be set (the Android app's launch)
            const std::string kv = next();
            const size_t eq = kv.find('=');
            if (eq != std::string::npos) { plat::set_env(kv.substr(0, eq).c_str(), kv.substr(eq + 1)); printf("env: %s\n", kv.c_str()); }
        }
        else if (a == "--unthrottled") unthrottled = true;
        else if (a == "--press-menu") { auto more = m3::parse_presses(next()); script.insert(script.end(), more.begin(), more.end()); }   // tests: with the menus
        else if (a == "--press") { auto more = m3::parse_presses(next()); script.insert(script.end(), more.begin(), more.end()); no_menu = true; }
        else if (a == "--shot-at") { std::string v = next(); for (char* p = v.data(); *p;) { shot_at.insert(strtoull(p, &p, 0)); if (*p == ',') p++; } }
        else if (a == "--shot-dir") shot_dir = next();
        else if (a == "--drive") drive_from = strtoull(next().c_str(), nullptr, 0);   // tests: our autopilot steers along AI line 0 from that frame
        else if (a == "--controllers") list_pads = true;
        else if (a == "--mame-tint") m3::scene_tint_all = false;   // textures tinted by MAME's rule, not Supermodel's (TECHNICAL.md 5 "Decals")
        else if (a == "--help" || a == "-h") { usage(); return 0; }
        else { fprintf(stderr, "unknown option %s\n", a.c_str()); usage(); return 2; }
    }
    plat::pin_thread(plat::parse_cpus(getenv("M3_MAIN_CPU")));   // the window's thread: menus, pictures (a test switch)

    if (list_pads) {
        if (!SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
        ui::list_controllers();
        SDL_Quit();
        return 0;
    }
    plat::make_dir(save);
    // the player's settings; options on the command line are for this run only
    ui::Settings settings;
    m3::RaceState race_state;   // Daytona's additions to the scene walk, kept from picture to picture (race_extras.h)
    const std::string settings_path = save + "/settings.ini";
    cab::Options opts;          // Cab603's own lines in settings.ini (games/cab_settings.h)
    settings.load(settings_path, &opts);
    // the games whose ROMs are made (data/<set>/), the one played from the
    // settings (the main menu's Game) unless --data names one
    const std::string data_root = [&] { size_t sl = data.rfind('/'); return sl == std::string::npos ? std::string(".") : data.substr(0, sl); }();
    auto have_set = [&](const std::string& set) { return m3::roms::made(data_root, set); };
    std::vector<std::pair<std::string, std::string>> games;
    for (auto g : std::initializer_list<std::pair<const char*, const char*>>{{"dayto2pe", "Daytona USA 2"}, {"scudplus", "Scud Race Plus"}})
        if (have_set(g.first)) games.push_back({g.first, g.second});
    if (!data_given && have_set(settings.game_set)) data = data_root + "/" + settings.game_set;
    std::string err;
    // no game made yet: the ROMs screen first (the zips into data/, TECHNICAL 16)
    const bool need_roms = !data_given && games.empty();
    if (need_roms && no_menu) { fprintf(stderr, "no game made in %s/: give the zips (cab603 with the menu, or cab603_headless --import)\n", data_root.c_str()); return 1; }
    const ui::Settings stored = settings;
    if (force_window) settings.fullscreen = false;
    if (force_full) settings.fullscreen = true;
    if (force_43) settings.widescreen = false;
    bool keep_fullscreen = force_window || force_full, keep_widescreen = force_43;
    auto save_settings = [&]() {
        ui::Settings out = settings;
        if (keep_fullscreen) out.fullscreen = stored.fullscreen;
        if (keep_widescreen) out.widescreen = stored.widescreen;
        out.save(settings_path, &opts);
    };
    save_settings();   // so the file lists every setting and binding

#ifdef __ANDROID__
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");   // else SDL lets a resizable window turn upright
#endif
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC)) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
    SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (settings.fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
    auto window_title = [&](const std::string& set) {
        return std::string("Cab603  \xc2\xb7  ") + (set == "scudplus" ? "Scud Race Plus" : "Daytona USA 2");
    };
    const std::string data_leaf = data.substr(data.rfind('/') + 1);
    SDL_Window* win = SDL_CreateWindow(window_title(data_leaf).c_str(), win_w, win_h, flags);
    if (!win) { fprintf(stderr, "SDL window: %s\n", SDL_GetError()); return 1; }
    Uint32 n_ext = 0;
    const char* const* sdl_exts = SDL_Vulkan_GetInstanceExtensions(&n_ext);
    std::vector<const char*> exts(sdl_exts, sdl_exts + n_ext);
    m3::VkRenderer gpu;
    // Android, Adreno: the player's own Vulkan driver (Settings > Display > GPU driver;
    // TECHNICAL 17 "Custom GPU drivers"), tried before the renderer takes it; one that
    // fails is dropped (settings back to System). drivers/trying names the driver while
    // it is new: still there at the next start, the driver stopped the app: dropped too
    std::string driver_note, driver_used;     // why the chosen one was not used; its name when used
#ifdef __ANDROID__
    const char* internal = SDL_GetAndroidInternalStoragePath();
    const std::string drivers_root = std::string(internal ? internal : ".") + "/drivers";
    const std::string driver_trying = drivers_root + "/trying";
    bool driver_trial = false;                 // drivers/trying written this run
    {
        auto drop = [&](const std::string& why) {
            driver_note = why;
            printf("GPU driver: %s\n", why.c_str());
            settings.gpu_driver.clear();
            save_settings();
        };
        if (FILE* f = fopen(driver_trying.c_str(), "r")) {
            char name[256] = {};
            if (!fgets(name, sizeof name, f)) name[0] = 0;
            fclose(f);
            remove(driver_trying.c_str());
            name[strcspn(name, "\r\n")] = 0;
            drop(std::string("The driver ") + name + " stopped the app: back to System.");
        }
        plat::gpu_driver::Driver d;
        if (!settings.gpu_driver.empty() && !plat::gpu_driver::find(drivers_root, settings.gpu_driver, d))
            drop("The chosen driver is no longer installed: back to System.");
        else if (!settings.gpu_driver.empty()) {
            std::string e, gpu_name;
            // M3_GPU_DRIVER_DIRECT=1 (--env): opened directly, not through libadrenotools (a test)
            const char* force = getenv("M3_GPU_DRIVER_DIRECT");
            const bool direct = force && *force == '1';
            void* gipa = plat::gpu_driver::open(drivers_root, d, direct, native_lib_dir(), std::string(internal ? internal : "."), e);
            if (gipa && plat::gpu_driver::probe(gipa, gpu_name, e)) {
                if (FILE* f = fopen(driver_trying.c_str(), "w")) { fprintf(f, "%s\n", d.label().c_str()); fclose(f); driver_trial = true; }
                gpu.use_loader(reinterpret_cast<PFN_vkGetInstanceProcAddr>(gipa));
                driver_used = d.label();
                printf("GPU driver: %s (%s), %s\n", d.label().c_str(), d.dir.c_str(), gpu_name.c_str());
            } else drop("The driver " + d.label() + " did not start (" + e + "): back to System.");
        }
    }
#endif
    if (!gpu.init(exts, err)) {
        fprintf(stderr, "%s\n", err.c_str());
#ifdef __ANDROID__
        if (!driver_used.empty()) {   // the next start on the phone's own driver
            remove(driver_trying.c_str());
            printf("GPU driver: %s failed (%s): System from the next start\n", driver_used.c_str(), err.c_str());
            settings.gpu_driver.clear();
            save_settings();
        }
#endif
        return 1;
    }
    gpu.set_layout(std::make_unique<m3::HudSpread>());   // Cab603's widescreen layout: the race HUD and the selects (hud_spread.h)
    // Android: the app's window may not be there yet (the phone locked, the app
    // left at once): making a surface without one crashes in the driver
    // (SDL sets the window property when the surface comes, but does not clear it when
    // it goes: in_background, set at once by an event watch, covers that)
    static std::atomic<bool> in_background{false};
    // the app left (Android: home, screen off, a call): the game thread holds from the
    // moment it is known (the main thread is blocked by SDL until the app is back) and
    // until the main loop has seen the return (the pause menu opened first): away_hold
    // SDL 3.2 never queues the app's life events (SDL_SendAppEvent: watches only), so
    // the main loop learns of the return by came_back
    static std::atomic<bool> away_hold{false}, came_back{false};
    SDL_AddEventWatch([](void*, SDL_Event* ev) {
        if (ev->type == SDL_EVENT_WILL_ENTER_BACKGROUND) { in_background = true; away_hold = true; }
        else if (ev->type == SDL_EVENT_DID_ENTER_FOREGROUND) { in_background = false; came_back = true; }
        return true;
    }, nullptr);
    auto have_native_window = [&]() {
#ifdef __ANDROID__
        return !in_background && SDL_GetPointerProperty(SDL_GetWindowProperties(win), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr) != nullptr;
#else
        return true;
#endif
    };
    // the surface: on Android made here from a window we hold ourselves (SDL_Vulkan_CreateSurface
    // reads SDL's window, which the activity's thread sets to null when the surface goes, while the
    // property above stays: started with the phone locked, the window went between the check and
    // the call and the driver crashed on a null window; TECHNICAL 17 "Started with the phone locked")
    auto make_surface = [&]() -> VkSurfaceKHR {
        VkSurfaceKHR s = VK_NULL_HANDLE;
        if (!have_native_window()) return VK_NULL_HANDLE;
#ifdef __ANDROID__
        JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
        jobject act = static_cast<jobject>(SDL_GetAndroidActivity());
        if (!env || !act) return VK_NULL_HANDLE;
        jclass cls = env->GetObjectClass(act);   // Cab603Activity: SDLActivity's static getNativeSurface
        jmethodID m = env->GetStaticMethodID(cls, "getNativeSurface", "()Landroid/view/Surface;");
        jobject js = m ? env->CallStaticObjectMethod(cls, m) : nullptr;
        if (env->ExceptionCheck()) { env->ExceptionClear(); js = nullptr; }
        ANativeWindow* w = js ? ANativeWindow_fromSurface(env, js) : nullptr;   // our own reference (null: no surface)
        if (js) env->DeleteLocalRef(js);
        env->DeleteLocalRef(cls);
        env->DeleteLocalRef(act);
        if (!w) return VK_NULL_HANDLE;
        // from the loader the renderer uses (volk), not SDL's: a custom driver's instance
        auto create = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(vkGetInstanceProcAddr(gpu.instance(), "vkCreateAndroidSurfaceKHR"));
        VkAndroidSurfaceCreateInfoKHR ci{};
        ci.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
        ci.window = w;
        if (!create || create(gpu.instance(), &ci, nullptr, &s) != VK_SUCCESS) s = VK_NULL_HANDLE;
        ANativeWindow_release(w);   // the Vulkan surface holds its own
        return s;
#else
        return SDL_Vulkan_CreateSurface(win, gpu.instance(), nullptr, &s) ? s : VK_NULL_HANDLE;
#endif
    };
    VkSurfaceKHR surface = VK_NULL_HANDLE;
#ifdef __ANDROID__
    while (!(surface = make_surface())) { SDL_PumpEvents(); SDL_Delay(50); }
#else
    if (!(surface = make_surface())) { fprintf(stderr, "surface: %s\n", SDL_GetError()); return 1; }
#endif
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(win, &pw, &ph);
    if (!gpu.attach_surface(surface, pw, ph, err)) {
#ifdef __ANDROID__
        if (err.empty()) printf("surface: lost while the swapchain was made; made again when the window is back\n");
        else
#endif
        { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    }
    gpu.remake_surface = make_surface;   // Android: the window comes back after the app was left
    printf("GPU: %s%s\n", gpu.device_name.c_str(), gpu.vulkan11() ? " (Vulkan 1.1: render passes)" : "");
    // the picture's size: the window's, or fewer lines scaled up (render_height)
    // in a race; a menu (or the pause) the window's own, so the menus are drawn
    // sharp at the screen's pixels (Android's 720 lines: the game font stretched
    // 1.5x was uneven). The menus are laid out at the window's size always
    // (UiFrame::width: placed right on a smaller picture too)
    int ow = pw, oh = ph;
    bool out_menu = true;   // the output at the window's size for a menu
    auto set_output = [&](int w, int h) {
        m3::RenderSettings rs;
        ow = w; oh = h;
        if (settings.render_height > 0 && settings.render_height < h && !out_menu) {
            oh = settings.render_height;
            ow = int(int64_t(w) * oh / h);
        }
        rs.width = std::max(ow, 64); rs.height = std::max(oh, 48);
        rs.widescreen = settings.widescreen;
        rs.max_aspect = ui::Settings::aspect_of(settings.max_aspect);
        rs.lighting = settings.lighting;
        race_state.car_shadow = opts.car_shadow;   // read by the scene thread's next walk
        race_state.baked_light = opts.baked_light;   // (as car_shadow)
        race_state.flame_light = opts.flame_light;
        rs.texture_filter = settings.texture_filter;
        rs.msaa = settings.msaa;
        rs.bloom = settings.bloom;
        rs.game_layout = true;   // Daytona 2 and Scud Race (HudSpread, set at init: each game's race HUD, hud_spread.h)
        gpu.set_output(rs);
    };
    set_output(pw, ph);

    // the front end: its fonts, and the game's logo (made from the title
    // screen the first time the board shows it, then kept in the data folder)
    ui::Canvas canvas;
    if (!canvas.init(err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    std::string logo_path;
    bool have_logo = false;
    std::unique_ptr<m3::Scene> title_scene;          // the title picture's scene (title_picture.h), when made
    std::string title_set;                           // its game (ui::draw_title_picture's crop and look)
    std::vector<uint16_t> title_sheet0, title_sheet1;
    int title_drawn_w = 0, title_drawn_h = 0;         // the size it was drawn at
    bool title_sheets_used = false;                   // drawn: the game's sheets to be sent again
    auto load_logo = [&](const std::string& set) {
        logo_path = data_root + "/" + set + "/logo.png";
        std::vector<uint32_t> px;
        int lw = 0, lh = 0;
        have_logo = ui::load_png(logo_path, px, lw, lh);
        if (have_logo) canvas.set_logo(px, lw, lh);
        else canvas.set_logo({}, 0, 0);   // the name in type
        // the menus' arcade look: the game's font and the title picture (made
        // with the logo, ui::Preparer; drawn at the window's size by title_refresh)
        std::vector<uint32_t> font;
        int fw = 0, fh = 0;
        if (ui::load_png(ui::game_font_path(data_root + "/" + set), font, fw, fh) && fw == ui::GAME_FONT_W && fh == ui::GAME_FONT_H)
            canvas.set_game_font(std::move(font));
        else canvas.set_game_font({});
        // the title picture: kept when it is this game's already (a logo
        // finished later must not drop it: drawing it again takes ~0.8 s on a phone)
        if (set == title_set && title_scene) return;
        title_scene.reset();
        title_drawn_w = title_drawn_h = 0;
        canvas.set_title({}, 0, 0);
        auto ts = std::make_unique<m3::Scene>();
        title_set = set;
        if (ui::load_title_scene(ui::title_scene_path(data_root + "/" + set), *ts, title_sheet0, title_sheet1)) title_scene = std::move(ts);
        else { title_sheet0 = {}; title_sheet1 = {}; }
    };
    auto layout = [&]() {
        if (canvas.layout(pw, ph)) gpu.set_ui_atlas(canvas.atlas().data(), canvas.atlas_w(), canvas.atlas_h());
    };
    // the title picture drawn again for the window's size (the menus only:
    // ~60-150 ms on an HD 620); the game's sheets go again with its next frame
    auto title_refresh = [&]() {
        if (!title_scene || (title_drawn_w == pw && title_drawn_h == ph)) return;   // (the menus' size: the window's)
        title_drawn_w = pw; title_drawn_h = ph;
        std::vector<uint32_t> px;
        const auto t0 = std::chrono::steady_clock::now();
        if (!ui::draw_title_picture(gpu, *title_scene, title_sheet0, title_sheet1, pw, ph, title_set, px)) return;
        title_sheets_used = true;
        canvas.set_title(std::move(px), pw, ph);
        layout();
        printf("title picture: %dx%d in %.0f ms\n", pw, ph, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    };
    layout();
    // Scud's course pictures for our course select (photos 0-4, cards 5-9),
    // made from the player's scudplus the first time they are wanted
    // Scud's course photos (496x384), also kept here: our course select's
    // background, put under Daytona's 3D in the below layer (TECHNICAL 15)
    std::vector<uint32_t> course_photo[5];
    // their cards' map bands (rows 40-168, the frame's columns left out)
    // centred on white in 128x128: Scud's course map in place of Daytona's
    // on its "course decided" (the texture that flies to the car select's
    // corner) and that corner's 40x40 badge (TECHNICAL 15 "Scud's map on
    // Daytona's course decided and car select"); read by both threads
    std::vector<uint32_t> course_map[5];
    std::mutex course_map_mutex;
    auto map_square = [](const ui::Canvas::Picture& cd) {
        std::vector<uint32_t> o;
        if (cd.w != 88 || cd.h != 184) return o;
        o.assign(128 * 128, 0xffffffffu);
        for (int y = 0; y < 128; y++)
            for (int x = 3; x < 85; x++) o[size_t(y) * 128 + size_t(x - 3 + 23)] = cd.rgba[size_t(40 + y) * 88 + size_t(x)] | 0xff000000u;
        return o;
    };
    auto load_course_pictures = [&]() {
        std::vector<ui::Canvas::Picture> pics(10);
        const std::string d = data_root + "/scudplus";
        for (int n = 0; n < 5; n++) {
            ui::Canvas::Picture& ph = pics[size_t(n)];
            ui::Canvas::Picture& cd = pics[size_t(5 + n)];
            if (!ui::load_png(ui::course_photo_path(d, n), ph.rgba, ph.w, ph.h)) ph = {};
            if (!ui::load_png(ui::course_card_path(d, n), cd.rgba, cd.w, cd.h)) cd = {};
            course_photo[n] = ph.w == m3::TileGen::W && ph.h == m3::TileGen::H ? ph.rgba : std::vector<uint32_t>{};
            std::lock_guard<std::mutex> l(course_map_mutex);
            course_map[n] = map_square(cd);
        }
        canvas.set_pictures(std::move(pics));
        layout();
    };
    ui::FrontEnd fe;
    cab::Asks asks;              // what Cab603's rows, pages and select asked (a ui::Request::Game)
    cab::Rows game_rows(opts, asks);   // Cab603's rows in the menus (games/cab_rows.h)
    cab::CourseSelect course_select(opts, asks);   // our course select over Daytona's (games/scud/course_select.h)
    fe.init(&settings, &game_rows);
#ifdef __ANDROID__
    // Settings > Display's GPU driver rows: Adreno and Mali (both through libadrenotools)
    std::mutex driver_mu;
    std::string driver_chosen;                 // the file dialog's answer (another thread)
    auto drivers_view = [&]() {
        fe.drivers.drivers.clear();
        for (auto& d : plat::gpu_driver::list(drivers_root)) fe.drivers.drivers.push_back({d.dir, d.short_name()});
    };
    fe.drivers.shown = plat::gpu_driver::supported(gpu.vendor_id);
    fe.drivers.in_use = gpu.device_name + ", " + gpu.driver_info;
    fe.drivers.status = driver_note;
    drivers_view();
    auto driver_choose = [&]() {
        static const SDL_DialogFileFilter zips[] = {{"Zip files", "zip"}};
        static std::pair<std::mutex*, std::string*> ctx;
        ctx = {&driver_mu, &driver_chosen};
        SDL_ShowOpenFileDialog([](void* u, const char* const* files, int) {
            if (!files || !*files) return;
            auto* c = static_cast<std::pair<std::mutex*, std::string*>*>(u);
            std::lock_guard<std::mutex> l(*c->first);
            *c->second = *files;
        }, &ctx, win, zips, 1, nullptr, false);
    };
    // a zip chosen: unpacked into drivers/ (a few MB, read through SDL for content://)
    auto driver_install = [&]() {
        std::string path;
        {
            std::lock_guard<std::mutex> l(driver_mu);
            path.swap(driver_chosen);
        }
        if (path.empty()) return;
        size_t n = 0;
        void* bytes = SDL_LoadFile(path.c_str(), &n);
        plat::gpu_driver::Driver d;
        std::string e;
        if (!bytes) fe.drivers.status = std::string("Not installed: the zip could not be read (") + SDL_GetError() + ").";
        else if (!plat::gpu_driver::install(bytes, n, drivers_root, d, e)) fe.drivers.status = "Not installed: " + e + ".";
        else {
            fe.drivers.status = "Installed: " + d.label() + ". Choose it above, then start the app again.";
            printf("GPU driver: installed %s in %s/%s (library %s)\n", d.label().c_str(), drivers_root.c_str(), d.dir.c_str(), d.library.c_str());
        }
        SDL_free(bytes);
        drivers_view();
    };
#endif

    // ---- what is made from the ROMs after the import, in one go (TECHNICAL
    // 16, "One preparing step"): the logos, the dome, Scud's courses once
    // accepted; the PREPARE screen shows them (static / never freed: their
    // threads may outlive main)
    static m3::DomePack dome;                 // the dome (TECHNICAL.md 12): BotE's BEGINNER scenery
    static std::atomic<bool> dome_ready{false};
    const std::string dome_vrom = data_root + "/daytona2/vrom.bin";
    // Scud Race's courses' scenery packs (loaded during the car select; made here or by the Preparer)
    m3::SceneryPacks& scud_packs = *new m3::SceneryPacks(data_root + "/scudplus");
    ui::Preparer& prep = *new ui::Preparer(data_root);
    static std::atomic<bool> pictures_new{false};   // Scud's course pictures written (loaded on this thread)
    dome.fill_flipbook_holes = true;   // (both loads below are the dome's: TECHNICAL 15 "The waterfall goes out")
    cab::add_prepare_jobs(prep, data_root, scud_packs, {
        [dome_vrom](std::string& e) { return dome.load(m3::dome_pack_path(), dome_vrom, e); },
        []() { dome_ready = true; },
        []() { pictures_new = true; }});
    // M3_SCUD_COURSE=N (developer): course N every time, no screen
    const char* scud_env = getenv("M3_SCUD_COURSE");
    const int scud_course_dev = scud_env && isdigit((unsigned char)scud_env[0]) ? atoi(scud_env) : -1;
    // jobs for every game made (Scud's courses when the Courses option is on)
    auto prep_add = [&]() {
        std::vector<std::string> sets;
        for (const char* set : {"dayto2pe", "scudplus", "daytona2"})
            if (have_set(set)) sets.push_back(set);
        prep.first = have_set(settings.game_set) ? settings.game_set : sets.empty() ? std::string() : sets[0];   // its logo run first
        std::vector<std::string> tags;
        if (scud_course_dev < 0 && opts.scud_courses && have_set("scudplus")) tags.push_back(cab::SCUD_COURSES);
        prep.add(sets, tags);
    };
    // the screen's rows (every frame); the menu's line while they go on behind it
    double prep_looked = -1;
    bool prep_left = false;   // the player went on from the first start's PREPARE: not shown again at the board's start
    auto prep_view = [&](double now) {
        ui::PrepareView& v = fe.prep;
        v.rows.clear();
        for (auto& r : prep.rows()) v.rows.push_back({r.name, r.state, r.done});
        v.progress = prep.progress();
        v.logos_making = prep.logos_making();
        v.menus_progress = prep.pieces_progress(fe.game);
        int done = 0;
        for (auto& r : v.rows) done += r.done;
        v.done = done == int(v.rows.size());
        fe.background_note = v.done ? std::string() : "Preparing in the background: " + std::to_string(done) + " of " + std::to_string(v.rows.size()) + " made";
        if (now - prep_looked >= 1.0) {   // files looked at: once a second
            prep_looked = now;
            static const bool ask_test = getenv("M3_UI_ASK") != nullptr;   // tests: the Courses pop-up as if Scud's packs were missing
            game_rows.scud_needs_prep = have_set("scudplus") && (ask_test || prep.missing(cab::SCUD_COURSES));
            const int rounds = (m3::SceneryPacks::COURSES + m3::SceneryPacks::makers() - 1) / m3::SceneryPacks::makers();
            game_rows.scud_prep_minutes = std::max(1, (rounds * 75 + 59) / 60);   // ~75 s a pack here
        }
    };
    // a logo run to its title frame: Daytona 2's captured on this renderer,
    // written to data/<set>/logo.png; its set, or empty when none came
    auto take_logo = [&]() -> std::string {
        auto lm = prep.take_logo();
        if (!lm) return {};
        std::vector<uint32_t> px = std::move(lm->src.rgba);
        int lw = lm->src.w, lh = lm->src.h;
        bool ok = !px.empty();
        if (lm->src.scene) {
            ok = ui::capture_logo(gpu, [&](m3::VkRenderer& g) {
                g.draw(lm->src.scene.get(), lm->src.sheet0.data(), lm->src.sheet1.data(), true, nullptr);
            }, px, lw, lh);
        }
        const std::string path = data_root + "/" + lm->set + "/logo.png";
        const bool wrote = ok && write_png(path.c_str(), px.data(), lw, lh, true);
        if (wrote) { ui::mark_logo(data_root + "/" + lm->set, lm->set); printf("logo: %s (%dx%d)\n", path.c_str(), lw, lh); }
        else if (!ok) fprintf(stderr, "logo: not found on %s's title screen\n", lm->set.c_str());
        prep.logo_written(lm->set, wrote);
        return lm->set;
    };

    // ---- the ROMs screen (TECHNICAL 16): an import on its own thread from
    // roms/ and the zips chosen in a file dialog or dropped on the window
    m3::roms::Job roms_job;
    std::vector<std::string> roms_paths = {"roms"};
    std::mutex roms_mu;                        // the file dialog's answer comes on another thread
    std::vector<std::string> roms_chosen;
    std::string roms_news;                     // the last import's outcome, shown on the screen
    bool roms_again = false;                   // files added while an import ran: look again after it
    ZipCopy zip_copy;                          // Android: the picker's content:// zips copied into roms/ first
    // roms/ and the chosen zips first, then the folders other programs keep
    // arcade zips in (EmuDeck's roms/model3, MAME's roms...), by name only
    auto roms_start = [&]() {
        std::vector<std::string> common = m3::roms::common_folders();
        if (roms_job.start(roms_paths, data_root, common)) {
            roms_news.clear();
            const char* h = getenv("HOME");
            if (!h) h = getenv("USERPROFILE");
            const std::string home = h && *h ? h : "\x01";
            fe.roms.elsewhere.clear();
            for (auto& c : common) fe.roms.elsewhere.push_back(c.compare(0, home.size(), home) == 0 ? "~" + c.substr(home.size()) : c);
        }
    };
    auto roms_add = [&](const std::string& path) {
        if (std::find(roms_paths.begin(), roms_paths.end(), path) == roms_paths.end()) roms_paths.push_back(path);
    };
    auto roms_choose = [&]() {
        static const SDL_DialogFileFilter zips[] = {{"Zip files", "zip"}};
        struct Ctx { std::mutex* mu; std::vector<std::string>* out; };
        static Ctx ctx;
        ctx = {&roms_mu, &roms_chosen};
        SDL_ShowOpenFileDialog([](void* u, const char* const* files, int) {
            if (!files) return;
            Ctx* c = static_cast<Ctx*>(u);
            std::lock_guard<std::mutex> l(*c->mu);
            for (; *files; files++) c->out->push_back(*files);
        }, &ctx, win, zips, 1, nullptr, true);
    };
    // the screen's rows; true when sets were just made
    auto roms_update = [&]() {
        {
            std::lock_guard<std::mutex> l(roms_mu);
            if (!roms_chosen.empty()) {
                std::vector<std::string> uris;
                for (auto& p : roms_chosen) { if (ZipCopy::needs(p)) uris.push_back(p); else roms_add(p); }
                roms_chosen.clear();
                if (uris.empty()) roms_start();
                else if (!zip_copy.start(uris, "roms")) roms_news = "Still copying: choose them again when it is done.";
            }
        }
        {   // zips from Android's file picker copied: imported as files
            std::vector<std::string> files;
            std::string e;
            if (zip_copy.finished(files, e)) {
                roms_again = !files.empty();   // in roms/, which every import looks in
                if (!e.empty()) roms_news = "Not copied: " + e;
            }
        }
        std::vector<std::string> wrote;
        std::string e;
        bool news = roms_job.finished(wrote, e);
        if (news) {
#ifdef __ANDROID__
            // the picker's copies kept only while a game still waits for another zip
            bool waiting = false;
            for (auto& st : roms_job.last_scan()) waiting |= !m3::roms::made(data_root, st.set) && st.own && !st.complete();
            if (!waiting && !roms_again && !zip_copy.busy()) zip_copy.remove_copies("roms");
#endif
            if (!e.empty()) roms_news = "Not made: " + e;
            else if (!wrote.empty()) { roms_news = "Made: "; for (size_t i = 0; i < wrote.size(); i++) roms_news += (i ? ", " : "") + m3::roms::description(wrote[i]); }
            else roms_news = "Nothing new in these zips.";
        }
        if (roms_again && !roms_job.busy()) { roms_again = false; roms_start(); }   // after the one running
        ui::RomsView& v = fe.roms;
        v.games.clear();
        auto scan = roms_job.last_scan();
        for (const std::string& set : m3::roms::known_sets()) {
            ui::RomsView::Game g;
            g.title = set == "dayto2pe" ? "Daytona USA 2: Power Edition (dayto2pe.zip)" : set == "daytona2" ? "Battle on the Edge, its dome (daytona2.zip)"
                    : set == "scudplus" ? "Scud Race Plus (scudplus.zip and scud.zip)" : m3::roms::description(set);
            g.ready = m3::roms::made(data_root, set);
            if (g.ready) g.state = "Ready";
            else {
                g.state = "Not found";
                for (auto& st : scan)
                    if (st.set == set && (st.complete() || st.own))
                        g.state = st.complete() ? "Found" : std::to_string(st.total - st.have) + " chips missing" + (set == "scudplus" ? " (scud.zip?)" : "");
            }
            v.games.push_back(g);
        }
        v.busy = roms_job.busy() || zip_copy.busy();
        v.status = zip_copy.busy() ? "Copying the zips from the phone\xe2\x80\xa6 " + std::to_string(zip_copy.megabytes()) + " MB"
                 : v.busy ? roms_job.doing() : roms_news;
        return news && !wrote.empty();
    };
    bool roms_open = false;                    // the main loop: the ROMs screen shown last frame
    if (need_roms) {
        // a small loop of its own: no board yet
        roms_start();
        fe.show_roms(true);
        std::vector<SDL_Event> later;   // controllers found meanwhile: handed to the main loop
        std::vector<SDL_Gamepad*> pads;
        bool quit = false, preparing = false, prepared = false;
        int stick_y = 0;   // the left stick's last step (-1 up, 1 down, 0 back in the middle)
        const Uint64 c0 = SDL_GetPerformanceCounter(), cf = SDL_GetPerformanceFrequency();
        double last = 0;
        while (!quit) {
            double now = double(SDL_GetPerformanceCounter() - c0) / double(cf);
            float dt = float(now - last);
            last = now;
            ui::Input in;
            float density = SDL_GetWindowPixelDensity(win);   // pointer positions in the menus' pixels (the window's)
            // tests: M3_ROMS_DROP="T:PATH|PATH" drops those files on this screen at T seconds
            static const char* roms_drop = getenv("M3_ROMS_DROP");
            if (roms_drop && now >= atof(roms_drop)) {
                const char* c = strchr(roms_drop, ':');
                std::string list = c ? c + 1 : "";
                for (size_t p = 0; p < list.size();) {
                    size_t q = list.find('|', p); if (q == std::string::npos) q = list.size();
                    std::lock_guard<std::mutex> l(roms_mu);
                    roms_chosen.push_back(list.substr(p, q - p));
                    p = q + 1;
                }
                roms_drop = nullptr;
            }
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if ((e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) && e.key.key == SDLK_AC_BACK) e.key.key = SDLK_ESCAPE;   // Android's back
                switch (e.type) {
                case SDL_EVENT_QUIT: quit = true; break;
                case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                    pw = e.window.data1; ph = e.window.data2;
                    gpu.resize_swapchain(pw, ph);
                    set_output(pw, ph);
                    layout();
                    break;
                case SDL_EVENT_DROP_FILE:
                    if (e.drop.data) { std::lock_guard<std::mutex> l(roms_mu); roms_chosen.push_back(e.drop.data); }
                    break;
                case SDL_EVENT_JOYSTICK_ADDED: later.push_back(e); break;
                case SDL_EVENT_GAMEPAD_ADDED:
                    later.push_back(e);
                    if (SDL_Gamepad* g = SDL_OpenGamepad(e.gdevice.which)) pads.push_back(g);
                    break;
                case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                    in.pad = true;
                    switch (e.gbutton.button) {
                    case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: in.nav.push_back(ui::Nav::Accept); break;
                    case SDL_GAMEPAD_BUTTON_EAST: in.nav.push_back(ui::Nav::Back); break;
                    case SDL_GAMEPAD_BUTTON_DPAD_UP: in.nav.push_back(ui::Nav::Up); break;
                    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: in.nav.push_back(ui::Nav::Down); break;
                    default: break;
                    }
                    break;
                case SDL_EVENT_GAMEPAD_AXIS_MOTION:   // the left stick up / down: a step each time it is pushed out
                    if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) {
                        int dir = e.gaxis.value < -18000 ? -1 : e.gaxis.value > 18000 ? 1 : 0;
                        if (dir && dir != stick_y) { in.pad = true; in.nav.push_back(dir < 0 ? ui::Nav::Up : ui::Nav::Down); }
                        if (dir || std::abs(int(e.gaxis.value)) < 9000) stick_y = dir;
                    }
                    break;
                case SDL_EVENT_MOUSE_MOTION:
                    in.mouse_moved = true; in.mouse_x = e.motion.x * density; in.mouse_y = e.motion.y * density;
                    break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    if (e.button.button == SDL_BUTTON_LEFT) { in.mouse_click = true; in.mouse_x = e.button.x * density; in.mouse_y = e.button.y * density; }
                    break;
                case SDL_EVENT_KEY_DOWN:
                    if (e.key.key == SDLK_F11 && !e.key.repeat) { settings.fullscreen = !settings.fullscreen; keep_fullscreen = false; SDL_SetWindowFullscreen(win, settings.fullscreen); save_settings(); break; }
                    switch (e.key.key) {
                    case SDLK_UP: case SDLK_W: in.nav.push_back(ui::Nav::Up); break;
                    case SDLK_DOWN: case SDLK_S: in.nav.push_back(ui::Nav::Down); break;
                    case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: if (!e.key.repeat) in.nav.push_back(ui::Nav::Accept); break;
                    case SDLK_ESCAPE: if (!e.key.repeat) in.nav.push_back(ui::Nav::Back); break;
                    default: break;
                    }
                    break;
                default: break;
                }
            }
            if (quit) break;
            const bool made = roms_update();
            // the ROMs screen stays until the starting game's font is made
            // (its logo run, ~frame 2000), then PREPARE in that font
            if (preparing && fe.on_roms()) {
                const auto& mk = fe.prep.logos_making;
                if (canvas.game_font_ok() || std::find(mk.begin(), mk.end(), fe.game) == mk.end()) fe.show_prepare(true);
                else { fe.roms.making = prep.title(fe.game); fe.roms.making_progress = fe.prep.menus_progress; fe.roms.status.clear(); }
            }
            switch (fe.update(dt, in)) {
            case ui::Request::RomsChoose: roms_choose(); break;
            case ui::Request::RomsLook: roms_start(); break;
            case ui::Request::Quit: quit = true; break;
            case ui::Request::PrepareLeft: prepared = prep_left = true; break;
            default: break;
            }
            if (preparing) {
                prep_view(now);
                // the game to start made its logo: its font and title picture
                // at once (the PREPARE screen leaves Outfit for the game's font)
                // (the font and title picture come first, ~frame 2000 of its run: the loading screen ends)
                std::string lg = prep.take_pieces();
                const bool made_logo = lg.empty() && !(lg = take_logo()).empty();
                if (!lg.empty() && lg == (have_set(settings.game_set) ? settings.game_set : games[0].first)) {
                    load_logo(lg);
                    if (made_logo && have_logo) ui::play_pop(float(settings.volume) / 100.0f);   // the new logo appears: pop
                    layout();
                    gpu.set_ui_atlas(canvas.atlas().data(), canvas.atlas_w(), canvas.atlas_h());
                }
            }
            if (getenv("M3_UI_SHOTS_ROMS") && now >= atof(getenv("M3_UI_SHOTS_ROMS")) && !shot_dir.empty()) {   // tests: a picture of this screen
                static bool once = false;
                if (!once) {
                    once = true;
                    std::vector<uint32_t> px;
                    gpu.read_back(px);
                    plat::make_dir(shot_dir);
                    std::string path = shot_dir + "/roms.png";
                    if (write_png(path.c_str(), px.data(), gpu.output().width, gpu.output().height)) printf("picture: %s\n", path.c_str());
                }
            }
            canvas.begin(float(now));
            fe.draw(canvas, float(now), false);
            gpu.draw(nullptr, nullptr, &canvas.frame());
            gpu.present();
            if (made && !preparing && (have_set("dayto2pe") || have_set("scudplus"))) {
                // a game made (the job has ended: every set in the zips is made):
                // what is made from it next, on the PREPARE screen, then on to it
                for (auto g : std::initializer_list<std::pair<const char*, const char*>>{{"dayto2pe", "Daytona USA 2"}, {"scudplus", "Scud Race Plus"}})
                    if (have_set(g.first)) games.push_back({g.first, g.second});
                prep_add();
                preparing = true;
                fe.game = have_set(settings.game_set) ? settings.game_set : games[0].first;   // the loading screen waits for this game's font
                prep_view(now);
                if (fe.prep.done) break;
            }
            if (prepared) break;
            // tests: a picture of the PREPARE screen at T seconds
            static const char* shot_prep = getenv("M3_UI_SHOTS_PREPARE");   // T[,T...]: prepare.png, then prepare_T.png
            static int prep_shots = 0;
            if (shot_prep && *shot_prep && preparing && now >= atof(shot_prep) && !shot_dir.empty()) {
                const double at = atof(shot_prep);
                shot_prep = strchr(shot_prep, ',');
                if (shot_prep) shot_prep++;
                std::vector<uint32_t> px;
                gpu.read_back(px);
                plat::make_dir(shot_dir);
                char nm[48];
                if (prep_shots++) snprintf(nm, sizeof nm, "/prepare_%.0f.png", at);
                else snprintf(nm, sizeof nm, "/prepare.png");
                std::string path = shot_dir + nm;
                if (write_png(path.c_str(), px.data(), gpu.output().width, gpu.output().height)) printf("picture: %s\n", path.c_str());
            }
        }
        for (auto* g : pads) SDL_CloseGamepad(g);
        if (quit) { SDL_Quit(); return 0; }
        for (auto& e : later) SDL_PushEvent(&e);
        data = data_root + "/" + (have_set(settings.game_set) ? settings.game_set : games[0].first);
    }

    static m3::Model3 board;
    m3::d2_attach(board);   // Cab603's hooks (d2_board.h)
    if (!board.load(data, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    // each game's EEPROM and backup RAM in <save>/<set>/ (those of before, in <save>/, are Daytona 2's)
    auto game_save = [&](const std::string& set) { std::string d = save + "/" + set; plat::make_dir(d); return d; };
    {
        std::string pe = save + "/dayto2pe";
        FILE* had = fopen((pe + "/eeprom.bin").c_str(), "rb");
        if (had) fclose(had);
        else {
            plat::make_dir(pe);
            // copied, not moved: cab603_headless --save reads the folder itself
            for (const char* n : {"eeprom.bin", "backup.bin"})
                if (FILE* in = fopen((save + "/" + n).c_str(), "rb")) {
                    if (FILE* out = fopen((pe + "/" + n).c_str(), "wb")) {
                        char buf[65536];
                        for (size_t k; (k = fread(buf, 1, sizeof buf, in)) > 0;) fwrite(buf, 1, k, out);
                        fclose(out);
                    }
                    fclose(in);
                }
        }
    }
    auto is_daytona = [](const std::string& set) { return set == "dayto2pe" || set == "daytona2"; };
    // the arcade's settings: the menu's into the EEPROM, or the EEPROM's into the menu
    // (the game thread works from its own copy, handed over under arcade_mu).
    // Daytona 2's and Scud Race Plus's, each at its own places (d2_eeprom.h).
    m3::D2Settings arcade = opts.game;
    bool arcade_known = opts.game_known;
    m3::ScudSettings scud_arcade = opts.scud;
    bool scud_known = opts.scud_known;
    auto arcade_settings = [&]() {
        if (board.cfg.set == "scudplus") {
            if (scud_known) m3::scud_set_settings(board.eeprom, scud_arcade);
            else if ((scud_known = m3::scud_get_settings(board.eeprom, scud_arcade))) {   // the first time: free play (our default)
                scud_arcade.coin_setting = m3::ScudSettings::FREE_PLAY;
                m3::scud_set_settings(board.eeprom, scud_arcade);
            }
        } else if (is_daytona(board.cfg.set)) {
            if (arcade_known) m3::d2_set_settings(board.eeprom, arcade);
            else if ((arcade_known = m3::d2_get_settings(board.eeprom, arcade))) {   // the first time: free play (our default)
                arcade.coin_setting = m3::D2Settings::FREE_PLAY;
                m3::d2_set_settings(board.eeprom, arcade);
            }
        }
    };
    auto arcade_to_menu = [&]() {   // what the EEPROM held, once, into the menu's settings
        if (arcade_known && !opts.game_known) { opts.game = arcade; opts.game_known = true; }
        if (scud_known && !opts.scud_known) { opts.scud = scud_arcade; opts.scud_known = true; }
    };
    // a saved LINK ID other than SINGLE: SINGLE again (our linked play sets
    // its own and never saves it; a save that held MASTER waited for linked
    // cabinets at every start: Scud Race Plus's first start once took
    // Daytona 2's EEPROM, see Model3::load_nvram)
    auto single_again = [&]() {
        if (m3::d2ee::valid(board.eeprom) && m3::d2ee::get(board.eeprom, m3::d2ee::REC + m3::d2ee::LINK_ID) != 0) {
            printf("%s: LINK ID %d saved: SINGLE again\n", board.cfg.set.c_str(), m3::d2ee::get(board.eeprom, m3::d2ee::REC + m3::d2ee::LINK_ID));
            m3::d2ee::set_link_id(board.eeprom, 0);
            board.power_on();
        }
    };
    board.load_nvram(game_save(board.cfg.set));
    board.power_on();
    if (!getenv("M3_NO_JIT")) board.enable_recompiler();   // the game's code to native code (TECHNICAL.md 8)
    // a new EEPROM: the game's defaults, LINK ID SINGLE (TECHNICAL 16)
    if (!board.single_if_new(err)) fprintf(stderr, "%s\n", err.c_str());
    single_again();
    arcade_settings();
    arcade_to_menu();
    std::string cur_set = board.cfg.set;   // the game shown (this thread's copy; the game thread loads another)
    SDL_SetWindowTitle(win, window_title(cur_set).c_str());
    load_logo(cur_set);
    layout();   // set_logo wants a new atlas (its scale 0 until laid out: the menu drawn at scale 0 after the ROMs screen)
    fe.games = games;
    fe.game = cur_set;

    SDL_AudioSpec aspec{SDL_AUDIO_S16, 2, m3::SoundBoard::SAMPLE_RATE};
    SDL_AudioStream* audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &aspec, nullptr, nullptr);
    if (audio) SDL_ResumeAudioStreamDevice(audio);
    else fprintf(stderr, "no sound: %s\n", SDL_GetError());
    // debug: M3_AUDIO_WAV=FILE keeps everything sent to the sound device
    static const char* audio_wav = getenv("M3_AUDIO_WAV");
    std::vector<int16_t> audio_sent;
    auto put_audio = [&](const std::vector<int16_t>& v) {
        SDL_PutAudioStreamData(audio, v.data(), int(v.size() * sizeof(int16_t)));
        if (audio_wav) audio_sent.insert(audio_sent.end(), v.begin(), v.end());
    };
    auto apply_volume = [&]() { if (audio) SDL_SetAudioStreamGain(audio, float(settings.volume) / 100.0f); };
    apply_volume();

    // ---- two threads: the game (board frames at the arcade's pace, the 3D
    // scene built at each display list's end, the tile memories copied)
    // and this one (events, controls, menus, tile layers, the renderer).
    // Finished frames pass through a triple buffer; the texture sheets
    // through a copy under a lock when the game changes them. TECHNICAL.md 5a.
    struct Published {
        std::shared_ptr<const m3::Scene> scene;
        m3::TileMem tiles;
        m3::bowling::Hud bowling;   // SB's bowling overlay (off elsewhere)
        uint64_t frame = 0;
        double time = 0;   // when it was handed over (clock_s): motion smoothing
        int map_badge = -1;   // the car select's course badge up with a Scud course grafted: course x 2 + mirrored (drawn over it)
    };
    static Published slots[3];
    int slot_write = 0, slot_ready = 1, slot_use = 2;
    bool slot_new = false;
    std::mutex slot_mutex;
    std::vector<uint16_t> sheet0(2048 * 1024), sheet1(2048 * 1024);
    uint64_t sheet_version = 0, sheet_drawn = ~0ull;
    std::mutex sheet_mutex;
    m3::Inputs keyed;                 // the player's controls, for the game thread
    std::mutex input_mutex;
    m3::DriveBoard::Motor motor_now;  // the drive board's motor after the last frame (under input_mutex; ui/force.h)
    std::atomic<bool> running{true};
    std::atomic<int> mode{no_menu ? GAME : MENU};
    std::atomic<bool> board_hold{false};   // the PREPARE screen shown: no frames run (the makers have the CPU)
    std::atomic<bool> restart{false};   // the game thread: save, then power the board on again
    std::string switch_to;              // with restart: load this set first (under arcade_mu)
    std::atomic<bool> switched{false};  // the game thread loaded another set: this thread follows (logo, title)
    std::mutex arcade_mu;               // opts.game: the menu changes it, the game thread writes it into the EEPROM
    bool arcade_restart = false;        // the arcade's settings changed in the main menu: restart on leaving that screen
    std::atomic<bool> played{false};    // the board has been shown since it was powered on
    bool booting = true;                // the board's boot screens since its power on (run as fast as they go)
    // linked play (stage 10, TECHNICAL 13): the lobby is this thread's; once
    // the race starts, its link is the game thread's (set up and taken down
    // at the board's restart)
    net::Lobby lobby;
    std::atomic<int> link_phase{0};     // 0 none, 1 to start, 2 linked, 3 to end
    std::atomic<bool> link_lost_seen{false}, link_start_failed{false};
    std::string link_fail;              // why the start failed (the game thread's, read after link_start_failed)
    bool link_host = false;
    std::atomic<uint64_t> frames_run{0};
    const double frame_s = 1.0 / m3::Model3::FRAME_HZ;
    const Uint64 freq = SDL_GetPerformanceFrequency(), t0 = SDL_GetPerformanceCounter();
    auto clock_s = [&]() { return double(SDL_GetPerformanceCounter() - t0) / double(freq); };
    double t_board = 0, t_scene = 0, t_publish = 0;   // game thread (seconds)
    double dropped_s = 0;                              // game time given up for being too slow
    uint64_t behind_frames = 0;                        // frames run more than a frame late
    double t_tiles = 0, t_gpu = 0;                     // this thread
    uint64_t presents = 0;
    double game_secs = 0;                              // seconds shown in GAME
    // the slow-play report (bug 18: SB's frame rate fell to single digits partway through a race,
    // not seen again on purpose): each 5 s of play, the game thread and the picture thread check
    // their own pace; a slow stretch is one line on the console and in <save>/slow.log
    std::mutex slow_mu;
    int slow_lines = 0;
    auto slow_note = [&](const std::string& line) {
        std::lock_guard<std::mutex> l(slow_mu);
        if (slow_lines++ >= 200) return;   // at most 200 lines a run
        printf("%s\n", line.c_str());
        if (FILE* f = fopen((save + "/slow.log").c_str(), "a")) { fprintf(f, "%s\n", line.c_str()); fclose(f); }
    };
    // the state dump (F10; src/ui/state_dump.h): the picture thread keeps a
    // second-by-second history and writes its part at the key; the game
    // thread, told by dump_game, measures 5 s of play and writes game.txt
    ui::StateDump state_dump;
    std::mutex dump_mu;
    std::string dump_game_dir;               // the game thread's part goes here (under dump_mu)
    std::atomic<bool> dump_game{false};
    std::atomic<uint64_t> g_board_us{0}, g_scene_us{0}, g_late{0}, g_frame{0};   // the game thread's, for the history
    std::atomic<int> g_game_mode{-1}, g_course{-1}, g_special{-1};
    std::atomic<bool> g_making{false};
    auto slow_stamp = [] {
        char t[32]; const time_t now = time(nullptr); strftime(t, sizeof t, "%Y-%m-%d %H:%M:%S", localtime(&now));
        return std::string(t);
    };

    // the menu's music: a second music board of our own, playing one of the
    // ROM's tunes (on the game thread: the 68000 core is shared, TECHNICAL.md 6)
    static m3::Dsb2 menu_dsb;
    const bool have_menu_dsb = menu_dsb.load(data_root + "/dayto2pe");
    // Scud Race Plus's: its own music board (the DSBZ80), when its ROMs are made
    static m3::DsbZ80 menu_dsbz;
    const bool have_menu_dsbz = menu_dsbz.load(data_root + "/scudplus");
    std::atomic<int> menu_tune{opts.menu_music}, menu_tune_scud{opts.scud_menu_music};
    // the music and effects volumes (the master one is the stream's gain)
    auto apply_mix = [&]() {
        board.sfx_volume = float(settings.sfx_volume) / 100.0f;
        board.dsb.volume = float(settings.music_volume) / 100.0f;
        board.dsbz.volume = board.dsb.volume;
        menu_dsb.volume = board.dsb.volume;
        menu_dsbz.volume = board.dsb.volume;
    };
    apply_mix();
    // the dome (TECHNICAL.md 12): Battle on the Edge's BEGINNER scenery, from a
    // pack made from the player's daytona2 ROMs once (the Preparer), loaded here
    std::thread dome_thread;
    if (m3::DomePack::current(m3::dome_pack_path())) {
        FILE* v = fopen(dome_vrom.c_str(), "rb");
        if (v) {
            fclose(v);
            dome_thread = std::thread([dome_vrom]() {
                plat::name_thread("dome loader");
                std::string e;
                if (dome.load(m3::dome_pack_path(), dome_vrom, e)) dome_ready = true;
                else fprintf(stderr, "the dome: %s\n", e.c_str());
            });
        }
    }
    m3::DomeChoice dome_choice;   // VIEW held on the course select: the other scenery for that game
    // a Scud Race course in BEGINNER's slot (stage 11 B): chosen at Daytona's
    // course select (Game options > Courses: our select screen; the
    // developer's M3_SCUD_COURSE=0..4 a fixed course), grafted in memory,
    // Daytona's select passed on BEGINNER
    m3::scud_graft::Hook scud_hook;
    m3::bowling::Game bowling;        // SUPER BEGINNER's pins (scud_bowling.h), on the game thread
    std::shared_ptr<const std::vector<uint32_t>> hit_art;   // the tank's hit counters' row (SB's pack)
    // the Courses option (read by the game thread at Daytona's select)
    std::atomic<bool> scud_courses{scud_course_dev < 0 && opts.scud_courses && have_set("scudplus")};
    std::atomic<bool> scud_rolling{opts.scud_rolling};
    // our select's hand-over: 0 nothing; 1 the game thread stopped the board
    // at Daytona's select (only it sets 1, from 0); 2 the main thread picked
    // scud_chosen (only it sets 2, from 1); the game thread takes it (to 0)
    std::atomic<int> scud_ask{0};
    // while ours is up: Daytona's select timer as the board left it (frames
    // left before the board holds, SCUD_HOLD_AT short of Daytona's own 0); -1 not yet running
    std::atomic<int> scud_timer{-1};
    // PE's select's intro as our cards follow it (TECHNICAL 15 "Scud's cards
    // drop in with PE's"): which of PE's card parts its layers hold (bit 0 the
    // headers, layer 2 tile rows 9-15; bit 1 the maps, layer 3 rows 16-31;
    // bit 2 the panel's box, layer 2 rows 40-46), layer 2's x shift (bits
    // 8-15), layer 3's x (16-23) and y (24-31), signed pixels the content moves
    std::atomic<uint32_t> select_anim{7};
    static constexpr uint32_t SCUD_HOLD_AT = 24;   // the pick's graft and gas pulse take ~10 frames (TECHNICAL 15)
    // the board is on a select screen (PE: game mode 0x0d; Scud: 0x104005 0x11; course / car /
    // transmission): there the pad's Start is the cabinet's START held, not
    // the pause menu (Scud's reverse and special cars; the Scud extras plan)
    std::atomic<bool> board_selecting{false};
    std::atomic<bool> board_racing{false};   // a race (PE, BotE: game mode 0x105005 0x0e-0x11; Scud: 0x104005 0x13-0x15): the pad's Start pauses at once
    std::atomic<int> scud_chosen{0};
    std::atomic<bool> scud_mirror{false};   // ... picked with START held: that race mirrored (Scud's "reverse")
    static const bool mirror_dev = getenv("M3_MIRROR") != nullptr;   // tests: M3_SCUD_COURSE's race mirrored
    // Daytona's select being passed under our black screen (set here with the
    // choice, cleared by the game thread when PE's mode leaves its select)
    std::atomic<bool> scud_passing{false};
    double scud_held_at = 0;
    int scud_waiting = -1;   // our select's pick, its scenery pack not loaded yet (main thread)
    std::vector<uint8_t> scud_crom;   // Scud's program ROM, read when first wanted
    // the pictures and packs, made once when Scud's courses are first wanted
    bool scud_made = false;
    auto want_scud_courses = [&]() {
        if (scud_made || !have_set("scudplus")) return;
        scud_made = true;
        if (ui::course_pictures_made(data_root + "/scudplus")) load_course_pictures();
        prep_add();                  // the pictures and packs missing (the Courses option on)
        if (scud_course_dev >= 0) {  // the developer's fixed course: without the option
            prep.add({}, {cab::SCUD_COURSES});
            scud_packs.make_missing();
        }
    };
    if (scud_courses || scud_course_dev >= 0) want_scud_courses();
    std::shared_ptr<const m3::DomePack> sheets_hold;
    const m3::DomePack* sheets_given = nullptr;   // the pack whose sheets the renderer holds (pages 2-3)

    // the scene thread (TECHNICAL 5a "The scene thread"): at a display list's end the
    // game thread fills a Scene's own fields, brings a copy of the Real3D's memories up
    // to date (the pages changed since) and leaves both in a one-job mailbox (a newer
    // job replaces one not yet taken); this thread builds the scene, the newest built is
    // what the game thread publishes. M3_SCENE_INLINE=1: built on the game thread as before.
    const bool scene_inline = getenv("M3_SCENE_INLINE") != nullptr;
    struct SceneJob { std::shared_ptr<m3::Scene> scene; std::shared_ptr<m3::Real3D> mem; };
    std::mutex scene_mu;
    std::condition_variable scene_cv;
    SceneJob scene_job;                            // under scene_mu
    bool scene_busy = false, scene_stop = false;   // under scene_mu
    std::shared_ptr<const m3::Scene> scene_built;  // the newest built (under scene_mu)
    double t_build = 0;                            // the scene thread's (under scene_mu)
    uint64_t scenes_dropped = 0;                   // jobs replaced before they were taken (under scene_mu)
    uint64_t copy_bytes = 0;                       // the game thread's: Real3D bytes copied for the scene thread
    std::thread scene_thread;
    if (!scene_inline)
        scene_thread = std::thread([&]() {
            plat::name_thread("scene");
            plat::pin_thread(plat::parse_cpus(getenv("M3_SCENE_CPU")));
            std::unique_lock<std::mutex> l(scene_mu);
            for (;;) {
                scene_cv.wait(l, [&] { return scene_stop || scene_job.scene; });
                if (scene_stop) break;
                SceneJob j = std::move(scene_job);
                scene_job = SceneJob{};
                scene_busy = true;
                l.unlock();
                const double t = clock_s();
                j.scene->build(*j.mem);
                const double dt = clock_s() - t;
                j.mem.reset();
                l.lock();
                scene_built = std::move(j.scene);
                t_build += dt;
                scene_busy = false;
                scene_cv.notify_all();
            }
        });
    // the scene thread idle and its work dropped (the board powered on again, another set loaded)
    auto scene_drain = [&]() {
        std::unique_lock<std::mutex> l(scene_mu);
        scene_job = SceneJob{};
        scene_cv.wait(l, [&] { return !scene_busy; });
        scene_built.reset();
    };

    std::thread game([&]() {
        plat::name_thread("game");
        plat::pin_thread(plat::parse_cpus(getenv("M3_GAME_CPU")));   // read once (a test switch: TECHNICAL 17 "Full speed, stage 1")
        std::vector<std::shared_ptr<m3::Real3D>> mem_pool;   // copies of the Real3D's memories for the scene thread
        auto free_mem = [&]() {
            for (auto& p : mem_pool) if (p.use_count() == 1) return p;
            mem_pool.push_back(std::make_shared<m3::Real3D>(m3::Real3D::scene_copy()));
            return mem_pool.back();
        };
        std::vector<std::shared_ptr<m3::Scene>> pool;
        std::shared_ptr<const m3::Scene> current = std::make_shared<m3::Scene>();
        auto free_scene = [&]() {
            for (auto& p : pool) if (p.use_count() == 1) return p;
            pool.push_back(std::make_shared<m3::Scene>());
            return pool.back();
        };
        double game_time = clock_s();
        int last_mode = mode;
        bool away_saved = false;   // the app away: the EEPROM saved once
        int tune_playing = 0;   // the menu's (0x100 + n: Scud's board)
        std::vector<int16_t> tune_buf;
        // Scud's selects tune carried on from our course select over Daytona's
        // car / transmission selects (their own stream swapped out, TECHNICAL
        // 15 "SUPER BEGINNER's music"): mixed into the board's sound below
        auto carrying = [&](int m) {
            return (m == GAME || m == PAUSED || m == COURSES) && audio && have_menu_dsbz && tune_playing == (0x100 | 6) && board.dsb.select_swapped();
        };
        // keeps 0.15-0.3 s of the menu's music queued: the game's own board's tunes
        auto menu_music = [&](int m) {
            const bool scud = board.dsbz.present();
            if (m != COURSES && carrying(m)) return;
            int want = 0;
            if (m == MENU && audio) {
                if (scud && have_menu_dsbz && menu_tune_scud.load()) want = 0x100 | menu_tune_scud.load();
                else if (!scud && have_menu_dsb) want = menu_tune.load();
            }
            if (m == COURSES && audio && have_menu_dsbz) want = 0x100 | 6;   // Scud's selects tune at our course select
            const int n_want = want & 0xff;
            if (want != tune_playing) {
                if (audio && !(m == GAME && tune_playing == (0x100 | 6))) SDL_ClearAudioStream(audio);   // a carried tune ends under the game's sound
                const bool same_board = (want & 0x100) == (tune_playing & 0x100) && tune_playing;
                if (want & 0x100) { if (same_board) menu_dsbz.next_track(n_want); else if (want) menu_dsbz.play_track(n_want); }
                else if (want) { if (same_board) menu_dsb.next_track(n_want); else menu_dsb.play_track(n_want); }   // running: straight on
                tune_playing = want;
            }
            if (!want || carrying(m)) return;   // (our course select: carried over Daytona's own, its voice heard: below)
            if (want & 0x100 ? menu_dsbz.track_over() : menu_dsb.track_over()) {   // once more
                if (want & 0x100) menu_dsbz.play_track(n_want); else menu_dsb.play_track(n_want);
            }
            const int bytes_per_s = m3::Dsb2::OUT_RATE * 4;
            while (SDL_GetAudioStreamQueued(audio) < bytes_per_s * 15 / 100) {
                const int n = m3::Dsb2::OUT_RATE * 3 / 100;
                tune_buf.assign(size_t(n) * 2, 0);
                if (m == COURSES) menu_dsbz.volume = board.dsb.volume * 2.0f;   // in Daytona: Scud's tunes ~half its level (as Model3::race_music)
                if (want & 0x100) menu_dsbz.run(n, tune_buf, 0); else menu_dsb.run(n, tune_buf, 0);
                menu_dsbz.volume = board.dsb.volume;
                put_audio(tune_buf);
            }
        };
        while (running) {
            int m = mode;
            if (restart) {
                scene_drain();   // (its copies may hold the old VROM's address)
                m3::scud_graft::undo(board, scud_hook.applied);   // Daytona's own bytes back before anything is reloaded
                scud_hook = m3::scud_graft::Hook{};
                // our select's sound swap (set while it asks, with no graft in for undo to clear):
                // left on, a linked session's selects played Scud's tune over a silenced stream
                board.dsb.swap_start = board.dsb.swap_select = 0;
                board.dsb.swap_recheck();
                m3::d2_board(board).course_call = 0;
                scud_ask = 0;
                scud_timer = -1;
                int lp = link_phase;
                if (lp >= 2) {
                    // the end of a linked session: its EEPROM was the link's, the player's own comes back from the save
                    board.comm.link = false;
                    board.comm.port = nullptr;
                    lobby.link.close_all();
                    link_phase = lp = 0;
                } else {
                    board.save_nvram(game_save(board.cfg.set));
                }
                std::string to;
                { std::lock_guard<std::mutex> l(arcade_mu); to.swap(switch_to); }
                if (!to.empty() && to != board.cfg.set) {
                    // the menu's Game: another set on the same board (its own recompiler cache and saves)
                    std::string from = board.cfg.set, e;
                    double t = clock_s();
                    if (!board.load(data_root + "/" + to, e)) {
                        fprintf(stderr, "%s\n", e.c_str());
                        board.load(data_root + "/" + from, e);
                    }
                    if (board.jit) board.enable_recompiler();
                    dome_choice = m3::DomeChoice{};
                    printf("game: %s (loaded in %.1f s)\n", board.cfg.set.c_str(), clock_s() - t);
                    switched = true;
                }
                board.load_nvram(game_save(board.cfg.set));
                if (!m3::d2ee::valid(board.eeprom)) {   // a game's first start: its defaults, LINK ID SINGLE (TECHNICAL 16)
                    std::string e;
                    if (!board.single_if_new(e)) fprintf(stderr, "%s\n", e.c_str());
                }
                single_again();   // (a link's MASTER / SLAVE: set below, never saved)
                {
                    std::lock_guard<std::mutex> l(arcade_mu);
                    arcade_settings();
                }
                board.comm.link_lost = false;
                board.comm.link_frame = 0;
                if (lp == 1) {
                    // the host MASTER with its own settings; a joiner SLAVE with the host's, its car its cabinet's number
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
                        board.load_nvram(game_save(board.cfg.set));
                        { std::lock_guard<std::mutex> l(arcade_mu); arcade_settings(); }
                        link_fail = e.rfind("link: ", 0) == 0 ? e.substr(6) : e;
                        link_phase = 0;
                        link_start_failed = true;
                    }
                }
                board.power_on();
                current = std::make_shared<m3::Scene>();
                played = false;
                booting = true;
                restart = false;
            }
            double now = clock_s();
            if (m != last_mode) { game_time = now - frame_s; last_mode = m; }
            menu_music(m);
            // the app away: no frames (linked, the race goes on: the others wait for us);
            // the EEPROM saved at once, as Android may end an app that is away without a word
            if ((in_background || away_hold) && link_phase != 2) {
                if (!away_saved) {
                    away_saved = true;
                    if (link_phase == 0) board.save_nvram(game_save(board.cfg.set));
                    printf("app away: board held, EEPROM saved (frame %llu)\n", (unsigned long long)board.frame);
                    fflush(stdout);
                }
                SDL_Delay(5); game_time = clock_s() - frame_s; continue;
            }
            away_saved = false;
            if (m == PAUSED && link_phase != 2) { SDL_Delay(5); continue; }   // linked, the race goes on under the pause menu
            if (board_hold && link_phase != 2) { SDL_Delay(5); game_time = clock_s() - frame_s; continue; }
            // our course select over Daytona's: the board runs on under it
            // (neutral inputs: Hook::inputs) until a course is picked, and
            // holds just before Daytona's own timer would decide (the pick
            // then made, or its scenery pack still being made)
            if (scud_hook.asking && scud_course_dev < 0) {
                // Daytona's select music (the DSB2's stream 0A) silent under Scud's tune,
                // the rest of its sound heard: the announcer's "please select a race
                // course" (the SCSP's; TECHNICAL 15 "Daytona's voice at our select")
                if (audio && have_menu_dsbz && board.dsb.swap_select != m3::scud_graft::SELECT_STREAM) {
                    board.dsb.swap_select = m3::scud_graft::SELECT_STREAM;
                    board.dsb.swap_recheck();
                }
                static bool timer_seen = false;   // Daytona's timer started (it is loaded after the select's intro)
                const uint32_t t = m3::scud_graft::Hook::select_timer(board);
                if (scud_ask == 2) { scud_hook.choose(scud_chosen, scud_mirror); scud_ask = 0; scud_timer = -1; timer_seen = false; }
                else {
                    int z = 0;
                    if (scud_ask.compare_exchange_strong(z, 1)) { timer_seen = false; select_anim = 0; }   // (nothing of PE's cards up yet)
                    static uint32_t t_was = 0;
                    if (t + 1 == t_was && t <= 0x23A) timer_seen = true;   // counting down (before, in the intro, a leftover value)
                    t_was = t;
                    scud_timer = timer_seen ? int(t > SCUD_HOLD_AT ? t - SCUD_HOLD_AT : 0) : -1;
                    if (timer_seen && t <= SCUD_HOLD_AT) { SDL_Delay(5); game_time = clock_s() - frame_s; continue; }
                }
            }
            // the boot's black screens with text (the boot ROM's tests, the
            // system screen, GAME ASSIGNMENTS, BotE's and Scud's WARNING: game
            // mode 0 and 1 in all three games, TECHNICAL 2b "The boot run fast")
            // run as fast as they go, seen or behind the menu; not linked (lock-step)
            if (booting && board.ram[board.cfg.set == "scudplus" ? 0x104005 : 0x105005] >= 2) booting = false;
            bool fast = unthrottled || (booting && link_phase == 0) || (scud_hook.unseen() && scud_course_dev >= 0);   // M3_SCUD_COURSE: Daytona's select passed as quickly as it goes (ours: "course decided" shown at the arcade's pace)
            if (fast) game_time = now - frame_s;
            if (game_time + frame_s > now) { SDL_DelayPrecise(Uint64((game_time + frame_s - now) * 1e9)); continue; }
            if (now - game_time > 0.25) {   // too slow: drop time rather than spiral
                dropped_s += now - frame_s - game_time;
                if (getenv("M3_LOG_LATE")) fprintf(stderr, "frame %llu: %.2f s behind, dropped (at %.1f s)\n", (unsigned long long)board.frame, now - game_time, now);
                game_time = now - frame_s;
            }
            // how far behind the arcade's clock the board is (a frame or more: it is not keeping up)
            if (!fast && m == GAME && now - game_time > 2 * frame_s) behind_frames++;
            if (m == GAME) {
                played = true;
                std::lock_guard<std::mutex> l(input_mutex);
                board.inputs.in0 = keyed.in0;
                board.inputs.in2 = keyed.in2;
                for (int i = 0; i < 3; i++) board.inputs.analog[i] = keyed.analog[i];
            } else {
                board.inputs = m3::Inputs{};   // nobody at the cabinet
                board.inputs.in2 = uint8_t(~0x50);   // the lever where the player's is (gear 1)
            }
            if (!script.empty()) m3::apply_presses(board, script);
            scud_hook.ask = board.cfg.set == "dayto2pe" && (scud_course_dev >= 0 || scud_courses) && link_phase == 0;
            scud_hook.inputs(board);
            if (drive_from && board.frame >= drive_from && !scud_hook.asking && !scud_hook.passing) m3::drive(board, false);   // (not over the hook's wheel at Daytona's select)
            double a = clock_s();
            board.run_frame();
            {
                std::lock_guard<std::mutex> l(input_mutex);
                motor_now = board.drive.motor;
            }
            if (board.cfg.set == "scudplus") {
                // Scud's game mode (0x104005; program_map scud game_mode): 0x11 START
                // and its selects (course, car, AT / MT), 0x13-0x15 the race
                // (the countdown on): as Daytona's, the pad's Start there START
                // held, here the pause menu at once (the specials' START on X)
                const uint8_t m = board.ram[0x104005];
                board_selecting = m == 0x11;
                board_racing = m >= 0x13 && m <= 0x15;
            } else {
                board_selecting = board.cfg.set == "dayto2pe" && board.ram[0x105005] == 0x0d;
                board_racing = is_daytona(board.cfg.set) && board.ram[0x105005] >= 0x0e && board.ram[0x105005] <= 0x11;
            }
            if (is_daytona(board.cfg.set)) dome_choice.frame(board.ram.data(), board.inputs.in2);
            if (board.cfg.set == "dayto2pe") {
                const int was = scud_hook.racing();
                scud_hook.rolling = scud_rolling;
                {   // a Scud course's laps: the Scud laps settings (Scud's own by default)
                    std::lock_guard<std::mutex> l(arcade_mu);
                    for (int c = 0; c < 5; c++) scud_hook.laps[c] = scud_arcade.laps[c];
                }
                scud_hook.frame(board, [&](int n, m3::scud_graft::Graft& g) {
                    std::string e;
                    if (scud_crom.empty()) {
                        if (FILE* f = fopen((data_root + "/scudplus/crom.bin").c_str(), "rb")) {
                            fseek(f, 0, SEEK_END);
                            scud_crom.resize(size_t(ftell(f)));
                            fseek(f, 0, SEEK_SET);
                            if (fread(scud_crom.data(), 1, scud_crom.size(), f) != scud_crom.size()) scud_crom.clear();
                            fclose(f);
                        }
                    }
                    auto& d2 = m3::d2_board(board);
                    if (!d2.race_music.present() && d2.race_music.load(data_root + "/scudplus")) {   // its race tunes
                        d2.race_music.reset();
                        d2.race_music.volume = board.dsb.volume;
                    }
                    if (m3::scud_graft::make(board.crom, scud_crom, n, g, e)) return true;
                    fprintf(stderr, "Scud course %d: %s\n", n, e.c_str());
                    return false;
                });
                if (scud_hook.asking && scud_course_dev >= 0) scud_hook.choose(scud_course_dev, mirror_dev);   // else our select (above, the board stopped)
                if (scud_ask == 0) scud_passing = scud_hook.unseen();
                m3::d2_board(board).special_sounds(board, data_root + "/scudplus", scud_hook.special_now(board) >= 0, scud_hook.sounds);   // SB's special: Scud's sound board
                if (scud_hook.racing() >= 0 && scud_hook.racing() != was) scud_packs.want(scud_hook.racing());
                // SUPER BEGINNER's bowling pins (scud_bowling.h): a new game each time it is raced
                if (scud_hook.racing() == m3::bowling::COURSE) {
                    if (was != m3::bowling::COURSE) bowling.reset();
                    if (!bowling.art)   // Scud's pin map art, from the course's pack once it is loaded
                        if (auto p = scud_packs.pack(m3::bowling::COURSE); p && !p->hud_art.empty())
                            bowling.art = std::make_shared<const std::vector<uint32_t>>(p->hud_art);
                    if (!hit_art || scud_hook.toy_kinds.empty())   // the tank's hit row and the toys' kinds, the same (plan step 5g)
                        if (auto p = scud_packs.pack(m3::bowling::COURSE)) {
                            if (!p->hit_art.empty()) hit_art = std::make_shared<const std::vector<uint32_t>>(p->hit_art);
                            scud_hook.toy_kinds = p->toy_kinds;
                        }
                    bowling.frame(board);
                }
                if (scud_hook.racing() != was)
                    printf("course: %s\n", scud_hook.racing() >= 0 ? ("Scud Race's " + std::to_string(scud_hook.racing())).c_str() : "Daytona's BEGINNER");
            }
            if (board.comm.link_lost && link_phase == 2 && !link_lost_seen) link_lost_seen = true;
            double b = clock_s();
            t_board += b - a;
            game_time += frame_s;
            if (board.frame_3d_ready) {
                auto sc = free_scene();
                m3::RaceExtras& rx = m3::race_extras(*sc);   // Daytona's additions to the walk: the pack, toys, the car shadow (race_extras.h)
                rx.st = &race_state;
                rx.pack_hold = scud_hook.racing() >= 0 ? scud_packs.pack(scud_hook.racing()) : nullptr;
                rx.pack = rx.pack_hold ? rx.pack_hold.get()
                        : dome_ready && scud_hook.racing() < 0 && dome_choice.dome(opts.beginner) ? &dome : nullptr;
                sc->recolour.clear();   // PE's select corners blue: the dome chosen, a special car asked
                if (dome_ready && dome_choice.blue) sc->recolour.push_back({m3::PE_SELECT_CORNERS, 0x0000ff});
                if (scud_hook.special_asked(board)) sc->recolour.push_back({m3::PE_CAR_CORNERS, 0x0000ff});
                sc->hide.clear();
                if ((scud_hook.asking || scud_hook.unseen()) && scud_course_dev < 0)   // our select over Daytona's (and its "course decided" after the pick): its checker and turning car (0x30200-0x30310), its red bracket
                    sc->hide = {{0x30200, 0x30310}, {0x7A200, 0x7A210}};
                rx.objects.clear();
                rx.objects_hide = 0;
                if (rx.pack_hold && scud_hook.racing() == m3::bowling::COURSE) { bowling.objects(rx.objects); rx.objects_hide = m3::bowling::PIN_NODE; }
                if (rx.pack) rx.pack->track_at(board.frame, rx.objects);   // SB's cat and rat, on their own clock
                rx.toy_cars.clear();
                rx.toy_lifts.clear();
                static std::vector<float> toy_last, lift_last;   // the cars' places and lifts at the last picture
                if (rx.pack_hold && scud_hook.racing() == m3::bowling::COURSE) { m3::bowling::car_places(board, rx.toy_cars, toy_last); m3::bowling::car_lifts(board, rx.toy_lifts, lift_last); }
                else { toy_last.clear(); lift_last.clear(); }   // SB's toys in place of the AI cars
                static std::vector<float> player_last;   // the player's car's place at the last picture (its shadow)
                if (board.cfg.step >= 0x20) m3::bowling::car_places(board, rx.player_car, player_last, 1);
                else { rx.player_car.clear(); player_last.clear(); }
                sc->mirror = scud_hook.mirrored(board);
                sc->map_node = m3::PE_MAP_NODE;   // PE's HUD map: flipped about its own middle in a mirrored race
                rx.player_toy = scud_hook.special_drawn(board);
                rx.player_toy_goal = board.ram[0x105005] >= 0x12;   // GOAL! on: the orbit round the toy pushed out
                scud_hook.lap_board(board, rx.board_done, rx.board_laps);   // Scud's LED lap board (bug 24)
                rx.board_frame = board.frame;
                rx.player_boost = rx.player_toy >= 0 && scud_hook.boosting();
                if (rx.pack && rx.player_toy >= 0 && scud_hook.sp.shell.live) {   // the tank's shell (plan step 5c)
                    const auto& sh = scud_hook.sp.shell;
                    rx.pack->shells_at({sh.p[0], sh.p[1], sh.p[2], sh.v[0], sh.v[1], sh.v[2]}, rx.objects);
                }
                if (scene_inline) {
                    sc->build(board.real3d);
                    current = sc;
                } else {
                    auto mem = free_mem();
                    copy_bytes += mem->refresh_from(board.real3d);
                    std::lock_guard<std::mutex> l(scene_mu);
                    if (scene_job.scene) scenes_dropped++;
                    scene_job = SceneJob{std::move(sc), std::move(mem)};
                    scene_cv.notify_one();
                }
                board.frame_3d_ready = false;
            }
            if (!scene_inline) {
                std::lock_guard<std::mutex> l(scene_mu);
                if (scene_built) current = scene_built;
            }
            double c = clock_s();
            t_scene += c - b;
            {   // the slow-play report, game thread: frames more than two frames late over a 5 s stretch
                static double w_start = 0, w_board = 0, w_board_max = 0, w_scene = 0, w_snd_wait0 = 0, w_snd_work0 = 0;
                static uint64_t w_frames = 0, w_late = 0;
                if (m == GAME && !fast) {
                    if (!w_frames) w_start = c, w_snd_wait0 = board.snd_wait_s, w_snd_work0 = board.snd_work_s;
                    w_frames++; w_board += b - a; w_scene += c - b; w_board_max = std::max(w_board_max, b - a);
                    if (now - game_time > 2 * frame_s) w_late++;
                    if (c - w_start >= 5) {
                        if (w_late * 4 > w_frames && board.frame > 1200) {   // not the boot (its code first translated)
                            bool making = false;
                            for (int n = 0; n < m3::SceneryPacks::COURSES; n++) making |= scud_packs.state(n) == m3::SceneryPacks::MAKING;
                            const std::string prep_now = prep.making();
                            char line[600];
                            snprintf(line, sizeof line, "%s slow game: %llu of %llu frames late in %.1f s; board %.1f ms a frame (max %.1f; waiting for the sound thread %.1f, its work %.1f), scene %.1f ms; "
                                     "frame %llu, mode %02x, course %d, special %d (its sound board %s), Scud pack being made %s, preparing %s",
                                     slow_stamp().c_str(), (unsigned long long)w_late, (unsigned long long)w_frames, c - w_start,
                                     w_board / w_frames * 1e3, w_board_max * 1e3, (board.snd_wait_s - w_snd_wait0) / w_frames * 1e3,
                                     (board.snd_work_s - w_snd_work0) / w_frames * 1e3, w_scene / w_frames * 1e3, (unsigned long long)board.frame,
                                     board.ram[0x105005], scud_hook.racing(), scud_hook.special_now(board),
                                     m3::d2_board(board).special_on() ? "on" : "off", making ? "yes" : "no",
                                     prep_now.empty() ? "nothing" : prep_now.c_str());
                            slow_note(line);
                        }
                        w_frames = w_late = 0; w_board = w_board_max = w_scene = 0;
                    }
                } else w_frames = w_late = 0, w_board = w_board_max = w_scene = 0;
            }
            {   // the history's numbers (state dump)
                g_frame = board.frame;
                g_board_us += uint64_t((b - a) * 1e6);
                g_scene_us += uint64_t((c - b) * 1e6);
                if (!fast && m == GAME && now - game_time > 2 * frame_s) g_late++;
                g_game_mode = is_daytona(board.cfg.set) ? int(board.ram[0x105005]) : -1;
                g_course = board.cfg.set == "dayto2pe" ? scud_hook.racing() : -1;
                g_special = board.cfg.set == "dayto2pe" ? scud_hook.special_now(board) : -1;
                if (board.frame % 60 == 0) {
                    bool making = false;
                    for (int n = 0; n < m3::SceneryPacks::COURSES; n++) making |= scud_packs.state(n) == m3::SceneryPacks::MAKING;
                    g_making = making;
                }
            }
            {   // the state dump's game part (F10): 5 s of play measured, then game.txt
                struct JitCounts { uint64_t ready = 0, asked = 0, dropped = 0, inval = 0, cached = 0; double compile = 0; };
                auto jit_counts = [&]() {
                    JitCounts j;
                    if (auto* r = board.jit.get()) j = {r->blocks_ready, r->blocks_asked, r->blocks_dropped, r->invalidations, r->from_cache, r->compile_seconds};
                    return j;
                };
                static std::string dir;
                static uint64_t from = 0, dma0 = 0, scsi0 = 0, unk0 = 0;
                static double wall0 = 0, board0 = 0, scene0 = 0, publish0 = 0, cpu0 = 0, build0 = 0;
                static uint64_t copy0 = 0, drop0 = 0;
                auto build_now = [&]() { std::lock_guard<std::mutex> l(scene_mu); return std::make_pair(t_build, scenes_dropped); };
                static JitCounts j0;
                static std::vector<uint32_t> pcs;
                if (dump_game.exchange(false)) {
                    { std::lock_guard<std::mutex> l(dump_mu); dir = dump_game_dir; }
                    if (FILE* f = fopen((dir + "/ram.bin").c_str(), "wb")) { fwrite(board.ram.data(), 1, board.ram.size(), f); fclose(f); }
                    from = board.frame; wall0 = clock_s(); board0 = t_board; scene0 = t_scene; publish0 = t_publish;
                    std::tie(build0, drop0) = build_now(); copy0 = copy_bytes;
                    cpu0 = plat::process_cpu_s();
                    dma0 = board.dma_runs; scsi0 = board.scsi_runs; unk0 = board.unknown_reads + board.unknown_writes;
                    j0 = jit_counts();
                    pcs.clear(); pcs.reserve(300000);
                    board.prof = {}; board.profile = true; board.pc_samples = &pcs;
                }
                const double span = clock_s() - wall0;
                if (!dir.empty() && (board.frame >= from + 288 || board.frame < from || span > 30)) {
                    board.profile = false; board.pc_samples = nullptr;
                    const uint64_t frames = board.frame >= from ? board.frame - from : 0;
                    const double nf = double(std::max<uint64_t>(frames, 1));
                    const auto& p = board.prof;
                    const double pn = double(std::max<uint64_t>(p.frames, 1));
                    const JitCounts j1 = jit_counts();
                    if (FILE* f = fopen((dir + "/game.txt").c_str(), "w")) {
                        fprintf(f, "the game thread over %llu frames from %llu, %.2f s of wall time (%s); %.1f frames a second (the arcade's %.2f)\n"
                                   "process CPU %.0f%% (100 = one core)\n\n",
                                (unsigned long long)frames, (unsigned long long)from, span, ui::StateDump::stamp().c_str(), double(frames) / span,
                                m3::Model3::FRAME_HZ, (plat::process_cpu_s() - cpu0) / span * 100);
                        fprintf(f, "ms a frame: board %.2f (main CPU %.2f, sound board %.2f, music boards %.2f, SB special's sound board %.2f), "
                                   "3D scene %.2f, hand-over %.2f; the arcade's frame %.2f\n",
                                (t_board - board0) / nf * 1e3, p.cpu / pn * 1e3, p.sound / pn * 1e3, p.music / pn * 1e3, p.extra / pn * 1e3,
                                (t_scene - scene0) / nf * 1e3, (t_publish - publish0) / nf * 1e3, frame_s * 1e3);
                        if (scene_inline) fprintf(f, "the 3D scene built on the game thread (M3_SCENE_INLINE)\n");
                        else {
                            const auto [b1, d1] = build_now();
                            fprintf(f, "the scene thread: building %.2f ms a frame, %llu scenes replaced before they were built; "
                                       "the game thread's 3D scene time holds the copies: %.0f KB a frame\n",
                                    (b1 - build0) / nf * 1e3, (unsigned long long)(d1 - drop0), double(copy_bytes - copy0) / nf / 1024.0);
                        }
                        fprintf(f, "state: set %s, window mode %d (0 menu 1 game 2 paused 3 courses), game mode %02x, course %d, mirrored %d, special %d "
                                   "(its sound board %s), Scud race music %s, link phase %d, audio queued %d bytes\n",
                                board.cfg.set.c_str(), int(mode), int(g_game_mode) & 0xff, int(g_course),
                                board.cfg.set == "dayto2pe" ? int(scud_hook.mirrored(board)) : 0, int(g_special),
                                m3::d2_board(board).special_on() ? "on" : "off", m3::d2_board(board).race_music.present() ? "loaded" : "no",
                                int(link_phase), audio ? SDL_GetAudioStreamQueued(audio) : -1);
                        fprintf(f, "Scud packs (0..4):");
                        for (int n = 0; n < m3::SceneryPacks::COURSES; n++) fprintf(f, " %d", int(scud_packs.state(n)));
                        fprintf(f, " (states, MAKING = %d)\n", int(m3::SceneryPacks::MAKING));
                        {   const std::string prep_now = prep.making();   // PREPARE's jobs under way (beside the game: a dome maker takes a core)
                            fprintf(f, "preparing: %s\n", prep_now.empty() ? "nothing" : prep_now.c_str()); }
                        const auto* rx = current ? dynamic_cast<const m3::RaceExtras*>(current->extras.get()) : nullptr;
                        if (current)
                            fprintf(f, "the last 3D scene: %zu opaque and %zu see-through vertices, %zu viewports, %zu instances, %zu objects, "
                                       "%zu toy cars, %zu point lights\n",
                                    current->opaque.size(), current->alpha.size(), current->viewports.size(), current->instances.size(),
                                    rx ? rx->objects.size() : size_t(0), rx ? rx->toy_cars.size() / 6 : size_t(0), current->point_lights.size());
                        fprintf(f, "board: DMA runs %llu, SCSI runs %llu, unknown accesses %llu (in the span)\n",
                                (unsigned long long)(board.dma_runs - dma0), (unsigned long long)(board.scsi_runs - scsi0),
                                (unsigned long long)(board.unknown_reads + board.unknown_writes - unk0));
                        fprintf(f, "recompiler: %s; blocks ready %llu (+%llu), asked %llu (+%llu), dropped %llu (+%llu), invalidations %llu (+%llu), "
                                   "from the cache %llu, compiling %.2f s (+%.2f)\n",
                                board.jit ? "on" : "off", (unsigned long long)j1.ready, (unsigned long long)(j1.ready - j0.ready),
                                (unsigned long long)j1.asked, (unsigned long long)(j1.asked - j0.asked),
                                (unsigned long long)j1.dropped, (unsigned long long)(j1.dropped - j0.dropped),
                                (unsigned long long)j1.inval, (unsigned long long)(j1.inval - j0.inval),
                                (unsigned long long)j1.cached, j1.compile, j1.compile - j0.compile);
                        std::map<uint32_t, uint64_t> hist;
                        for (uint32_t pc : pcs) hist[pc]++;
                        std::vector<std::pair<uint64_t, uint32_t>> top;
                        for (auto& [pc, n] : hist) top.push_back({n, pc});
                        std::sort(top.rbegin(), top.rend());
                        fprintf(f, "\nthe main CPU's places at the end of its run slices (%zu samples, %zu places), the busiest:\n", pcs.size(), hist.size());
                        for (size_t i = 0; i < top.size() && i < 40; i++)
                            fprintf(f, "  %08x %6.2f%%\n", top[i].second, 100.0 * double(top[i].first) / double(std::max<size_t>(pcs.size(), 1)));
                        fclose(f);
                    }
                    printf("state dump: the game's part written (%s/game.txt)\n", dir.c_str());
                    dir.clear();
                    pcs.clear(); pcs.shrink_to_fit();
                }
            }
            static bool carried = false;
            if (carrying(m) != carried) {
                carried = !carried;
                printf("music: Scud's selects tune %s (frame %llu, %.1f s)\n", carried ? "carried over Daytona's selects" : "ends", (unsigned long long)board.frame, clock_s());
            }
            if ((m == GAME || m == COURSES) && carrying(m)) {   // the carried tune, at the level the game gives its own select stream (its fades)
                menu_dsbz.volume = board.dsb.volume * board.dsb.swap_level() * 2.0f;
                if (menu_dsbz.track_over()) menu_dsbz.play_track(6);
                menu_dsbz.run(int(board.audio.size() / 2), board.audio, 0);
                menu_dsbz.volume = board.dsb.volume;
            }
            // a mirrored Scud race: left and right swapped with the picture
            // (only while racing it: Hook::mirrored, so the result screens are not)
            if (board.cfg.set == "dayto2pe" && scud_hook.mirrored(board))
                for (size_t i = 0; i + 1 < board.audio.size(); i += 2) std::swap(board.audio[i], board.audio[i + 1]);
            if ((m == GAME || (m == COURSES && carrying(m))) && audio && !board.audio.empty() && !in_background && SDL_GetAudioStreamQueued(audio) < m3::SoundBoard::SAMPLE_RATE * 4 * 12 / 100)
                put_audio(board.audio);
            board.audio.clear();
            bool tex = false;
            for (auto d : board.real3d.tex_dirty) if (d) { tex = true; break; }
            if (tex) {
                std::lock_guard<std::mutex> l(sheet_mutex);
                memcpy(sheet0.data(), board.real3d.texture_ram[0].data(), sheet0.size() * 2);
                memcpy(sheet1.data(), board.real3d.texture_ram[1].data(), sheet1.size() * 2);
                sheet_version++;
                std::fill(board.real3d.tex_dirty.begin(), board.real3d.tex_dirty.end(), 0);
            }
            {   // a Scud course grafted: its map in Daytona's course-map texture (page 0,
                // 128x128 at 1664,256, format 0: RGB555, bit 15 clear) on "course decided",
                // where it flies to the car select's corner; in our copy only (the board
                // untouched), and only then (other screens may use that place)
                static constexpr int MX = 1664, MY = 256, MS = 128;
                static int patched = -1;
                const int want = scud_hook.unseen() && scud_hook.racing() >= 0 ? scud_hook.racing() * 2 + (scud_hook.mirror ? 1 : 0) : -1;
                if (tex || want != patched) {
                    std::lock_guard<std::mutex> l(sheet_mutex);
                    if (!tex)   // Daytona's own back first
                        for (int y = 0; y < MS; y++)
                            memcpy(&sheet0[size_t(MY + y) * 2048 + MX], &board.real3d.texture_ram[0][size_t(MY + y) * 2048 + MX], MS * 2);
                    std::lock_guard<std::mutex> lm(course_map_mutex);
                    if (want >= 0 && !course_map[want >> 1].empty()) {
                        const uint32_t* mp = course_map[want >> 1].data();
                        for (int y = 0; y < MS; y++)
                            for (int x = 0; x < MS; x++) {
                                const uint32_t c = mp[size_t(y) * MS + size_t(want & 1 ? MS - 1 - x : x)];
                                sheet0[size_t(MY + y) * 2048 + size_t(MX + x)] = uint16_t((c >> 3 & 31) << 10 | (c >> 11 & 31) << 5 | (c >> 19 & 31));
                            }
                    }
                    sheet_version++;
                    patched = want;
                }
            }
            if (m == GAME || m == COURSES) {   // (our course select: Daytona's own under it)
                Published& w = slots[slot_write];
                w.scene = current;
                w.tiles.copy_from(board);
                // our select over Daytona's: its cards (layer 2; their maps on
                // layer 3 while they drop in, the select's intro) and lap badges
                // (layer 0's row) left out (TECHNICAL 15 "PE's course select: nodes, ...")
                const bool ours = (scud_hook.asking || scud_hook.unseen()) && scud_course_dev < 0;   // (unseen: after the pick, "course decided")
                w.tiles.layers_off = ours ? (1 << 2 | 1 << 3) : 0;
                if (ours) {
                    const uint8_t* tr = board.tile_ram.data();
                    auto rows_hold = [&](int layer, int r0, int r1) {   // any tile other than blank (0 / 0x0020) in those map rows
                        for (int r = r0; r <= r1; r++)
                            for (int c = 0; c < 64; c++) {
                                const uint8_t* t = tr + layer * 0x2000 + (r * 64 + c) * 2;
                                const unsigned v = unsigned(t[0]) << 8 | t[1];
                                if (v != 0 && v != 0x0020 && v != 0x2000) return true;
                            }
                        return false;
                    };
                    auto scroll = [&](int layer, int& dx, int& dy) {   // as tilegen's draw_layer reads it
                        const uint64_t reg = board.layer_scroll[layer >> 1];
                        const uint32_t d = __builtin_bswap32((layer & 1) ? uint32_t(reg) : uint32_t(reg >> 32));
                        int sx = d & 0x1ff, sy = (d >> 16) & 0x1ff;
                        if (sx >= 256) sx -= 512;
                        if (sy >= 256) sy -= 512;
                        dx = -sx; dy = -sy;   // a line shows map x + sx: the content moves by -sx
                    };
                    int x2, y2, x3, y3;
                    scroll(2, x2, y2);
                    scroll(3, x3, y3);
                    select_anim = uint32_t(rows_hold(2, 9, 15)) | uint32_t(rows_hold(3, 16, 31)) << 1 | uint32_t(rows_hold(2, 40, 46)) << 2 |
                                  uint32_t(uint8_t(int8_t(std::clamp(x2, -128, 127)))) << 8 | uint32_t(uint8_t(int8_t(std::clamp(x3, -128, 127)))) << 16 |
                                  uint32_t(uint8_t(int8_t(std::clamp(y3, -128, 127)))) << 24;
                }
                w.tiles.cut = ours ? m3::TileSrc::Cut{0, 64, 112, 328, 128} : m3::TileSrc::Cut{};
                // the car select's course badge (layer 1, 40x40 at 376,16: its 5x5 tiles) with a Scud course grafted
                w.map_badge = -1;
                if (scud_hook.racing() >= 0 && !scud_hook.unseen() && board.ram[0x105005] == 0x0d) {
                    bool up = false;
                    for (int r = 2; r < 7 && !up; r++)
                        for (int c = 47; c < 52 && !up; c++) {
                            const uint8_t* t = board.tile_ram.data() + 1 * 0x2000 + (r * 64 + c) * 2;
                            const unsigned v = unsigned(t[0]) << 8 | t[1];
                            up = v != 0 && v != 0x0020 && v != 0x2000;
                        }
                    if (up) w.map_badge = scud_hook.racing() * 2 + (scud_hook.mirror ? 1 : 0);
                }
                w.bowling = scud_hook.racing() == m3::bowling::COURSE ? bowling.hud() : m3::bowling::Hud{};
                w.bowling.mirror = scud_hook.mirrored(board);
                w.bowling.hits_on = scud_hook.racing() == m3::bowling::COURSE && scud_hook.special_now(board) == 2 && scud_hook.race_shown(board);   // the tank's hit counters
                if (w.bowling.hits_on) { std::copy(scud_hook.sp.hits, scud_hook.sp.hits + 3, w.bowling.hits); w.bowling.hit_art = hit_art; }
                w.frame = board.frame;
                w.time = clock_s();
                std::lock_guard<std::mutex> l(slot_mutex);
                std::swap(slot_write, slot_ready);
                slot_new = true;
            }
            t_publish += clock_s() - c;
            uint64_t n = ++frames_run;
            if (max_frames >= 0 && (long long)n >= max_frames) running = false;
        }
    });

    ui::Controls controls(settings);
    ui::Force force;                   // the drive board's motor out to wheels and pads (TECHNICAL 9c4)
    force.set(settings.force_strength, settings.pad_rumble, settings.force_reverse);
    std::vector<uint32_t> below, above;
    double last_t = 0;
    uint64_t last_shot_frame = 0;
    bool shot_now = false;
    std::string dump_pic_dir;          // the state dump's picture goes here (F10)
    double title_until = 0;            // the window's title says where the dump went until then
    std::string corner_note;           // a line in the top right corner until note_until (the dump's folder)
    double note_until = 0;
    auto dump_now = [&]() {   // F10: the state dump (src/ui/state_dump.h)
        const std::string dir = ui::StateDump::make_folder(save);
        if (dir.empty()) { printf("state dump: could not make a folder in %s/dumps\n", save.c_str()); return; }
        state_dump.write_history(dir);
        ui::StateDump::sample_threads(dir, 3.0);
        ui::StateDump::copy_file(save + "/settings.ini", dir + "/settings.ini");
        ui::StateDump::copy_file(save + "/slow.log", dir + "/slow.log");
        if (FILE* f = fopen((dir + "/info.txt").c_str(), "w")) {
            int ww = 0, wh = 0, pw2 = 0, ph2 = 0;
            SDL_GetWindowSize(win, &ww, &wh);
            SDL_GetWindowSizeInPixels(win, &pw2, &ph2);
            const auto& o = gpu.output();
            fprintf(f, "state dump %s; the program built %s %s\n", ui::StateDump::stamp().c_str(), __DATE__, __TIME__);
            fprintf(f, "set %s, window mode %d (0 menu 1 game 2 paused 3 courses), %.1f s since start, board frame %llu, %llu frames run, %llu pictures\n",
                    cur_set.c_str(), int(mode), clock_s(), (unsigned long long)g_frame.load(), (unsigned long long)frames_run.load(), (unsigned long long)presents);
            fprintf(f, "GPU %s; window %dx%d (%dx%d pixels), drawn %dx%d, msaa %d, bloom %d, widescreen %d, fullscreen %d, smoothing %d, unthrottled %d\n",
                    gpu.device_name.c_str(), ww, wh, pw2, ph2, o.width, o.height, o.msaa, int(o.bloom), int(o.widescreen),
                    int(settings.fullscreen), int(settings.smooth), int(unthrottled));
            fprintf(f, "time so far: game thread board %.1f s, scene %.1f s; picture thread tile layers %.1f s, renderer %.1f s; dropped for running slow %.1f s, frames late %llu\n",
                    t_board, t_scene, t_tiles, t_gpu, dropped_s, (unsigned long long)behind_frames);
            fprintf(f, "files: history.csv (the last 10 minutes, a row a second), threads.txt (3 s from the key), picture.png, "
                       "game.txt and ram.bin (the game thread: 5 s of play from the key; not while paused), settings.ini, slow.log\n");
            fclose(f);
        }
        { std::lock_guard<std::mutex> l(dump_mu); dump_game_dir = dir; }
        dump_game = true;
        dump_pic_dir = dir;
        shot_now = true;
        slow_note(slow_stamp() + " state dump (F10): " + dir);
        SDL_SetWindowTitle(win, (window_title(cur_set) + " - state saved: " + dir).c_str());
        title_until = clock_s() + 8;
        corner_note = "State dump: " + dir;   // a phone has no window title (shown once the dump's picture is taken)
    };
    double sticks_down = -1;           // a pad's L3 and R3 both down since (the state dump at DUMP_HOLD_S)
    bool sticks_fired = false;
    double start_down = -1;            // the pad's Start: when it went down (in the game)
    bool start_passing = false;        // ... down on a select screen: the cabinet's START held while it is
    bool pad_start_held = false;       // the pad's Start is down (anywhere; our course select's mirror pick)
    std::map<SDL_JoystickID, std::array<float, SDL_GAMEPAD_AXIS_COUNT>> axis_prev;
    float stick_hold[4] = {0, 0, 0, 0};
    std::vector<SDL_Gamepad*> menu_pads;   // the front end's own handles (the controls keep theirs)
    // motion smoothing (TECHNICAL.md 5b): the last three different scenes and
    // when they arrived; pictures in between drawn at the display's rate
    std::shared_ptr<const m3::Scene> sm[3];   // oldest first; sm[2] the newest
    double sm_t[3] = {0, 0, 0};
    uint64_t sm_frame = 0;
    m3::Scene sm_out;
    uint64_t smooth_draws = 0;
    Uint64 fps_t = SDL_GetPerformanceCounter();
    uint64_t fps_frames = 0;
    float fps_shown = 0;

    auto enter_game = [&]() {
        if (audio) SDL_ClearAudioStream(audio);
        mode = GAME;
        SDL_HideCursor();
    };
    auto open_pause = [&]() {
        mode = PAUSED;
        if (audio) SDL_ClearAudioStream(audio);
        fe.show_pause();
        SDL_ShowCursor();
        start_down = -1;
        start_passing = false;
        controls.hold_start(false);
    };
    auto toggle_fullscreen = [&]() {
        settings.fullscreen = !settings.fullscreen;
        keep_fullscreen = false;
        SDL_SetWindowFullscreen(win, settings.fullscreen);
        save_settings();
    };
    if (mode == MENU) fe.show_title();
    // something not made yet (a game's first start after the import, a new
    // version of the packs, files deleted): the PREPARE screen first
    prep_add();
    prep_view(0);
    if (mode == MENU && !fe.prep.done && !prep_left) fe.show_prepare(false);
    else SDL_HideCursor();

    // debug: keys pushed at given seconds (M3_UI_SCRIPT="1.5:Return,4:Down,6-9:F7,7:=abc": F7 held 6-9 s, "abc" typed;
    // "PadStart": a game pad's Start button, as its events alone), as
    // SDL events inside this program; pictures of the window at given seconds
    // (M3_UI_SHOTS="2,5.5", to --shot-dir or SAVE/shots), menus included
    struct UiKey { double t; SDL_Keycode key; bool up; std::string text; bool pad = false; };
    static bool script_held[SDL_SCANCODE_COUNT] = {};
    std::vector<UiKey> ui_script;
    if (const char* sc = getenv("M3_UI_SCRIPT")) {
        std::string v = sc;
        for (size_t p = 0; p < v.size();) {
            size_t c = v.find(',', p); if (c == std::string::npos) c = v.size();
            std::string item = v.substr(p, c - p);
            size_t colon = item.find(':');
            if (colon != std::string::npos) {
                // "T:KEY" a tap; "T-U:KEY" held from T to U seconds
                const std::string when = item.substr(0, colon);
                const size_t dash = when.find('-');
                double t = atof(when.c_str());
                double u = dash != std::string::npos ? atof(when.c_str() + dash + 1) : t + 0.08;
                if (item[colon + 1] == '=') { ui_script.push_back({t, SDLK_UNKNOWN, false, item.substr(colon + 2)}); p = c + 1; continue; }   // "T:=TEXT" typed
                if (item.substr(colon + 1) == "PadStart") { ui_script.push_back({t, SDLK_UNKNOWN, false, "", true}); ui_script.push_back({u, SDLK_UNKNOWN, true, "", true}); p = c + 1; continue; }
                SDL_Keycode k = SDL_GetKeyFromName(item.substr(colon + 1).c_str());
                if (k != SDLK_UNKNOWN) { ui_script.push_back({t, k, false}); ui_script.push_back({u, k, true}); }
                else fprintf(stderr, "M3_UI_SCRIPT: no key %s\n", item.c_str() + colon + 1);
            }
            p = c + 1;
        }
    }
    std::vector<double> ui_shots;
    if (const char* sh = getenv("M3_UI_SHOTS")) for (char* p = const_cast<char*>(sh); *p;) { ui_shots.push_back(strtod(p, &p)); if (*p == ',') p++; else break; }
    auto ui_shot = [&](double now) {
        for (size_t i = 0; i < ui_shots.size(); i++)
            if (ui_shots[i] >= 0 && now >= ui_shots[i]) {
                ui_shots[i] = -1;
                std::string dir = shot_dir.empty() ? save + "/shots" : shot_dir;
                plat::make_dir(dir);
                std::vector<uint32_t> px;
                gpu.read_back(px);
                char name[64];
                snprintf(name, sizeof name, "/ui_%05.1f.png", now);
                std::string path = dir + name;
                if (write_png(path.c_str(), px.data(), gpu.output().width, gpu.output().height)) printf("picture: %s\n", path.c_str());
            }
    };

    while (running) {
        double now = clock_s();
        float dt = float(now - last_t);
        last_t = now;
#ifdef __ANDROID__
        driver_install();   // a driver's zip chosen in Settings
        if (driver_trial && now > 8) {   // the new driver has drawn for a while: no longer on trial
            driver_trial = false;
            remove(driver_trying.c_str());
        }
#endif
        {   // the state dump's history: a row a second
            static double next = 1, cpu_prev = 0, tiles_prev = 0, gpu_prev = 0;
            static uint64_t frames_prev = 0, presents_prev = 0, board_prev = 0, scene_prev = 0, late_prev = 0;
            if (now >= next) {
                const double span = now - (next - 1);
                ui::StateDump::Second r;
                r.t = now;
                const uint64_t fr = frames_run, bu = g_board_us, su = g_scene_us, lt = g_late;
                const double cpu = plat::process_cpu_s();
                const double nf = double(std::max<uint64_t>(fr - frames_prev, 1)), np = double(std::max<uint64_t>(presents - presents_prev, 1));
                r.board_fps = double(fr - frames_prev) / span;
                r.pictures_fps = double(presents - presents_prev) / span;
                r.board_ms = double(bu - board_prev) / nf * 1e-3;
                r.scene_ms = double(su - scene_prev) / nf * 1e-3;
                r.tiles_ms = (t_tiles - tiles_prev) / np * 1e3;
                r.gpu_ms = (t_gpu - gpu_prev) / np * 1e3;
                r.cpu_pct = (cpu - cpu_prev) / span * 100;
                r.frame = g_frame;
                r.late = lt - late_prev;
                r.ui_mode = mode; r.game_mode = g_game_mode; r.course = g_course; r.special = g_special; r.making = g_making;
                const plat::MemUse m = plat::mem_use();
                r.rss_mb = double(m.rss) / (1 << 20);
                r.heap_mb = m.heap_used < 0 ? -1.0 : double(m.heap_used) / (1 << 20);
                state_dump.add(r);
                frames_prev = fr; presents_prev = presents; board_prev = bu; scene_prev = su; late_prev = lt;
                cpu_prev = cpu; tiles_prev = t_tiles; gpu_prev = t_gpu;
                next = now + 1;
            }
            if (title_until > 0 && now > title_until) { title_until = 0; SDL_SetWindowTitle(win, window_title(cur_set).c_str()); }
        }
        // the board stopped at Daytona's course select: our own over it
        if (mode == GAME && scud_ask == 1) {
            mode = COURSES;
            if (audio) SDL_ClearAudioStream(audio);
            course_select.open(1e6f);   // timed by Daytona's own select (below)
            fe.show_screen(&course_select);
            scud_waiting = -1;
            SDL_ShowCursor();
            start_down = -1;
            start_passing = false;
        }
        // Daytona's select timer, run by the board under ours: picked when it ends
        if (mode == COURSES && !course_select.course_held && scud_waiting < 0) {
            const int t = scud_timer;
            course_select.courses_left(t < 0 ? 1e6f : float(t) / float(m3::Model3::FRAME_HZ));
        }
        if (mode == COURSES) {
            const uint32_t v = select_anim;
            course_select.select_anim = {(v & 1) != 0, (v & 2) != 0, (v & 4) != 0, int(int8_t(v >> 8)), int(int8_t(v >> 16)), int(int8_t(v >> 24))};
        }
        // our select chosen: the course's scenery pack first (made once from
        // Scud's ROMs, ~1 min; the board stays stopped meanwhile), so a race
        // never starts in Daytona's BEGINNER scenery
        if (mode == COURSES && scud_waiting >= 0) {
            const int n = scud_waiting;
            const bool ready = scud_packs.pack(n) != nullptr || scud_packs.state(n) == m3::SceneryPacks::FAILED;
            if (ready) {
                if (course_select.course_preparing >= 0) printf("our course select: course %d's scenery ready\n", n);
                course_select.course_preparing = -1;
                scud_waiting = -1;
                scud_chosen = n;
                scud_mirror = course_select.course_mirror;
                scud_passing = true;
                scud_ask = 2;
                scud_held_at = now;   // ours over Daytona's "course decided" until its car select (below)
            } else if (course_select.course_held) {
                int making = -1;   // the pack the worker is on: this one, or another first
                for (int k = 0; k < m3::SceneryPacks::COURSES; k++)
                    if (scud_packs.state(k) == m3::SceneryPacks::MAKING) making = k;
                course_select.preparing_other = making >= 0 && making != n;
                course_select.course_preparing = making >= 0 ? scud_packs.progress(making) : std::max(0.0f, course_select.course_preparing);
            }
        }
        // then the game once Daytona's own select is passed ("course decided" under ours, ~1.5 s; 10 s at most)
        if (mode == COURSES && course_select.course_held && scud_waiting < 0 && ((scud_ask == 0 && !scud_passing) || now - scud_held_at > 10)) {
            course_select.course_held = false;
            enter_game();
        }
        if (pictures_new.exchange(false)) load_course_pictures();
        // our course select over Daytona's own (the board running under it),
        // the pick's pack being made (the board held under it) and Daytona's
        // "course decided" after the pick, until its car select
        const bool select_over = mode == COURSES;
        const bool menu = mode != GAME;
        if (menu != out_menu) { out_menu = menu; set_output(pw, ph); }   // a menu: the window's own size (above)
        ui::Input in;
        float density = SDL_GetWindowPixelDensity(win);   // pointer positions in the menus' pixels (the window's)
        for (auto& k : ui_script)
            if (k.t >= 0 && now >= k.t && !k.text.empty()) {
                SDL_Event ev{};
                ev.type = SDL_EVENT_TEXT_INPUT;
                ev.text.text = k.text.c_str();   // lives as long as the script
                SDL_PushEvent(&ev);
                k.t = -1;
            } else if (k.t >= 0 && now >= k.t && k.pad) {
                SDL_Event ev{};
                ev.type = k.up ? SDL_EVENT_GAMEPAD_BUTTON_UP : SDL_EVENT_GAMEPAD_BUTTON_DOWN;
                ev.gbutton.button = SDL_GAMEPAD_BUTTON_START;
                ev.gbutton.down = !k.up;
                SDL_PushEvent(&ev);
                k.t = -1;
            } else if (k.t >= 0 && now >= k.t) {
                SDL_Event ev{};
                ev.type = k.up ? SDL_EVENT_KEY_UP : SDL_EVENT_KEY_DOWN;
                ev.key.key = k.key;
                ev.key.scancode = SDL_GetScancodeFromKey(k.key, nullptr);
                ev.key.down = !k.up;
                SDL_PushEvent(&ev);
                script_held[ev.key.scancode] = !k.up;   // the game's keys read the keyboard's state
                controls.script_keys = script_held;
                k.t = -1;
            }
        if (came_back.exchange(false)) {   // Android: back after the app was left (home, screen off, a call)
            if (mode == GAME && !no_menu) open_pause();   // the race waits in the pause menu
            if (audio) SDL_ClearAudioStream(audio);       // no stale sound from before
            away_hold = false;                            // the game thread goes on
            printf("app back: the board goes on (frame %llu)\n", (unsigned long long)board.frame);
        }
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if ((e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP) && e.key.key == SDLK_AC_BACK) e.key.key = SDLK_ESCAPE;   // Android's back
            if (e.type == SDL_EVENT_JOYSTICK_REMOVED) force.removed(e.jdevice.which);   // before Controls closes it
            controls.event(e);
            switch (e.type) {
            case SDL_EVENT_QUIT: running = false; break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                pw = e.window.data1; ph = e.window.data2;
                gpu.resize_swapchain(pw, ph);
                set_output(pw, ph);
                layout();
                break;
            case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
                settings.fullscreen = e.type == SDL_EVENT_WINDOW_ENTER_FULLSCREEN;
                break;
            case SDL_EVENT_GAMEPAD_ADDED: if (SDL_Gamepad* g = SDL_OpenGamepad(e.gdevice.which)) menu_pads.push_back(g); break;
            case SDL_EVENT_DROP_FILE:   // zips dropped on the window: the ROMs screen takes them
                if (e.drop.data && menu) {
                    { std::lock_guard<std::mutex> l(roms_mu); roms_chosen.push_back(e.drop.data); }
                    if (!fe.on_roms() && mode == MENU) { fe.show_main(); fe.show_roms(false); }
                }
                break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                for (auto it = menu_pads.begin(); it != menu_pads.end(); ++it)
                    if (SDL_GetGamepadID(*it) == e.gdevice.which) { SDL_CloseGamepad(*it); menu_pads.erase(it); break; }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START) pad_start_held = true;
                if (menu) {
                    in.pad = true;
                    in.any_press = true;
                    if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START) in.cancel = true;
                    else if (const char* name = SDL_GetGamepadStringForButton(SDL_GamepadButton(e.gbutton.button))) in.pad_name = name;
                    switch (e.gbutton.button) {
                    // (the D-pad: held, with repeat, below)
                    case SDL_GAMEPAD_BUTTON_SOUTH: in.nav.push_back(ui::Nav::Accept); break;
                    case SDL_GAMEPAD_BUTTON_EAST: in.nav.push_back(ui::Nav::Back); break;
                    case SDL_GAMEPAD_BUTTON_START:   // (our course select: only held for the mirror, below)
                        if (!fe.on_game_screen()) in.nav.push_back(mode == PAUSED ? ui::Nav::Back : ui::Nav::Accept);
                        break;
                    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: in.nav.push_back(ui::Nav::PrevPage); break;
                    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: in.nav.push_back(ui::Nav::NextPage); break;
                    default: break;
                    }
                } else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START && board_racing) {
                    open_pause();   // in a race Start has nothing else to do (the specials are on X)
                } else if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START) {
                    start_down = now;
                    start_passing = board_selecting;
                    if (start_passing) { controls.hold_start(true); controls.pulse_start(); }
                }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_UP:
                if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START) pad_start_held = false;
                // a tap of Start is the cabinet's START (held: the pause menu, below;
                // on a select screen, held as long as the button is)
                if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START && controls.start_held()) controls.hold_start(false);
                if (!menu && e.gbutton.button == SDL_GAMEPAD_BUTTON_START && start_down >= 0) {
                    if (!start_passing && now - start_down < START_HOLD_S) controls.pulse_start();
                    start_down = -1;
                    start_passing = false;
                }
                break;
            case SDL_EVENT_TEXT_INPUT:
                if (menu && e.text.text) in.text += e.text.text;
                break;
            case SDL_EVENT_MOUSE_MOTION:
                if (menu) { in.mouse_moved = true; in.mouse_x = e.motion.x * density; in.mouse_y = e.motion.y * density; }
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (menu && e.button.button == SDL_BUTTON_LEFT) {
                    in.mouse_click = true;
                    in.mouse_x = e.button.x * density; in.mouse_y = e.button.y * density;
                }
                break;
            case SDL_EVENT_KEY_DOWN: {
                SDL_Keycode k = e.key.key;
                // keys that work everywhere
                if (!e.key.repeat) {
                    if (k == SDLK_F11 || (k == SDLK_RETURN && (e.key.mod & SDL_KMOD_ALT))) { toggle_fullscreen(); break; }
                    if (k == SDLK_F12) { shot_now = true; break; }
                    if (k == SDLK_F10) { dump_now(); break; }
                    if (k == SDLK_F9) {
                        settings.widescreen = !settings.widescreen;
                        keep_widescreen = false;
                        set_output(pw, ph);
                        save_settings();
                        break;
                    }
                }
                if (!menu) {
                    if (k == SDLK_ESCAPE && !e.key.repeat) {
                        if (no_menu) running = false;   // tests: no menu to go to
                        else open_pause();
                    }
                    break;
                }
                if (k == SDLK_BACKSPACE) in.backspace = true;
                if (!e.key.repeat) {
                    in.any_press = true;
                    if (k == SDLK_ESCAPE) in.cancel = true;
                    else if (k == SDLK_DELETE) in.clear = true;
                    else if (const char* name = SDL_GetKeyName(k); name && *name) in.key_name = name;
                }
                in.pad = false;
                switch (k) {
                case SDLK_UP: case SDLK_W: in.nav.push_back(ui::Nav::Up); break;
                case SDLK_DOWN: case SDLK_S: in.nav.push_back(ui::Nav::Down); break;
                case SDLK_LEFT: case SDLK_A: in.nav.push_back(ui::Nav::Left); break;
                case SDLK_RIGHT: case SDLK_D: in.nav.push_back(ui::Nav::Right); break;
                case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE:
                    if (!e.key.repeat) in.nav.push_back(ui::Nav::Accept);
                    break;
                case SDLK_ESCAPE: case SDLK_BACKSPACE:
                    if (!e.key.repeat) in.nav.push_back(ui::Nav::Back);
                    break;
                case SDLK_Q: case SDLK_PAGEUP: if (!e.key.repeat) in.nav.push_back(ui::Nav::PrevPage); break;
                case SDLK_E: case SDLK_PAGEDOWN: if (!e.key.repeat) in.nav.push_back(ui::Nav::NextPage); break;
                default: break;
                }
                break;
            }
            }
        }
        if (!running) break;
        if (!menu && start_down >= 0 && !start_passing && now - start_down >= START_HOLD_S) open_pause();
        {   // both sticks pressed in, held: the state dump (F10 on a pad; docs/ANDROID.md phase 4)
            bool both = false;
            for (SDL_Gamepad* g : menu_pads) both |= SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_LEFT_STICK) && SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_RIGHT_STICK);
            if (!both) { sticks_down = -1; sticks_fired = false; }
            else if (sticks_down < 0) sticks_down = now;
            else if (!sticks_fired && now - sticks_down >= DUMP_HOLD_S) { sticks_fired = true; dump_now(); }
        }
        {
            std::lock_guard<std::mutex> l(input_mutex);
            controls.racing = board_racing.load();   // the Special action holds START in a race only
            controls.update(keyed, dt);
            force.update(controls.steer_device(), controls.gamepads(), motor_now, mode == GAME);
        }

        // linked play: the lobby's news; the link lost or not started
        if (link_phase == 0 && (fe.page_on() >= 0 || lobby.state != net::Lobby::IDLE)) {   // (Cab603's pages: Link play and its lobby)
            if (fe.page_on() >= 0) lobby.search(opts.link_port, cur_set);
            lobby.step();
            cab::LinkView& v = game_rows.link;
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
                if (lobby.state == net::Lobby::READY && fe.page_on() == cab::Rows::PAGE_LOBBY && !fe.closing()) {   // the host's start reached us: fade, then LinkStart
                    asks.ask = cab::Ask::LinkStart;
                    fe.fade_out(ui::Request::Game);
                }
                break;
            case net::Lobby::FAILED: {
                std::string e = lobby.error.rfind("link: ", 0) == 0 ? lobby.error.substr(6) : lobby.error;
                lobby.state = net::Lobby::IDLE;
                lobby.leave();
                if (!e.empty()) e[0] = char(toupper((unsigned char)e[0]));
                game_rows.notice = e + ".";
                fe.show_page(cab::Rows::PAGE_LINK);
                break;
            }
            default: v.role = 0; break;
            }
        }
        if (link_lost_seen || link_start_failed) {
            std::string why = link_lost_seen ? "The link was lost: another PC left or stopped answering."
                                             : "The race could not start: " + link_fail + ".";
            if (link_lost_seen) { link_phase = 3; restart = true; }
            link_lost_seen = false;
            link_start_failed = false;
            mode = MENU;
            if (audio) SDL_ClearAudioStream(audio);
            SDL_ShowCursor();
            game_rows.notice = why;
            fe.show_page(cab::Rows::PAGE_LINK);
            continue;
        }
        fe.pause_note = link_phase == 2 ? "THE LINKED RACE GOES ON" : "";
        if (fe.editing() != SDL_TextInputActive(win)) {
            if (fe.editing()) SDL_StartTextInput(win);
            else SDL_StopTextInput(win);
        }

        // the game thread loaded the menu's Game: its logo, its window title, its options
        if (switched) {
            switched = false;
            cur_set = board.cfg.set;
            fe.game = cur_set;
            { std::lock_guard<std::mutex> l(arcade_mu); arcade_to_menu(); }
            save_settings();
            load_logo(cur_set);
            prep_add();   // its logo, when missing (a job once a run)
            layout();
            gpu.set_ui_atlas(canvas.atlas().data(), canvas.atlas_w(), canvas.atlas_h());
            SDL_SetWindowTitle(win, window_title(cur_set).c_str());
            set_output(pw, ph);
        }

        // what the Preparer makes (TECHNICAL 16, "One preparing step"): a logo
        // run to its title captured here; the PREPARE screen's rows
        {
            const std::string pc = prep.take_pieces();   // a game's font and title picture, before its logo
            if (!pc.empty() && pc == cur_set) { load_logo(cur_set); layout(); gpu.set_ui_atlas(canvas.atlas().data(), canvas.atlas_w(), canvas.atlas_h()); }
            const std::string lg = take_logo();
            if (menu) title_refresh();
            if (title_sheets_used) { sheet_drawn = ~0ull; title_sheets_used = false; }
            if (!lg.empty()) {
                sheet_drawn = ~0ull;   // the game's sheets sent again with its next frame
                if (lg == cur_set) {
                    load_logo(cur_set);
                    if (have_logo) ui::play_pop(float(settings.volume) / 100.0f);   // the new logo appears: pop
                    layout();
                    gpu.set_ui_atlas(canvas.atlas().data(), canvas.atlas_w(), canvas.atlas_h());
                }
            }
            prep_view(now);
            board_hold = fe.on_prepare();   // the board waits: the makers have the CPU
        }

        if (menu) {
            // ---- the front end
            // the left stick and the D-pad step through the menus (held: with repeat; any pad)
            bool pad_sideways = false;   // a pad's D-pad (or a stick that steps) left / right: the course select's wheel leaves it be
            // our course select: a left stick that steers is read by its place
            // (as the wheel, Daytona's way), not stepped by
            const bool stick_placed = fe.on_game_screen() && controls.steer_on_left_stick();
            {
                bool dirs[4] = {false, false, false, false};
                for (SDL_Gamepad* g : menu_pads) {
                    float ax = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f, ay = SDL_GetGamepadAxis(g, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;
                    if (stick_placed) ax = 0;
                    pad_sideways |= std::abs(ax) > 0.25f || SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_LEFT) || SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
                    dirs[0] |= ay < -0.55f || SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_UP);
                    dirs[1] |= ay > 0.55f || SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
                    dirs[2] |= ax < -0.55f || SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
                    dirs[3] |= ax > 0.55f || SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
                }
                const ui::Nav navs[4] = {ui::Nav::Up, ui::Nav::Down, ui::Nav::Left, ui::Nav::Right};
                for (int d = 0; d < 4; d++) {
                    if (!dirs[d]) { stick_hold[d] = 0; continue; }
                    float before = stick_hold[d];
                    stick_hold[d] += dt;
                    if (before == 0 || (before > 0.4f && int((stick_hold[d] - 0.4f) / 0.11f) != int((before - 0.4f) / 0.11f))
                        || (before <= 0.4f && stick_hold[d] > 0.4f)) {
                        in.nav.push_back(navs[d]);
                        in.pad = true;
                    }
                }
            }
            // a stick or trigger pushed far (for changing the controls)
            for (SDL_Gamepad* g : menu_pads) {
                auto& prev = axis_prev[SDL_GetGamepadID(g)];
                for (int a = 0; a < SDL_GAMEPAD_AXIS_COUNT; a++) {
                    float v = float(SDL_GetGamepadAxis(g, SDL_GamepadAxis(a))) / 32767.0f;
                    const char* name = SDL_GetGamepadStringForAxis(SDL_GamepadAxis(a));
                    bool trigger = a == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || a == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
                    if (name && v > 0.6f && prev[size_t(a)] <= 0.6f) { in.pad_name = std::string(name) + (trigger ? "" : "+"); in.pad = true; }
                    if (name && !trigger && v < -0.6f && prev[size_t(a)] >= -0.6f) { in.pad_name = std::string(name) + "-"; in.pad = true; }
                    prev[size_t(a)] = v;
                }
            }
            // wheels and other joysticks, for changing the controls
            if (fe.capturing()) { std::string j = controls.joystick_moved(); if (!j.empty()) in.pad_name = j; }
            else controls.joystick_moved();   // keeps its record of where they rest
            // our course select: the cabinet's wheel (and a pad's left stick bound
            // to the steering) lights the course at its place, as Daytona's own
            // select reads the wheel (FrontEnd::course_wheel; the maintainer,
            // 2026-12-15); the accelerator picks. A D-pad steps through the
            // menus' own stepping (above), not here too (the maintainer,
            // 2026-12-10: stepping and place together skipped a course)
            if (fe.on_game_screen()) {
                if (!pad_sideways) course_select.course_wheel(controls.wheel_alone());
                if (controls.go_pressed()) in.nav.push_back(ui::Nav::Accept);
                // START (the pad's Start or START's key): held, the next pick is
                // mirrored (Scud's "reverse": START held while the accelerator
                // picks), the cards' maps mirrored at once (no wait: the maintainer,
                // 2026-12-09); START never
                // picks by itself (the maintainer, 2026-12-09: only the accelerator,
                // Enter or A do)
                const bool st = controls.start_on() || pad_start_held;
                course_select.course_start = course_select.course_start_shown = st;
            }
            if (fe.on_roms() && !roms_open) roms_start();   // opened: roms/ (and the zips given) looked in again
            roms_open = fe.on_roms();
            if (fe.on_roms() || roms_job.busy()) {
                if (roms_update()) {   // more games made: the main menu's Game row
                    games.clear();
                    for (auto g : std::initializer_list<std::pair<const char*, const char*>>{{"dayto2pe", "Daytona USA 2"}, {"scudplus", "Scud Race Plus"}})
                        if (have_set(g.first)) games.push_back({g.first, g.second});
                    fe.games = games;
                    prep_add();   // what is made from the new games, now
                    prep_view(now);
                    if (!fe.prep.done && fe.on_roms()) fe.show_prepare(false);
                }
            }
            ui::Request rq = fe.update(dt, in);
            // the main menu's Game: the board starts the other game behind the menu
            auto change_game = [&]() {
                {
                    std::lock_guard<std::mutex> l(arcade_mu);
                    switch_to = fe.game;
                }
                load_logo(fe.game);    // its logo at once (the menu names it already)
                layout();
                gpu.set_ui_atlas(canvas.atlas().data(), canvas.atlas_w(), canvas.atlas_h());
                restart = true;
            };
            if (arcade_restart && !fe.on_arcade_screen()) { arcade_restart = false; if (!played) restart = true; }
            switch (rq) {
            case ui::Request::Play: enter_game(); break;
            case ui::Request::Resume: enter_game(); break;
            case ui::Request::Game:   // Cab603's own (games/cab_asks.h)
                switch (asks.take()) {
                case cab::Ask::CourseChosen:
                    printf("our course select: Scud Race's %d%s\n", course_select.course, course_select.course_mirror ? ", mirrored" : "");
                    scud_packs.want(course_select.course);   // made first if missing: the race waits for it (below)
                    scud_waiting = course_select.course;
                    break;
                case cab::Ask::ScudAccept:           // the Courses pop-up's OK (Daytona USA 2 + Scud): Scud's courses made now
                    scud_courses = scud_course_dev < 0 && have_set("scudplus");
                    save_settings();
                    if (fe.game != cur_set) change_game();   // chosen with Scud Race Plus's board running
                    want_scud_courses();
                    prep_view(now);
                    if (!fe.prep.done) fe.show_prepare(false);
                    break;
                case cab::Ask::LinkHost: lobby.host(opts.link_port, cur_set); break;   // a failure shows on the next frame
                case cab::Ask::LinkJoin:
                    lobby.join(game_rows.join_address, game_rows.join_port > 0 ? game_rows.join_port : opts.link_port, cur_set);
                    save_settings();   // the address typed
                    break;
                case cab::Ask::LinkLeave: lobby.leave(); break;
                case cab::Ask::LinkStart:
                    if ((lobby.state == net::Lobby::HOSTING && lobby.joined() >= 2) || lobby.state == net::Lobby::READY) {
                        link_host = lobby.state == net::Lobby::HOSTING;
                        lobby.handed_over();
                        link_phase = 1;
                        restart = true;   // the board powers on again, linked
                        enter_game();
                    } else {
                        lobby.leave();
                        game_rows.notice = "The race could not start: the other PCs left.";
                        fe.show_page(cab::Rows::PAGE_LINK);
                    }
                    break;
                case cab::Ask::None: break;
                }
                break;
            case ui::Request::QuitToMenu:
                if (link_phase == 2) link_phase = 3;   // the others see the link lost
                restart = true;   // the board starts again behind the menu
                mode = MENU;
                fe.show_main();
                break;
            case ui::Request::Quit: running = false; break;
            case ui::Request::PrepareLeft: break;   // the jobs go on in the background
            case ui::Request::SettingsChanged:
                if (settings.fullscreen != stored.fullscreen) keep_fullscreen = false;
                if (settings.widescreen != stored.widescreen) keep_widescreen = false;
                if (bool(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) != settings.fullscreen) SDL_SetWindowFullscreen(win, settings.fullscreen);
                set_output(pw, ph);
                layout();   // the resolution may have changed the menus' size
                apply_volume();
                menu_tune = opts.menu_music;
                menu_tune_scud = opts.scud_menu_music;
                apply_mix();
                scud_courses = scud_course_dev < 0 && opts.scud_courses && have_set("scudplus");
                scud_rolling = opts.scud_rolling;
                if (scud_courses) want_scud_courses();
                save_settings();
                break;
            case ui::Request::ArcadeChanged:
                {
                    std::lock_guard<std::mutex> l(arcade_mu);
                    arcade = opts.game;
                    arcade_known = opts.game_known;
                    scud_arcade = opts.scud;
                    scud_known = opts.scud_known;
                }
                save_settings();
                // not yet played since it started: the board starts again with them behind the menu
                if (mode == MENU && !played) arcade_restart = true;
                break;
            case ui::Request::ControlsChanged:
                controls.rebind(settings);
                force.set(settings.force_strength, settings.pad_rumble, settings.force_reverse);
                save_settings();
                break;
            case ui::Request::GameChanged:
                save_settings();
                scud_courses = scud_course_dev < 0 && opts.scud_courses && have_set("scudplus");   // Daytona USA 2 + Scud
                if (scud_courses) want_scud_courses();
                change_game();
                break;
            case ui::Request::RomsChoose: roms_choose(); break;
            case ui::Request::RomsLook: roms_start(); break;
            case ui::Request::DriverInstall:
#ifdef __ANDROID__
                driver_choose();
#endif
                break;
            case ui::Request::DriverRemove:
#ifdef __ANDROID__
                if (plat::gpu_driver::Driver d; plat::gpu_driver::find(drivers_root, settings.gpu_driver, d)) {
                    const bool ok = plat::gpu_driver::remove(drivers_root, d.dir);
                    fe.drivers.status = ok ? "Removed: " + d.label() + "." + (driver_used == d.label() ? " The phone's own driver from the next start." : "")
                                           : "Not removed: " + d.label() + ".";
                }
                settings.gpu_driver.clear();
                save_settings();
                drivers_view();
#endif
                break;
            case ui::Request::None: break;
            }
            if (!running) break;
            if (mode == GAME) continue;   // the game takes over from the next frame

            canvas.begin(float(now));
            {   // where the arcade's 496x384 lies (our course select draws at its pixels)
                float ax, ay, aw, ah;
                gpu.game_area(ax, ay, aw, ah);
                canvas.game_area = {ax, ay, ah / 384.0f};
            }
            fe.draw(canvas, float(now), mode == PAUSED || select_over);
            if (!select_over) {
                {
                    // paused: the game's last picture under the menu
                    std::lock_guard<std::mutex> l(sheet_mutex);
                    const Published& f = slots[slot_use];
                    if (mode == PAUSED && f.scene) {
                        bool changed = sheet_version != sheet_drawn;
                        sheet_drawn = sheet_version;
                        gpu.set_layers(below.data(), above.data(), int(below.size() / 384));
                        gpu.draw(f.scene.get(), sheet0.data(), sheet1.data(), changed, &canvas.frame());
                    } else {
                        gpu.draw(nullptr, nullptr, &canvas.frame());
                    }
                }
                ui_shot(now);
                gpu.present();
                continue;
            }
            // our course select: drawn over Daytona's own, which the board runs on under it (below)
        }

        // ---- the game: the newest finished frame; none new: nothing to draw yet
        bool fresh = false;
        {
            std::lock_guard<std::mutex> l(slot_mutex);
            if (slot_new) { std::swap(slot_use, slot_ready); slot_new = false; fresh = true; }
        }
        // smoothing: draw at every refresh (the present waits for it), the
        // 3D moved between the last two scenes; the 2D only when new
        static const bool no_smooth_env = getenv("M3_NO_SMOOTH") != nullptr;   // debug; read once (never getenv per picture)
        const bool smooth = settings.smooth && !unthrottled && !no_smooth_env;
        const bool between = smooth && sm[1] && sm[2] && slots[slot_use].scene == sm[2];
        static int layers_w_drawn = 0;
        if (!fresh && !shot_now && !(between && layers_w_drawn == gpu.layer_width())) { SDL_DelayPrecise(1000000); continue; }
        game_secs += dt;
        presents++;
        {   // the slow-play report, picture thread: pictures under half the board's rate over a 5 s stretch
            static double w_start = -1, w_tiles = 0, w_gpu = 0;
            static uint64_t w_presents = 0, w_frames = 0;
            const double tn = clock_s();
            if (mode == GAME) {
                if (w_start < 0) { w_start = tn; w_tiles = t_tiles; w_gpu = t_gpu; w_presents = presents; w_frames = frames_run; }
                else if (tn - w_start >= 5) {
                    const double pics = double(presents - w_presents) / (tn - w_start);
                    if (pics < m3::Model3::FRAME_HZ / 2 && !unthrottled) {
                        const double n = std::max<double>(1, double(presents - w_presents));
                        char line[300];
                        snprintf(line, sizeof line, "%s slow pictures: %.1f a second over %.1f s (the board %.1f frames a second); tile layers %.1f ms, renderer %.1f ms a picture",
                                 slow_stamp().c_str(), pics, tn - w_start, double(frames_run - w_frames) / (tn - w_start),
                                 (t_tiles - w_tiles) / n * 1e3, (t_gpu - w_gpu) / n * 1e3);
                        slow_note(line);
                    }
                    w_start = -1;
                }
            } else w_start = -1;
        }
        const Published& f = slots[slot_use];
        if (fresh) {
            if (f.frame < sm_frame) for (auto& p : sm) p.reset();   // the board started again
            sm_frame = f.frame;
            if (f.scene != sm[2]) {
                sm[0] = std::move(sm[1]); sm[1] = std::move(sm[2]); sm[2] = f.scene;
                sm_t[0] = sm_t[1]; sm_t[1] = sm_t[2]; sm_t[2] = f.time;
            }
        }
        double ta = clock_s();
        const auto& rs = gpu.output();
        (void)rs;
        int layer_w = gpu.layer_width();
        // our course select: the lit course's photo behind Daytona's select
        // (its checker and turning car hidden), changed with the lit card
        static int photo_drawn = -1;
        const int photo = select_over && size_t(course_select.course) < 5 && !course_photo[course_select.course].empty() ? course_select.course : -1;
        if (fresh || shot_now || layer_w != layers_w_drawn || photo != photo_drawn) {
            below.assign(size_t(layer_w) * 384, 0);
            above.assign(size_t(layer_w) * 384, 0);
            m3::TileSrc src = f.tiles.src();
            m3::TileGen::draw(src, false, below.data(), layer_w);
            if (const m3::RaceExtras* rs = f.scene ? m3::race_extras(std::as_const(*f.scene)) : nullptr; rs && rs->pack) m3::draw_sky(*rs->pack, rs->sky_x, below.data(), layer_w);   // SB's sky (the pack's)
            if (photo >= 0) {   // where the layers leave it clear; wide: scaled to the width, cropped top and bottom
                const uint32_t* ph = course_photo[photo].data();
                const int W = m3::TileGen::W, H = m3::TileGen::H;
                for (int y = 0; y < H; y++) {
                    const int sy = std::clamp(H / 2 + (y - H / 2) * W / layer_w, 0, H - 1);
                    uint32_t* row = below.data() + size_t(y) * size_t(layer_w);
                    for (int x = 0; x < layer_w; x++)
                        if (!(row[x] >> 24)) row[x] = ph[size_t(sy) * size_t(W) + size_t(std::min(x * W / layer_w, W - 1))] | 0xff000000u;
                }
            }
            photo_drawn = photo;
            uint8_t moving[384] = {};
            m3::TileGen::draw(src, true, above.data(), layer_w, moving);
            if (f.map_badge >= 0) {   // Scud's map over Daytona's badge (128 -> 40, a box filter)
                std::lock_guard<std::mutex> lm(course_map_mutex);
                const std::vector<uint32_t>& mp = course_map[f.map_badge >> 1];
                const int x0 = 376 + (layer_w - m3::TileGen::W) / 2, y0 = 16;
                if (!mp.empty())
                    for (int y = 0; y < 40; y++)
                        for (int x = 0; x < 40; x++) {
                            const int sx0 = x * 128 / 40, sx1 = (x + 1) * 128 / 40, sy0 = y * 128 / 40, sy1 = (y + 1) * 128 / 40;
                            unsigned r = 0, g = 0, b = 0, n = 0;
                            for (int sy = sy0; sy < sy1; sy++)
                                for (int sx = sx0; sx < sx1; sx++) {
                                    const uint32_t c = mp[size_t(sy) * 128 + size_t(f.map_badge & 1 ? 127 - sx : sx)];
                                    r += c & 255; g += c >> 8 & 255; b += c >> 16 & 255; n++;
                                }
                            above[size_t(y0 + y) * size_t(layer_w) + size_t(x0 + x)] = 0xff000000u | (b / n) << 16 | (g / n) << 8 | (r / n);
                        }
            }
            static std::vector<uint32_t> overlay;   // SB's bowling: ours, spread apart from the game's banners
            if (f.bowling.shown()) {
                overlay.assign(size_t(layer_w) * 384, 0);
                m3::bowling::draw_hud(f.bowling, overlay.data(), layer_w);
            }
            gpu.set_layers(below.data(), above.data(), layer_w, moving, f.bowling.shown() ? overlay.data() : nullptr);
            layers_w_drawn = layer_w;
        }
        double tb = clock_s();
        t_tiles += tb - ta;
        // the picture shown is the moment a frame before now, between the
        // two scenes that arrived either side of it (by their arrival
        // times: measured, they give steadier motion than the arcade's
        // clock, which the board can run behind)
        const m3::Scene* shown = f.scene.get();
        if (smooth && sm[1] && sm[2] && f.scene == sm[2]) {
            const double target = clock_s() - frame_s;
            int k = sm[0] && target < sm_t[1] ? 0 : 1;   // the pair sm[k], sm[k + 1]
            double span = sm_t[k + 1] - sm_t[k];
            double t = span > 0 ? (target - sm_t[k]) / span : 1.0;
            static const bool print_smooth_t = getenv("M3_PRINT_SMOOTH_T") != nullptr;   // debug
            if (print_smooth_t) fprintf(stderr, "frame %llu fresh %d pair %d span %.4f t %.3f\n", (unsigned long long)f.frame, int(fresh), k, span, t);   // debug
            if (t <= 0.0) shown = sm[k].get();
            else if (t < 0.999 && span < 3 * frame_s && m3::scene_between(*sm[k], *sm[k + 1], float(t), sm_out)) { shown = &sm_out; smooth_draws++; }
            else shown = sm[k + 1].get();
        }
        const m3::UiFrame* overlay = nullptr;
        fps_frames++;
        Uint64 tn = SDL_GetPerformanceCounter();
        if (tn - fps_t > freq / 2) {
            fps_shown = float(double(fps_frames) * double(freq) / double(tn - fps_t));
            fps_t = tn; fps_frames = 0;
        }
        const bool note_on = now < note_until;
        if (select_over) overlay = &canvas.frame();   // our course select (drawn above)
        else if (settings.show_fps || note_on) {
            canvas.begin(float(now));
            float s = canvas.s(), y = 20 * s;
            auto pill = [&](const char* b) {   // a line in the top right corner
                float tw = canvas.measure(ui::SMALL, b);
                float x = canvas.W() - tw - 44 * s;
                canvas.rect(x - 16 * s, y, tw + 32 * s, 36 * s, ui::Color(0.02f, 0.04f, 0.08f, 0.6f), 18 * s);
                canvas.text(ui::SMALL, x, y + (36 * s - canvas.line_h(ui::SMALL)) * 0.5f, b, ui::Color(1, 1, 1, 0.85f));
                y += 48 * s;
            };
            if (settings.show_fps) {
                char b[32];
                snprintf(b, sizeof b, "%.0f fps", double(fps_shown));
                pill(b);
            }
            if (note_on) pill(corner_note.c_str());
            overlay = &canvas.frame();
        }
        {
            std::lock_guard<std::mutex> l(sheet_mutex);
            bool changed = sheet_version != sheet_drawn;
            sheet_drawn = sheet_version;
            static const m3::Scene empty_scene;
            // sheet pages 2-3: the newest scene's pack (a Scud course's), else the dome's
            const m3::RaceExtras* rs = f.scene ? m3::race_extras(std::as_const(*f.scene)) : nullptr;
            const m3::DomePack* want_sheets = rs && rs->pack ? rs->pack : dome_ready ? &dome : nullptr;
            if (want_sheets && want_sheets != sheets_given) {
                gpu.graft_sheet[0] = want_sheets->mem.texture_ram[0].data();
                gpu.graft_sheet[1] = want_sheets->mem.texture_ram[1].data();
                gpu.graft_dirty = true;
                sheets_given = want_sheets;
                sheets_hold = rs ? rs->pack_hold : nullptr;   // the renderer may read the sheets again (kept alive)
            }
            gpu.draw(shown ? shown : &empty_scene, sheet0.data(), sheet1.data(), changed, overlay);
        }

        bool shot_frame = false;
        for (uint64_t fr : shot_at) if (fr > last_shot_frame && fr <= f.frame) shot_frame = true;
        if (shot_now || shot_frame) {
            last_shot_frame = f.frame;
            std::string dir = !dump_pic_dir.empty() ? dump_pic_dir : shot_dir.empty() ? save + "/shots" : shot_dir;
            plat::make_dir(dir);
            std::vector<uint32_t> px;
            gpu.read_back(px);
            char name[64];
            snprintf(name, sizeof name, "/f%06llu.png", (unsigned long long)f.frame);
            std::string path = dump_pic_dir.empty() ? dir + name : dir + "/picture.png";
            if (!dump_pic_dir.empty()) note_until = clock_s() + 4;   // the dump's note after its picture
            dump_pic_dir.clear();
            if (write_png(path.c_str(), px.data(), rs.width, rs.height)) printf("picture: %s\n", path.c_str());
            shot_now = false;
        }
        ui_shot(now);
        gpu.present();
        t_gpu += clock_s() - tb;
        {   // M3_PICTURE_MS=N: at most a picture every N ms (a test switch: the board's speed against the picture thread's load)
            static const double gap = getenv("M3_PICTURE_MS") ? atof(getenv("M3_PICTURE_MS")) / 1e3 : 0;
            static double last = 0;
            const double t = clock_s();
            if (gap > 0 && t - last < gap) SDL_DelayPrecise(Uint64((gap - (t - last)) * 1e9));
            last = clock_s();
        }
    }
    running = false;
    game.join();
    if (scene_thread.joinable()) {
        { std::lock_guard<std::mutex> l(scene_mu); scene_stop = true; }
        scene_cv.notify_all();
        scene_thread.join();
    }
    if (dome_thread.joinable()) dome_thread.detach();   // still making the pack: it stops with the program (a .tmp file left)
    printf("time: game thread: board %.1f s, 3D scene %.1f s, hand-over %.1f s; picture thread: tile layers %.1f s, renderer %.1f s; "
           "%llu pictures, texture sheets changed %llu times\n",
           t_board, t_scene, t_publish, t_tiles, t_gpu, (unsigned long long)presents, (unsigned long long)sheet_version);
    if (!scene_inline)
        printf("scene thread: building %.1f s; the game thread's copies %.1f MB (in its 3D scene time), %llu scenes replaced before they were built\n",
               t_build, double(copy_bytes) / 1048576.0, (unsigned long long)scenes_dropped);
    printf("motion smoothing: %llu pictures drawn between the board's\n", (unsigned long long)smooth_draws);
    const uint64_t nf = frames_run;
    if (!unthrottled) printf("time dropped for running slow: %.2f s; frames run late: %llu\n", dropped_s, (unsigned long long)behind_frames);
    printf("%llu game frames in %.1f s (%.1f%% of arcade speed); %.1f s shown\n", (unsigned long long)nf, clock_s(),
           100.0 * double(nf) / (std::max(clock_s(), 1e-6) * m3::Model3::FRAME_HZ), game_secs);
    if (link_phase == 0) board.save_nvram(game_save(board.cfg.set));   // linked, the EEPROM is the link's: the player's own stays saved
    save_settings();
    board.jit.reset();   // its worker threads stop and the blocks cache is written
    if (audio) SDL_DestroyAudioStream(audio);
    if (audio_wav)
        if (FILE* w = fopen(audio_wav, "wb")) {
            uint32_t bytes = uint32_t(audio_sent.size() * 2), rate = 44100;
            auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, w); };
            auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, w); };
            fwrite("RIFF", 1, 4, w); u32(36 + bytes); fwrite("WAVEfmt ", 1, 8, w); u32(16); u16(1); u16(2);
            u32(rate); u32(rate * 4); u16(4); u16(16); fwrite("data", 1, 4, w); u32(bytes);
            fwrite(audio_sent.data(), 2, audio_sent.size(), w);
            fclose(w);
        }
    force.close();
    for (SDL_Gamepad* g : menu_pads) SDL_CloseGamepad(g);
    gpu.shutdown();
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
