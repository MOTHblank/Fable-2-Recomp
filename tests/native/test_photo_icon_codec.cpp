#include "../../src/gui/gui_tex_codec.h"
#include <cassert>
using namespace fable2::gui;
int main() {
  std::vector<uint8_t> out, data(64,0);
  data[3]=7; data[7]=48; data[11]=16;
  // Xbox-endian raw BC3 block: alpha 255, RGB565 red, all indices zero.
  data[49]=255; data[56]=0xf8; data[57]=0;
  assert(DecodeCompressedIconToRgba(data.data(),data.size(),4,4,out));
  assert(out.size()==64);
  for(size_t i=0;i<out.size();i+=4) assert(out[i]==255&&out[i+1]==0&&out[i+2]==0&&out[i+3]==255);
  assert(!DecodeCompressedIconToRgba(data.data(),63,4,4,out));
  assert(!DecodeCompressedIconToRgba(data.data(),data.size(),257,4,out));
  data[3]=1; assert(!DecodeCompressedIconToRgba(data.data(),data.size(),4,4,out));
  texcodec::BitStream bits(data.data(),1);
  bits.take(9); assert(!bits.valid());
}
