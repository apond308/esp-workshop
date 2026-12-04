#!/usr/bin/env bash
# SPDX-License-Identifier: CC-BY-SA-4.0
# Renders every printable part from the OpenSCAD sources. Never edit an STL by hand: change the .scad and re-run.
# Needs OpenSCAD 2021.01+ on PATH (Windows: run from Git Bash, or add OpenSCAD's folder to PATH).
set -euo pipefail
cd "$(dirname "$0")"
OPENSCAD=${OPENSCAD:-openscad}

render() {  # render <scad> <out.stl> [-D var=value ...]
  local src=$1 out=$2; shift 2
  echo "-> $out"
  "$OPENSCAD" -q -o "$out" "$@" "$src"
}

mkdir -p picopd/stl rotopd/stl
render picopd/picopd_enclosure.scad picopd/stl/base.stl        -D 'part="base"'
render picopd/picopd_enclosure.scad picopd/stl/lid.stl         -D 'part="lid"'
render picopd/picopd_enclosure.scad picopd/stl/lid_oled.stl    -D 'part="lid"' -D 'oled=true'
render rotopd/rotopd_enclosure.scad rotopd/stl/base.stl        -D 'part="base"'
render rotopd/rotopd_enclosure.scad rotopd/stl/lid.stl         -D 'part="lid"'
render rotopd/rotopd_enclosure.scad rotopd/stl/lid_oled.stl    -D 'part="lid"' -D 'has_oled=true'
echo "done"
