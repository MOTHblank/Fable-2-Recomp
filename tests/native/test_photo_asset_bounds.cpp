#include "../../src/core/photo_asset_bounds.h"
#include <cassert>
#include <limits>
using namespace fable2::photoassets;
int main() {
  assert(Slice(10,10,0));
  assert(Slice(10,3,7));
  assert(!Slice(10,3,8));
  assert(!Slice(10,11,0));
  assert(!Slice(10,1,std::numeric_limits<std::size_t>::max()));
  assert(IconSize(24,24)&&IconSize(64,64)&&IconSize(256,256));
  assert(!IconSize(0,64)&&!IconSize(257,64));
  assert(BankCount(2,28)&&!BankCount(3,28));
  assert(!BankCount(0,3)&&!BankCount(100001,2000000));
  assert(RestoreFlag(1,0,true));
  assert(!RestoreFlag(1,0,false)&&!RestoreFlag(1,1,true)&&!RestoreFlag(0,0,true));
}
