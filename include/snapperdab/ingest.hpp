#pragma once
#include "snapperdab/types.hpp"
#include <cstdint>
#include <string>

namespace snapperdab {

struct IngestResult {
  bool kept = false;
  uint32_t crc = 0;
  uint64_t phash = 0;
  uint64_t seq = 0;
  std::string path;
  std::string reason;
};

struct IngestOpts {
  bool force = false;
  bool exact_only = false;
  int hamming = 4;
  uint32_t last_crc = 0;
  uint64_t last_phash = 0;
  const char *force_reason = "force";
};

/* Dedup by CRC, then near-dup dHash; write PNG when kept. force keeps even on a match. */
IngestResult ingest_frame(const std::string &session_dir,
                          SessionMeta &meta,
                          const FrameBgra &frame,
                          const IngestOpts &opts);

/* Compatibility wrapper: exact CRC + force flag. */
IngestResult ingest_frame(const std::string &session_dir,
                          SessionMeta &meta,
                          const FrameBgra &frame,
                          uint32_t last_crc,
                          bool force);

} // namespace snapperdab
