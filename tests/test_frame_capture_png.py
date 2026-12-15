"""Decode actual C++ screenshot output using Python's independent zlib implementation."""
import os
from pathlib import Path
import shlex
import shutil
import struct
import subprocess
import tempfile
import unittest
import zlib

ROOT = Path(__file__).resolve().parents[1]


class FrameCapturePngTests(unittest.TestCase):
    def test_stored_blocks_round_trip(self):
        compiler = shlex.split(os.environ.get("CXX", "")) or [
            shutil.which("clang++") or shutil.which("g++") or ""
        ]
        if not compiler[0]:
            self.skipTest("C++ compiler unavailable")
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            source = tmp / "encode.cpp"
            source.write_text(r'''
#include "src/diagnostics/frame_capture_png.h"
#include <cstdlib>
int main(int argc, char** argv) {
    if (argc != 4) return 2;
    const int w = std::atoi(argv[2]), h = std::atoi(argv[3]);
    std::vector<uint8_t> rgb(static_cast<size_t>(w) * h * 3);
    for (size_t i = 0; i < rgb.size(); ++i)
        rgb[i] = static_cast<uint8_t>(i * 31 + 7);
    return fable2::framecapture::detail::WritePngRgb(
        argv[1], w, h, rgb.data()) ? 0 : 1;
}
''', encoding="utf-8")
            exe = tmp / ("encode.exe" if os.name == "nt" else "encode")
            subprocess.run(compiler + ["-std=c++17", "-I", str(ROOT),
                                       str(source), "-o", str(exe)], check=True)
            # Short block, exact maximum LEN, and multiple blocks with a
            # non-palindromic final LEN (the original corruption case).
            for w, h in [(4, 4), (28, 771), (640, 480)]:
                with self.subTest(width=w, height=h):
                    png = tmp / "capture.png"
                    subprocess.run([str(exe), str(png), str(w), str(h)], check=True)
                    data = png.read_bytes()
                    self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
                    offset = 8
                    chunks = []
                    while offset < len(data):
                        length, kind = struct.unpack_from(">I4s", data, offset)
                        payload = data[offset + 8:offset + 8 + length]
                        crc, = struct.unpack_from(">I", data, offset + 8 + length)
                        self.assertEqual(crc, zlib.crc32(kind + payload))
                        chunks.append((kind, payload))
                        offset += length + 12
                    self.assertEqual(offset, len(data))
                    self.assertEqual([kind for kind, _ in chunks],
                                     [b"IHDR", b"IDAT", b"IEND"])
                    self.assertEqual(struct.unpack(">IIBBBBB", chunks[0][1]),
                                     (w, h, 8, 2, 0, 0, 0))
                    stream = zlib.decompressobj()
                    raw = stream.decompress(chunks[1][1]) + stream.flush()
                    self.assertTrue(stream.eof)
                    self.assertEqual(stream.unused_data, b"")
                    expected = b"".join(
                        b"\0" + bytes((i * 31 + 7) & 255
                                      for i in range(y * w * 3, (y + 1) * w * 3))
                        for y in range(h))
                    self.assertEqual(raw, expected)


if __name__ == "__main__":
    unittest.main()
