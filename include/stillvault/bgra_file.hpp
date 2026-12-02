#pragma once
#include "stillvault/types.hpp"
#include <string>

namespace stillvault {
bool load_bgra_file(const std::string &path, FrameBgra &out);
bool load_bmp_bgra(const std::string &path, FrameBgra &out);
}
