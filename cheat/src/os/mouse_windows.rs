use std::mem::size_of;

use glam::{IVec2, Vec2};
use windows_sys::Win32::UI::Input::KeyboardAndMouse::{
    INPUT, INPUT_0, INPUT_MOUSE, MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP, MOUSEEVENTF_MOVE,
    MOUSEINPUT, SendInput,
};

/// Native Windows mouse input backend.
///
/// This uses the documented SendInput API and does not install a virtual
/// device or require a third-party driver.
pub struct Mouse;

impl Mouse {
    pub fn open() -> Result<Self, String> {
        Ok(Self)
    }

    pub fn move_rel(&mut self, coords: Vec2) {
        let coords = IVec2::new(coords.x as i32, coords.y as i32);
        if coords.x == 0 && coords.y == 0 {
            return;
        }

        Self::send(coords.x, coords.y, MOUSEEVENTF_MOVE);
    }

    pub fn left_press(&mut self) {
        Self::send(0, 0, MOUSEEVENTF_LEFTDOWN);
    }

    pub fn left_release(&mut self) {
        Self::send(0, 0, MOUSEEVENTF_LEFTUP);
    }

    fn send(dx: i32, dy: i32, flags: u32) {
        let input = INPUT {
            r#type: INPUT_MOUSE,
            Anonymous: INPUT_0 {
                mi: MOUSEINPUT {
                    dx,
                    dy,
                    mouseData: 0,
                    dwFlags: flags,
                    time: 0,
                    dwExtraInfo: 0,
                },
            },
        };

        let sent = unsafe { SendInput(1, &input, size_of::<INPUT>() as i32) };
        if sent != 1 {
            utils::warn!(
                "Windows rejected a simulated mouse event (SendInput returned {sent})"
            );
        }
    }
}
