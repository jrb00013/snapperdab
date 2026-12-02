#pragma once
#include <cstdint>
#include <string>

namespace stillvault {
uint64_t unix_ms_now();
std::string format_session_id(uint64_t unix_ms);
std::string pad_seq(uint64_t seq, int width = 6);
} // namespace stillvault
