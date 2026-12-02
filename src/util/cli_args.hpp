#pragma once
#include <string>
#include <vector>
namespace stillvault {
inline std::string arg_value(int argc, char **argv, const std::string &key) {
  for (int i = 0; i + 1 < argc; ++i)
    if (argv[i] == key) return argv[i + 1];
  return {};
}
inline bool arg_flag(int argc, char **argv, const std::string &key) {
  for (int i = 0; i < argc; ++i) if (argv[i] == key) return true;
  return false;
}
}
