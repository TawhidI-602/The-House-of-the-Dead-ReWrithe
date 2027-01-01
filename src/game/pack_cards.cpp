#include "game/pack_cards.h"

#include "assets/mod_log.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace hotd::game::packcards {

namespace {
std::string trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
std::vector<std::string> fields(const std::string& s)
{
    std::vector<std::string> out;
    std::stringstream in(s);
    for (std::string f; std::getline(in, f, ',');) out.push_back(trim(f));
    return out;
}
bool number(const std::string& s, float& v)
{
    char* end = nullptr;
    v = std::strtof(s.c_str(), &end);
    return !s.empty() && end && *end == 0;
}
std::string gDir;
Deck gDeck;
bool gRead = false, gHave = false;
unsigned gGeneration = 1;
}   // namespace

Deck parse(const std::string& text, const std::string& dir, std::vector<std::string>* errors)
{
    Deck d;
    std::stringstream in(text);
    std::string section;
    int lineNo = 0;
    auto bad = [&](const char* why) {
        if (errors) errors->push_back("line " + std::to_string(lineNo) + ": " + why);
    };
    for (std::string line; std::getline(in, line);) {
        ++lineNo;
        line = trim(line);
        if (line.empty() || line[0] == ';') continue;
        if (line.front() == '[' && line.back() == ']') {
            section = line.substr(1, line.size() - 2);
            continue;
        }
        const size_t eq = line.find('=');
        if (eq == std::string::npos) {
            bad("no =");
            continue;
        }
        const std::string k = trim(line.substr(0, eq));
        const std::vector<std::string> f = fields(line.substr(eq + 1));
        if (section == "cards" && k == "screen") {
            float w, h;
            if (f.size() == 2 && number(f[0], w) && number(f[1], h) && w > 0 && h > 0) d.w = w, d.h = h;
            else bad("screen = w, h");
        } else if (section.rfind("chapter.", 0) == 0) {
            Picture p;
            if (f.size() != 3 || !number(f[1], p.dx) || !number(f[2], p.dy) || f[0].empty() ||
                f[0].find_first_of("/\\:") != std::string::npos) {   // (a file of the cards folder itself only)
                bad("layer = picture.png, dx, dy");
                continue;
            }
            p.file = dir + "/" + f[0];
            d.cards[section.substr(8)][k] = p;
        } else if (section == "motion") {
            Move m;
            m.layer = k;
            float v[12];
            bool ok = f.size() == 12;
            for (int i = 0; ok && i < 12; ++i) ok = number(f[size_t(i)], v[i]);
            if (!ok) {
                bad("layer = from, to, x, y, sx, sy, a, x, y, sx, sy, a");
                continue;
            }
            m.from = int(v[0]), m.to = int(v[1]);
            std::copy(v + 2, v + 7, m.a);
            std::copy(v + 7, v + 12, m.b);
            d.moves.push_back(m);
        } else {
            bad("not a key of this section");
        }
    }
    return d;
}

bool has(const Deck& deck, int chapter) { return deck.cards.count(std::to_string(chapter + 1)) != 0; }

std::vector<Quad> at(const Deck& deck, int chapter, bool japan, int frame)
{
    std::vector<Quad> out;
    const std::string name = std::to_string(chapter + 1);
    auto card = japan ? deck.cards.find(name + ".japan") : deck.cards.end();
    if (card == deck.cards.end()) card = deck.cards.find(name);
    if (card == deck.cards.end()) return out;
    for (const Move& m : deck.moves) {
        if (frame < m.from || frame > m.to) continue;
        const auto p = card->second.find(m.layer);
        if (p == card->second.end()) continue;
        const float t = m.to > m.from ? float(frame - m.from) / float(m.to - m.from) : 0.0f;
        float v[5];
        for (int i = 0; i < 5; ++i) v[i] = m.a[i] + (m.b[i] - m.a[i]) * t;
        Quad q;
        q.pic = &p->second;
        q.x = v[0] + p->second.dx, q.y = v[1] + p->second.dy;
        q.sx = v[2], q.sy = v[3];
        q.a = std::clamp(v[4], 0.0f, 1.0f);
        if (q.a > 0.0f && q.sx > 0.0f && q.sy > 0.0f) out.push_back(q);
    }
    return out;
}

void setDir(const std::string& modDir)
{
    if (modDir == gDir) return;
    gDir = modDir;
    gRead = gHave = false;
    gDeck = Deck{};
    ++gGeneration;
}

const Deck* deck()
{
    if (!gRead) {
        gRead = true;
        if (!gDir.empty()) {
            const std::filesystem::path dir = std::filesystem::path(gDir) / "cards";
            std::ifstream file(dir / "cards.ini", std::ios::binary);
            if (file) {
                std::stringstream text;
                text << file.rdbuf();
                std::vector<std::string> errors;
                gDeck = parse(text.str(), dir.string(), &errors);
                for (const std::string& e : errors)
                    hotd::modlog::warn("mods: %s: cards.ini %s (skipped)\n", gDir.c_str(), e.c_str());
                gHave = !gDeck.cards.empty() && !gDeck.moves.empty();
            }
        }
    }
    return gHave ? &gDeck : nullptr;
}

unsigned generation() { return gGeneration; }

}   // namespace hotd::game::packcards
