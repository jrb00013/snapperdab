#include "snapperdab/time_util.hpp"
#include <chrono>
#include <cstdio>
#include <iomanip>
#include <sstream>

namespace snapperdab {

uint64_t unix_ms_now() {
  using namespace std::chrono;
  return (uint64_t)duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

std::string format_session_id(uint64_t unix_ms) {
  std::ostringstream os;
  os << "sess-" << unix_ms;
  return os.str();
}

std::string pad_seq(uint64_t seq, int width) {
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%0*llu", width, (unsigned long long)seq);
  return buf;
}

} // namespace snapperdab
