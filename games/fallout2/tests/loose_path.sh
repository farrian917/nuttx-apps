#!/bin/bash
# Check loose override precedence and directory cost on real archive fallback.
set -euo pipefail
source_dir=$(realpath "$1")
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/data" "$work/Archive Folder"
ln -s "$source_dir/master.dat" "$work/Archive Folder/Master.DAT"
g++ -std=gnu++17 -O2 -ffunction-sections -fdata-sections -iquote engine \
  -Ithird_party/fpattern/include -include stdlib.h -include string.h \
  engine/xfile.cc engine/dfile.cc engine/platform_compat.cc -x c++ - -Wl,--gc-sections,--wrap=opendir \
  -lz -o "$work/check" <<'CPP'
#include "xfile.h"
#include <cstring>
#include <filesystem>
#include <cassert>
#include <chrono>
#include <dirent.h>
using namespace fallout;
static unsigned walks;
extern "C" DIR* __real_opendir(const char*);
extern "C" DIR* __wrap_opendir(const char* path)
{
  ++walks;
  return __real_opendir(path);
}
int main()
{
  namespace fs = std::filesystem;
  const char* archive = "Archive Folder/Master.DAT";
  auto db = dbaseOpen(archive);
  assert(db);
  int index = 0;
  while (index < db->entriesLength && compat_strnicmp(db->entries[index].path, "art\\", 4)) {
    ++index;
  }
  assert(index < db->entriesLength);
  char name[COMPAT_MAX_PATH];
  strcpy(name, db->entries[index].path);
  auto original = dfileOpen(db, name, "rb");
  assert(original);
  int expected = dfileReadChar(original);
  assert(expected >= 0);
  dfileClose(original);
  dbaseClose(db);
  assert(xbaseOpen(archive) && xbaseOpen("data"));
  xbaseBeginMapLoad();
  walks = 0;
  for (int i = 0; i < 512; ++i) {
    auto f = xfileOpen(name, "rb");
    assert(f && f->type == XFILE_TYPE_DFILE && xfileReadChar(f) == expected);
    xfileClose(f);
  }
  unsigned misses = walks;
  xbaseEndMapLoad();
  char native[COMPAT_MAX_PATH];
  strcpy(native, name);
  compat_windows_path_to_native(native);
  memcpy(native, "ArT", 3);
  auto path = fs::path("data") / native;
  fs::create_directories(path.parent_path());
  FILE* patch = compat_fopen(path.c_str(), "wb");
  assert(patch && fputc(expected ^ 255, patch) >= 0);
  fclose(patch);
  for (auto spelling : {"data", "DaTa"}) {
    xbaseBeginMapLoad();
    auto f = xfileOpen(name, "rb");
    xbaseEndMapLoad();
    assert(f && f->type == XFILE_TYPE_FILE && xfileReadChar(f) == (expected ^ 255));
    xfileClose(f);
    if (!strcmp(spelling, "data")) fs::rename("data", "DaTa");
  }
  fs::remove(fs::path("DaTa") / native);
  auto f = xfileOpen(name, "rb");
  assert(f && f->type == XFILE_TYPE_DFILE && xfileReadChar(f) == expected);
  xfileClose(f);
  printf("512 loose misses before DAT hits: %u opendir calls\n", misses);
  return misses != 0;
}
CPP
(cd "$work" && ./check)
