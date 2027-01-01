// HOTD2 add-on: the no-children rule (docs/hotd2_addon.md). One list; every step that picks bodies asks it.
#pragma once

#include <string>

namespace hotd::hotd2 {

inline bool isChildBody(const std::string& body)
{
    for (const char* child : {"hito_boyaa", "hito_garl", "hito_garl2", "hitoc"})
        if (body == child) return true;
    return false;
}

} // namespace hotd::hotd2
