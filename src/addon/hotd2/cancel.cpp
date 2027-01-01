// HOTD2 add-on: Cancel inside a long step (cancel.h).
#include "addon/hotd2/cancel.h"

namespace hotd::hotd2 {

namespace {
thread_local CancelScope* current = nullptr;
}

CancelScope::CancelScope(std::function<bool()> keepGoing)
    : keepGoing_(std::move(keepGoing)), asked_(std::chrono::steady_clock::now()), outer_(current)
{
    current = this;
}

CancelScope::~CancelScope() { current = outer_; }

void checkCancel()
{
    CancelScope* s = current;
    if (!s) return;
    const auto now = std::chrono::steady_clock::now();
    if (now - s->asked_ < std::chrono::milliseconds(100)) return;
    s->asked_ = now;
    if (!s->keepGoing_()) throw Cancelled{};
}

} // namespace hotd::hotd2
