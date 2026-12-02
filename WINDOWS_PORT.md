# Windows port status

This branch is a separate Windows port-in-progress. The original Linux implementation remains on the `rust` branch.

## Windows platform work

- Native process discovery and memory access use Win32 process/module APIs.
- The mouse backend uses Win32 `SendInput`; it does not need the original Linux `uinput` driver.
- The GUI uses the Windows event loop and WGL.
- The overlay gets the CS2 client-window bounds from Win32.
- Windows keyboard and mouse-button hotkeys use `GetAsyncKeyState`; vertical mouse-wheel hotkeys use Winit raw device events captured while CS2 is focused. Wheel events expire after 150 ms and are delivered as a one-poll key press.
- The Windows SchemaSystem signature and TypeScope hash-table layout are separated from the Linux layout.
- Windows signatures are provided for the local-player controller, view matrix, global variables, SchemaSystem, build number, physics-query interface, and surface-properties manager. The physics and surface signatures are optional: if a game update changes them, those dependent features are skipped instead of blocking startup.

## Known Windows limitations

- The map BVH/penetration data path depends on the optional physics and surface-property scans. If either scan fails on a particular CS2 build, those features will not be available; normal entity/schema features can still initialize.
- Windows CI verifies compilation and tests, not live behavior inside CS2. The overlay, process reads, offsets, and feature behavior still need an actual Windows CS2 runtime check.
- No anti-cheat bypass, stealth mechanism, or kernel driver is included. Do not assume that the program is undetectable or safe for a game account.

## Windows CI

The workflow on this branch runs:

```powershell
cargo check --workspace --all-targets
cargo test --workspace --all-targets
cargo build --release --bin deadlocked
```

A successful build means the Windows source compiles; it does not by itself verify the current game signatures or prove every in-game feature works.
