#pragma once
#include "stillvault/types.hpp"
#include <optional>
#include <string>

namespace stillvault {

VaultPaths vault_paths(const std::string &root);
bool vault_init(const std::string &root, const std::string &game, const std::string &iso_hint);
std::optional<std::string> vault_read_game(const std::string &root);

std::string session_create(const std::string &root, const SessionMeta &seed);
bool session_append_index(const std::string &session_dir,
                          uint64_t seq,
                          uint32_t crc,
                          const std::string &rel_path,
                          uint64_t ts_ms,
                          bool kept);
bool session_write_meta(const std::string &session_dir, const SessionMeta &meta);
SessionMeta session_read_meta(const std::string &session_dir);

} // namespace stillvault
