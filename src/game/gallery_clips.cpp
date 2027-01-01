// The Gallery's HOTD2 entries' own clips: the list, the choice, the time (game/gallery_clips.h)
#include "game/gallery_clips.h"

#include "assets/clip_pose.h"

namespace hotd::game {

const char* galleryAnimationsName(int setting)
{
    return setting == kGalAnimHotd1 ? "HOTD1" : "HOTD2 (own)";
}

bool galleryOwnClips(const ImportSkin* skin, int setting)
{
    return skin && !skin->clips.empty() && setting == kGalAnimOwn;
}

std::vector<std::string> galleryClipNames(const ImportSkin* skin)
{
    std::vector<std::string> out;
    if (!skin) return out;
    for (size_t i = 0; i < skin->clips.size(); ++i)
        out.push_back(skin->clips[i].name.empty() ? "Clip " + std::to_string(i + 1) : skin->clips[i].name);
    return out;
}

int galleryStepClip(int current, int dir, int n)
{
    if (n <= 0) return 0;
    return ((current + dir) % n + n) % n;
}

std::string galleryClipLabel(const std::vector<std::string>& names, int current)
{
    if (names.empty() || current < 0 || size_t(current) >= names.size()) return "-";
    return std::to_string(current + 1) + " / " + std::to_string(names.size()) + ":  " + names[size_t(current)];
}

float galleryClipAdvance(float time, float dt, float speed, float length)
{
    if (length <= 0) return 0.0f;
    return clip::wrapTime(time + dt * speed, length, true);
}

} // namespace hotd::game
