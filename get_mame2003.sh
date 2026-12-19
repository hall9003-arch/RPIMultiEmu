#!/bin/bash
#
# get_mame2003.sh - downloads and caches a pinned snapshot of
# libretro/mame2003-libretro into third_party/mame2003/ (not checked into git).
#

set -euo pipefail

SRC_DIR=$(cd "$(dirname "$0")" && pwd)
MAME2003_COMMIT="6db8b53904ec210b09f998b9e2299d650c6d7614"
MAME2003_DIR="$SRC_DIR/third_party/mame2003"
CACHE_DIR="${XDG_CACHE_HOME:-$HOME/.cache}/rpimultiemu/mame2003"
TARBALL="$CACHE_DIR/mame2003-libretro-${MAME2003_COMMIT}.tar.gz"
STAMP="$MAME2003_DIR/.bmmame2003_commit"

if [ -f "$STAMP" ] && [ "$(cat "$STAMP")" = "${MAME2003_COMMIT}-p1" ] && [ -f "$MAME2003_DIR/src/mame2003/mame2003.c" ]
then
    exit 0
fi

mkdir -p "$CACHE_DIR"
if [ ! -s "$TARBALL" ]
then
    echo "Downloading libretro/mame2003-libretro (${MAME2003_COMMIT:0:10})..."
    URL="https://github.com/libretro/mame2003-libretro/archive/${MAME2003_COMMIT}.tar.gz"
    if command -v curl >/dev/null 2>&1
    then
        curl -fsSL --retry 3 -o "${TARBALL}.tmp" "$URL"
    else
        wget -q -O "${TARBALL}.tmp" "$URL"
    fi
    mv "${TARBALL}.tmp" "$TARBALL"
else
    echo "Using cached MAME 2003 archive ($TARBALL)"
fi

echo "Extracting libretro/mame2003-libretro into third_party/mame2003..."
rm -rf "$MAME2003_DIR"
mkdir -p "$MAME2003_DIR"
tar -xzf "$TARBALL" --strip-components=1 -C "$MAME2003_DIR"

# Patch src/fileio.c so FILETYPE_ROM searches both the ROM directory
# (options.libretro_content_path, e.g. /mame2003/roms) and the shared BIOS
# directory (options.libretro_system_path, e.g. /mame2003/bios) for shared
# arcade BIOS zip archives (neogeo.zip, pgm.zip, skns.zip, stvbios.zip, etc.).
python3 - "$MAME2003_DIR/src/fileio.c" <<'PYEOF'
import sys

path = sys.argv[1]
with open(path, "r", encoding="utf-8") as f:
    src = f.read()

old_count = """int osd_get_path_count(int pathtype)
{
\treturn 1;
}"""
new_count = """int osd_get_path_count(int pathtype)
{
\tif (pathtype == FILETYPE_ROM && options.libretro_system_path && options.libretro_system_path[0])
\t\treturn 2;
\treturn 1;
}"""
assert old_count in src, "Expected osd_get_path_count pattern not found in fileio.c"
src = src.replace(old_count, new_count, 1)

old_info = """int osd_get_path_info(int pathtype, int pathindex, const char *filename)
{
   char buffer[PATH_MAX_LENGTH];
   char currDir[PATH_MAX_LENGTH];

   osd_get_path(pathtype, currDir);"""
new_info = """int osd_get_path_info(int pathtype, int pathindex, const char *filename)
{
   char buffer[PATH_MAX_LENGTH];
   char currDir[PATH_MAX_LENGTH];

   if (pathtype == FILETYPE_ROM && pathindex == 1 && options.libretro_system_path && options.libretro_system_path[0])
      snprintf(currDir, PATH_MAX_LENGTH, "%s", options.libretro_system_path);
   else
      osd_get_path(pathtype, currDir);"""
assert old_info in src, "Expected osd_get_path_info pattern not found in fileio.c"
src = src.replace(old_info, new_info, 1)

old_fopen = """FILE* osd_fopen(int pathtype, int pathindex, const char *filename, const char *mode)
{
   char buffer[PATH_MAX_LENGTH]= {0};
   char currDir[PATH_MAX_LENGTH]= {0};
   FILE* out;

   osd_get_path(pathtype, currDir);"""
new_fopen = """FILE* osd_fopen(int pathtype, int pathindex, const char *filename, const char *mode)
{
   char buffer[PATH_MAX_LENGTH]= {0};
   char currDir[PATH_MAX_LENGTH]= {0};
   FILE* out;

   if (pathtype == FILETYPE_ROM && pathindex == 1 && options.libretro_system_path && options.libretro_system_path[0])
      snprintf(currDir, PATH_MAX_LENGTH, "%s", options.libretro_system_path);
   else
      osd_get_path(pathtype, currDir);"""
assert old_fopen in src, "Expected osd_fopen pattern not found in fileio.c"
src = src.replace(old_fopen, new_fopen, 1)

with open(path, "w", encoding="utf-8") as f:
    f.write(src)
PYEOF

printf '%s\n' "${MAME2003_COMMIT}-p1" > "$STAMP"
