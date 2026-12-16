#pragma once
// Safe Buffers (Clang's -Wunsafe-buffer-usage, for code that turns it on): no
// raw pointer arithmetic, unchecked [] on pointers / C arrays, or memcpy-style libc calls; spans,
// std::array and containers instead, which libc++ hardening bounds-checks.
//
// PORTA_UNSAFE_BUFFERS_BEGIN / _END fence the few places raw memory must come in (a pointer +
// size from a C API or the caller). Keep each fence small and say why it is sound.

#if defined(__clang__)
#define PORTA_UNSAFE_BUFFERS_BEGIN _Pragma("clang unsafe_buffer_usage begin")
#define PORTA_UNSAFE_BUFFERS_END _Pragma("clang unsafe_buffer_usage end")
#else
#define PORTA_UNSAFE_BUFFERS_BEGIN
#define PORTA_UNSAFE_BUFFERS_END
#endif
