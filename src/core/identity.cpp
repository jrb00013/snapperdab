#include "snapperdab/identity.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>

namespace fs = std::filesystem;
namespace snapperdab {

static std::string trim(std::string s) {
  while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t'))
    s.pop_back();
  size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
  return s.substr(i);
}

static std::string lower(std::string s) {
  for (char &c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

static bool ends_with_ci(const std::string &s, const char *suf) {
  auto a = lower(s), b = lower(suf);
  return a.size() >= b.size() && a.compare(a.size() - b.size(), b.size(), b) == 0;
}

static bool is_disc_path(const std::string &p) {
  return ends_with_ci(p, ".iso") || ends_with_ci(p, ".chd") || ends_with_ci(p, ".cso") ||
         ends_with_ci(p, ".bin") || ends_with_ci(p, ".cue") || ends_with_ci(p, ".mdf") ||
         ends_with_ci(p, ".nrg") || ends_with_ci(p, ".img") || ends_with_ci(p, ".gz");
}

std::string serial_from_text(const std::string &text) {
  // SLUS-12345, SLUS_123.45, SLES-54321, SCUS, SCES, SLPM, SLPS, SCPS, SLAJ
  const char *prefs[] = {"SLUS", "SLES", "SCUS", "SCES", "SLPM", "SLPS", "SCPS", "SLAJ", "SLED", "SCED"};
  std::string up = text;
  for (char &c : up) c = (char)std::toupper((unsigned char)c);
  for (auto *p : prefs) {
    auto pos = up.find(p);
    while (pos != std::string::npos) {
      size_t i = pos + 4;
      if (i < up.size() && (up[i] == '-' || up[i] == '_' || up[i] == ' ')) i++;
      std::string digits;
      while (i < up.size() && (std::isdigit((unsigned char)up[i]) || up[i] == '.')) {
        if (std::isdigit((unsigned char)up[i])) digits.push_back(up[i]);
        i++;
      }
      if (digits.size() >= 5) {
        return std::string(p) + "-" + digits.substr(0, 5);
      }
      pos = up.find(p, pos + 1);
    }
  }
  return {};
}

std::string title_from_iso_path(const std::string &path) {
  fs::path p(path);
  std::string stem = p.stem().string();
  // drop trailing serial-like tokens
  auto ser = serial_from_text(stem);
  if (!ser.empty()) {
    auto pos = lower(stem).find(lower(ser.substr(0, 4)));
    if (pos != std::string::npos && pos > 0) stem = trim(stem.substr(0, pos));
  }
  for (char &c : stem) if (c == '_' || c == '.') c = ' ';
  return trim(stem);
}

static void add_unique(std::vector<std::string> &v, const std::string &p) {
  if (p.empty()) return;
  if (std::find(v.begin(), v.end(), p) == v.end()) v.push_back(p);
}

static std::vector<fs::path> pcsx2_candidates(const std::string &override_root) {
  std::vector<fs::path> roots;
  if (!override_root.empty()) {
    roots.push_back(override_root);
    return roots;
  }
  if (const char *env = std::getenv("SNAPPERDAB_PCSX2_ROOT")) roots.push_back(env);
  if (const char *xdg = std::getenv("XDG_CONFIG_HOME")) roots.push_back(fs::path(xdg) / "PCSX2");
  if (const char *home = std::getenv("HOME")) {
    roots.push_back(fs::path(home) / ".config" / "PCSX2");
    roots.push_back(fs::path(home) / ".config" / "PCSX2-Qt");
  }
  // WSL / mounted Windows Documents
  if (fs::exists("/mnt/c/Users")) {
    std::error_code ec;
    for (auto &u : fs::directory_iterator("/mnt/c/Users", ec)) {
      if (!u.is_directory()) continue;
      roots.push_back(u.path() / "Documents" / "PCSX2");
      roots.push_back(u.path() / "OneDrive" / "Documents" / "PCSX2");
    }
  }
  return roots;
}

static std::string ini_value_after(const std::string &line) {
  auto eq = line.find('=');
  if (eq == std::string::npos) return {};
  return trim(line.substr(eq + 1));
}

static void parse_ini_isos(const fs::path &ini, std::vector<std::string> &recent, std::string &current) {
  std::ifstream in(ini);
  if (!in) return;
  std::string line, section;
  std::vector<std::pair<int, std::string>> numbered;
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;
    if (line.front() == '[' && line.back() == ']') {
      section = lower(line.substr(1, line.size() - 2));
      continue;
    }
    auto key = line.substr(0, line.find('='));
    key = lower(trim(key));
    auto val = ini_value_after(line);
    if (val.empty()) continue;
    if (key == "currentiso" || key == "current_iso") current = val;
    if (section == "recentiso" && key.rfind("filename", 0) == 0) {
      int n = 0;
      try { n = std::stoi(key.substr(8)); } catch (...) { n = 0; }
      numbered.push_back({n, val});
    }
    if (key.rfind("recentiso", 0) == 0 && key != "recentisocount") {
      numbered.push_back({(int)numbered.size(), val});
    }
    if ((section == "ui" || section.empty()) && is_disc_path(val) &&
        (key.find("iso") != std::string::npos || key.find("disc") != std::string::npos)) {
      numbered.push_back({(int)numbered.size(), val});
    }
  }
  std::sort(numbered.begin(), numbered.end());
  // wx stores oldest first; present newest first
  for (auto it = numbered.rbegin(); it != numbered.rend(); ++it) add_unique(recent, it->second);
  if (!current.empty()) {
    recent.erase(std::remove(recent.begin(), recent.end(), current), recent.end());
    recent.insert(recent.begin(), current);
  }
}

static void parse_gamelist_dirs(const fs::path &ini, std::vector<std::string> &dirs) {
  std::ifstream in(ini);
  if (!in) return;
  std::string line, section;
  while (std::getline(in, line)) {
    line = trim(line);
    if (line.empty()) continue;
    if (line.front() == '[' && line.back() == ']') {
      section = lower(line.substr(1, line.size() - 2));
      continue;
    }
    if (section != "gamelist") continue;
    auto key = lower(trim(line.substr(0, line.find('='))));
    auto val = ini_value_after(line);
    if (val.empty()) continue;
    if (key == "paths" || key == "recursivepaths" || key.rfind("paths", 0) == 0 ||
        key.rfind("recursivepaths", 0) == 0)
      add_unique(dirs, val);
  }
}

static void scan_dir_isos(const fs::path &dir, bool recursive, std::vector<std::string> &out, int depth = 0) {
  std::error_code ec;
  if (!fs::is_directory(dir, ec) || depth > 4) return;
  for (auto &e : fs::directory_iterator(dir, ec)) {
    if (e.is_regular_file() && is_disc_path(e.path().string())) add_unique(out, e.path().string());
    else if (recursive && e.is_directory()) scan_dir_isos(e.path(), true, out, depth + 1);
  }
}

static std::string latest_playtime_serial(const fs::path &playtime) {
  std::ifstream in(playtime);
  if (!in) return {};
  std::string line, best;
  long long best_last = -1;
  while (std::getline(in, line)) {
    std::istringstream ss(line);
    std::string serial;
    long long total = 0, last = 0;
    if (!(ss >> serial >> total >> last)) continue;
    if (last > best_last) {
      best_last = last;
      best = serial;
    }
  }
  return best;
}

static std::string read_proc_cmdline_iso() {
  DIR *d = opendir("/proc");
  if (!d) return {};
  std::string found;
  while (auto *ent = readdir(d)) {
    if (!std::isdigit((unsigned char)ent->d_name[0])) continue;
    fs::path comm = fs::path("/proc") / ent->d_name / "comm";
    std::ifstream c(comm);
    std::string name;
    if (!c || !std::getline(c, name)) continue;
    auto ln = lower(name);
    if (ln.find("pcsx2") == std::string::npos) continue;
    std::ifstream cmd(fs::path("/proc") / ent->d_name / "cmdline", std::ios::binary);
    std::string raw((std::istreambuf_iterator<char>(cmd)), std::istreambuf_iterator<char>());
    std::string arg;
    for (size_t i = 0; i <= raw.size(); ++i) {
      if (i == raw.size() || raw[i] == '\0') {
        if (is_disc_path(arg)) {
          found = arg;
          break;
        }
        arg.clear();
      } else arg.push_back(raw[i]);
    }
    if (!found.empty()) break;
  }
  closedir(d);
  return found;
}

static bool title_matches(const std::string &title, const std::string &iso) {
  if (title.empty() || iso.empty()) return false;
  auto t = lower(title);
  auto stem = lower(title_from_iso_path(iso));
  if (stem.size() >= 4 && t.find(stem) != std::string::npos) return true;
  auto file = lower(fs::path(iso).filename().string());
  if (file.size() >= 4 && t.find(fs::path(file).stem().string()) != std::string::npos) return true;
  return false;
}

std::vector<std::string> pcsx2_recent_isos(const std::string &pcsx2_root) {
  std::vector<std::string> recent;
  for (auto &root : pcsx2_candidates(pcsx2_root)) {
    std::string current;
    parse_ini_isos(root / "inis" / "PCSX2_ui.ini", recent, current);
    parse_ini_isos(root / "PCSX2_ui.ini", recent, current);
    parse_ini_isos(root / "inis" / "PCSX2.ini", recent, current);
    parse_ini_isos(root / "PCSX2.ini", recent, current);
  }
  return recent;
}

GameIdentity identify_game(const IdentityQuery &q) {
  GameIdentity id;
  id.emulator = "PCSX2";

  auto proc_iso = read_proc_cmdline_iso();
  if (!proc_iso.empty()) {
    id.iso_path = proc_iso;
    id.game = title_from_iso_path(proc_iso);
    id.serial = serial_from_text(proc_iso);
    id.source = "process";
  }

  std::vector<std::string> recent = pcsx2_recent_isos(q.pcsx2_root);
  std::vector<std::string> library;
  std::string play_serial;
  for (auto &root : pcsx2_candidates(q.pcsx2_root)) {
    std::vector<std::string> dirs;
    parse_gamelist_dirs(root / "inis" / "PCSX2.ini", dirs);
    parse_gamelist_dirs(root / "PCSX2.ini", dirs);
    for (auto &d : dirs) {
      scan_dir_isos(d, true, library);
    }
    auto ps = latest_playtime_serial(root / "inis" / "playtime.dat");
    if (ps.empty()) ps = latest_playtime_serial(root / "playtime.dat");
    if (!ps.empty()) play_serial = ps;
  }

  auto title = q.window_title.empty() ? q.window_needle : q.window_title;
  if (id.iso_path.empty() && !title.empty()) {
    for (auto &iso : recent) {
      if (title_matches(title, iso) && fs::exists(iso)) {
        id.iso_path = iso;
        id.game = title_from_iso_path(iso);
        id.serial = serial_from_text(iso);
        id.source = "recent";
        break;
      }
    }
    if (id.iso_path.empty()) {
      for (auto &iso : library) {
        if (title_matches(title, iso)) {
          id.iso_path = iso;
          id.game = title_from_iso_path(iso);
          id.serial = serial_from_text(iso);
          id.source = "gamelist";
          break;
        }
      }
    }
  }

  if (id.iso_path.empty() && !recent.empty()) {
    id.iso_path = recent.front();
    id.game = title_from_iso_path(id.iso_path);
    id.serial = serial_from_text(id.iso_path);
    id.source = "recent";
  }

  if (id.serial.empty() && !play_serial.empty()) {
    id.serial = play_serial;
    if (id.source.empty()) id.source = "playtime";
    for (auto &iso : library) {
      if (serial_from_text(iso) == play_serial || serial_from_text(iso) == serial_from_text(play_serial)) {
        id.iso_path = iso;
        if (id.game.empty()) id.game = title_from_iso_path(iso);
        break;
      }
    }
  }

  if (id.game.empty() && !title.empty()) {
    id.game = title;
    // strip common PCSX2 suffixes
    auto cut = id.game.find(" | ");
    if (cut != std::string::npos) id.game = trim(id.game.substr(0, cut));
    id.source = id.source.empty() ? "window" : id.source;
  }
  if (id.serial.empty()) id.serial = serial_from_text(title + " " + id.iso_path + " " + id.game);
  if (id.game.empty()) id.game = "Unknown";
  if (id.source.empty()) id.source = "unknown";
  return id;
}

} // namespace snapperdab
