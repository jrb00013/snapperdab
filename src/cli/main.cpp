#include "snapperdab/bgra_file.hpp"
#include "snapperdab/capture.hpp"
#include "snapperdab/force_keep.hpp"
#include "snapperdab/identity.hpp"
#include "snapperdab/index.hpp"
#include "snapperdab/ingest.hpp"
#include "snapperdab/sheet.hpp"
#include "snapperdab/time_util.hpp"
#include "snapperdab/vault.hpp"
#include "snapperdab/version.hpp"
#include "snapperdab/build_info.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

namespace fs = std::filesystem;
using namespace snapperdab;

static std::atomic<bool> g_stop{false};
static void on_sigint(int) { g_stop = true; }

static void usage() {
  std::cerr
      << "snapperdab " << SNAPPERDAB_VERSION_STRING << " (" << SNAPPERDAB_BUILD_INFO << ")\n"
      << "  init     --game NAME [--iso HINT] --out DIR\n"
      << "  init     --from-pcsx2 [--window NEEDLE] --out DIR\n"
      << "  identify [--window NEEDLE] [--pcsx2-root DIR]\n"
      << "  session  --vault DIR [--window TITLE] [--interval-ms N]\n"
      << "  ingest   --session DIR --bmp FILE | --bgra FILE | --png FILE [--force] [--exact]\n"
      << "  grab     --vault DIR [--window NEEDLE] [--interval-ms N] [--count N]\n"
      << "           [--hotkey F8|none] [--no-share] [--backend auto|linux|windows]\n"
      << "           [--win-backend auto|gdi|wgc] [--exact] [--hamming N] [--sheet]\n"
      << "           count 0 = keep grabbing until Ctrl-C (default)\n"
      << "  sheet    --session DIR | --vault DIR\n"
      << "  status   --vault DIR [--sessions]\n";
}

static std::string flag_or(int argc, char **argv, const char *key, const std::string &def) {
  for (int i = 0; i + 1 < argc; ++i)
    if (std::string(argv[i]) == key) return argv[i + 1];
  return def;
}
static bool has_flag(int argc, char **argv, const char *key) {
  for (int i = 0; i < argc; ++i)
    if (std::string(argv[i]) == key) return true;
  return false;
}

static int cmd_init(int argc, char **argv) {
  std::string game = flag_or(argc, argv, "--game", "");
  std::string iso = flag_or(argc, argv, "--iso", "");
  std::string out = flag_or(argc, argv, "--out", "");
  std::string window = flag_or(argc, argv, "--window", "");
  if (out.empty()) { usage(); return 2; }
  if (has_flag(argc, argv, "--from-pcsx2")) {
    IdentityQuery q;
    q.window_needle = window;
    auto id = identify_game(q);
    if (!vault_init_identity(out, id)) { std::cerr << "init failed\n"; return 1; }
    std::cout << "vault ready: " << out << " game=" << id.game
              << " serial=" << id.serial << " iso=" << id.iso_path
              << " source=" << id.source << "\n";
    return 0;
  }
  if (game.empty()) { usage(); return 2; }
  if (!vault_init(out, game, iso)) { std::cerr << "init failed\n"; return 1; }
  std::cout << "vault ready: " << out << " game=" << game << "\n";
  return 0;
}

static int cmd_identify(int argc, char **argv) {
  IdentityQuery q;
  q.window_needle = flag_or(argc, argv, "--window", "");
  q.pcsx2_root = flag_or(argc, argv, "--pcsx2-root", "");
  auto id = identify_game(q);
  std::cout << "game:    " << id.game << "\n"
            << "serial:  " << (id.serial.empty() ? "(none)" : id.serial) << "\n"
            << "iso:     " << (id.iso_path.empty() ? "(none)" : id.iso_path) << "\n"
            << "source:  " << id.source << "\n"
            << "emu:     " << id.emulator << "\n";
  auto recent = pcsx2_recent_isos(q.pcsx2_root);
  std::cout << "recent:  " << recent.size() << "\n";
  for (auto &p : recent) std::cout << "  " << p << "\n";
  return 0;
}

static int cmd_session(int argc, char **argv) {
  std::string vault = flag_or(argc, argv, "--vault", "");
  std::string window = flag_or(argc, argv, "--window", "unknown");
  int interval = std::atoi(flag_or(argc, argv, "--interval-ms", "500").c_str());
  if (vault.empty()) { usage(); return 2; }
  SessionMeta seed;
  seed.window = window;
  seed.interval_ms = interval;
  auto dir = session_create(vault, seed);
  std::cout << dir << "\n";
  return 0;
}

static int cmd_ingest(int argc, char **argv) {
  std::string session = flag_or(argc, argv, "--session", "");
  std::string bmp = flag_or(argc, argv, "--bmp", "");
  std::string bgra = flag_or(argc, argv, "--bgra", "");
  std::string png = flag_or(argc, argv, "--png", "");
  bool force = has_flag(argc, argv, "--force");
  bool exact = has_flag(argc, argv, "--exact");
  int hamming = std::atoi(flag_or(argc, argv, "--hamming", "4").c_str());
  if (session.empty() || (bmp.empty() && bgra.empty() && png.empty())) { usage(); return 2; }
  FrameBgra frame;
  std::string path = !bmp.empty() ? bmp : (!bgra.empty() ? bgra : png);
  if (!load_frame_file(path, frame)) { std::cerr << "failed to load frame\n"; return 1; }
  auto meta = session_read_meta(session);
  IngestOpts opts;
  opts.force = force;
  opts.exact_only = exact;
  opts.hamming = hamming;
  opts.last_crc = read_last_kept_crc(session);
  opts.last_phash = read_last_kept_phash(session);
  opts.force_reason = "force";
  auto r = ingest_frame(session, meta, frame, opts);
  std::cout << (r.kept ? "KEPT" : "SKIP") << " seq=" << r.seq << " crc=0x" << std::hex << r.crc
            << " phash=0x" << r.phash << std::dec << " " << r.reason << " " << r.path << "\n";
  return 0;
}

static int cmd_status(int argc, char **argv) {
  std::string vault = flag_or(argc, argv, "--vault", "");
  if (vault.empty()) { usage(); return 2; }
  auto id = vault_read_identity(vault);
  std::cout << "vault: " << vault << "\n";
  std::cout << "game:  " << (id ? id->game : "(missing manifest)") << "\n";
  if (id) {
    if (!id->serial.empty()) std::cout << "serial: " << id->serial << "\n";
    if (!id->iso_path.empty()) std::cout << "iso:    " << id->iso_path << "\n";
  }
  size_t sessions = 0, frames = 0;
  std::error_code ec;
  for (auto &e : fs::directory_iterator(fs::path(vault) / "sessions", ec)) {
    if (!e.is_directory()) continue;
    sessions++;
    auto meta = session_read_meta(e.path().string());
    size_t pngs = 0;
    auto frames_dir = e.path() / "frames";
    if (fs::exists(frames_dir))
      for (auto &f : fs::directory_iterator(frames_dir))
        if (f.path().extension() == ".png") pngs++;
    frames += pngs;
    if (has_flag(argc, argv, "--sessions") || true) {
      std::cout << "  " << e.path().filename().string()
                << " window=" << meta.window
                << " kept=" << (meta.frames_kept ? meta.frames_kept : pngs)
                << " seen=" << meta.frames_seen << "\n";
    }
  }
  std::cout << "sessions: " << sessions << "\nframes:   " << frames << "\n";
  return 0;
}

static int cmd_sheet(int argc, char **argv) {
  std::string session = flag_or(argc, argv, "--session", "");
  std::string vault = flag_or(argc, argv, "--vault", "");
  if (session.empty() && vault.empty()) { usage(); return 2; }
  SheetResult r = !session.empty() ? write_session_sheet(session) : write_vault_gallery(vault);
  if (!r.ok) { std::cerr << "sheet failed: " << r.error << "\n"; return 1; }
  if (!r.sheet_png.empty()) std::cout << "sheet:   " << r.sheet_png << "\n";
  std::cout << "gallery: " << r.gallery_html << "\nframes:  " << r.frames << "\n";
  return 0;
}

static int cmd_grab(int argc, char **argv) {
  std::string vault = flag_or(argc, argv, "--vault", "");
  std::string window = flag_or(argc, argv, "--window", "");
  int interval = std::atoi(flag_or(argc, argv, "--interval-ms", "500").c_str());
  int count = std::atoi(flag_or(argc, argv, "--count", "0").c_str());
  std::string hotkey = flag_or(argc, argv, "--hotkey", "F8");
  std::string backend = flag_or(argc, argv, "--backend", "auto");
  std::string win_backend = flag_or(argc, argv, "--win-backend", "auto");
  bool exact = has_flag(argc, argv, "--exact");
  bool no_share = has_flag(argc, argv, "--no-share");
  bool sheet = has_flag(argc, argv, "--sheet");
  int hamming = std::atoi(flag_or(argc, argv, "--hamming", "4").c_str());
  if (vault.empty()) { usage(); return 2; }
  if (interval < 20) interval = 20;

  if (!fs::exists(fs::path(vault) / "manifest.json")) {
    IdentityQuery q;
    q.window_needle = window;
    auto id = identify_game(q);
    if (id.game == "Unknown" && !window.empty()) id.game = window;
    if (!vault_init_identity(vault, id)) { std::cerr << "auto-init vault failed\n"; return 1; }
    std::cout << "auto-init game=" << id.game << " serial=" << id.serial
              << " source=" << id.source << "\n";
  }
  if (window.empty()) {
    auto id = vault_read_identity(vault);
    window = id && !id->game.empty() ? id->game : "PCSX2";
  }

  SessionMeta seed;
  seed.window = window;
  seed.interval_ms = interval;
  auto session = session_create(vault, seed);
  auto meta = session_read_meta(session);

  CaptureRequest req;
  req.window = window;
  req.windows_backend = win_backend;
  if (backend == "linux") req.kind = CaptureKind::Linux;
  else if (backend == "windows") req.kind = CaptureKind::Windows;
  else req.kind = CaptureKind::Auto;

  Grabber grabber;
  std::string err;
  if (!grabber.open(req, err)) {
    std::cerr << "grab open failed: " << err << "\n";
    return 1;
  }

  ForceKeepConfig fk;
  fk.hotkey = hotkey;
  fk.pad_share = !no_share;
  fk.stdin_key = true;
  ForceKeep keeper;
  keeper.open(fk, err);

  std::signal(SIGINT, on_sigint);
  std::signal(SIGTERM, on_sigint);

  std::cout << "session " << session << " backend=" << grabber.backend_name()
            << " window=" << window << " interval_ms=" << interval
            << " count=" << count << " hotkey=" << hotkey
            << " (Ctrl-C to stop; k/Enter force-keep)\n";

  IngestOpts opts;
  opts.exact_only = exact;
  opts.hamming = hamming;
  opts.last_crc = read_last_kept_crc(session);
  opts.last_phash = read_last_kept_phash(session);

  int taken = 0;
  while (!g_stop && (count <= 0 || taken < count)) {
    std::string force_reason = keeper.poll();
    if (grabber.poll_force_keep() && force_reason.empty()) force_reason = "hotkey";

    FrameBgra frame;
    if (!grabber.grab(frame, err)) {
      std::cerr << "grab failed: " << err << "\n";
      if (taken == 0) { keeper.close(); grabber.close(); return 1; }
      break;
    }
    opts.force = !force_reason.empty() || meta.frames_kept == 0;
    opts.force_reason = force_reason.empty() ? (meta.frames_kept == 0 ? "first" : "force")
                                             : force_reason.c_str();
    auto r = ingest_frame(session, meta, frame, opts);
    if (r.kept) {
      opts.last_crc = r.crc;
      opts.last_phash = r.phash;
    }
    std::cout << (r.kept ? "KEPT" : "SKIP") << " " << r.seq << " "
              << frame.width << "x" << frame.height << " " << r.reason << "\n";
    taken++;

    auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(interval);
    while (!g_stop && std::chrono::steady_clock::now() < until) {
      auto why = keeper.poll();
      if (!why.empty()) {
        // Immediate extra grab on keep trigger.
        FrameBgra f2;
        std::string e2;
        if (grabber.grab(f2, e2)) {
          opts.force = true;
          opts.force_reason = why.c_str();
          auto r2 = ingest_frame(session, meta, f2, opts);
          if (r2.kept) { opts.last_crc = r2.crc; opts.last_phash = r2.phash; }
          std::cout << (r2.kept ? "KEPT" : "SKIP") << " " << r2.seq << " "
                    << f2.width << "x" << f2.height << " " << r2.reason << "\n";
        }
        break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
  }

  keeper.close();
  grabber.close();
  std::cout << "session " << session << " kept=" << meta.frames_kept
            << " seen=" << meta.frames_seen << "\n";
  if (sheet || meta.frames_kept > 0) {
    auto sr = write_session_sheet(session);
    if (sr.ok) std::cout << "gallery " << sr.gallery_html << "\n";
  }
  return 0;
}

int main(int argc, char **argv) {
  if (argc < 2) { usage(); return 2; }
  std::string cmd = argv[1];
  if (cmd == "init") return cmd_init(argc - 2, argv + 2);
  if (cmd == "identify") return cmd_identify(argc - 2, argv + 2);
  if (cmd == "session") return cmd_session(argc - 2, argv + 2);
  if (cmd == "ingest") return cmd_ingest(argc - 2, argv + 2);
  if (cmd == "grab") return cmd_grab(argc - 2, argv + 2);
  if (cmd == "sheet") return cmd_sheet(argc - 2, argv + 2);
  if (cmd == "status") return cmd_status(argc - 2, argv + 2);
  if (cmd == "-h" || cmd == "--help") { usage(); return 0; }
  usage();
  return 2;
}
