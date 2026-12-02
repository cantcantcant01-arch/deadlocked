#pragma once

#if defined(_WIN32)

#include "deadlocked/config.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace deadlocked::win32 {

class InputState final {
public:
    static constexpr std::size_t max_key = 512;
    static constexpr std::uint64_t wheel_event_ttl_ms = 150;

    InputState() = default;

    void update() noexcept;
    [[nodiscard]] bool is_pressed(KeyCode key) const noexcept;
    [[nodiscard]] bool just_pressed(KeyCode key) const noexcept;

    // Call this from the Windows message handler when WM_MOUSEWHEEL arrives.
    static void record_mouse_wheel(int delta) noexcept;

private:
    static std::optional<int> virtual_key(KeyCode key) noexcept;

    std::array<std::uint8_t, max_key / 8> previous_{};
    std::array<std::uint8_t, max_key / 8> current_{};
};

class MouseInput final {
public:
    [[nodiscard]] static bool move_relative(int x, int y) noexcept;
    [[nodiscard]] static bool left_press() noexcept;
    [[nodiscard]] static bool left_release() noexcept;
};

} // namespace deadlocked::win32

#endif // _WIN32
