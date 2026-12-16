// porta::BinaryStream and porta::ReadOnlyBinaryStream: every encoding written and read back, known
// byte patterns, and the overflow latch on short or malformed input.
#include "porta/binary_stream.hpp"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>

namespace {

int failures = 0;
void check(bool ok, const char* what) {
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) failures++;
}

porta::ReadOnlyBinaryStream reader(const std::string& bytes) { return {bytes.data(), bytes.size()}; }

} // namespace

int main() {
    std::printf("binary stream tests\n");

    // Round trip of every encoding.
    porta::BinaryStream out;
    out.writeByte(0xab);
    out.writeBool(true);
    out.writeUnsignedShort(0xbeef);
    out.writeInt(-123456);
    out.writeUnsignedInt(0xdeadbeef);
    out.writeUnsignedInt64(0x0123456789abcdefull);
    out.writeFloat(1.5f);
    out.writeSignedBigEndianInt(0x01020304);
    out.writeUnsignedVarInt(300);
    out.writeUnsignedVarInt64(std::numeric_limits<uint64_t>::max());
    out.writeVarInt(-2);
    out.writeVarInt(std::numeric_limits<int32_t>::min());
    out.writeVarInt64(std::numeric_limits<int64_t>::min());
    out.writeString("porta");
    out.writeBytes("xyz");

    const std::string bytes = out.buffer();
    porta::ReadOnlyBinaryStream in = reader(bytes);
    check(in.getByte() == 0xab && in.getBool(), "byte and bool");
    check(in.getUnsignedShort() == 0xbeef, "unsigned short");
    check(in.getInt() == -123456 && in.getUnsignedInt() == 0xdeadbeef, "32-bit integers");
    check(in.getUnsignedInt64() == 0x0123456789abcdefull, "64-bit integer");
    check(in.getFloat() == 1.5f, "float");
    check(in.getSignedBigEndianInt() == 0x01020304, "big-endian int");
    check(in.getUnsignedVarInt() == 300, "unsigned var-int");
    check(in.getUnsignedVarInt64() == std::numeric_limits<uint64_t>::max(), "unsigned 64-bit var-int");
    check(in.getVarInt() == -2 && in.getVarInt() == std::numeric_limits<int32_t>::min(), "zigzag var-ints");
    check(in.getVarInt64() == std::numeric_limits<int64_t>::min(), "zigzag 64-bit var-int");
    const size_t beforeString = in.pos();
    check(in.getString() == "porta", "string");
    check(in.bytesSince(beforeString) == std::string("\x05porta"), "bytesSince gives a field as received");
    check(in.getBytes(3) == "xyz", "raw bytes");
    check(!in.overflowed() && !in.hasDataLeft() && in.remaining() == 0, "everything read, nothing left");

    // Known byte patterns.
    porta::BinaryStream known;
    known.writeUnsignedVarInt(300);
    check(known.buffer() == std::string("\xac\x02"), "300 is AC 02 as a var-int");
    known = {};
    known.writeVarInt(-1);
    check(known.buffer() == std::string("\x01"), "-1 zigzags to 1");
    known = {};
    known.writeUnsignedShort(0x1234);
    check(known.buffer() == std::string("\x34\x12"), "scalars are little-endian");
    known = {};
    known.writeSignedBigEndianInt(1);
    check(known.buffer() == std::string("\x00\x00\x00\x01", 4), "the big-endian int is big-endian");

    // Overflow: a short read latches, and everything after reads as zero or empty.
    const std::string shortBuffer("\x01\x02", 2);
    porta::ReadOnlyBinaryStream cut = reader(shortBuffer);
    check(cut.getUnsignedInt() == 0 && cut.overflowed(), "a scalar past the end is 0 and latches");
    check(cut.getByte() == 0 && cut.getString().empty(), "later reads give nothing");

    const std::string longString("\x05"
                                 "ab",
                                 3);
    porta::ReadOnlyBinaryStream lying = reader(longString);
    check(lying.getString().empty() && lying.overflowed(), "a string longer than the buffer latches");

    const std::string endless("\xff\xff\xff\xff\xff\xff", 6);
    porta::ReadOnlyBinaryStream runaway = reader(endless);
    check(runaway.getUnsignedVarInt() == 0 && runaway.overflowed(), "a var-int that never ends latches");

    porta::ReadOnlyBinaryStream skipper = reader(shortBuffer);
    skipper.skip(1);
    check(skipper.pos() == 1 && !skipper.overflowed(), "skip within the buffer");
    skipper.skip(5);
    check(skipper.overflowed() && skipper.remaining() == 0, "skip past the end latches");

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
