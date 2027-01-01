// Light gun feedback over a COM port (game/gun_feedback.h). The RS3 Reaper: 115200 8N1, two letters a command: ZS the host
// drives the gun, ZX the gun drives itself; Z1-Z5 one kick and the side LEDs (Z5 the last round), Z0 the slide locked back,
// Z6 the slide home and the LEDs full, ZZ the rumble motor once; ID is answered with id=1..4.
#include "game/gun_feedback.h"

#include "game/launcher.h"
#include "game/runtime.h"

#include <SDL3/SDL_log.h>
#include <algorithm>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <setupapi.h>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>
#endif

namespace hotd::game {
namespace gunfb {

void Plan::post(unsigned events, int ledNow)
{
    if (events & Reload)
        pending &= ~unsigned(Shot | Empty);   // what was left of the old magazine is over
    pending |= events;
    if (events & Shot)
        led = ledNow;
}

const char* Plan::next(double now, double& wait)
{
    static const char* const kShot[6] = {"Z1", "Z1", "Z2", "Z3", "Z4", "Z5"};
    wait = -1;
    if (pending == 0)
        return nullptr;
    if (now - lastSent < kGapMs) {
        wait = kGapMs - (now - lastSent);
        return nullptr;
    }
    const char* c = nullptr;
    if (pending & Reload) {
        pending &= ~unsigned(Reload);
        c = "Z6";
    } else if (pending & Shot) {
        pending &= ~unsigned(Shot);
        lastShot = now;
        c = kShot[std::clamp(led, 1, 5)];
    } else if (pending & Hit) {
        pending &= ~unsigned(Hit);
        c = "ZZ";
    } else if (now - lastShot < kLockMs) {
        wait = kLockMs - (now - lastShot);
        return nullptr;
    } else {
        pending &= ~unsigned(Empty);
        c = "Z0";
    }
    lastSent = now;
    wait = 0;
    return c;
}

int ledStep(int left, int size)
{
    if (left <= 0) return 5;
    if (size < 2) return 1;
    const int used = std::max(1, size - left);
    return std::min(4, 1 + (used - 1) * 4 / (size - 1));
}

unsigned Watch::step(uint32_t shotsNow, int roundsNow, int livesNow, int size, bool playing, int& led)
{
    unsigned e = 0;
    led = 1;
    if (playing && !seen) {
        e = Reload;                    // the play begins: the slide home, the LEDs full
    } else if (playing) {
        const bool fired = shotsNow != shots;
        if (roundsNow > rounds)
            e |= Reload;
        if (fired) {
            // (Infinite Ammo: the rounds stay as they are and so do the LEDs)
            led = roundsNow < rounds || roundsNow == 0 ? ledStep(roundsNow, size) : 1;
            if (!(e & Reload)) e |= Shot | (roundsNow == 0 ? unsigned(Empty) : 0u);
            else e = Shot;             // the last round fired and the magazine full again in one step (Auto Reload)
        }
        if (livesNow < lives)
            e |= Hit;
    }
    seen = playing;
    shots = shotsNow, rounds = roundsNow, lives = livesNow;
    return e;
}

int reaperNumber(const std::string& usb)
{
    static const char kId[] = "VID_0483&PID_575";
    std::string u = usb;
    for (char& c : u)
        if (c >= 'a' && c <= 'z') c = char(c - 32);
    const size_t at = u.find(kId);
    const size_t n = at + sizeof kId - 1;
    return at != std::string::npos && n < u.size() && u[n] >= '0' && u[n] <= '3' ? u[n] - '0' + 1 : 0;
}

} // namespace gunfb

#ifdef _WIN32
namespace {
using Clock = std::chrono::steady_clock;
double nowMs() { return std::chrono::duration<double, std::milli>(Clock::now().time_since_epoch()).count(); }
void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

HANDLE openPort(int com)
{
    const std::string path = "\\\\.\\COM" + std::to_string(com);
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return h;
    DCB d{};
    d.DCBlength = sizeof d;
    GetCommState(h, &d);
    d.BaudRate = 115200, d.ByteSize = 8, d.Parity = NOPARITY, d.StopBits = ONESTOPBIT, d.fBinary = 1, d.fParity = 0;
    d.fOutxCtsFlow = d.fOutxDsrFlow = d.fOutX = d.fInX = d.fDsrSensitivity = 0;
    d.fDtrControl = DTR_CONTROL_ENABLE, d.fRtsControl = RTS_CONTROL_ENABLE;
    SetCommState(h, &d);
    COMMTIMEOUTS t{};
    t.ReadIntervalTimeout = 50, t.ReadTotalTimeoutConstant = 300, t.WriteTotalTimeoutConstant = 300;
    SetCommTimeouts(h, &t);
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    return h;
}
bool send(HANDLE h, const char* c)
{
    DWORD n = 0;
    return WriteFile(h, c, 2, &n, nullptr) && n == 2;
}
int askNumber(HANDLE h)   // 0: no answer
{
    char b[65] = {};
    DWORD n = 0;
    sleepMs(50);
    send(h, "ID");
    if (!ReadFile(h, b, 64, &n, nullptr))
        return 0;
    for (const char* p = b; *p; ++p)
        if ((*p | 32) == 'i' && (p[1] | 32) == 'd' && p[2] == '=' && p[3] >= '1' && p[3] <= '4')
            return p[3] - '0';
    return 0;
}
struct Port {
    int com = 0, number = 0;           // the COM port's number; the gun's player number in its USB ID (0: another device)
};
bool listPorts(std::vector<Port>& out)
{
    static const GUID kPorts = {0x4D36E978, 0xE325, 0x11CE, {0xBF, 0xC1, 0x08, 0x00, 0x2B, 0xE1, 0x03, 0x18}};
    out.clear();
    HDEVINFO set = SetupDiGetClassDevsA(&kPorts, nullptr, nullptr, DIGCF_PRESENT);
    if (set == INVALID_HANDLE_VALUE)
        return false;
    SP_DEVINFO_DATA d{};
    d.cbSize = sizeof d;
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &d); ++i) {
        char hw[512] = {}, name[16] = {};
        DWORD size = sizeof name - 1;
        SetupDiGetDeviceRegistryPropertyA(set, &d, SPDRP_HARDWAREID, nullptr, reinterpret_cast<BYTE*>(hw), sizeof hw - 2, nullptr);
        HKEY k = SetupDiOpenDevRegKey(set, &d, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
        if (k != INVALID_HANDLE_VALUE) {
            RegQueryValueExA(k, "PortName", nullptr, nullptr, reinterpret_cast<BYTE*>(name), &size);
            RegCloseKey(k);
        }
        if (std::strncmp(name, "COM", 3) == 0 && std::atoi(name + 3) > 0)
            out.push_back({std::atoi(name + 3), gunfb::reaperNumber(hw)});
    }
    SetupDiDestroyDeviceInfoList(set);
    return true;
}
} // namespace

struct GunFeedback::Impl {
    static constexpr int kGuns = 4;
    struct Gun {
        HANDLE port = INVALID_HANDLE_VALUE;
        int com = 0, number = 0;
        std::atomic<bool> alive{false}, quit{false};
        std::mutex m;
        std::condition_variable wake;
        gunfb::Plan plan;
        unsigned kicks = 0;
        std::thread thread;
        bool open() const { return port != INVALID_HANDLE_VALUE; }
    };
    std::array<Gun, kGuns> guns;
    std::atomic<int> byNumber[5] = {-1, -1, -1, -1, -1};   // the gun set to player 1-4
    std::atomic<int> map[kPlayers] = {-1, -1};             // the gun of player 1 / 2 as found (one gun: player 1's)
    int pin[kPlayers] = {};
    std::thread watcher;
    std::mutex wm;
    std::condition_variable wwake;
    bool stop = false;

    explicit Impl(const int pins[kPlayers])
    {
        std::copy(pins, pins + kPlayers, pin);
        watcher = std::thread([this]() { watch(); });
    }
    ~Impl()
    {
        { std::lock_guard<std::mutex> l(wm); stop = true; }
        wwake.notify_all();
        watcher.join();
        for (Gun& g : guns)
            if (g.open()) letGo(g, true);
    }
    void post(int gun, unsigned e, int led)
    {
        if (gun < 0) return;
        Gun& g = guns[size_t(gun)];
        {
            std::lock_guard<std::mutex> l(g.m);
            g.plan.post(e, led);
        }
        g.wake.notify_one();
    }
    void run(Gun& g)
    {
        std::unique_lock<std::mutex> l(g.m);
        while (!g.quit) {
            double wait = -1;
            const char* c = g.plan.next(nowMs(), wait);
            if (!c) {
                if (wait < 0) g.wake.wait(l, [&]() { return g.quit || g.plan.pending != 0; });
                else g.wake.wait_for(l, std::chrono::duration<double, std::milli>(wait + 0.5));
                continue;
            }
            l.unlock();
            const bool ok = send(g.port, c);
            l.lock();
            if (!ok) break;
            if (c[1] >= '1' && c[1] <= '5') ++g.kicks;
        }
        g.alive = false;               // (the watcher closes the port)
    }
    bool takeOn(Gun& g, const Port& p, bool tell)
    {
        HANDLE h = openPort(p.com);
        if (h == INVALID_HANDLE_VALUE) {
            const DWORD e = GetLastError();
            if (tell)
                SDL_Log("light gun feedback: COM%d cannot be opened (error %lu%s); tried again every 3 s", p.com, e,
                        e == ERROR_ACCESS_DENIED ? ": another program has it" : "");
            return false;
        }
        const int answered = askNumber(h);
        g.port = h, g.com = p.com, g.number = answered ? answered : p.number;
        const bool ok = send(h, "ZS");
        sleepMs(200);
        send(h, "Z6");
        sleepMs(400);
        send(h, "ZZ");                 // felt once: the gun and the game are connected
        g.plan = gunfb::Plan{};
        g.plan.lastSent = nowMs();
        g.kicks = 0;
        g.quit = false, g.alive = true;
        g.thread = std::thread([this, &g]() { run(g); });
        SDL_Log("light gun feedback: RS3 Reaper on COM%d, set to player %d%s", g.com, g.number, ok ? "" : " (it takes no commands)");
        return true;
    }
    void letGo(Gun& g, bool goodbye)
    {
        { std::lock_guard<std::mutex> l(g.m); g.quit = true; }
        g.wake.notify_all();
        if (g.thread.joinable()) g.thread.join();
        if (goodbye) {
            sleepMs(90);
            if (send(g.port, "Z6")) {
                sleepMs(90);
                send(g.port, "ZX");
                sleepMs(30);
            }
        }
        g.alive = false;
        CloseHandle(g.port);
        g.port = INVALID_HANDLE_VALUE;
        SDL_Log("light gun feedback: COM%d %s (%u kicks)", g.com, goodbye ? "closed" : "is gone", g.kicks);
    }
    void assign()
    {
        int n = 0, used[kGuns] = {}, m[kPlayers] = {-1, -1}, num[5] = {-1, -1, -1, -1, -1};
        for (int i = 0; i < kGuns; ++i) {
            Gun& g = guns[size_t(i)];
            if (!g.open() || !g.alive) { used[i] = 1; continue; }
            ++n;
            if (g.number >= 1 && num[g.number] < 0) num[g.number] = i;
        }
        const auto take = [&](int p, auto fits) {
            for (int i = 0; i < kGuns && m[p] < 0; ++i)
                if (!used[i] && fits(guns[size_t(i)])) m[p] = i, used[i] = 1;
        };
        if (n == 1) take(0, [](const Gun&) { return true; });
        else {
            for (int p = 0; p < kPlayers; ++p) take(p, [&](const Gun& g) { return pin[p] > 0 && g.com == pin[p]; });
            for (int p = 0; p < kPlayers; ++p) take(p, [&](const Gun& g) { return g.number == p + 1; });
            for (int p = 0; p < kPlayers; ++p) take(p, [](const Gun&) { return true; });
        }
        for (int p = 0; p < kPlayers; ++p) map[p] = m[p];
        for (int k = 1; k <= 4; ++k) byNumber[k] = num[k];
    }
    void watch()
    {
        std::vector<int> told;
        std::vector<Port> ports;
        for (bool first = true;; first = false) {
            const bool listed = listPorts(ports);
            const auto has = [&](int com) { return std::any_of(ports.begin(), ports.end(), [com](const Port& p) { return p.com == com; }); };
            for (Gun& g : guns)
                if (g.open() && (!g.alive || (listed && !has(g.com)))) letGo(g, false);
            bool any = false;
            for (const Port& p : ports) {
                if (p.number == 0 && p.com != pin[0] && p.com != pin[1]) continue;
                any = true;
                if (std::any_of(guns.begin(), guns.end(), [&](const Gun& g) { return g.open() && g.com == p.com; })) continue;
                const auto free = std::find_if(guns.begin(), guns.end(), [](const Gun& g) { return !g.open(); });
                if (free == guns.end()) break;
                const bool tell = std::find(told.begin(), told.end(), p.com) == told.end();
                if (!takeOn(*free, p, tell) && tell) told.push_back(p.com);
            }
            if (first && !any) SDL_Log("light gun feedback: no RS3 Reaper's COM port found (looked for every 3 s)");
            assign();
            std::unique_lock<std::mutex> l(wm);
            if (wwake.wait_for(l, std::chrono::seconds(3), [this]() { return stop; })) return;
        }
    }
    // the gun a seat's feedback goes to: the one it aims with when that is known to be a Reaper; none when the seat has
    // another device; as found while its device is not known yet
    int gunOf(int seat, const std::string& device) const
    {
        if (!device.empty()) {
            const int n = gunfb::reaperNumber(device);
            return n ? byNumber[n].load() : -1;
        }
        return map[seat].load();
    }
};
#else
struct GunFeedback::Impl {
    explicit Impl(const int*) {}
    int pin[kPlayers] = {};
    void post(int, unsigned, int) {}
    int gunOf(int, const std::string&) const { return -1; }
};
#endif

GunFeedback::GunFeedback() = default;
GunFeedback::~GunFeedback() = default;

void GunFeedback::configure(const LaunchConfig& c)
{
    const int pins[kPlayers] = {c.gunCom[0], c.gunCom[1]};
    if (c.gunFeedback != 1) impl_.reset();
    else if (!impl_ || !std::equal(pins, pins + kPlayers, impl_->pin)) {
        impl_.reset();                 // (the old ports closed before the new ones are opened)
        impl_ = std::make_unique<Impl>(pins);
        std::copy(pins, pins + kPlayers, impl_->pin);
    }
}

void GunFeedback::frame(const Runtime& rt, bool playing, const int gamePlayer[kPlayers], const std::string device[kPlayers])
{
    if (!impl_)
        return;
    for (int s = 0; s < kPlayers; ++s) {
        const int p = gamePlayer[s];
        const uint32_t rec = Runtime::player_rec(p);
        const bool on = playing && rt.mem.u32(rec) == 5;   // the player's state: in play
        int led = 1;
        const unsigned e = watch_[s].step(rt.shotsFired[p & 3], rt.mem.at<uint8_t>(rec + 0x3D), int32_t(rt.mem.u32(rec + 0xC)),
                                          rt.pm_full_rounds(p), on, led);
        if (e) impl_->post(impl_->gunOf(s, device[s]), e, led);
    }
}

} // namespace hotd::game
