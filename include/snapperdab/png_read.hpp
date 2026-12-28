#pragma once
#include "snapperdab/types.hpp"
#include <string>

namespace snapperdab {
bool load_png_bgra(const std::string &path, FrameBgra &out);
}
