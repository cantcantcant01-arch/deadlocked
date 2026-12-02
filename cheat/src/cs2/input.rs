#[cfg(windows)]
use std::{
    sync::atomic::{AtomicU64, Ordering},
    time::{SystemTime, UNIX_EPOCH},
};

use utils::DynamicBitSet;

use crate::{
    cs2::{key_codes::KeyCode, offsets::Offsets},
    os::process::Process,
};

#[cfg(windows)]
static WINDOWS_MOUSE_WHEEL_STATE: AtomicU64 = AtomicU64::new(0);

#[cfg(windows)]
const WHEEL_UP_BIT: u64 = 1 << 0;
#[cfg(windows)]
const WHEEL_DOWN_BIT: u64 = 1 << 1;
#[cfg(windows)]
const WHEEL_EVENT_TTL_MS: u64 = 150;

#[cfg(windows)]
fn windows_now_ms() -> u64 {
    SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap_or_default()
        .as_millis()
        .min((u64::MAX >> 2) as u128) as u64
}

#[cfg(windows)]
fn fresh_wheel_bits(wheel_event: u64, now_ms: u64) -> u64 {
    let event_time = wheel_event >> 2;
    if now_ms.saturating_sub(event_time) <= WHEEL_EVENT_TTL_MS {
        wheel_event & 0b11
    } else {
        0
    }
}

#[cfg(windows)]
pub(crate) fn record_mouse_wheel(delta: winit::event::MouseScrollDelta) {
    let vertical = match delta {
        winit::event::MouseScrollDelta::LineDelta(_, y) => y as f64,
        winit::event::MouseScrollDelta::PixelDelta(position) => position.y,
    };

    let bit = if vertical > 0.0 {
        WHEEL_UP_BIT
    } else if vertical < 0.0 {
        WHEEL_DOWN_BIT
    } else {
        0
    };

    if bit != 0 {
        let now = windows_now_ms();
        let _ = WINDOWS_MOUSE_WHEEL_STATE.fetch_update(
            Ordering::Relaxed,
            Ordering::Relaxed,
            |previous| {
                let previous_time = previous >> 2;
                let pending = if now.saturating_sub(previous_time) <= WHEEL_EVENT_TTL_MS {
                    previous & 0b11
                } else {
                    0
                };
                Some((now << 2) | pending | bit)
            },
        );
    }
}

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
        if (unsafe { GetAsyncKeyState(virtual_key) } as u16 & 0x8000) != 0 {
            let index = key.usize();
            state[index / 8] |= 1 << (index % 8);
        }
    }

    // Windows reports wheel movement as an event, not a held key state.
    // Consume the raw wheel event collected by the Winit device-event handler.
    let wheel_event = WINDOWS_MOUSE_WHEEL_STATE.swap(0, Ordering::AcqRel);
    let wheel_state = fresh_wheel_bits(wheel_event, windows_now_ms());
    for (key, bit) in [
        (KeyCode::MouseWheelUp, WHEEL_UP_BIT),
        (KeyCode::MouseWheelDown, WHEEL_DOWN_BIT),
    ] {
        if wheel_state & bit != 0 {
            let index = key.usize();
            state[index / 8] |= 1 << (index % 8);
        }
    }

    state
}

#[cfg(windows)]
fn windows_virtual_key(key: KeyCode) -> Option<i32> {
    let index = key.usize();
    if (KeyCode::Num0 as usize..=KeyCode::Num9 as usize).contains(&index) {
        return Some(0x30 + index as i32 - KeyCode::Num0 as i32);
    }
    if (KeyCode::A as usize..=KeyCode::Z as usize).contains(&index) {
        return Some(0x41 + index as i32 - KeyCode::A as i32);
    }

    Some(match key {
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
        KeyCode::Num0
        | KeyCode::Num1
        | KeyCode::Num2
        | KeyCode::Num3
        | KeyCode::Num4
        | KeyCode::Num5
        | KeyCode::Num6
        | KeyCode::Num7
        | KeyCode::Num8
        | KeyCode::Num9
        | KeyCode::A
        | KeyCode::B
        | KeyCode::C
        | KeyCode::D
        | KeyCode::E
        | KeyCode::F
        | KeyCode::G
        | KeyCode::H
        | KeyCode::I
        | KeyCode::J
        | KeyCode::K
        | KeyCode::L
        | KeyCode::M
        | KeyCode::N
        | KeyCode::O
        | KeyCode::P
        | KeyCode::Q
        | KeyCode::R
        | KeyCode::S
        | KeyCode::T
        | KeyCode::U
        | KeyCode::V
        | KeyCode::W
        | KeyCode::X
        | KeyCode::Y
        | KeyCode::Z => unreachable!("alphanumeric keys were handled above"),
    })
}


#[cfg(all(test, windows))]
mod windows_wheel_tests {
    use super::{fresh_wheel_bits, WHEEL_DOWN_BIT, WHEEL_EVENT_TTL_MS, WHEEL_UP_BIT};

    #[test]
    fn recent_wheel_event_is_preserved() {
        let event_time = 1_000;
        let event = (event_time << 2) | WHEEL_UP_BIT;
        assert_eq!(fresh_wheel_bits(event, event_time + 100), WHEEL_UP_BIT);
    }

    #[test]
    fn expired_wheel_event_is_ignored() {
        let event_time = 1_000;
        let event = (event_time << 2) | WHEEL_DOWN_BIT;
        assert_eq!(
            fresh_wheel_bits(event, event_time + WHEEL_EVENT_TTL_MS + 1),
            0
        );
    }

    #[test]
    fn rapid_opposite_wheel_directions_are_preserved_together() {
        let event_time = 1_000;
        let event = (event_time << 2) | WHEEL_UP_BIT | WHEEL_DOWN_BIT;
        assert_eq!(
            fresh_wheel_bits(event, event_time + 1),
            WHEEL_UP_BIT | WHEEL_DOWN_BIT
        );
    }
}
