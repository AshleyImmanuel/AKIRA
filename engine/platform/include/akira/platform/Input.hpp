#pragma once

#include <cstdint>

namespace akira::platform {

enum class KeyCode : uint16_t {
    Unknown = 0,
    Escape,
    Space,
    Enter,
    Left,
    Right,
    Up,
    Down,
    W,
    A,
    S,
    D,
    R,
    F1,
    F2,
    F3,
    F4,
    F5
};

struct MouseState {
    int x{0};
    int y{0};
    bool leftButton{false};
    bool rightButton{false};
    bool middleButton{false};
};

} // namespace akira::platform

