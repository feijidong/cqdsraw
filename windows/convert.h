#pragma once
#include <filesystem>
namespace fs = std::filesystem;
// Return 0 on success, 2 for unreadable RAW, 3 for a write error, 4 for name conflict.
int convert(const fs::path &src, const fs::path &dest, int quality);
