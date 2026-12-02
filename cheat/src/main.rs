use std::sync::Arc;

use shared::Data;
use utils::{
    Channel, Mutex,
    log::{Level, LoggerOptions},
};
#[cfg(target_os = "linux")]
use winit::platform::x11::EventLoopBuilderExtX11;

use crate::{config::BASE_PATH, parser::clear_cache, ui::app::App};

mod audio;
mod config;
mod constants;
mod cs2;
mod error;
mod font;
mod game;
mod math;
mod message;
mod os;
mod parser;
mod radar;
mod ui;
mod update;

#[cfg(not(any(target_os = "linux", windows)))]
compile_error!("only Linux and Windows are supported.");

fn main() {
    let debug = std::env::args().any(|arg| arg == "--debug");
    utils::log::init_ext(
        LoggerOptions::default()
            .level(if debug { Level::Debug } else { Level::Info })
            .file(BASE_PATH.join("deadlocked.log"))
            .truncate(true),
    )
    .expect("failed to initialize logger");

    if std::env::args().any(|arg| arg == "--clear-cache") {
        utils::info!("clearing bvh cache");
        clear_cache();
    }

    let (channel_gui_game, channel_game) = Channel::new();
    let (channel_gui_radar, channel_radar) = Channel::new();
    let data = Arc::new(Mutex::new(Data::default()));
    let data_game = data.clone();
    let data_radar = data.clone();

    std::thread::spawn(move || {
        game::GameManager::new(channel_game, data_game).run();
    });

    std::thread::spawn(move || {
        radar::Radar::new(channel_radar, data_radar).run();
    });

    let event_loop_result = {
        #[cfg(target_os = "linux")]
        {
            winit::event_loop::EventLoop::builder().with_x11().build()
        }
        #[cfg(windows)]
        {
            winit::event_loop::EventLoop::builder().build()
        }
    };
    let event_loop = match event_loop_result {
        Ok(event_loop) => event_loop,
        Err(err) => {
            utils::error!("failed to create event loop: {err}");
            return;
        }
    };
    #[cfg(windows)]
    event_loop.listen_device_events(winit::event_loop::DeviceEvents::Always);
    event_loop.set_control_flow(winit::event_loop::ControlFlow::Poll);
    let mut app = App::new(channel_gui_game, channel_gui_radar, data);
    event_loop.run_app(&mut app).unwrap();
}
