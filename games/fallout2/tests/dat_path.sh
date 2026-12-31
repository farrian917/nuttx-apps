#!/bin/bash
# Count case-resolution walks for real DAT opens, without modifying game data.
set -euo pipefail
source_dir=$(realpath "$1")
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/Archive Folder"
ln -s "$source_dir/master.dat" "$work/Archive Folder/Master.DAT"
g++ -std=gnu++17 -O2 -ffunction-sections -fdata-sections -iquote engine \
  -Ithird_party/fpattern/include -include stdlib.h -include string.h \
  engine/dfile.cc engine/platform_compat.cc -x c++ - -Wl,--gc-sections,--wrap=opendir,--wrap=fopen \
  -lz -o "$work/check" <<'CPP'
#include "dfile.h"
#include <cassert>
#include <chrono>
#include <dirent.h>
using namespace fallout;
static unsigned walks, opens;
extern "C" FILE* __real_fopen(const char*, const char*);
extern "C" FILE* __wrap_fopen(const char* path, const char* mode)
{
  ++opens;
  return __real_fopen(path, mode);
}
extern "C" DIR* __real_opendir(const char*);
extern "C" DIR* __wrap_opendir(const char* path)
{
  ++walks;
  return __real_opendir(path);
}
int main()
{
  auto db = dbaseOpen("archive folder\\master.dat");
  assert(db && db->entriesLength > 0);
  auto name = db->entries[0].path;
  auto first = dfileOpen(db, name, "rb");
  assert(first);
  int expected = dfileReadChar(first);
  assert(expected >= 0);
  walks = opens = 0;
  for (int pass = 0; pass < 3; ++pass) {
    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 512; ++i) {
      auto next = dfileOpen(db, name, "rb");
      assert(next && dfileReadChar(next) == expected);
      dfileClose(next);
    }
    auto elapsed = std::chrono::steady_clock::now() - start;
    printf("512 open/read/close: %.3f ms\n", std::chrono::duration<double, std::milli>(elapsed).count());
  }
  assert(dfileTell(first) == 1);
  dfileClose(first);
  unsigned repeated = walks;
  printf("extra archive opens: %u\n", opens);
  if (opens > 1) return 2;
  assert(rename("Archive Folder/Master.DAT", "Archive Folder/master.dat") == 0);
  auto retry = dfileOpen(db, name, "rb");
  assert(retry && dfileReadChar(retry) == expected);
  dfileClose(retry);
  dbaseClose(db);
  printf("repeated opendir calls: %u\n", repeated);
  return repeated != 0;
}
CPP
(cd "$work" && ./check)
