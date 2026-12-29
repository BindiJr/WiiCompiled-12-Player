#!/usr/bin/env bash
# First builds and starts on a Mac for someone who isn't a programmer: the steps are in
# docs/8-player/126-mac-version.md. It checks what is needed, asks for the disc image, builds, tells the
# game where its files are, and starts it. Run again after a failure, it goes on where it stopped.
# Everything stays on this Mac; "logs" only makes a zip beside this checkout's files to send by hand.
set -euo pipefail

usage() {
    cat <<'EOT'
Usage: Launcher/macos/first-run.command [build|play|check|plain|logs] [--slow]

  build   everything: checks, disc image, build, first start (the default)
  play    start the game
  check   start it with every replayed draw compared (slow; finds drawing faults)
  plain   start it with draw replay off
  logs    put the logs in one zip and show it in Finder

  --slow  build with two jobs at once, for a Mac that runs out of memory
EOT
}
action=build; slow=0
for argument in "$@"; do
    case "$argument" in
        build|play|check|plain|logs) action=$argument ;;
        --slow) slow=1 ;;
        -h|--help) usage; exit 0 ;;
        *) printf 'Unknown word: %s\n\n' "$argument" >&2; usage >&2; exit 1 ;;
    esac
done
[[ $(uname -s) == Darwin ]] || { printf 'This is for a Mac.\n' >&2; exit 1; }

workspace=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
log="$workspace/mac-first-run.log"
data="$HOME/Library/Application Support/WiiCompiled12P"
products="$HOME/WiiCompiled12P-build"
app="$products/WiiCompiled 12-Player.app"
game="$app/Contents/MacOS/WiiCompiled"

# Newer tools than the open Terminal window knows about.
for folder in /opt/homebrew/bin /usr/local/bin /usr/local/share/dotnet; do
    [[ ! -d "$folder" ]] || PATH="$folder:$PATH"
done
export PATH

say() { printf '\n==> %s\n' "$*"; }
stop() {
    printf '\n*** STOPPED: %s\n' "$1"
    shift
    (($# == 0)) || printf '    %s\n' "$@"
    exit 1
}

if [[ "$action" == logs ]]; then
    folder="$workspace/mac-logs-$(date +%Y%m%d-%H%M%S)"
    mkdir "$folder"
    [[ ! -f "$log" ]] || cp "$log" "$folder/"
    [[ ! -f "$data/Config.toml" ]] || cp "$data/Config.toml" "$folder/"
    # The memory snapshots of a crash hold the game's own data and stay here.
    [[ ! -d "$data/Logs" ]] || rsync -a --exclude 'mem1.bin*' --exclude 'mem2.bin*' "$data/Logs/" "$folder/Logs/"
    mkdir "$folder/crashes"
    find "$HOME/Library/Logs/DiagnosticReports" -maxdepth 1 -name 'WiiCompiled*' -mtime -3 \
        -exec cp {} "$folder/crashes/" \; 2>/dev/null || true
    ditto -c -k --keepParent "$folder" "$folder.zip"
    rm -rf "$folder"
    open -R "$folder.zip"
    printf 'Send this file: %s\nPrivately: it holds your user name and settings. Not on GitHub or Discord.\n' "$folder.zip"
    exit 0
fi

# From here on everything shown is also in the log.
exec > >(tee -a "$log") 2>&1
printf '\n===== %s: %s =====\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$action"
printf 'Mac: %s, %s, %s GB, macOS %s\n' "$(sysctl -n hw.model)" "$(sysctl -n machdep.cpu.brand_string)" \
    "$(( $(sysctl -n hw.memsize) / 1073741824 ))" "$(sw_vers -productVersion)"
printf 'Version: %s\n' "$(git -C "$workspace" rev-parse --short HEAD 2>/dev/null || echo unknown)"

start_game() {
    [[ -x "$game" ]] || stop 'The game is not built yet.' 'Run: Launcher/macos/first-run.command'
    say "Starting the game. Leave this window open; it closes with the game."
    local code=0
    case "$action" in
        play) "$game" || code=$? ;;
        plain) MKW_DRAW_REPLAY=0 "$game" || code=$? ;;
        *) MKW_DRAW_REPLAY=check "$game" || code=$? ;;
    esac
    if (( code != 0 )); then
        stop "The game ended with an error (number $code)." 'Run this and send the file it shows:' \
            'Launcher/macos/first-run.command logs'
    fi
    say 'The game closed normally.'
}
if [[ "$action" != build ]]; then start_game; exit 0; fi

caffeinate -i -w $$ & # (no sleep while this runs)

say 'Checking what is needed'
missing=()
xcode-select -p >/dev/null 2>&1 && xcrun --show-sdk-path >/dev/null 2>&1 || missing+=("Apple's command line tools:  xcode-select --install")
command -v cmake >/dev/null && command -v ninja >/dev/null || missing+=('CMake and Ninja:  brew install cmake ninja')
# (Read whole before searching: a search that stops early would count as a failure here.)
runtimes=$(dotnet --list-runtimes 2>/dev/null || true)
[[ "$runtimes" == *'Microsoft.NETCore.App 8.'* ]] || missing+=('.NET 8:  brew install --cask dotnet-sdk@8')
if ((${#missing[@]})); then
    stop 'Something is missing. Paste each of these into this window, one at a time, then run this again:' "${missing[@]}"
fi
free=$(df -g "$workspace" | awk 'NR == 2 { print $4 }')
if [[ "$free" =~ ^[0-9]+$ ]] && (( free < 25 )); then
    printf 'Only %s GB free on this disk; the build may need about 25.\n' "$free"
fi
printf 'All there.\n'

say 'Fetching the parts the mod is built from (first time: a few minutes)'
git -C "$workspace" submodule update --init --recursive || stop 'The download failed.' 'Check the internet connection and run this again.'

assets="$workspace/Assets"
extract=()
if [[ -f "$assets/main.dol" && -f "$assets/StaticR.rel" && -d "$assets/DATA/files" ]]; then
    say 'The disc was read before; using that'
else
    # Reads the disc image. The same version and checksums as .github/workflows/package.yml.
    nodtool="$workspace/build/tools/nodtool-v2.0.0-alpha.12"
    case "$(uname -m)" in
        arm64) asset=nodtool-macos-arm64; sum=524c0b27c0c4289e435df4474d288ea7e63d6a34814cc7c650231688dd1e53b4 ;;
        x86_64) asset=nodtool-macos-x86_64; sum=d1e7ba904c2e557fafbd3bf2d9b75a7901a2bf1568c0fb3a505fca0f30b0a833 ;;
        *) stop "This Mac's processor type is unknown: $(uname -m)" ;;
    esac
    if [[ ! -x "$nodtool" ]]; then
        say 'Fetching the disc reader'
        mkdir -p "$(dirname "$nodtool")"
        curl -fsSL --retry 2 -o "$nodtool.part" \
            "https://github.com/encounter/nod/releases/download/v2.0.0-alpha.12/$asset" ||
            stop 'The download failed.' 'Check the internet connection and run this again.'
        [[ "$(shasum -a 256 "$nodtool.part" | awk '{ print $1 }')" == "$sum" ]] ||
            stop 'The disc reader that arrived is not the expected file, so it was not used.'
        chmod +x "$nodtool.part"
        mv "$nodtool.part" "$nodtool"
    fi
    say 'Choose your Mario Kart Wii disc image in the window that opens'
    image=$(osascript -e 'POSIX path of (choose file with prompt "Choose your Mario Kart Wii disc image")') ||
        stop 'No disc image chosen.' 'Run this again when you have it on this Mac.'
    extract=(--game "$image" --nodtool "$nodtool")
fi

say 'Building. This takes long, an hour or more is possible. The fans may get loud; keep it plugged in'
build=(--profile base --output-dir "$products")
((${#extract[@]} == 0)) || build+=("${extract[@]}")
(( slow == 0 )) || build+=(--parallel 2)
"$workspace/Launcher/local-build-macos.command" "${build[@]}" ||
    stop 'The build failed.' 'If it says "Killed" or the Mac ran out of memory, run: Launcher/macos/first-run.command --slow' \
        'Otherwise run this and send the file it shows: Launcher/macos/first-run.command logs'

# The game reads its files from [paths] dvd_root; every other setting stays.
say 'Telling the game where its files are'
config="$data/Config.toml"
mkdir -p "$data"
touch "$config"
value=$(printf '%s' "$assets/DATA" | sed -e 's/\\/\\\\/g' -e 's/"/\\"/g')
LINE="dvd_root = \"$value\"" awk '
    /^[[:space:]]*\[/ { inside = 0 }
    /^[[:space:]]*\[paths\][[:space:]]*(#.*)?$/ { print; if (!done) print ENVIRON["LINE"]; inside = 1; done = 1; next }
    inside && /^[[:space:]]*dvd_root[[:space:]]*=/ { next }
    { print }
    END { if (!done) printf "\n[paths]\n%s\n", ENVIRON["LINE"] }
' "$config" > "$config.new"
mv "$config.new" "$config"

say "Built: $app"
start_game
