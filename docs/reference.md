# brodbus API Reference & Testing Guide

This document details `brodbus`'s ecosystem role, platform semantics, RAII
classes, headers, build integration, and private-bus test suite.

## Ecosystem Role & Platform Support

Within the [bro ecosystem](https://github.com/wlejon/bro/blob/main/docs/ecosystem.md),
`brodbus` is the shared D-Bus substrate for Linux system and portal libraries:
- **[brosys](https://github.com/wlejon/brosys)**: power, network,
  notifications, and system tray.
- **[brocred](https://github.com/wlejon/brocred)**: Secret Service provider and
  Polkit agent.
- **[broseat](https://github.com/wlejon/broseat)**: logind sessions, seat
  device management, and systemd user manager units.
- **[broportal](https://github.com/wlejon/broportal)**: `xdg-desktop-portal`
  backend (file picker, screenshot, screencast, remote desktop, settings,
  inhibitors, shortcuts).

`brodbus` targets **Linux** using `sd-bus` from `libsystemd >= 246`. On
**Windows and macOS**, `src/unavailable.cpp` provides clean stubs: all headers
compile and link unconditionally, value types work everywhere, and connection
or bus entry points fail cleanly with `"D-Bus is only supported on Linux"`, so
downstream libraries link `brodbus::brodbus` without `#ifdef` guards.

## Core Classes

- **`Bus` (`bus.h`)**: RAII wrapper around `sd_bus*` (`sd_bus_flush_close_unref`).
  - `open_system()`: connects to the system bus.
  - `open_user()`: connects to the user session bus with automatic fallback to
    `/run/user/<uid>/bus`.
  - `open_address(address)`: connects to arbitrary bus addresses (such as
    private test daemons), setting `sd_bus_set_bus_client(bus, 1)` so the
    mandatory `Hello` handshake completes cleanly.
  - Event loop integration: `process()`, `wait()`, `flush()`, and `get_fd()`
    for `poll`/`epoll` integration.
  - Names: `request_name()`, `release_name()`, `unique_name()`.
  - Method calls & signals: `new_method_call()`, `new_signal()`, `call()`,
    `send()`, `emit_signal()`, `call_method()`.
  - Typed property access: `get_property_bool()`, `get_property_string()`,
    `get_property_uint32()`, `set_property_*()`, etc.
- **`Slot` (`slot.h`)**: RAII wrapper for `sd_bus_slot*` (`sd_bus_slot_unref`),
  managing signal match lifetime and dispatch callbacks.
- **`Message` (`message.h`)**: RAII wrapper around `sd_bus_message*`.
  - Header inspection: `get_path()`, `get_interface()`, `get_member()`,
    `get_sender()`, `get_destination()`, `get_signature()`.
  - Basic types: `bool`, `uint8_t`, `int16_t`, `uint16_t`, `int32_t`,
    `uint32_t`, `int64_t`, `uint64_t`, `double`, `std::string`, `ObjectPath`,
    `UnixFd`.
  - Container operations: `open_container()`, `close_container()`,
    `enter_container()`, `exit_container()`, `peek_type()`, `rewind()`,
    `at_end()`.
  - Collections & variants: `append_string_list()`, `read_string_list()`,
    `append_byte_list()`, `read_byte_list()`, `append_variant()`,
    `read_variant()`.
  - Replies: `new_method_return()`, `new_method_error()`.
- **`PropertyCache` (`property_cache.h`)**: Caches interface properties via
  `GetAll` and keeps them synchronized in real time by matching
  `org.freedesktop.DBus.Properties.PropertiesChanged`.
  - Queries: `has_property()`, `get()`, `all()`, typed getters (`get_bool()`,
    `get_string()`, `get_uint32()`, ...).
  - Callbacks: `on_change()` and `on_invalidate()`.
- **`Error` (`error.h`)**: RAII wrapper around `sd_bus_error`
  (`sd_bus_error_free`) with `"Name: Message"` formatting and `errno` mapping.
- **`PrivateBus` (`private_bus.h`)**: Test fixture that spawns an isolated
  `dbus-daemon --session --nofork --nopidfile --print-address=1`, reads its
  socket address, exposes `DBUS_SESSION_BUS_ADDRESS`, and terminates cleanly on
  destruction via `SIGTERM` and `waitpid`.

## Header Table

| Header | Contents |
| :--- | :--- |
| `types.h` | `ObjectPath`, `UnixFd`, `PropertyValue` variant, type inspection |
| `error.h` | `Error`: RAII `sd_bus_error` management and formatting |
| `slot.h` | `Slot`: RAII `sd_bus_slot` signal match holder |
| `message.h` | `Message`: serialization, containers, typed reading/writing |
| `bus.h` | `Bus`: connection, event loop, names, calls, signals, properties |
| `property_cache.h` | `PropertyCache`: `GetAll` query, real-time property sync |
| `private_bus.h` | `PrivateBus`: isolated test daemon lifecycle |
| `brodbus.h` | Master umbrella header |

## CMake Dependency Resolution & Options

Ecosystem consumers declare `brodbus` with `bro_dependency()`
(`cmake/bro_deps.cmake`): an outer project target wins, else `../brodbus`
beside the top-level project, else the head of `main` fetched at configure time
(override with `-DFETCHCONTENT_SOURCE_DIR_BRODBUS=<path>`).

- `BRODBUS_BUILD_TESTS`: Build tests (default `ON` when top-level, `OFF` when
  included via `add_subdirectory`).

## Test Suite & Private Bus Fixture

Test assertions use `tests/check.h` (active in every configuration, no
`assert()`). Tests that cannot run in the current environment exit with code 77
and print the reason so `ctest` reports them as skipped.

| Test | Platform | Target / Environment | Oracle |
|---|---|---|---|
| `test_types` | Everywhere | In-process | Variant type storage, type queries, object path validation, unix fd holding |
| `test_unavailable` | Windows, macOS | In-process | All entry points fail with `"D-Bus is only supported on Linux"` |
| `test_error` | Linux | In-process | RAII error creation, errno translation, reset, string formatting |
| `test_slot` | Linux | In-process | RAII slot wrapping, release, move semantics, lifetime termination |
| `test_private_bus` | Linux | Spawned `dbus-daemon` | Starting, address discovery, environment export, stopping, restarting |
| `test_message` | Linux | Private `dbus-daemon` | Message header inspection, basic types, container nesting (array/dict), variant read/write, reply generation |
| `test_bus` | Linux | Private `dbus-daemon` | Connection creation, address connection with `Hello` handshake, name request/release, synchronous method calls, signal emission and matching |
| `test_property_cache` | Linux | Private `dbus-daemon` | Initial `GetAll` refresh, change callbacks, invalidation handling, typed getters |

- **Test isolation**: All Linux D-Bus tests run against `PrivateBus` on an
  ephemeral UNIX socket and never touch the host's session or system bus.
- **CI skipping**: When `dbus-daemon` is not installed, live bus tests exit 77
  (skipped) with an explanatory message.
