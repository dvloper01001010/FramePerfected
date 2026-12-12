# FramePerfected v0.1.0

Initial Android64 Geode project scaffold.

## Current contents

- Geode mod entry point that logs when the mod loads.
- Shared macro input data model (recording TPS defaults to 240).
- Full-range offset scanner that preserves disjoint passing regions.
- Explicit `Pass`, `Fail`, and `Inconclusive` states.
- A host-side unit test for the scanner.

## Important limitations

This is **not yet a functional macro analyzer** and is not an installable `.geode` package.
The scanner only groups outcomes supplied by a replay validator. It does not replay
Geometry Dash, parse `.gdr`/`.gdr2` files, or calculate real frame windows yet.
Those require a real sample macro and a deterministic integration with the game's
replay/physics state.

The Android persistent-folder picker is also not implemented in this first scaffold.

## Target environment

The project metadata is initially set for the previously reported environment:
- Geode: 5.11.2
- Geometry Dash: 2.2081
- Android ABI: arm64-v8a (android64)

If your installed versions have changed, update `mod.json` and build against the
matching Geode SDK.

## Build prerequisites

You need:
- Geode CLI
- Matching Geode SDK and Android64 binaries
- Android NDK
- CMake and Ninja

From the project directory:

```bash
geode sdk install-binaries -p android64
geode build -p android64
```

The official Geode Android workflow uses the Android NDK and the matching
Geode Android64 SDK binaries. The generated `.geode` package is produced by
the Geode build system; it cannot be safely fabricated by renaming a ZIP.

## Test the independent scanner

On a desktop or Linux environment with a C++23 compiler:

```bash
g++ -std=c++23 -Wall -Wextra -pedantic \\
    tests/window_scanner_test.cpp src/core/WindowScanner.cpp \\
    -o window_scanner_test
./window_scanner_test
```

## Next implementation steps

1. Inspect a real macro recording and identify its exact format.
2. Implement and test its parser.
3. Implement Android folder selection with persistent URI permission.
4. Connect a deterministic replay validator to `scanOffsets`.
5. Validate tick consistency and player-state drift.
6. Add the in-game macro library and results UI.
