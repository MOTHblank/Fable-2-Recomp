#include "../../src/core/morph_release_scope.h"
#include <cassert>
#include <thread>

using fable2::morph_release_defer::Scope;

int main() {
  int ctx = 0, base = 0, other = 0;
  assert(!Scope::Find(&ctx, &base));
  {
    Scope scope(&ctx, &base, false);
    assert(!scope.Defer({1, 2, 3}));
  }
  {
    Scope scope(&ctx, &base, true);
    assert(Scope::Find(&ctx, &base) == &scope);
    assert(!Scope::Find(&other, &base));
    assert(!Scope::Find(&ctx, &other));
    assert(scope.Defer({0x100000001ull, 2, 3}));
    assert(!scope.Defer({4, 5, 6}));
    {
      Scope nested(&ctx, &base, true);
      assert(Scope::Find(&ctx, &base) == &nested);
      assert(!nested.Defer({4, 5, 6}));
      assert(!nested.Take());
    }
    std::thread worker([&] { assert(!Scope::Find(&ctx, &base)); });
    worker.join();
    auto call = scope.Take();
    assert(call && call->r3 == 0x100000001ull && call->r4 == 2 && call->lr == 3);
    assert(!scope.Take());
    assert(scope.Defer({4, 5, 6}));
    assert(scope.Take()->r3 == 4);
  }
  assert(!Scope::Find(&ctx, &base));
}
