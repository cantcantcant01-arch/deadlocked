# Deadlocked C++ port

This is a separate C++20 implementation track. The existing Rust implementation and its
branches are intentionally left unchanged while the port is developed.

## Current status

Milestone 1 is the shared data/model layer:

- Core vector and matrix value types
- Team, weapon, weapon-class, and skeleton-bone definitions
- Player, bomb, and entity data structures
- Weapon index, name, icon, and class conversions
- CMake build and basic regression tests

The Windows process layer, CS2 schema/offset discovery, game-state collection, feature
logic, overlay, settings UI, audio, and server are **not yet ported**. This first milestone
is not a working CS2 client and must not be treated as a finished replacement for the Rust
program.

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

The test executable verifies the shared conversions only. Passing these tests does not
verify game integration or runtime behavior.

## Porting order

1. Shared types and protocol compatibility.
2. Windows process and module abstraction.
3. CS2 schema, offsets, entity collection, and game state.
4. Feature modules and input handling.
5. Overlay rendering and settings UI.
6. Audio, update/config support, and the companion server.
7. Windows CI and end-to-end validation.

No anti-cheat bypass, stealth feature, or kernel driver is part of this port.
