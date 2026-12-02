#pragma once
#include "snapperdab/types.hpp"
#include <cstdint>
#include <string>

namespace snapperdab {

struct IngestResult {
  bool kept = false;
  uint32_t crc = 0;
  uint64_t seq = 0;
  std::string path;
};

/* Dedup by CRC against last kept frame; write PNG when new. */
IngestResult ingest_frame(const std::string &session_dir,
                          SessionMeta &meta,
                          const FrameBgra &frame,
                          uint32_t last_crc,
                          bool force);

} // namespace snapperdab
