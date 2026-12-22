#!/bin/sh
# Compile the shaders here to SPIR-V and write them into ../rdr_vk_spv.h, which is
# kept with the source: building the game needs no shader compiler. Run it after
# editing a shader (glslangValidator and, where it is there, spirv-val: glslang and
# SPIRV-Tools, or the Vulkan SDK). OUT=FILE writes another file.
set -e
cd "$(dirname "$0")"
OUT=${OUT:-../rdr_vk_spv.h}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
for s in draw.vert draw.frag; do
  glslangValidator -V --target-env vulkan1.0 -o "$T/$s.spv" $s >/dev/null || { glslangValidator -V $s; exit 1; }
  ! command -v spirv-val >/dev/null || spirv-val --target-env vulkan1.0 "$T/$s.spv"
  glslangValidator -V --target-env vulkan1.0 --vn k_$(echo $s | tr . _) -o "$T/$s.h" $s >/dev/null
done
{
  echo "/* rdr_vk_spv.h: SPIR-V of shaders/draw.vert and draw.frag, written by"
  echo " * shaders/build.sh: do not edit. */"
  for s in draw.vert draw.frag; do
    sed -n '/^const uint32_t/,$p' "$T/$s.h" | sed 's/^const/static const/'
  done
} > "$T/all.h"
cp "$T/all.h" "$OUT"
