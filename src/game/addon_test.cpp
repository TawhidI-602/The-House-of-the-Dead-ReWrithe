// (testing) the add-on page driven by a script (addon_test.h).
#include "game/addon_test.h"

#include "game/launcher.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace hotd::game {

namespace {

constexpr int kW = 960, kH = 600;
using Box = Launcher::LayoutBox;

// the button with this action, where it is drawn now, pressed and released; false: not on the page (or greyed)
bool press(Launcher& m, int action)
{
    for (const Box& b : m.layout(kW, kH))
        if (b.kind == Box::Hit && b.action == action) {
            SDL_Event e{};
            e.type = SDL_EVENT_MOUSE_MOTION;
            e.motion.x = float(b.x0 + b.x1) / 2, e.motion.y = float(b.y0 + b.y1) / 2;
            m.handle(e, nullptr);
            e = {};
            e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
            e.button.button = SDL_BUTTON_LEFT;
            e.button.x = float(b.x0 + b.x1) / 2, e.button.y = float(b.y0 + b.y1) / 2;
            m.handle(e, nullptr);
            e.type = SDL_EVENT_MOUSE_BUTTON_UP;
            m.handle(e, nullptr);
            return true;
        }
    return false;
}

std::string pageText(Launcher& m)
{
    std::string out;
    for (const Box& b : m.layout(kW, kH))
        if (b.kind == Box::Text && !b.text.empty()) out += b.text + " / ";
    return out;
}

int action(const std::string& name)
{
    return name == "build" ? kAddonBuild : name == "cancel" ? kAddonCancel : name == "remove" ? kAddonRemove
         : name == "back" ? kAddonBack : name == "yes" ? kAddonYes : name == "no" ? kAddonNo
         : name == "play" ? kAddonPlay : name == "beside" ? kAddonBeside : 0;
}

bool busy(Launcher& m)
{
    hotd2::PackJob* j = m.addon.job();
    return j && (j->phase() == hotd2::JobPhase::Checking || j->phase() == hotd2::JobPhase::Building);
}

const char* phaseName(hotd2::JobPhase p)
{
    constexpr const char* k[] = {"empty", "checking", "unusable", "ready", "building", "built", "failed", "cancelled"};
    return k[int(p)];
}

// the progress as the player reads it: a line when the percent or the step's words change
void waitFor(Launcher& m, double until)
{
    std::string last;
    int draws = 0;
    float high = 0;
    bool back = false;
    const auto t0 = std::chrono::steady_clock::now();
    while (busy(m)) {
        hotd2::PackJob* j = m.addon.job();
        const float f = j->fraction();
        if (j->phase() == hotd2::JobPhase::Building) {
            back = back || f < high - 1e-6f;
            high = std::max(high, f);
            std::string shown = pageText(m);
            const size_t at = shown.find('%');
            shown = at == std::string::npos ? shown.substr(0, 0) : shown.substr(shown.rfind(" / ", at) == std::string::npos ? 0 : shown.rfind(" / ", at) + 3, 90);
            ++draws;
            if (shown != last) std::printf("ADDON progress %.1f s: %s (%s)\n",
                                           std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), shown.c_str(), j->step().c_str());
            last = shown;
        }
        std::fflush(stdout);
        if (until < 1.0 && j->phase() == hotd2::JobPhase::Building && f >= until) break;
        SDL_Delay(100);
    }
    if (draws) std::printf("ADDON progress: %d looks, highest %.3f, %s\n", draws, double(high), back ? "WENT BACK" : "never back");
    std::printf("ADDON waited %.1f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
}

} // namespace

int runAddonPageScript(Launcher& m, const std::string& file)
{
    std::ifstream in(std::filesystem::path(std::u8string(file.begin(), file.end())));
    if (!in) return std::printf("ADDON cannot read the script %s\n", file.c_str()), 2;
    int failed = 0;
    for (std::string l; std::getline(in, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.empty() || l[0] == '#') continue;
        const size_t sp = l.find(' ');
        const std::string cmd = l.substr(0, sp), arg = sp == std::string::npos ? std::string() : l.substr(sp + 1);
        bool ok = true;
        if (cmd == "check") ok = m.testCheck();
        else if (cmd == "free") m.addon.testFreeBytes = std::strtoull(arg.c_str(), nullptr, 10) << 20;
        else if (cmd == "open") {
            m.mode = Launcher::Mode::Repair, m.setPage(Launcher::kFiles);
            ok = press(m, kAddonOpen) && m.addon.isOpen();
        } else if (cmd == "drop") {
            SDL_Event e{};
            e.type = SDL_EVENT_DROP_FILE;
            e.drop.data = arg.c_str();
            m.handle(e, nullptr);
        } else if (cmd == "key") {
            SDL_Event e{};
            e.type = SDL_EVENT_KEY_DOWN;
            e.key.key = arg == "esc" ? SDLK_ESCAPE : SDLK_RETURN;
            m.handle(e, nullptr);
        } else if (cmd == "click") {
            ok = action(arg) != 0 && press(m, action(arg));
        } else if (cmd == "wait") waitFor(m, 2.0);
        else if (cmd == "waitfrac") waitFor(m, std::strtod(arg.c_str(), nullptr));
        else if (cmd == "shot") m.layout(kW, kH, arg);
        else if (cmd == "text") std::printf("ADDON text: %s\n", pageText(m).c_str());
        else ok = false;
        hotd2::PackJob* j = m.addon.job();
        std::printf("ADDON %s %s: %s; open %d, phase %s, pack %d\n", cmd.c_str(), arg.c_str(), ok ? "ok" : "NOT DONE", m.addon.isOpen() ? 1 : 0,
                    j ? phaseName(j->phase()) : "-", j ? int(j->pack()) : -1);
        std::fflush(stdout);
        failed += !ok;
    }
    return failed ? 1 : 0;
}

} // namespace hotd::game
