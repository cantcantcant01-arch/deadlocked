# Windows port status

This branch contains the initial native Windows platform layer for Deadlocked.

## Changes in this branch

- Adds a Windows process backend using documented Win32 process and module-enumeration APIs.
- Adds a Windows mouse backend using the documented \`SendInput\` API. No third-party virtual-mouse driver is required.
- Selects Windows or Linux platform modules with conditional compilation.
- Enables the WGL graphics backend and the native Windows event loop.
- Keeps the original Linux implementation on the \`rust\` branch.

## Important compatibility status

This is an **experimental port in progress**, not a verified working Windows CS2 build.

The original project's memory signatures and offset discovery were written for the Linux CS2 binaries. Windows uses different PE modules and binary layouts. The existing signature patterns in the shared game logic still need Windows-specific validation and adaptation. A successful Rust compilation would only verify the Windows platform code; it would not prove that the game data is read correctly or that any feature works in CS2.

No anti-cheat bypass or kernel driver is included. Do not assume that running this branch is undetectable or safe for a game account.

## Build check

On a Windows machine with the stable Rust toolchain installed:

\`\`\`powershell
cargo check --workspace --all-targets
cargo build --release --bin deadlocked
\`\`\`

The GitHub Actions workflow on this branch runs these checks on \`windows-latest\`.
