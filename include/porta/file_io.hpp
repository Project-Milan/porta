// Whole-file reads. One fread of the file's size: `stringstream << rdbuf()` copies a character at a
// time through the stream machinery, which showed up as a tenth of boot (server packs, the vanilla
// pack's JSON, sound banks).
#pragma once
#include <optional>
#include <string>

namespace porta {

std::optional<std::string> readFile(const std::string& path);

} // namespace porta
