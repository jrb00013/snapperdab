#include "snapperdab/sheet.hpp"
#include "snapperdab/index.hpp"
#include "snapperdab/json_escape.hpp"
#include "snapperdab/png_read.hpp"
#include "snapperdab/png_write.hpp"
#include "snapperdab/vault.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
namespace snapperdab {

static void blit_scaled(FrameBgra &dst, int dx, int dy, int dw, int dh, const FrameBgra &src) {
  if (src.width <= 0 || src.height <= 0) return;
  for (int y = 0; y < dh; ++y) {
    int sy = y * src.height / dh;
    for (int x = 0; x < dw; ++x) {
      int sx = x * src.width / dw;
      const uint8_t *s = src.pixels.data() + ((size_t)sy * src.width + sx) * 4u;
      uint8_t *d = dst.pixels.data() + ((size_t)(dy + y) * dst.width + (dx + x)) * 4u;
      d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = 255;
    }
  }
}

static std::string html_escape(const std::string &s) {
  std::string o;
  for (char c : s) {
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

SheetResult write_session_sheet(const std::string &session_dir, int tile_w) {
  SheetResult r;
  auto rows = read_index(session_dir);
  std::vector<IndexRow> kept;
  for (auto &row : rows) if (row.kept && !row.path.empty()) kept.push_back(row);
  r.frames = (int)kept.size();
  if (kept.empty()) {
    r.error = "no kept frames";
    return r;
  }
  if (tile_w < 64) tile_w = 64;

  std::vector<FrameBgra> thumbs;
  int tile_h = tile_w * 9 / 16;
  for (auto &k : kept) {
    FrameBgra img;
    auto path = (fs::path(session_dir) / k.path).string();
    if (!load_png_bgra(path, img)) continue;
    int th = img.height > 0 ? std::max(32, tile_w * img.height / img.width) : tile_h;
    tile_h = std::max(tile_h, th);
    thumbs.push_back(std::move(img));
  }
  if (thumbs.empty()) {
    r.error = "failed to decode kept PNGs";
    return r;
  }

  const int cols = std::min(6, std::max(1, (int)std::ceil(std::sqrt((double)thumbs.size()))));
  const int rows_n = ((int)thumbs.size() + cols - 1) / cols;
  const int pad = 6;
  FrameBgra sheet;
  sheet.width = cols * tile_w + (cols + 1) * pad;
  sheet.height = rows_n * tile_h + (rows_n + 1) * pad;
  sheet.pixels.assign((size_t)sheet.width * sheet.height * 4u, 0);
  for (size_t i = 0; i < sheet.pixels.size(); i += 4) {
    sheet.pixels[i] = 18; sheet.pixels[i + 1] = 18; sheet.pixels[i + 2] = 18; sheet.pixels[i + 3] = 255;
  }
  for (size_t i = 0; i < thumbs.size(); ++i) {
    int c = (int)i % cols;
    int rr = (int)i / cols;
    int dx = pad + c * (tile_w + pad);
    int dy = pad + rr * (tile_h + pad);
    int dw = tile_w;
    int dh = thumbs[i].height > 0 ? tile_w * thumbs[i].height / thumbs[i].width : tile_h;
    if (dh > tile_h) dh = tile_h;
    blit_scaled(sheet, dx, dy, dw, dh, thumbs[i]);
  }

  r.sheet_png = (fs::path(session_dir) / "sheet.png").string();
  if (snapperdab_write_png_bgra(r.sheet_png.c_str(), sheet.width, sheet.height,
                                sheet.pixels.data(), sheet.pixels.size()) != 0) {
    r.error = "sheet png write failed";
    return r;
  }

  r.gallery_html = (fs::path(session_dir) / "gallery.html").string();
  std::ofstream html(r.gallery_html);
  if (!html) {
    r.error = "gallery html write failed";
    return r;
  }
  auto meta = session_read_meta(session_dir);
  html << "<!doctype html><html><head><meta charset='utf-8'><title>Snapperdab "
       << html_escape(meta.id) << "</title><style>"
       << "body{margin:0;background:#111;color:#eee;font:14px/1.4 sans-serif}"
       << "header{padding:16px 20px;background:#1b1b1b;position:sticky;top:0}"
       << "h1{margin:0 0 6px;font-size:20px} .grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(240px,1fr));gap:10px;padding:16px}"
       << "figure{margin:0;background:#000} img{width:100%;height:auto;display:block}"
       << "figcaption{padding:6px 8px;color:#bbb;font-size:12px}</style></head><body><header>"
       << "<h1>Snapperdab session</h1><div>" << html_escape(meta.id)
       << " · window " << html_escape(meta.window)
       << " · kept " << meta.frames_kept << " / seen " << meta.frames_seen
       << "</div><p><a href='sheet.png' style='color:#9cf'>contact sheet</a></p></header><div class='grid'>\n";
  for (auto &k : kept) {
    html << "<figure><a href='" << html_escape(k.path) << "'><img src='" << html_escape(k.path)
         << "' alt='frame " << k.seq << "'></a><figcaption>#" << k.seq
         << " · " << k.ts_ms << " · " << html_escape(k.reason) << "</figcaption></figure>\n";
  }
  html << "</div></body></html>\n";
  r.ok = true;
  return r;
}

SheetResult write_vault_gallery(const std::string &vault_dir) {
  SheetResult r;
  auto sessions = fs::path(vault_dir) / "sessions";
  std::error_code ec;
  if (!fs::is_directory(sessions, ec)) {
    r.error = "no sessions dir";
    return r;
  }
  std::vector<fs::path> dirs;
  for (auto &e : fs::directory_iterator(sessions, ec))
    if (e.is_directory()) dirs.push_back(e.path());
  std::sort(dirs.begin(), dirs.end());

  r.gallery_html = (fs::path(vault_dir) / "gallery.html").string();
  std::ofstream html(r.gallery_html);
  if (!html) {
    r.error = "vault gallery write failed";
    return r;
  }
  auto game = vault_read_game(vault_dir);
  html << "<!doctype html><html><head><meta charset='utf-8'><title>Snapperdab vault</title><style>"
       << "body{margin:0;background:#111;color:#eee;font:14px/1.4 sans-serif;padding:20px}"
       << "a{color:#9cf} li{margin:8px 0}</style></head><body>"
       << "<h1>" << html_escape(game ? *game : "Snapperdab vault") << "</h1><ul>\n";
  for (auto &d : dirs) {
    auto sr = write_session_sheet(d.string());
    if (sr.ok) r.frames += sr.frames;
    auto meta = session_read_meta(d.string());
    html << "<li><a href='sessions/" << html_escape(d.filename().string()) << "/gallery.html'>"
         << html_escape(d.filename().string()) << "</a> · kept " << meta.frames_kept
         << " / seen " << meta.frames_seen << "</li>\n";
  }
  html << "</ul></body></html>\n";
  r.ok = true;
  return r;
}

} // namespace snapperdab
