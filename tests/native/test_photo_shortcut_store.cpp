#include "../../src/core/photo_shortcut_store.h"
#include <cassert>
using namespace fable2::photomode;
int main() {
  const auto dir=std::filesystem::temp_directory_path()/("f2-photo-test-"+std::to_string(ShortcutGate::Clock::now().time_since_epoch().count()));
  std::filesystem::create_directory(dir);
  const auto p=dir/"photo-shortcut.txt";
  assert(!LoadShortcutPreference(p));
  assert(SaveShortcutPreference(p,0xc0));
  assert(LoadShortcutPreference(p)==0xc0);
  assert(SaveShortcutPreference(p,0));
  assert(LoadShortcutPreference(p)==0);
  assert(!SaveShortcutPreference(p,0x10));
  assert(LoadShortcutPreference(p)==0);
  { std::ofstream out(p); out<<"invalid"; }
  assert(!LoadShortcutPreference(p));
  { std::ofstream out(p); out<<std::string(65,' '); }
  assert(!LoadShortcutPreference(p));
  assert(!SaveShortcutPreference(dir/"missing"/"x",0));
  std::filesystem::remove_all(dir);
}
