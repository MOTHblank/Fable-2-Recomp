// Bounds shared by the optional photo-mode game asset readers.
#pragma once
#include <cstddef>
#include <cstdint>
namespace fable2::photoassets {
inline constexpr bool Slice(std::size_t size, std::size_t offset, std::size_t length) {
  return offset <= size && length <= size-offset;
}
inline constexpr bool IconSize(uint32_t w, uint32_t h) {
  return w && h && w <= 256 && h <= 256;
}
inline constexpr bool BankCount(uint32_t count, std::size_t bytes) {
  return bytes >= 4 && count <= 100000 && count <= (bytes-4)/12;
}
inline constexpr bool RestoreFlag(uint8_t original, uint8_t current, bool same_identity) {
  return same_identity && original == 1 && current == 0;
}
} // namespace fable2::photoassets
