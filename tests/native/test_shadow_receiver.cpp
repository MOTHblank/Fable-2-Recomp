#include "../../src/core/shadow_receiver.h"
#include <cassert>
#include <cstring>

using fable_receiver::Matrix;
using fable_receiver::correct_uv;

int main() {
  const Matrix light = {{{2,0,0,0}, {0,3,0,0}, {0,0,4,0}, {0,0,0,1}}};
  const Matrix input = {{{2,0,5,5.006f}, {0,3,6,5.988f}, {0,0,7,11}, {0,0,1,1}}};
  Matrix m = input;
  assert(correct_uv(m, light));
  Matrix expected = input;
  expected[0][3] = 5;
  expected[1][3] = 6;
  assert(m == expected);
  assert(correct_uv(m, light) && m == expected);
  m = input;
  m[2][3] = 3;
  assert(correct_uv(m, light));
  assert(m[0][3] == 5 && m[1][3] == 6 && m[2][3] == 3);
  auto reject = [&](Matrix candidate, const Matrix& axes) {
    const Matrix before = candidate;
    assert(!correct_uv(candidate, axes));
    assert(std::memcmp(&before, &candidate, sizeof(Matrix)) == 0);
  };
  m = input; m[3][2] = 0; reject(m, light);
  m = input; m[3][0] = 0.001f; reject(m, light);
  m = input; m[3][0] = std::numeric_limits<float>::quiet_NaN(); reject(m, light);
  m = input; m[0][3] = 8; reject(m, light);
  m = input; m[1][1] = 0; reject(m, light);
  m = input; m[0][3] = std::numeric_limits<float>::infinity(); reject(m, light);
  Matrix bad_light = light; bad_light[0][0] = 0; reject(input, bad_light);
  bad_light = light; bad_light[1][1] = std::numeric_limits<float>::infinity(); reject(input, bad_light);
}
