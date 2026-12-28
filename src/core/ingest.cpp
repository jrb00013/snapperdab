#include "snapperdab/ingest.hpp"
#include "snapperdab/crc32.hpp"
#include "snapperdab/phash.hpp"
#include "snapperdab/png_write.hpp"
#include "snapperdab/time_util.hpp"
#include "snapperdab/vault.hpp"
#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;
namespace snapperdab {

IngestResult ingest_frame(const std::string &session_dir, SessionMeta &meta,
                          const FrameBgra &frame, const IngestOpts &opts) {
  IngestResult r;
  if (frame.width <= 0 || frame.height <= 0 || frame.pixels.empty()) return r;

  r.crc = snapperdab_crc32(frame.pixels.data(), frame.pixels.size());
  r.phash = frame_dhash(frame);
  meta.frames_seen += 1;
  r.seq = meta.frames_seen;
  const uint64_t ts = unix_ms_now();

  const bool have_prev = meta.frames_kept > 0;
  const bool crc_same = have_prev && r.crc == opts.last_crc;
  const bool near_same = have_prev && !opts.exact_only &&
                         hamming64(r.phash, opts.last_phash) <= opts.hamming;

  if (opts.force) {
    r.kept = true;
    r.reason = opts.force_reason ? opts.force_reason : "force";
  } else if (crc_same) {
    r.kept = false;
    r.reason = "crc";
  } else if (near_same) {
    r.kept = false;
    r.reason = "near";
  } else {
    r.kept = true;
    r.reason = have_prev ? "new" : "first";
  }

  std::string rel;
  if (r.kept) {
    rel = "frames/" + pad_seq(meta.frames_kept + 1) + ".png";
    auto abs = fs::path(session_dir) / rel;
    int rc = snapperdab_write_png_bgra(abs.string().c_str(), frame.width, frame.height,
                                       frame.pixels.data(), frame.pixels.size());
    if (rc != 0) {
      std::cerr << "png write failed rc=" << rc << " path=" << abs << "\n";
      r.kept = false;
      r.reason = "png-fail";
      session_append_index(session_dir, r.seq, r.crc, "", ts, false, r.phash, r.reason);
      session_write_meta(session_dir, meta);
      return r;
    }
    meta.frames_kept += 1;
    r.path = abs.string();
  }
  session_append_index(session_dir, r.seq, r.crc, rel, ts, r.kept, r.phash, r.reason);
  session_write_meta(session_dir, meta);
  return r;
}

IngestResult ingest_frame(const std::string &session_dir, SessionMeta &meta,
                          const FrameBgra &frame, uint32_t last_crc, bool force) {
  IngestOpts o;
  o.last_crc = last_crc;
  o.force = force;
  o.exact_only = true;
  o.force_reason = "force";
  return ingest_frame(session_dir, meta, frame, o);
}

} // namespace snapperdab
