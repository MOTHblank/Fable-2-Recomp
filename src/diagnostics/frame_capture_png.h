// SDK-independent RGB PNG encoder for guest screenshots.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace fable2::framecapture {

namespace detail {

inline void PutBE32(std::vector<uint8_t>& o, uint32_t v) {
  o.push_back(static_cast<uint8_t>(v >> 24));
  o.push_back(static_cast<uint8_t>(v >> 16));
  o.push_back(static_cast<uint8_t>(v >> 8));
  o.push_back(static_cast<uint8_t>(v));
}

inline uint32_t Crc32(const uint8_t* d, size_t n) {
  static uint32_t table[256];
  static bool init = false;
  if (!init) {
    for (int i = 0; i < 256; ++i) {
      uint32_t c = static_cast<uint32_t>(i);
      for (int k = 0; k < 8; ++k)
        c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
      table[i] = c;
    }
    init = true;
  }
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; ++i)
    c = table[(c ^ d[i]) & 0xFFu] ^ (c >> 8);
  return c ^ 0xFFFFFFFFu;
}

inline uint32_t Adler32(const uint8_t* d, size_t n) {
  uint32_t a = 1, b = 0;
  for (size_t i = 0; i < n; ++i) {
    a = (a + d[i]) % 65521u;
    b = (b + a) % 65521u;
  }
  return (b << 16) | a;
}

// Append a full PNG chunk (length + type + data + CRC) to `out`.
inline void PngChunk(std::vector<uint8_t>& out, const char type[4],
                     const uint8_t* data, size_t n) {
  PutBE32(out, static_cast<uint32_t>(n));
  out.insert(out.end(), type, type + 4);
  if (n > 0) out.insert(out.end(), data, data + n);
  // CRC covers type + data.
  uint32_t crc = 0xFFFFFFFFu;
  static uint32_t table[256];
  static bool init = false;
  if (!init) {
    for (int i = 0; i < 256; ++i) {
      uint32_t c = static_cast<uint32_t>(i);
      for (int k = 0; k < 8; ++k)
        c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
      table[i] = c;
    }
    init = true;
  }
  auto crcb = [&](uint8_t x) {
    crc = table[(crc ^ x) & 0xFFu] ^ (crc >> 8);
  };
  for (int i = 0; i < 4; ++i) crcb(static_cast<uint8_t>(type[i]));
  for (size_t i = 0; i < n; ++i) crcb(data[i]);
  PutBE32(out, crc ^ 0xFFFFFFFFu);
}

// Encode `w` x `h` 24-bit RGB pixels as a PNG (stored / uncompressed deflate).
// Parent directories are created. Returns false on write failure.
inline bool WritePngRgb(const std::string& utf8_path, int w, int h,
                        const uint8_t* rgb) {
  // 1) Filtered scanlines: each row is a filter byte (0 = None) + w*3 bytes.
  std::vector<uint8_t> filt;
  filt.reserve(static_cast<size_t>(h) * (1 + static_cast<size_t>(w) * 3));
  for (int y = 0; y < h; ++y) {
    filt.push_back(0);
    const uint8_t* row = rgb + static_cast<size_t>(y) * w * 3;
    filt.insert(filt.end(), row, row + w * 3);
  }

  // 2) zlib stream: header (0x78 0x01) + stored deflate blocks + adler32.
  std::vector<uint8_t> idat;
  idat.reserve(filt.size() + 8);
  idat.push_back(0x78);
  idat.push_back(0x01);
  size_t off = 0;
  while (off < filt.size()) {
    size_t len = filt.size() - off;
    if (len > 65535u) len = 65535u;
    const bool last = (off + len == filt.size());
    idat.push_back(last ? 1 : 0);  // BFINAL | (BTYPE=00 << 1)
    // RFC 1951 stored-block LEN and NLEN are little-endian.
    const uint16_t len16 = static_cast<uint16_t>(len);
    const uint16_t nlen = static_cast<uint16_t>(~len16);
    idat.push_back(static_cast<uint8_t>(len16));
    idat.push_back(static_cast<uint8_t>(len16 >> 8));
    idat.push_back(static_cast<uint8_t>(nlen));
    idat.push_back(static_cast<uint8_t>(nlen >> 8));
    idat.insert(idat.end(), filt.data() + off, filt.data() + off + len);
    off += len;
  }
  PutBE32(idat, Adler32(filt.data(), filt.size()));

  // 3) Assemble PNG.
  std::vector<uint8_t> png;
  png.insert(png.end(), {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A});
  std::vector<uint8_t> ihdr;
  PutBE32(ihdr, static_cast<uint32_t>(w));
  PutBE32(ihdr, static_cast<uint32_t>(h));
  ihdr.push_back(8);  // bit depth
  ihdr.push_back(2);  // color type: truecolor (RGB)
  ihdr.push_back(0);  // compression
  ihdr.push_back(0);  // filter
  ihdr.push_back(0);  // interlace
  PngChunk(png, "IHDR", ihdr.data(), ihdr.size());
  PngChunk(png, "IDAT", idat.data(), idat.size());
  PngChunk(png, "IEND", nullptr, 0);

  // 4) Write to disk (creating parent directories).
  std::error_code ec;
  std::filesystem::path out(utf8_path);
  if (out.has_parent_path())
    std::filesystem::create_directories(out.parent_path(), ec);
  std::FILE* f = std::fopen(utf8_path.c_str(), "wb");
  if (!f) return false;
  const bool wrote =
      std::fwrite(png.data(), 1, png.size(), f) == png.size();
  const bool closed = std::fclose(f) == 0;
  return wrote && closed;
}

}  // namespace detail

}  // namespace fable2::framecapture
