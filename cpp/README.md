# Deadlocked C++ port

The native C++20 implementation is developed on this existing `cpp-port` branch. The
original Rust branches remain as reference implementations and have not been replaced.

## Implemented in C++ so far

- Shared player, bomb, weapon, team, entity, skeleton, and protocol data types
- Weapon index/name/icon/class conversions and skeleton connections
- Math, angle handling, projection, acceleration, and ray geometry
- Configuration structures and original defaults
- Windows process discovery, module enumeration, PE export lookup, pattern scanning,
  SchemaSystem access, and generated CS2 offsets
- Win32 process reads/writes and game-window bounds lookup
- Native Windows keyboard/mouse polling, press-edge detection, wheel events, and SendInput
- Initial player/entity cache and live game-data snapshot collection
- First settings behaviors: ESP toggle, no-flash, FOV setting, smoke settings, and recoil control
- Native Windows desktop shell with Overview, Preferences, and About pages; responsive profile controls and a minimum 760×580 window size
- Saved UI preferences (compact layout, diagnostics visibility, accent color, interface font, dark/light theme, last-opened page, window size, and maximized state)
- UI profile import/export, open-settings-folder action, automatic preference saving, restore-defaults confirmation, and strict malformed-profile validation
- Keyboard navigation shortcuts (Ctrl+1/2/3), Ctrl+S save, Ctrl+O import, Ctrl+E export, Ctrl+G open settings folder, Ctrl+R restore defaults, and F5 process-status refresh
- Automated tests for UI preference defaults, persistence, replacement, malformed profiles, invalid values, and non-overwriting backups for corrupt saved preferences
- Windows and Linux CI workflow with a downloadable Windows development artifact

## Still outstanding

- Complete overlay renderer and end-to-end app integration
- TOML configuration load/save for the full application config (UI preferences are saved separately)
- Remaining original client systems and their integration
- BVH/map parsing and collision/line-of-sight systems
- Radar communication and companion server
- End-to-end runtime validation against the current CS2 build

**This is not yet a finished replacement for the Rust client.** The Windows desktop application
is still a UI scaffold and does not attach to CS2 or provide game features. The ported game reader
is not proof that current game signatures or live behavior work correctly.

## Build on Windows

Install Visual Studio with the **Desktop development with C++** workload and CMake.

From the repository root, open PowerShell and run:

```powershell
cmake -S cpp -B cpp/build -A x64
cmake --build cpp/build --config Release
ctest --test-dir cpp/build -C Release --output-on-failure
```

The native Windows desktop shell is written to:

```text
cpp\build\Release\deadlocked_desktop.exe
```

The console diagnostic executable is written to:

```text
cpp\build\Release\deadlocked_cpp.exe
```

The Windows CI workflow publishes an artifact ZIP named
`deadlocked-windows-development-build` after the Windows build and tests pass.

To compile in read-only mode (disabling remote-process writes and recoil mouse movement):

```powershell
cmake -S cpp -B cpp/build-readonly -A x64 -DDEADLOCKED_READ_ONLY=ON
cmake --build cpp/build-readonly --config Release
```

No anti-cheat bypass, stealth feature, or kernel driver is included. Windows process access
may be denied by the operating system or game protections; the code does not try to circumvent
those protections.
