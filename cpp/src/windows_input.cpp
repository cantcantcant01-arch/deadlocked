#include "deadlocked/windows_input.hpp"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <optional>

namespace deadlocked::win32 {
namespace {

constexpr std::uint64_t wheel_up_bit = 1ULL << 0;
constexpr std::uint64_t wheel_down_bit = 1ULL << 1;
std::atomic<std::uint64_t> wheel_state{0};

std::uint64_t monotonic_milliseconds() noexcept {
    return GetTickCount64();
}

void set_key(
    std::array<std::uint8_t, InputState::max_key / 8>& state,
    const KeyCode key
) noexcept {
    const auto index = static_cast<std::size_t>(key);
    if (index >= InputState::max_key) return;
    state[index / 8] |= static_cast<std::uint8_t>(1U << (index % 8));
}

bool get_key(
    const std::array<std::uint8_t, InputState::max_key / 8>& state,
    const KeyCode key
) noexcept {
    const auto index = static_cast<std::size_t>(key);
    if (index >= InputState::max_key) return false;
    return (state[index / 8] & static_cast<std::uint8_t>(1U << (index % 8))) != 0;
}

bool send_mouse_event(const LONG dx, const LONG dy, const DWORD flags) noexcept {
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dx = dx;
    input.mi.dy = dy;
    input.mi.dwFlags = flags;
    return SendInput(1, &input, sizeof(INPUT)) == 1;
}

} // namespace

void InputState::record_mouse_wheel(const int delta) noexcept {
    const auto bit = delta > 0 ? wheel_up_bit : (delta < 0 ? wheel_down_bit : 0ULL);
    if (bit == 0) return;

    const auto now = monotonic_milliseconds();
    auto previous = wheel_state.load(std::memory_order_relaxed);
    for (;;) {
        const auto previous_time = previous >> 2U;
        const auto pending = now >= previous_time && now - previous_time <= wheel_event_ttl_ms
            ? previous & 0x3ULL
            : 0ULL;
        const auto desired = (now << 2U) | pending | bit;
        if (wheel_state.compare_exchange_weak(
            previous,
            desired,
            std::memory_order_relaxed,
            std::memory_order_relaxed
        )) {
            break;
        }
    }
}

std::optional<int> InputState::virtual_key(const KeyCode key) noexcept {
    const auto index = static_cast<std::uint16_t>(key);
    const auto first_digit = static_cast<std::uint16_t>(KeyCode::num0);
    const auto last_digit = static_cast<std::uint16_t>(KeyCode::num9);
    const auto first_letter = static_cast<std::uint16_t>(KeyCode::a);
    const auto last_letter = static_cast<std::uint16_t>(KeyCode::z);

    if (index >= first_digit && index <= last_digit) {
        return 0x30 + static_cast<int>(index - first_digit);
    }
    if (index >= first_letter && index <= last_letter) {
        return 0x41 + static_cast<int>(index - first_letter);
    }

    switch (key) {
    case KeyCode::space: return 0x20;
    case KeyCode::backspace: return 0x08;
    case KeyCode::tab: return 0x09;
    case KeyCode::escape: return 0x1B;
    case KeyCode::insert: return 0x2D;
    case KeyCode::delete_key: return 0x2E;
    case KeyCode::home: return 0x24;
    case KeyCode::end: return 0x23;
    case KeyCode::left_shift: return 0xA0;
    case KeyCode::left_alt: return 0xA4;
    case KeyCode::left_control: return 0xA2;
    case KeyCode::mouse_left: return 0x01;
    case KeyCode::mouse_right: return 0x02;
    case KeyCode::mouse_middle: return 0x04;
    case KeyCode::mouse4: return 0x05;
    case KeyCode::mouse5: return 0x06;
    case KeyCode::none:
    case KeyCode::mouse_wheel_up:
    case KeyCode::mouse_wheel_down:
        return std::nullopt;
    default:
        return std::nullopt;
    }
}

void InputState::update() noexcept {
    previous_ = current_;
    current_.fill(0);

    for (std::uint16_t raw = static_cast<std::uint16_t>(KeyCode::num0);
         raw <= static_cast<std::uint16_t>(KeyCode::mouse5);
         ++raw) {
        const auto key = static_cast<KeyCode>(raw);
        const auto vk = virtual_key(key);
        if (!vk) continue;

        const auto state = static_cast<std::uint16_t>(GetAsyncKeyState(*vk));
        if ((state & 0x8000U) != 0) set_key(current_, key);
    }

    // Wheel movement is event-based in Windows, not a held key state.
    const auto event = wheel_state.exchange(0, std::memory_order_acq_rel);
    const auto event_time = event >> 2U;
    const auto now = monotonic_milliseconds();
    if (event != 0 && now >= event_time && now - event_time <= wheel_event_ttl_ms) {
        if ((event & wheel_up_bit) != 0) set_key(current_, KeyCode::mouse_wheel_up);
        if ((event & wheel_down_bit) != 0) set_key(current_, KeyCode::mouse_wheel_down);
    }
}

bool InputState::is_pressed(const KeyCode key) const noexcept {
    return key != KeyCode::none && get_key(current_, key);
}

bool InputState::just_pressed(const KeyCode key) const noexcept {
    return key != KeyCode::none && !get_key(previous_, key) && get_key(current_, key);
}

bool MouseInput::move_relative(const int x, const int y) noexcept {
    if (x == 0 && y == 0) return true;
    return send_mouse_event(static_cast<LONG>(x), static_cast<LONG>(y), MOUSEEVENTF_MOVE);
}

bool MouseInput::left_press() noexcept {
    return send_mouse_event(0, 0, MOUSEEVENTF_LEFTDOWN);
}

bool MouseInput::left_release() noexcept {
    return send_mouse_event(0, 0, MOUSEEVENTF_LEFTUP);
}

} // namespace deadlocked::win32

#endif // _WIN32
