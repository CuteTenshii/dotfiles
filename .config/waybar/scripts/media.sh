#!/usr/bin/env bash
# dependencies: playerctl, jq, curl, imagemagick
# usage: media.sh follow | media.sh cover
set -uo pipefail

cache_dir="${XDG_CACHE_HOME:-$HOME/.cache}/waybar-media"
state_file="${XDG_RUNTIME_DIR:?}/waybar-media-cover"
# must match "signal" of image#cover in config.jsonc
cover_signal=8
max_line_length=50

set_cover() {
  printf '%s\n' "$1" > "$state_file"
  pkill "-RTMIN+$cover_signal" -x waybar
}

# waybar's max-length forces a single line, so each line is shortened here
print_track() {
  local icon="$1" title="$2" artist="$3"
  jq -nc --arg title "$title" --arg artist "$artist" --arg icon "$icon" --argjson max "$max_line_length" '
    def shorten: if length > $max then .[:$max - 1] + "…" else . end;
    [$title, $artist] | map(select(. != ""))
    | {text: (map(shorten) | join("\n")), tooltip: join("\n"), alt: $icon, class: $icon}'
}

cover_path() {
  local hash
  hash="$(printf '%s' "$1" | sha256sum)"
  printf '%s/%s.png' "$cache_dir" "${hash%% *}"
}

# waybar can't clip images to a border radius, so the corners are cut here
render_cover() {
  local url="$1" target="$2" source tmp status=1
  tmp="$(mktemp -d)" || return 1

  case "$url" in
    file://*)
      source="${url#file://}"
      source="$(printf '%b' "${source//%/\\x}")"
      ;;
    http://*|https://*)
      source="$tmp/source"
      curl -fsSL --proto '=http,https' --max-time 5 --max-filesize 10M -o "$source" -- "$url"
      ;;
    *)
      source=""
      ;;
  esac

  if [[ -f "$source" ]] &&
    magick "${source}[0]" -resize '192x192^' -gravity center -extent 192x192 "png:$tmp/large.png" 2>/dev/null &&
    magick "$tmp/large.png" -resize 88x88 \
      \( -size 88x88 xc:black -fill white -draw 'roundrectangle 0,0 87,87 28,28' \) \
      -alpha off -compose CopyOpacity -composite "png:$tmp/cover.png" 2>/dev/null; then
    mv "$tmp/large.png" "${target%.png}.large.png" &&
      mv "$tmp/cover.png" "$target" && status=0
  fi

  rm -rf "$tmp"
  return "$status"
}

follow() {
  local sep=$'\x1f' player title artist url cover
  mkdir -p "$cache_dir"
  find "$cache_dir" -name '*.png' -mtime +7 -delete

  playerctl --follow metadata \
    --format "{{ playerName }}$sep{{ title }}$sep{{ artist }}$sep{{ mpris:artUrl }}" 2>/dev/null |
    while IFS="$sep" read -r player title artist url; do
      if [[ -z "$title" ]]; then
        set_cover ""
        echo
        continue
      fi

      cover="$(cover_path "$url")"
      if [[ -n "$url" && ! -f "$cover" ]]; then
        set_cover ""
        print_track "$player" "$title" "$artist"
        render_cover "$url" "$cover"
      fi

      if [[ -n "$url" && -f "$cover" ]]; then
        set_cover "$cover"
        print_track cover "$title" "$artist"
      else
        set_cover ""
        print_track "$player" "$title" "$artist"
      fi
    done
}

# waybar keeps the old image on empty output, but hides it for a missing file
print_cover() {
  local cover=""
  [[ -f "$state_file" ]] && cover="$(< "$state_file")"
  printf '%s\n' "${cover:-$cache_dir/none}"
}

case "${1:-}" in
  follow) follow ;;
  cover) print_cover ;;
  *) echo "usage: ${0##*/} follow|cover" >&2; exit 2 ;;
esac
