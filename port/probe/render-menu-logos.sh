#!/usr/bin/env bash
# Renders the main menu logos' vectors (port/probe/extra/*.svg, from Summer's halo-3 port) to the PNGs
# h3_hd_logo.cpp embeds, framed like their retail textures. The PNGs are kept in the repository, so the build needs no
# SVG renderer: run this only after changing an SVG. Uses rsvg-convert, Inkscape or ImageMagick, whichever is found.
set -euo pipefail
src=${1:-$(dirname "$0")/extra}
out=${2:-$src}
render() {
  local svg=$src/$1 png=$out/$2.png framed
  framed=$(mktemp --suffix=.svg)
  sed -e "$5" -e "$6" "$svg" > "$framed"
  if command -v rsvg-convert >/dev/null; then
    rsvg-convert -w "$3" -h "$4" "$framed" -o "$png"
  elif command -v inkscape >/dev/null; then
    inkscape "$framed" --export-type=png --export-width="$3" --export-height="$4" \
      --export-background-opacity=0 --export-filename="$png"
  else
    magick -background none "RSVG:$framed" -resize "$3x$4!" -depth 8 "PNG32:$png"
  fi
  rm -f "$framed"
}
render halo-3-menu-press.svg h3_hd_logo 2048 256 \
  's/width="1880" height="275"/width="2048" height="256"/' \
  's/viewBox="-124 -125 7520 1100"/viewBox="-100 -32 7520 940"/'
render bungie-halo-3-menu.svg bungie_hd_logo 992 384 \
  's/width="903" height="354"/width="992" height="384"/' \
  's/viewBox="-9 -9 903 354"/viewBox="-1.5 -1.5 885 342.58"/'
