#pragma once

class PocketOS;
struct PocketOSEvent;

namespace pocketos {

// Silk owns OS-level gestures, navigation, chrome, notifications and
// transitions. Graphics remains the rasterizer and PocketGUI remains the
// component library; Silk composes them into the interactive shell.
class Silk final {
public:
    static void update(PocketOS& os);
    static void dispatch(PocketOS& os, const PocketOSEvent& event);
    static void render(PocketOS& os);
};

} // namespace pocketos
