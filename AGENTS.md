# brodbus — Agent Guide

## Role & API Surface
- **Role**: C++20 RAII wrapper around `sd-bus` (`libsystemd >= 246`) for Linux D-Bus connections, message serialization, signal matching, cached properties, and isolated `PrivateBus` test fixtures. Compiles honest unavailable stubs on Windows and macOS with zero external dependencies.
- **Namespace**: `brodbus` (umbrella header `<brodbus/brodbus.h>`).
- **JS API status**: C++-only — no `<name>_api` target or Bronze bindings.
- **Consumers**: `broseat` and `helm` (`helm/libs/{brosys,brocred,broportal,brompris}`).

## Build & Test
```bash
# Linux / macOS (Ninja)
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure

# Windows (MSVC / Visual Studio 2022)
cmake -B build
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```
- Portable: `test_types`; Windows/macOS: `test_unavailable`; Linux: `test_error`, `test_slot`, `test_private_bus`, `test_message`, `test_bus`, `test_property_cache`.
- Live Linux bus tests spawn ephemeral `dbus-daemon` instances via `PrivateBus` and skip (exit 77) if `dbus-daemon` is unavailable.

## CMake Targets & Options
- **Targets**: `brodbus` (alias `brodbus::brodbus`, static library).
- **Options**:
  - `BRODBUS_BUILD_TESTS` (`ON` top-level / `OFF` embedded) — build ctest suite.

## Dependencies
- Zero sibling dependencies. Downstream repos resolve `brodbus` via `bro_dependency(brodbus GITHUB wlejon/brodbus)` (no git submodules).
- System: `Threads::Threads` (`PUBLIC`); on Linux `libsystemd >= 246` (`PRIVATE`) plus `dbus-daemon` for tests.
- Windows / macOS: zero external libraries.

## Directory Map
- `include/brodbus/` — public headers (`brodbus.h`, `bus.h`, `slot.h`, `message.h`, `property_cache.h`, `error.h`, `private_bus.h`, `types.h`).
- `src/` — portable `types.cpp`, Linux `sd-bus` wrappers, and non-Linux `unavailable.cpp`.
- `tests/` — unit tests, `PrivateBus`-isolated integration tests, and `check.h`.
- `docs/reference.md` — class reference and test suite matrix.

## Invariants
- Keep every source and documentation file strictly under 1,000 lines; decompose oversized files.
- Edit downstream consumers in their standalone sibling checkouts (`../broseat`, `../helm`), never inside `_deps/<name>-src`.
- Keep all Linux tests strictly isolated to `PrivateBus` so they never touch the host's session or system bus.
- On non-Linux hosts, every bus entry point must fail cleanly with `"D-Bus is only supported on Linux"` (no mock buses).
