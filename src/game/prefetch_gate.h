// v150fix (B6, QA 2026-12-21: "chapter 1's world: preparing ahead" 18 times in 25 s while the user's log was in the
// settings pages): the menu's view prefetch (main.cpp ViewPrefetch) restarted the whole Chapter 1 load on a worker at
// every change of its settings key (Models, Blood Color and its custom red / green / blue bars, Mixed's rows). Now:
// the menu's first key at once; a changed key never while a settings page is open (the player is still choosing), and
// otherwise only once it has stayed the same for kSettleMs. A whole visit to the settings pages is one load, with the
// settings the player leaves with.
#pragma once

#include <cstdint>
#include <string>

namespace hotd::game {

struct PrefetchGate {
    static constexpr uint64_t kSettleMs = 2000;
    std::string want;    // the key last seen
    uint64_t since = 0;  // when it was first seen (ms)
    bool seen = false;
    // true: start (or keep) the prefetch for `key` now. editing: a settings page is open
    bool ready(const std::string& key, uint64_t nowMs, bool editing)
    {
        if (!seen) {
            want = key, since = nowMs, seen = true;
            return true;
        }
        if (key != want)
            want = key, since = nowMs;
        return !editing && nowMs - since >= kSettleMs;
    }
};

} // namespace hotd::game
