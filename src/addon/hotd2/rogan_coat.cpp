// HOTD2 add-on: Rogan's (logan) long coat over his jacket. The coat itself: character.cpp (kRogansCoat). Our own code.
#include "addon/hotd2/character_passes.h"

namespace hotd::hotd2 {

// One corner of the jacket, at the right shoulder's front, lies 0.03 outside the coat and showed through it: moved in by
// 0.08 (his body is 16 tall), against the way that corner faces
bool tuckRogansJacket(CharacterModel& model)
{
    constexpr D3 kCorner{-1.7233, 12.6925, 0.9346}, kIn{0.43 * 0.08, 0.01 * 0.08, -0.90 * 0.08};
    constexpr double kNear = 0.03;
    bool found = false;
    for (size_t m = 0; m < model.parts.size() && m < model.materials.size(); ++m) {
        if (model.materials[m].name != "logan_t15" && model.materials[m].name != "logan_t16") continue;
        for (Triangle& t : model.parts[m])
            for (D3& p : t.p) {
                double d = 0;
                for (size_t k = 0; k < 3; ++k) d += (p[k] - kCorner[k]) * (p[k] - kCorner[k]);
                if (d > kNear * kNear) continue;
                for (size_t k = 0; k < 3; ++k) p[k] += kIn[k];
                found = true;
            }
    }
    return found;
}

} // namespace hotd::hotd2
