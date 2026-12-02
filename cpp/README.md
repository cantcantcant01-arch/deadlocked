# Deadlocked C++ port

This directory is the native C++20 implementation track. The Rust code is retained as
the reference implementation; the C++ work is kept on the existing \`cpp-port\` branch.

## Current status

### Ported into C++ so far

- Shared player, bomb, entity, weapon, team, and skeleton data models
- Weapon index/name/icon/class mappings
- Core math, angle handling, world-to-screen projection, acceleration helpers, and ray geometry
- Configuration data structures and defaults for aim, player display, HUD, text, radar, colors, keys, and fonts
- Windows process discovery and documented Win32 process/module APIs
- Windows module/export/interface lookup, pattern scanning, process memory read/write wrappers, and game-window bounds discovery
- Native Windows mouse input wrapper using \`SendInput\`
- CMake targets and initial regression tests
- Windows and Linux CI workflow definition

### Not ported yet

- BVH/map collision parsing and ray-based visibility/penetration checks
- Remaining feature modules, including full aim/trigger/grenade behavior
- Full overlay renderer and settings UI
- Audio playback and asset/font integration
- Configuration file parsing and persistence
- Radar client, updater, and companion TCP/WebSocket server
- Complete Windows runtime validation against the game

**This is not a finished replacement for the Rust client yet.** The current executable is still
a development entry point; the Windows data-reader/features are library code and the original
overlay/settings UI is not yet present. Passing the shared-core tests does not demonstrate that
the game integration works.

## Build on Windows

Install Visual Studio with the **Desktop development with C++** workload and CMake.

From the repository root, open PowerShell and run:

\`\`\`powershell
cmake -S cpp -B cpp/build -A x64
cmake --build cpp/build --config Release
ctest --test-dir cpp/build -C Release --output-on-failure
\`\`\`

The initial executable is written to:

\`\`\`text
cpp\build\Release\deadlocked_cpp.exe
\`\`\`

To compile the Windows platform wrapper without enabling writes to another process, configure
with:

\`\`\`powershell
cmake -S cpp -B cpp/build-readonly -A x64 -DDEADLOCKED_READ_ONLY=ON
cmake --build cpp/build-readonly --config Release
\`\`\`

No anti-cheat bypass, stealth feature, or kernel driver is part of this port. Windows process
access can be denied by the operating system or game protections; this code does not attempt
to circumvent those protections.
