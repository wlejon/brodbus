# brodbus

[![CI](https://github.com/wlejon/brodbus/actions/workflows/ci.yml/badge.svg)](https://github.com/wlejon/brodbus/actions/workflows/ci.yml)

C++20 D-Bus wrapper layer built on `sd-bus` (`libsystemd >= 246`), providing
RAII connections, message serialization, signal matching, cached properties,
and isolated `dbus-daemon` test fixtures.

Part of the **[bro ecosystem](https://github.com/wlejon/bro/blob/main/docs/ecosystem.md)**,
backing [broseat](https://github.com/wlejon/broseat) and [helm](https://github.com/wlejon/helm) (`helm/libs/{brosys,brocred,broportal,brompris}`).

## Platform Support & Components

- **Linux**: Full `sd-bus` implementation (`Bus`, `Slot`, `Message`,
  `PropertyCache`, `Error`, `PrivateBus`), including automatic `Hello`
  handshakes on private bus addresses.
- **Windows & macOS**: Compiles and links cleanly with zero external
  dependencies (`src/unavailable.cpp`); value types work everywhere and bus
  entry points fail cleanly with `"D-Bus is only supported on Linux"`.

## Quick Start

```cpp
#include <brodbus/brodbus.h>

std::string err;
auto bus = brodbus::Bus::open_user(&err); // or open_system() / open_address()
if (!bus) return 1;

bus->request_name("org.example.MyService", 0, &err);

auto slot = bus->add_match(
    "type='signal',interface='org.freedesktop.DBus',member='NameOwnerChanged'",
    [](brodbus::Message& msg) {
        std::string name, old_owner, new_owner;
        msg.read_string(&name);
        msg.read_string(&old_owner);
        msg.read_string(&new_owner);
    });

brodbus::PropertyCache cache(*bus, "org.freedesktop.systemd1",
                             "/org/freedesktop/systemd1",
                             "org.freedesktop.systemd1.Manager");
cache.refresh(&err);
std::string version = cache.get_string("Version");

while (running) {
    bus->wait(1000000); // 1s timeout
    bus->process();
}
```

## Building

Requires CMake 3.24+ and a C++20 compiler. Linux needs `libsystemd` >= 246
(`libsystemd-dev` on Debian/Ubuntu, `systemd-libs` on Arch) plus `dbus-daemon`
for live bus tests; Windows and macOS need no external libraries.

```bash
# Linux / macOS
cmake -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
ctest --test-dir build-release --output-on-failure
```

```powershell
# Windows (MSVC)
cmake -B build
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### Consuming in CMake

```cmake
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/bro_deps.cmake)
bro_dependency(brodbus OPTIONS BRODBUS_BUILD_TESTS=OFF)
target_link_libraries(your_target PRIVATE brodbus::brodbus)
```

Option: `BRODBUS_BUILD_TESTS` (default `ON` when top-level, `OFF` when embedded).

## Documentation

- [API Reference & Testing Guide](docs/reference.md) — ecosystem consumers,
  RAII classes (`Bus`, `Slot`, `Message`, `PropertyCache`, `Error`), header
  table, `PrivateBus` fixture, and full test matrix.

## License

[MIT](LICENSE)
