#!/bin/sh
# tools/check_shader_es.sh SHADER... — compile shaders (assets/shaders, both stages) as GLSL ES 3.00, the phone's language,
# with common.glsl put in where they include it. Exit code = how many failed. Needs glslangValidator.
cd "$(dirname "$0")/.." || exit 1
command -v glslangValidator >/dev/null 2>&1 || { echo "glslangValidator not found: skipped"; exit 0; }
tmp=$(mktemp -d); fails=0
for s in "$@"; do
  for stage in vert frag; do
    def=VERTEX; [ "$stage" = frag ] && def=FRAGMENT
    {
      printf '#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler3D;\nprecision highp sampler2DArray;\nprecision highp usampler2D;\nprecision highp sampler2DShadow;\n#define %s 1\n' "$def"
      sed -e '/#include "common.glsl"/{r assets/shaders/common.glsl' -e 'd' -e '}' "assets/shaders/$s"
    } > "$tmp/s.$stage"
    if glslangValidator -S "$stage" "$tmp/s.$stage" > "$tmp/out" 2>&1; then echo "ok   $s ($stage, ES 3.00)"
    else echo "FAIL $s ($stage, ES 3.00)"; grep -E 'ERROR' "$tmp/out" | head -8; fails=$((fails + 1)); fi
  done
done
rm -rf "$tmp"
exit $fails
