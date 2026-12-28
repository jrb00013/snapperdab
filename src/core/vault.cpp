#include "snapperdab/vault.hpp"
#include "snapperdab/time_util.hpp"
#include "snapperdab/json_escape.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
namespace snapperdab {

static std::string json_get_string(const std::string &s, const char *k) {
  std::string key = std::string("\"") + k + "\": \"";
  auto p = s.find(key);
  if (p == std::string::npos) return {};
  p += key.size();
  auto e = s.find('"', p);
  if (e == std::string::npos) return {};
  return s.substr(p, e - p);
}

VaultPaths vault_paths(const std::string &root) {
  VaultPaths p;
  p.root = root;
  p.manifest = (fs::path(root) / "manifest.json").string();
  p.sessions = (fs::path(root) / "sessions").string();
  return p;
}

bool vault_init(const std::string &root, const std::string &game, const std::string &iso_hint) {
  GameIdentity id;
  id.game = game;
  id.iso_path = iso_hint;
  id.source = "manual";
  return vault_init_identity(root, id);
}

bool vault_init_identity(const std::string &root, const GameIdentity &id) {
  std::error_code ec;
  fs::create_directories(fs::path(root) / "sessions", ec);
  auto paths = vault_paths(root);
  std::ofstream out(paths.manifest);
  if (!out) return false;
  out << "{\n"
      << "  \"game\": \"" << json_escape(id.game) << "\",\n"
      << "  \"iso_hint\": \"" << json_escape(id.iso_path) << "\",\n"
      << "  \"iso_path\": \"" << json_escape(id.iso_path) << "\",\n"
      << "  \"serial\": \"" << json_escape(id.serial) << "\",\n"
      << "  \"emulator\": \"" << json_escape(id.emulator) << "\",\n"
      << "  \"identity_source\": \"" << json_escape(id.source) << "\",\n"
      << "  \"created_unix_ms\": " << unix_ms_now() << ",\n"
      << "  \"snapperdab\": \"" << "0.2.0" << "\"\n"
      << "}\n";
  return true;
}

std::optional<std::string> vault_read_game(const std::string &root) {
  auto id = vault_read_identity(root);
  if (!id) return std::nullopt;
  return id->game;
}

std::optional<GameIdentity> vault_read_identity(const std::string &root) {
  std::ifstream in(vault_paths(root).manifest);
  if (!in) return std::nullopt;
  std::stringstream ss; ss << in.rdbuf();
  auto s = ss.str();
  GameIdentity id;
  id.game = json_get_string(s, "game");
  if (id.game.empty()) return std::nullopt;
  id.iso_path = json_get_string(s, "iso_path");
  if (id.iso_path.empty()) id.iso_path = json_get_string(s, "iso_hint");
  id.serial = json_get_string(s, "serial");
  id.emulator = json_get_string(s, "emulator");
  id.source = json_get_string(s, "identity_source");
  return id;
}

std::string session_create(const std::string &root, const SessionMeta &seed) {
  auto id = seed.id.empty() ? format_session_id(unix_ms_now()) : seed.id;
  auto dir = fs::path(root) / "sessions" / id;
  fs::create_directories(dir / "frames");
  SessionMeta m = seed;
  m.id = id;
  if (m.started_unix_ms == 0) m.started_unix_ms = unix_ms_now();
  session_write_meta(dir.string(), m);
  std::ofstream idx(dir / "index.csv");
  idx << "seq,crc,path,ts_ms,kept,phash,reason\n";
  return dir.string();
}

bool session_append_index(const std::string &session_dir, uint64_t seq, uint32_t crc,
                          const std::string &rel_path, uint64_t ts_ms, bool kept,
                          uint64_t phash, const std::string &reason) {
  std::ofstream idx(fs::path(session_dir) / "index.csv", std::ios::app);
  if (!idx) return false;
  idx << seq << ",0x" << std::hex << crc << std::dec << "," << rel_path << ","
      << ts_ms << "," << (kept ? 1 : 0) << ",0x" << std::hex << phash << std::dec
      << "," << reason << "\n";
  return true;
}

bool session_write_meta(const std::string &session_dir, const SessionMeta &meta) {
  std::ofstream out(fs::path(session_dir) / "meta.json");
  if (!out) return false;
  out << "{\n"
      << "  \"id\": \"" << meta.id << "\",\n"
      << "  \"window\": \"" << json_escape(meta.window) << "\",\n"
      << "  \"interval_ms\": " << meta.interval_ms << ",\n"
      << "  \"frames_seen\": " << meta.frames_seen << ",\n"
      << "  \"frames_kept\": " << meta.frames_kept << ",\n"
      << "  \"started_unix_ms\": " << meta.started_unix_ms << "\n"
      << "}\n";
  return true;
}

SessionMeta session_read_meta(const std::string &session_dir) {
  SessionMeta m;
  std::ifstream in(fs::path(session_dir) / "meta.json");
  if (!in) return m;
  std::stringstream ss; ss << in.rdbuf();
  auto s = ss.str();
  auto grab = [&](const char *k) -> std::string {
    std::string key = std::string("\"") + k + "\": \"";
    auto p = s.find(key);
    if (p == std::string::npos) {
      key = std::string("\"") + k + "\": ";
      p = s.find(key);
      if (p == std::string::npos) return {};
      p += key.size();
      auto e = s.find_first_of(",\n}", p);
      return s.substr(p, e - p);
    }
    p += key.size();
    auto e = s.find('"', p);
    return s.substr(p, e - p);
  };
  m.id = grab("id");
  m.window = grab("window");
  try { m.interval_ms = std::stoi(grab("interval_ms")); } catch (...) {}
  try { m.frames_seen = std::stoull(grab("frames_seen")); } catch (...) {}
  try { m.frames_kept = std::stoull(grab("frames_kept")); } catch (...) {}
  try { m.started_unix_ms = std::stoull(grab("started_unix_ms")); } catch (...) {}
  return m;
}

} // namespace snapperdab
