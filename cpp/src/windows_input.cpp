#include "deadlocked/windows_input.hpp"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

namespace deadlocked::win32 {
namespace {

bool send_mouse_event(const LONG dx, const LONG dy, const DWORD flags) noexcept {
    INPUT input{};
    input.type = INPUT_MOUSE;
    input.mi.dx = dx;
    input.mi.dy = dy;
    input.mi.dwFlags = flags;
    return SendInput(1, &input, sizeof(INPUT)) == 1;
}

} // namespace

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
