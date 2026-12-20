// Scud Race Plus courses' scenery packs in the window (stage 11 B,
// TECHNICAL.md 15): the pack of the Scud course raced in Daytona 2's
// BEGINNER slot, loaded on a thread of its own while the car select runs,
// and the packs not made yet made in the background from the player's
// scudplus ROMs (~45 s each, once; cache/scudplus/sceneryN.bin).
// One pack is held loaded at a time (each ~150 MB with Scud's VROM); a pack
// given to a scene is kept alive by the scene's shared pointer until no
// scene shows it.
#pragma once
#include "../daytona/dome.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace m3 {

class SceneryPacks {
public:
    static constexpr int COURSES = 5;
    enum State : int { UNKNOWN, MISSING, MAKING, MADE, FAILED };

    // scud_data: the player's data/scudplus (crom.bin, vrom.bin, ...)
    explicit SceneryPacks(std::string scud_data) : data_(std::move(scud_data)) {}
    ~SceneryPacks();   // the worker detached if still making (it stops with the program)

    // course n is to be raced: its pack loaded (made first when missing,
    // before any other making)
    void want(int n);
    // every pack not made yet is made in the background, makers() at a time
    void make_missing();
    // packs made at once: 1 on 4 hardware threads, up to 3 with 12 or more
    static int makers();
    // a pack still to be made (missing, waiting or being made)
    bool any_missing();
    // the loaded pack of course n, or null while loading / making / failed
    std::shared_ptr<const DomePack> pack(int n) const;
    State state(int n) const { return n >= 0 && n < COURSES ? State(state_[n].load()) : FAILED; }
    float progress(int n) const { return n >= 0 && n < COURSES ? progress_[n].load() : 0.0f; }   // making, 0..1

private:
    void start();
    void run();          // a maker: one pack at a time (makers() of them)
    void run_loads();    // loading the wanted pack once it is made (never behind another's making)
    bool made(int n);   // the pack file is there
    std::string data_;
    mutable std::mutex m_;
    std::condition_variable cv_;
    std::vector<std::thread> workers_;
    std::thread loader_;
    bool stop_ = false;
    int wanted_ = -1;               // the course whose pack is to be loaded
    std::deque<int> to_make_;       // background making, in order
    int loaded_n_ = -1;
    std::shared_ptr<const DomePack> loaded_;
    std::atomic<int> state_[COURSES] = {};
    std::atomic<float> progress_[COURSES] = {};
};

} // namespace m3
