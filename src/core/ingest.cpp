#include "snapperdab/ingest.hpp"
#include "snapperdab/crc32.hpp"
#include "snapperdab/png_write.hpp"
#include "snapperdab/time_util.hpp"
#include "snapperdab/vault.hpp"
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;
namespace snapperdab {

IngestResult ingest_frame(const std::string &session_dir, SessionMeta &meta,
                          const FrameBgra &frame, uint32_t last_crc, bool force) {
  IngestResult r;
  if (frame.width <= 0 || frame.height <= 0 || frame.pixels.empty()) return r;

  r.crc = snapperdab_crc32(frame.pixels.data(), frame.pixels.size());
  meta.frames_seen += 1;
  r.seq = meta.frames_seen;
  const uint64_t ts = unix_ms_now();
  const bool same = (meta.frames_kept > 0 && r.crc == last_crc && !force);
  r.kept = !same;

  std::string rel;
  if (r.kept) {
    rel = "frames/" + pad_seq(meta.frames_kept + 1) + ".png";
    auto abs = fs::path(session_dir) / rel;
    int rc = snapperdab_write_png_bgra(abs.string().c_str(), frame.width, frame.height,
                                       frame.pixels.data(), frame.pixels.size());
    if (rc != 0) {
      std::cerr << "png write failed rc=" << rc << " path=" << abs << "\n";
      r.kept = false;
      session_append_index(session_dir, r.seq, r.crc, "", ts, false);
      session_write_meta(session_dir, meta);
      return r;
    }
    meta.frames_kept += 1;
    r.path = abs.string();
  }
  session_append_index(session_dir, r.seq, r.crc, rel, ts, r.kept);
  session_write_meta(session_dir, meta);
  return r;
}

} // namespace snapperdab
