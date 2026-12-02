#pragma once

#if defined(_WIN32)

namespace deadlocked::win32 {

class MouseInput final {
public:
    [[nodiscard]] static bool move_relative(int x, int y) noexcept;
    [[nodiscard]] static bool left_press() noexcept;
    [[nodiscard]] static bool left_release() noexcept;
};

} // namespace deadlocked::win32

#endif // _WIN32
