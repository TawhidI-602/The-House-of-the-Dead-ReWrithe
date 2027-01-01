// proof 2026-12-17, #116: VR "Hold to Skip Cut-scenes" reads either trigger wherever it points; the held state is a
// hysteresis (0.6 to start, 0.4 to end) so a trigger resting near one threshold does not flicker the hold.
#include "check.h"

#include "vr/vr_aim.h"

using namespace hotd;

TEST(fixes, vr_trigger_held_hysteresis)
{
    bool held = false;
    held = vr::triggerHeldNext(held, 0.5f, 0.0f);   CHECK(!held);   // below 0.6: not yet
    held = vr::triggerHeldNext(held, 0.7f, 0.0f);   CHECK(held);    // pulled past 0.6
    held = vr::triggerHeldNext(held, 0.5f, 0.0f);   CHECK(held);    // eased to 0.5: still held (above 0.4)
    held = vr::triggerHeldNext(held, 0.45f, 0.0f);  CHECK(held);
    held = vr::triggerHeldNext(held, 0.3f, 0.0f);   CHECK(!held);   // under 0.4: let go
    held = vr::triggerHeldNext(held, 0.5f, 0.0f);   CHECK(!held);   // and 0.5 is not enough to hold again
}

TEST(fixes, vr_trigger_held_either_hand)
{
    CHECK(vr::triggerHeldNext(false, 0.0f, 0.9f));    // the right trigger alone
    CHECK(vr::triggerHeldNext(false, 0.9f, 0.0f));    // the left alone
    CHECK(!vr::triggerHeldNext(false, 0.0f, 0.0f));
    // one hand letting go does not end the hold while the other still holds
    CHECK(vr::triggerHeldNext(true, 0.1f, 0.5f));
    CHECK(!vr::triggerHeldNext(true, 0.1f, 0.2f));
}
