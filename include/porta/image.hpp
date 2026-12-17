// A decoded picture: the value type libraries hand pixels to each other in, so that two of them
// agree on it without either depending on the other. Decoding and encoding are their users' business.
#pragma once
#include <cstdint>
#include <vector>

namespace porta {

struct Image {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba; // width * height * 4 bytes, rows from the top, each left to right
    bool valid() const { return width > 0 && height > 0 && static_cast<int>(rgba.size()) == width * height * 4; }
};

} // namespace porta
