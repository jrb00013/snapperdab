#include "stillvault/bgra_file.hpp"
#include "stillvault/ingest.hpp"
#include "stillvault/time_util.hpp"
#include "stillvault/vault.hpp"
#include "stillvault/version.hpp"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

namespace fs = std::filesystem;
using namespace stillvault;

static void usage() {
  std::cerr
      << "stillvault " << STILLVAULT_VERSION_STRING << "\n"
      << "  init   --game NAME [--iso HINT] --out DIR\n"
      << "  session --vault DIR [--window TITLE] [--interval-ms N]\n"
      << "  ingest --session DIR --bmp FILE | --bgra FILE [--force]\n"
      << "  grab   --vault DIR --window NEEDLE [--interval-ms N] [--count N]\n"
      << "         (calls WinGrab.exe / scripts/wingrab.ps1 on Windows)\n"
      << "  status --vault DIR\n";
}

static int cmd_init(int argc, char **argv) {
  std::string game, iso, out;
  for (int i = 0; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--game" && i + 1 < argc) game = argv[++i];
    else if (a == "--iso" && i + 1 < argc) iso = argv[++i];
    else if (a == "--out" && i + 1 < argc) out = argv[++i];
  }
  if (game.empty() || out.empty()) { usage(); return 2; }
  if (!vault_init(out, game, iso)) { std::cerr << "init failed\n"; return 1; }
  std::cout << "vault ready: " << out << " game=" << game << "\n";
  return 0;
}

static int cmd_session(int argc, char **argv) {
  std::string vault, window = "unknown";
  int interval = 500;
  for (int i = 0; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--vault" && i + 1 < argc) vault = argv[++i];
    else if (a == "--window" && i + 1 < argc) window = argv[++i];
    else if (a == "--interval-ms" && i + 1 < argc) interval = std::atoi(argv[++i]);
  }
  if (vault.empty()) { usage(); return 2; }
  SessionMeta seed;
  seed.window = window;
  seed.interval_ms = interval;
  auto dir = session_create(vault, seed);
  std::cout << dir << "\n";
  return 0;
}

static int cmd_ingest(int argc, char **argv) {
  std::string session, bmp, bgra;
  bool force = false;
  for (int i = 0; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--session" && i + 1 < argc) session = argv[++i];
    else if (a == "--bmp" && i + 1 < argc) bmp = argv[++i];
    else if (a == "--bgra" && i + 1 < argc) bgra = argv[++i];
    else if (a == "--force") force = true;
  }
  if (session.empty() || (bmp.empty() && bgra.empty())) { usage(); return 2; }
  FrameBgra frame;
  bool ok = !bmp.empty() ? load_bmp_bgra(bmp, frame) : load_bgra_file(bgra, frame);
  if (!ok) { std::cerr << "failed to load frame\n"; return 1; }
  auto meta = session_read_meta(session);
  uint32_t last = 0;
  // last crc from index would be ideal; force first frame keep via frames_kept==0
  auto r = ingest_frame(session, meta, frame, last, force || meta.frames_kept == 0);
  std::cout << (r.kept ? "KEPT" : "SKIP") << " seq=" << r.seq << " crc=0x" << std::hex << r.crc
            << std::dec << " " << r.path << "\n";
  return 0;
}

static int cmd_status(int argc, char **argv) {
  std::string vault;
  for (int i = 0; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--vault" && i + 1 < argc) vault = argv[++i];
  }
  if (vault.empty()) { usage(); return 2; }
  auto game = vault_read_game(vault);
  std::cout << "vault: " << vault << "\n";
  std::cout << "game:  " << (game ? *game : "(missing manifest)") << "\n";
  size_t sessions = 0, frames = 0;
  std::error_code ec;
  for (auto &e : fs::directory_iterator(fs::path(vault) / "sessions", ec)) {
    if (!e.is_directory()) continue;
    sessions++;
    auto frames_dir = e.path() / "frames";
    if (fs::exists(frames_dir))
      for (auto &f : fs::directory_iterator(frames_dir))
        if (f.path().extension() == ".png") frames++;
  }
  std::cout << "sessions: " << sessions << "\nframes:   " << frames << "\n";
  return 0;
}

static int cmd_grab(int argc, char **argv) {
  std::string vault, window = "Marvel";
  int interval = 500, count = 10;
  for (int i = 0; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--vault" && i + 1 < argc) vault = argv[++i];
    else if (a == "--window" && i + 1 < argc) window = argv[++i];
    else if (a == "--interval-ms" && i + 1 < argc) interval = std::atoi(argv[++i]);
    else if (a == "--count" && i + 1 < argc) count = std::atoi(argv[++i]);
  }
  if (vault.empty()) { usage(); return 2; }
  SessionMeta seed;
  seed.window = window;
  seed.interval_ms = interval;
  auto session = session_create(vault, seed);
  auto meta = session_read_meta(session);
  uint32_t last_crc = 0;
  const char *wingrab = std::getenv("STILLVAULT_WINGRAB");
  std::string grabber = wingrab ? wingrab : "tools/wingrab/WinGrab.exe";

  for (int i = 0; i < count; ++i) {
    auto tmp = fs::temp_directory_path() / ("stillvault-frame-" + std::to_string(i) + ".bmp");
    std::string cmd = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/wingrab.ps1 -Window \"" +
                      window + "\" -OutFile \"" + tmp.string() + "\"";
    // Prefer exe if present
    if (fs::exists(grabber)) {
      cmd = "powershell.exe -NoProfile -Command \"& '" + grabber + "' -Window '" + window +
            "' -OutFile '" + tmp.string() + "'\"";
    }
    int rc = std::system(cmd.c_str());
    if (rc != 0) {
      std::cerr << "grab failed rc=" << rc << "\n";
      return 1;
    }
    FrameBgra frame;
    if (!load_bmp_bgra(tmp.string(), frame)) {
      std::cerr << "bad bmp " << tmp << "\n";
      return 1;
    }
    auto r = ingest_frame(session, meta, frame, last_crc, meta.frames_kept == 0);
    if (r.kept) last_crc = r.crc;
    std::cout << (r.kept ? "KEPT" : "SKIP") << " " << r.seq << " "
              << frame.width << "x" << frame.height << "\n";
    std::error_code ec;
    fs::remove(tmp, ec);
    std::this_thread::sleep_for(std::chrono::milliseconds(interval));
  }
  std::cout << "session " << session << " kept=" << meta.frames_kept
            << " seen=" << meta.frames_seen << "\n";
  return 0;
}

int main(int argc, char **argv) {
  if (argc < 2) { usage(); return 2; }
  std::string cmd = argv[1];
  if (cmd == "init") return cmd_init(argc - 2, argv + 2);
  if (cmd == "session") return cmd_session(argc - 2, argv + 2);
  if (cmd == "ingest") return cmd_ingest(argc - 2, argv + 2);
  if (cmd == "grab") return cmd_grab(argc - 2, argv + 2);
  if (cmd == "status") return cmd_status(argc - 2, argv + 2);
  if (cmd == "-h" || cmd == "--help") { usage(); return 0; }
  usage();
  return 2;
}
