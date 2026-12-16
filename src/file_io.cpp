#include "porta/file_io.hpp"

#include <cstdio>

namespace porta {

std::optional<std::string> readFile(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return std::nullopt;
    std::string out;
    if (std::fseek(f, 0, SEEK_END) == 0) {
        const long size = std::ftell(f);
        if (size > 0) {
            out.resize(static_cast<size_t>(size));
            std::fseek(f, 0, SEEK_SET);
            out.resize(std::fread(out.data(), 1, out.size(), f));
        }
    }
    std::fclose(f);
    return out;
}

} // namespace porta
