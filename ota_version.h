#pragma once

#include <array>
#include <cstdint>
#include <string_view>

namespace air_monitor {
inline bool parse_stable(std::string_view s, std::array<uint32_t, 3> &out) {
  for (size_t i = 0; i < out.size(); i++) {
    const auto dot = s.find('.');
    if ((i == 2) != (dot == std::string_view::npos))
      return false;
    const auto part = s.substr(0, dot);
    if (part.empty() || part.size() > 9 || (part.size() > 1 && part.front() == '0'))
      return false;
    uint32_t value = 0;
    for (char ch : part) {
      if (ch < '0' || ch > '9')
        return false;
      value = value * 10 + (ch - '0');
    }
    out[i] = value;
    if (dot != std::string_view::npos)
      s.remove_prefix(dot + 1);
  }
  return true;
}

inline bool is_newer_stable(std::string_view candidate, std::string_view installed) {
  std::array<uint32_t, 3> next{}, current{};
  return parse_stable(candidate, next) && parse_stable(installed, current) && next > current;
}
}
