#pragma once
#include "snapperdab/types.hpp"
#include <string>

namespace snapperdab {
bool load_bgra_file(const std::string &path, FrameBgra &out);
bool load_bmp_bgra(const std::string &path, FrameBgra &out);
bool load_frame_file(const std::string &path, FrameBgra &out);
}
