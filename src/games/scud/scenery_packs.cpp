#include "scenery_packs.h"
#include "../../core/platform/threads.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace m3 {

SceneryPacks::~SceneryPacks() {
    {
        std::lock_guard<std::mutex> l(m_);
        stop_ = true;
    }
    cv_.notify_all();
    // a pack being made cannot be stopped half way: the worker is left to
    // end with the program (a .tmp file left, made again next time)
    for (auto& w : workers_) if (w.joinable()) w.detach();
    if (loader_.joinable()) loader_.detach();
}

bool SceneryPacks::made(int n) {
    const bool f = DomePack::current(scud_scenery_path(n));   // an older version's pack is made again
    if (state_[n] == UNKNOWN || state_[n] == MISSING) state_[n] = f ? MADE : MISSING;
    return f;
}

int SceneryPacks::makers() {
    // each maker is a board with its recompiler's threads (~0.5 GB): one per 4 hardware
    // threads, and one per 2 GB of memory past the first 4 (a 4 GB phone: one; two at once
    // there, beside the app compiling its kept code, got it killed: TECHNICAL 17
    // "Scud's packs on a 4 GB phone, two at once") (tests: M3_PACK_MAKERS=N, 1-4)
    static const int n = [] {
        if (const char* e = getenv("M3_PACK_MAKERS")) return std::clamp(atoi(e), 1, 4);
        const int by_threads = int(std::thread::hardware_concurrency()) / 4;
        const int64_t gb = (plat::physical_memory() + (256 << 20)) >> 30;   // a "4 GB" phone reports a little less
        const int by_memory = gb > 0 ? int((gb - 4) / 2) : 3;
        return std::clamp(std::min(by_threads, by_memory), 1, 3);
    }();
    return n;
}

bool SceneryPacks::any_missing() {
    std::lock_guard<std::mutex> l(m_);
    for (int n = 0; n < COURSES; n++)
        if (state_[n] != FAILED && !made(n)) return true;
    return false;
}

void SceneryPacks::start() {   // with m_ held
    if (workers_.empty())
        for (int i = 0; i < makers(); i++) workers_.emplace_back([this]() { plat::name_thread("pack maker"); run(); });
    if (!loader_.joinable()) loader_ = std::thread([this]() { plat::name_thread("pack loader"); run_loads(); });
}

void SceneryPacks::want(int n) {
    if (n < 0 || n >= COURSES) return;
    {
        std::lock_guard<std::mutex> l(m_);
        wanted_ = n;
        start();
    }
    cv_.notify_all();
}

void SceneryPacks::make_missing() {
    {
        std::lock_guard<std::mutex> l(m_);
        for (int n = 0; n < COURSES; n++)
            if (!made(n) && state_[n] != FAILED) to_make_.push_back(n);
        if (to_make_.empty()) return;
        start();
    }
    cv_.notify_all();
}

std::shared_ptr<const DomePack> SceneryPacks::pack(int n) const {
    std::lock_guard<std::mutex> l(m_);
    return loaded_n_ == n ? loaded_ : nullptr;
}

void SceneryPacks::run() {
    std::unique_lock<std::mutex> l(m_);
    auto wanted_missing = [&] { return wanted_ >= 0 && state_[wanted_] != FAILED && state_[wanted_] != MAKING && !made(wanted_); };
    for (;;) {
        cv_.wait(l, [&] { return stop_ || wanted_missing() || !to_make_.empty(); });
        if (stop_) return;
        int n;
        if (wanted_missing()) n = wanted_;   // the one to be raced first
        else { n = to_make_.front(); to_make_.pop_front(); }
        if (state_[n] == MAKING || state_[n] == FAILED || made(n)) continue;   // another maker has it
        state_[n] = MAKING;
        progress_[n] = 0;
        l.unlock();
        std::string e;
        printf("Scud course %d's scenery: making it (about a minute, once)\n", n);
        const bool ok = make_scenery_pack(data_, scud_course_source(n), scud_scenery_path(n), e,
                                          [this, n](float p) { progress_[n] = p; });
        if (!ok) fprintf(stderr, "Scud course %d's scenery: %s\n", n, e.c_str());
        l.lock();
        state_[n] = ok ? MADE : FAILED;
        cv_.notify_all();   // the loader: it may be the wanted one
    }
}

void SceneryPacks::run_loads() {
    std::unique_lock<std::mutex> l(m_);
    for (;;) {
        cv_.wait(l, [&] { return stop_ || (wanted_ >= 0 && wanted_ != loaded_n_ && state_[wanted_] != FAILED && state_[wanted_] != MAKING && made(wanted_)); });
        if (stop_) return;
        const int n = wanted_;
        l.unlock();
        std::string e;
        auto p = std::make_shared<DomePack>();
        if (!p->load(scud_scenery_path(n), data_ + "/vrom.bin", e)) {
            fprintf(stderr, "Scud course %d's scenery: %s\n", n, e.c_str());
            p.reset();
        } else { p->map_node = scud_map_node(n); p->own_light = true; }   // Scud's HUD map and lighting in place of PE's
        l.lock();
        if (p) {
            loaded_ = p;
            loaded_n_ = n;
            printf("Scud course %d's scenery: loaded\n", n);
        } else {
            state_[n] = FAILED;
            if (wanted_ == n) wanted_ = -1;   // not tried again in a loop
        }
        cv_.notify_all();
    }
}

} // namespace m3
