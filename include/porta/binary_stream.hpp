// A little-endian binary reader and writer, for file formats and network protocols built from
// fixed-width scalars, LEB128 var-ints (zigzag for the signed ones) and strings stored as an
// unsigned var-int length followed by the bytes.
//
// Reads are bounds-checked: on overrun the reader latches an error (`overflowed()`) and every
// further read returns zero or empty, so a truncated buffer fails cleanly instead of reading out of
// bounds. Check `overflowed()` once, after reading a whole structure.
#pragma once

#include "porta/safe_buffers.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace porta {

// Scalars are copied in host byte order, which is the wire's (little-endian).
static_assert(std::endian::native == std::endian::little, "ReadOnlyBinaryStream assumes a little-endian host");

class ReadOnlyBinaryStream {
public:
    // The one place a raw pointer + size comes in (the caller's buffer): everything after reads
    // through the span, bounds-checked.
    PORTA_UNSAFE_BUFFERS_BEGIN
    ReadOnlyBinaryStream(const uint8_t* data, std::size_t size) : mData(data, size) {}
    ReadOnlyBinaryStream(const char* data, std::size_t size) : mData(reinterpret_cast<const uint8_t*>(data), size) {}
    PORTA_UNSAFE_BUFFERS_END
    explicit ReadOnlyBinaryStream(std::span<const uint8_t> data) : mData(data) {}

    bool overflowed() const { return mOverflow; }
    std::size_t pos() const { return mPos; }
    std::size_t size() const { return mData.size(); }
    std::size_t remaining() const { return mPos <= mData.size() ? mData.size() - mPos : 0; }
    bool hasDataLeft() const { return !mOverflow && mPos < mData.size(); }
    // The bytes read since position `start` (to re-send a field exactly as received).
    std::string bytesSince(std::size_t start) const {
        const std::size_t end = std::min(mPos, mData.size());
        return start < end ? toString(mData.subspan(start, end - start)) : std::string();
    }

    uint8_t getByte() { return getRaw<uint8_t>(); }
    bool getBool() { return getByte() != 0; }
    uint16_t getUnsignedShort() { return getRaw<uint16_t>(); }
    int32_t getInt() { return static_cast<int32_t>(getRaw<uint32_t>()); }
    uint32_t getUnsignedInt() { return getRaw<uint32_t>(); }
    uint64_t getUnsignedInt64() { return getRaw<uint64_t>(); }
    float getFloat() { return std::bit_cast<float>(getRaw<uint32_t>()); }
    double getDouble() { return std::bit_cast<double>(getRaw<uint64_t>()); }

    // LEB128 unsigned var-int (little-endian base-128, 7 bits/byte).
    uint32_t getUnsignedVarInt() { return static_cast<uint32_t>(getVarIntRaw(5)); }
    uint64_t getUnsignedVarInt64() { return getVarIntRaw(10); }
    // Zigzag-decoded signed var-ints.
    int32_t getVarInt() {
        uint32_t u = getUnsignedVarInt();
        return static_cast<int32_t>((u >> 1) ^ (~(u & 1) + 1));
    }
    int64_t getVarInt64() {
        uint64_t u = getUnsignedVarInt64();
        return static_cast<int64_t>((u >> 1) ^ (~(u & 1) + 1));
    }

    // A string is an unsigned-var-int length followed by that many bytes.
    std::string getString() {
        uint32_t len = getUnsignedVarInt();
        if (mOverflow || len > remaining()) {
            mOverflow = true;
            return {};
        }
        std::string s = toString(mData.subspan(mPos, len));
        mPos += len;
        return s;
    }

    // Big-endian int32.
    int32_t getSignedBigEndianInt() {
        uint32_t v = getRaw<uint32_t>();
        return static_cast<int32_t>(__builtin_bswap32(v));
    }
    // Raw bytes into `out` (latches overflow if short).
    std::string getBytes(std::size_t n) {
        if (mOverflow || n > remaining()) {
            mOverflow = true;
            return {};
        }
        std::string s = toString(mData.subspan(mPos, n));
        mPos += n;
        return s;
    }

    // Skip n bytes (clamped; latches overflow if short).
    void skip(std::size_t n) {
        if (n > remaining()) {
            mOverflow = true;
            mPos = mData.size();
        } else {
            mPos += n;
        }
    }

private:
    static std::string toString(std::span<const uint8_t> bytes) { return {bytes.begin(), bytes.end()}; }

    template <typename T>
    T getRaw() {
        if (mOverflow || sizeof(T) > remaining()) {
            mOverflow = true;
            return 0;
        }
        std::array<uint8_t, sizeof(T)> b;
        std::ranges::copy(mData.subspan(mPos, sizeof(T)), b.begin());
        mPos += sizeof(T);
        return std::bit_cast<T>(b); // LE host (static_assert above)
    }

    uint64_t getVarIntRaw(int maxBytes) {
        uint64_t result = 0;
        for (int i = 0; i < maxBytes; ++i) {
            uint8_t b = getByte();
            if (mOverflow) return 0;
            result |= static_cast<uint64_t>(b & 0x7f) << (7 * i);
            if ((b & 0x80) == 0) return result;
        }
        mOverflow = true; // var-int too long
        return 0;
    }

    std::span<const uint8_t> mData;
    std::size_t mPos = 0;
    bool mOverflow = false;
};

// The writing half: the same encodings, appended to an owned buffer.
class BinaryStream {
public:
    const std::string& buffer() const { return mBuf; }
    std::string take() { return std::move(mBuf); }
    std::size_t size() const { return mBuf.size(); }

    void writeByte(uint8_t v) { mBuf.push_back(static_cast<char>(v)); }
    void writeBool(bool v) { writeByte(v ? 1 : 0); }
    void writeUnsignedShort(uint16_t v) { putRaw(v); }
    void writeInt(int32_t v) { putRaw(static_cast<uint32_t>(v)); }
    void writeUnsignedInt(uint32_t v) { putRaw(v); }
    void writeUnsignedInt64(uint64_t v) { putRaw(v); }
    void writeFloat(float f) { putRaw(std::bit_cast<uint32_t>(f)); }
    void writeSignedBigEndianInt(int32_t v) { putRaw(__builtin_bswap32(static_cast<uint32_t>(v))); }
    void writeUnsignedVarInt(uint32_t v) { putVarInt(v); }
    void writeUnsignedVarInt64(uint64_t v) { putVarInt(v); }
    void writeVarInt(int32_t v) { putVarInt(static_cast<uint32_t>((v << 1) ^ (v >> 31))); }
    void writeVarInt64(int64_t v) { putVarInt(static_cast<uint64_t>((v << 1) ^ (v >> 63))); }
    void writeString(const std::string& s) {
        writeUnsignedVarInt(static_cast<uint32_t>(s.size()));
        mBuf += s;
    }
    void writeBytes(const std::string& s) { mBuf += s; }

private:
    template <typename T>
    void putRaw(T v) {
        const auto b = std::bit_cast<std::array<char, sizeof(T)>>(v); // LE host
        mBuf.append(b.begin(), b.end());
    }
    void putVarInt(uint64_t v) {
        do {
            uint8_t b = v & 0x7f;
            v >>= 7;
            if (v) b |= 0x80;
            writeByte(b);
        } while (v);
    }
    std::string mBuf;
};

} // namespace porta
