#pragma once
#include "snapperdab/types.hpp"
#include <cstdint>

namespace snapperdab {

/* Difference hash of a BGRA frame. Nearby frames stay close in Hamming space. */
uint64_t frame_dhash(const FrameBgra &frame);
int hamming64(uint64_t a, uint64_t b);

} // namespace snapperdab
