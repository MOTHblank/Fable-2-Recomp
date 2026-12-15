// Independent, bounded shortcut preference; never rewrite the user's TOML.
#pragma once
#include "photo_shortcut.h"
#include <filesystem>
#include <fstream>
#include <system_error>
namespace fable2::photomode {
inline std::optional<uint16_t> LoadShortcutPreference(const std::filesystem::path& path) {
  std::ifstream in(path,std::ios::binary);
  char bytes[65]{};
  if (!in) return {};
  in.read(bytes,sizeof(bytes));
  const auto count=in.gcount();
  if (in.bad() || count<=0 || count>=static_cast<std::streamsize>(sizeof(bytes))) return {};
  std::string_view value(bytes,static_cast<size_t>(count));
  if (!value.empty() && value.back()=='\n') value.remove_suffix(1);
  if (!value.empty() && value.back()=='\r') value.remove_suffix(1);
  return ParseShortcut(value);
}
inline bool SaveShortcutPreference(const std::filesystem::path& path,uint16_t mask) {
  if (path.empty() || !ValidShortcut(mask)) return false;
  auto temp=path;
  temp+="."+std::to_string(ShortcutGate::Clock::now().time_since_epoch().count())+".tmp";
  {
    std::ofstream out(temp,std::ios::binary|std::ios::trunc);
    out<<ShortcutName(mask)<<'\n';
    out.close();
    if (!out) { std::error_code ec; std::filesystem::remove(temp,ec); return false; }
  }
  std::error_code ec;
  std::filesystem::rename(temp,path,ec);
  if (!ec) return true;
  // Never delete the previous valid preference to force a failed replacement.
  std::filesystem::remove(temp,ec);
  return false;
}
} // namespace fable2::photomode
