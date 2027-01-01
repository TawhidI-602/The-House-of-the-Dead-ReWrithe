// HOTD2 add-on: Cancel inside a long step. The members ask for it between files (Progress); the heavy work in between
// (pictures, models, fits) calls checkCancel(), so a Cancel is seen within a fraction of a second everywhere.
#pragma once

#include <chrono>
#include <functional>

namespace hotd::hotd2 {

struct Cancelled {};   // thrown by checkCancel (buildMember turns it into BuildResult::Cancelled)

// while it lives, checkCancel() on this thread asks `keepGoing` (at most every 100 ms)
class CancelScope {
public:
    explicit CancelScope(std::function<bool()> keepGoing);
    ~CancelScope();
    CancelScope(const CancelScope&) = delete;
    CancelScope& operator=(const CancelScope&) = delete;

private:
    std::function<bool()> keepGoing_;
    std::chrono::steady_clock::time_point asked_;
    CancelScope* outer_;
    friend void checkCancel();
};

// no scope on this thread: does nothing
void checkCancel();

} // namespace hotd::hotd2
