# porta

A small C++20 base library: logging, environment flags, whole-file reads, a binary stream and plain
vector and image types. It has no dependencies beyond the standard library.

The other [Project Milan](https://github.com/Project-Milan) libraries are built on it, so that they
log, read their settings and parse bytes the same way.

> Porta is unofficial and is not affiliated with, endorsed by, or connected to Microsoft or Mojang.
> It contains none of their code.

## What is in it

| Header | What it gives |
|---|---|
| `porta/log.hpp` | Levelled logging by area, filtered at compile time and at run time |
| `porta/flag.hpp` | Environment variables as named, typed, read-once values |
| `porta/binary_stream.hpp` | A bounds-checked little-endian reader, and the matching writer |
| `porta/file_io.hpp` | Reading a whole file in one call |
| `porta/vec.hpp` | Plain `Vec2`, `Vec3` and `Vec4` value types, shared so libraries agree on them |
| `porta/image.hpp` | A plain RGBA8 `Image` value type, shared the same way |
| `porta/thread_name.hpp` | Naming threads for profilers and debuggers |
| `porta/lifetime.hpp` | `PORTA_LIFETIMEBOUND`, so Clang rejects a dangling temporary |
| `porta/safe_buffers.hpp` | Fences for code built with Clang's `-Wunsafe-buffer-usage` |

### Logging

```cpp
#include "porta/log.hpp"

inline const porta::log::Area kNet{"net"};

PORTA_INFO(kNet, "connected to {}:{}", host, port);
PORTA_DEBUG(kNet, "{} bytes", size);
```

An area is a named part of a program. Each library declares its own, and two areas declared with the
same name are the same area. A program may declare up to 64.

Every area logs at `info` and above unless told otherwise. `porta::log::configure("warn,net=debug")`
sets a level for every area and then overrides for single ones. The `PORTA_LOG` environment
variable takes the same text.

Levels below `PORTA_LOG_ACTIVE_LEVEL` are removed at compile time: their arguments are never
evaluated, though the format string is still checked.

Messages go to stderr. `porta::log::setSink` sends them somewhere else.

### Flags

```cpp
#include "porta/flag.hpp"

const porta::Flag kWorkers{"APP_WORKERS", "worker thread count"};

int main() {
    porta::flags::boot("APP_");
    const int workers = kWorkers.as<int>(4);
}
```

The environment is copied once, before `main`, so a flag's value never changes while the program
runs. Flags are declared at namespace scope and register themselves. `boot("APP_")` prints every
flag the program knows when `APP_FLAGS=help` is set, and otherwise reports any `APP_*` variable in
the environment that no flag reads, which catches misspelt names.

### Binary stream

```cpp
#include "porta/binary_stream.hpp"

porta::ReadOnlyBinaryStream in(data, size);
const uint32_t count = in.getUnsignedVarInt();
const std::string name = in.getString();
if (in.overflowed()) return fail();
```

A read past the end does not throw or read out of bounds. It marks the stream as overflowed and
returns zero or an empty string, as does every read after it, so a whole structure can be read and
checked once at the end. `porta::BinaryStream` writes the same encodings.

The streams assume a little-endian host, checked at compile time.

## Building

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

To use it from another CMake project, add this repository as a subdirectory (or through
`FetchContent`) and link `porta::porta`.

Porta is written for Clang and GCC on macOS, iOS and Linux. It uses POSIX calls for thread names and
terminal detection, so it does not build with MSVC as it stands.

## Licence

Public domain, under the [Unlicense](LICENSE). No copyright is claimed.

This project makes heavy use of Claude and Claude Code, Anthropic's AI model and coding tool.
