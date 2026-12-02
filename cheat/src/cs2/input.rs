use utils::DynamicBitSet;

use crate::{
    cs2::{key_codes::KeyCode, offsets::Offsets},
    os::process::Process,
};

pub struct Input {
    previous_state: DynamicBitSet,
    current_state: DynamicBitSet,
}

impl Input {
    const MAX_KEY: usize = 512;

    pub fn new() -> Self {
        Self {
            previous_state: DynamicBitSet::new(),
            current_state: DynamicBitSet::new(),
        }
    }

    pub fn update(&mut self, process: &Process, offsets: &Offsets) {
        #[cfg(target_os = "linux")]
        let state = process.read_bytes(
            offsets.interface.input + offsets.direct.button_state,
            Self::MAX_KEY / 8,
        );

        #[cfg(windows)]
        let state = {
            let _ = (process, offsets);
            windows_key_state()
        };

        std::mem::swap(&mut self.previous_state, &mut self.current_state);
        self.current_state = DynamicBitSet::from(state);
    }

    pub fn is_key_pressed(&self, key: KeyCode) -> bool {
        if key == KeyCode::None {
            return false;
        }
        self.current_state.get(key.usize()).unwrap_or(false)
    }

    pub fn key_just_pressed(&self, key: KeyCode) -> bool {
        if key == KeyCode::None {
            return false;
        }
        !self.previous_state.get(key.usize()).unwrap_or(false)
            && self.current_state.get(key.usize()).unwrap_or(false)
    }
}


#[cfg(windows)]
fn windows_key_state() -> Vec<u8> {
    use strum::IntoEnumIterator;
    use windows_sys::Win32::UI::Input::KeyboardAndMouse::GetAsyncKeyState;

    let mut state = vec![0u8; 512 / 8];
    for key in KeyCode::iter() {
        let Some(virtual_key) = windows_virtual_key(key) else {
            continue;
        };

        let pressed = unsafe { GetAsyncKeyState(virtual_key) } as u16 & 0x8000 != 0;
        if pressed {
            let index = key.usize();
            state[index / 8] |= 1 << (index % 8);
        }
    }

    state
}

#[cfg(windows)]
fn windows_virtual_key(key: KeyCode) -> Option<i32> {
    Some(match key {
        KeyCode::Num0..=KeyCode::Num9 => 0x30 + key.usize() as i32 - KeyCode::Num0 as i32,
        KeyCode::A..=KeyCode::Z => 0x41 + key.usize() as i32 - KeyCode::A as i32,
        KeyCode::Space => 0x20,
        KeyCode::Backspace => 0x08,
        KeyCode::Tab => 0x09,
        KeyCode::Escape => 0x1B,
        KeyCode::Insert => 0x2D,
        KeyCode::Delete => 0x2E,
        KeyCode::Home => 0x24,
        KeyCode::End => 0x23,
        KeyCode::LeftShift => 0xA0,
        KeyCode::LeftAlt => 0xA4,
        KeyCode::LeftControl => 0xA2,
        KeyCode::MouseLeft => 0x01,
        KeyCode::MouseRight => 0x02,
        KeyCode::MouseMiddle => 0x04,
        KeyCode::Mouse4 => 0x05,
        KeyCode::Mouse5 => 0x06,
        KeyCode::None | KeyCode::MouseWheelUp | KeyCode::MouseWheelDown => return None,
    })
}


#[cfg(windows)]
fn windows_key_state() -> Vec<u8> {
    use strum::IntoEnumIterator;
    use windows_sys::Win32::UI::Input::KeyboardAndMouse::GetAsyncKeyState;

    let mut state = vec![0u8; 512 / 8];
    for key in KeyCode::iter() {
        let Some(virtual_key) = windows_virtual_key(key) else {
            continue;
        };

        let pressed = (unsafe { GetAsyncKeyState(virtual_key) } as u16 & 0x8000) != 0;
        if pressed {
            let index = key.usize();
            state[index / 8] |= 1 << (index % 8);
        }
    }

    state
}

#[cfg(windows)]
fn windows_virtual_key(key: KeyCode) -> Option<i32> {
    Some(match key {
        KeyCode::Num0..=KeyCode::Num9 => 0x30 + key.usize() as i32 - KeyCode::Num0 as i32,
        KeyCode::A..=KeyCode::Z => 0x41 + key.usize() as i32 - KeyCode::A as i32,
        KeyCode::Space => 0x20,
        KeyCode::Backspace => 0x08,
        KeyCode::Tab => 0x09,
        KeyCode::Escape => 0x1B,
        KeyCode::Insert => 0x2D,
        KeyCode::Delete => 0x2E,
        KeyCode::Home => 0x24,
        KeyCode::End => 0x23,
        KeyCode::LeftShift => 0xA0,
        KeyCode::LeftAlt => 0xA4,
        KeyCode::LeftControl => 0xA2,
        KeyCode::MouseLeft => 0x01,
        KeyCode::MouseRight => 0x02,
        KeyCode::MouseMiddle => 0x04,
        KeyCode::Mouse4 => 0x05,
        KeyCode::Mouse5 => 0x06,
        KeyCode::None | KeyCode::MouseWheelUp | KeyCode::MouseWheelDown => return None,
    })
}
