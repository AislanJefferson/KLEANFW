#!/usr/bin/env bash
# Copyright 2026 AislanJefferson
# https://github.com/AislanJefferson/KLEANFW
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
# Build F4HWN's overlay apps for KLEANFW.
#
#   tools/f4hwn_apps/build.sh [-o <dir>] [-j <jobs>] <F4HWN repository> [app ...]
#
# Most apps are built as they are, with the compiler of F4HWN's own Dockerfile,
# and compared byte by byte with the files F4HWN published. The ones that need
# something KLEANFW does not have are adapted first:
#
#   patches/<app>.patch   changes to F4HWN's files
#   src/<app>/            files added to the app's folder
#   patches/common.patch  what more than one adapted app needs
#
# Everything happens on a copy inside the container: the F4HWN repository is
# mounted read-only.
#
set -euo pipefail
export MSYS_NO_PATHCONV=1

usage() {
    cat <<'TXT'
Usage: build.sh [-o <dir>] [-j <jobs>] <F4HWN repository> [app ...]

Builds F4HWN's overlay apps (.app) so that they work on KLEANFW.

  <F4HWN repository>  clone of armel/uv-k1-k5v3-firmware-custom. Its current
                      commit is built, and nothing is written there
  app ...             only these apps, by folder name in App/apps (default: all)
  -o, --output        output folder (default: build/Apps-F4HWN)
  -j, --jobs          apps built at the same time (default: one per CPU, up to 8)
  -h, --help          this help

The first run builds a Docker image with F4HWN's compiler (a large download).

Examples:
  tools/f4hwn_apps/build.sh ~/uv-k1-k5v3-firmware-custom
  tools/f4hwn_apps/build.sh ~/uv-k1-k5v3-firmware-custom flashmap geonav -o /tmp/apps
TXT
}

fail() {
    echo "error: $*" >&2
    exit 1
}

here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
root=$(cd "$here/../.." && pwd)

# Why an app is not built; empty for the ones that are.
left_out() {
    case "$1" in
        handoffa|handoffb|vfotest)
            echo "test helper of F4HWN's own" ;;
        aprsrx|aprstx|aprsedit|aprsdigi)
            echo "a screen of F4HWN's APRS app, not an app of its own" ;;
        rflog)
            echo "KLEANFW keeps no RX/TX log, so its list would always be empty" ;;
        aprs|aircopy)
            [ -f "$here/patches/$1.patch" ] ||
                echo "does not work on KLEANFW without an adaptation" ;;
    esac
}

repo=""
output="$root/build/Apps-F4HWN"
jobs=""
wanted=()

while [ $# -gt 0 ]; do
    case "$1" in
        -h|--help) usage; exit 0 ;;
        -o|--output) [ $# -ge 2 ] || fail "$1 needs a folder"; output=$2; shift 2 ;;
        -j|--jobs) [ $# -ge 2 ] || fail "$1 needs a number"; jobs=$2; shift 2 ;;
        -*) fail "unknown option $1 (see --help)" ;;
        *) if [ -z "$repo" ]; then repo=$1; else wanted+=("$1"); fi; shift ;;
    esac
done

[ -n "$repo" ] || { usage >&2; exit 2; }
[ -d "$repo" ] || fail "no such folder: $repo"
repo=$(cd "$repo" && pwd)
rev=$(git -C "$repo" rev-parse --short=8 HEAD 2>/dev/null) || fail "not a git repository: $repo"
[ "$(git -C "$repo" rev-parse --show-toplevel)" = "$repo" ] || fail "not the top folder of a repository: $repo"
[ ! -d "$repo/tools/f4hwn_apps" ] || fail "that is KLEANFW itself, not F4HWN's repository: $repo"
[ -f "$repo/App/apps/pack_app.py" ] && [ -f "$repo/Dockerfile" ] ||
    fail "not an F4HWN firmware repository with overlay apps: $repo"

if [ -z "$jobs" ]; then
    jobs=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)
    [ "$jobs" -le 8 ] || jobs=8
fi
case "$jobs" in ''|*[!0-9]*|0) fail "not a number of jobs: $jobs" ;; esac

# --- which apps ---
every=()
while IFS= read -r file; do
    every+=("$(basename "$(dirname "$file")")")
done < <(git -C "$repo" ls-tree -r --name-only HEAD App/apps | grep -E '^App/apps/[^/]+/build\.sh$')
[ ${#every[@]} -gt 0 ] || fail "no apps in $repo/App/apps"

apps=(); skipped=()
if [ ${#wanted[@]} -eq 0 ]; then
    for app in "${every[@]}"; do
        if [ -n "$(left_out "$app")" ]; then skipped+=("$app"); else apps+=("$app"); fi
    done
else
    for app in "${wanted[@]}"; do
        case " ${every[*]} " in *" $app "*) ;; *) fail "no app '$app' there. Apps: ${every[*]}" ;; esac
        why=$(left_out "$app")
        [ -z "$why" ] || fail "$app: $why"
        apps+=("$app")
    done
fi

if [ -n "$(git -C "$repo" status --porcelain -- App)" ]; then
    echo "note: uncommitted changes in $repo/App are not built, only commit $rev"
fi

# --- the compiler ---
command -v docker >/dev/null 2>&1 || fail "docker not found"
docker info >/dev/null 2>&1 || fail "docker is not running, or this user may not use it"
gcc=$(sed -n 's/^ARG ARM_GCC_VERSION=\([0-9.]*[0-9]\).*/\1/p' "$repo/Dockerfile" | head -1)
[ -n "$gcc" ] || fail "no ARM_GCC_VERSION in $repo/Dockerfile"
image="uvk1-f4hwn-apps:gcc$gcc"      # its own name: uvk1-uvk5v3 is KLEANFW's compiler
if [ -z "$(docker images -q "$image")" ]; then
    echo "Building the Docker image $image (downloads ARM GCC $gcc)..."
    docker build -t "$image" - < "$repo/Dockerfile" || fail "could not build $image"
fi

mkdir -p "$output"
output=$(cd "$output" && pwd)
echo "Building ${#apps[@]} app(s) of F4HWN $rev with GCC $gcc, $jobs at a time"

status=0
docker run --rm -i --network none -u "$(id -u):$(id -g)" -e HOME=/work \
    --tmpfs /work:exec,mode=1777,size=1g \
    -v "$repo":/repo:ro -v "$here":/port:ro -v "$output":/out \
    "$image" bash -s -- "$rev" "$jobs" "${apps[@]}" <<'IN' || status=$?
set -euo pipefail
export PATH=/opt/toolchain/bin:/usr/local/bin:/usr/bin:/bin
rev=$1; jobs=$2; shift 2

git config --global --add safe.directory '*'
mkdir -p /work/src /work/log /work/state
cd /work/src
paths=(App)
if git -C /repo cat-file -e "$rev:archive/apps" 2>/dev/null; then paths+=(archive/apps); fi
git -C /repo archive "$rev" "${paths[@]}" | tar -x
official=$(ls -d archive/apps/v* 2>/dev/null | sort -V | tail -1 || true)

# Both the check and the change: a patch goes in whole or not at all.
adapt() {
    [ -f "/port/patches/$1.patch" ] || return 0
    git apply --whitespace=nowarn "/port/patches/$1.patch" > "/work/log/$1" 2>&1
}

adapt common || { echo "error: patches/common.patch does not fit this version of F4HWN:" >&2; cat /work/log/common >&2; }
for app in "$@"; do
    if ! adapt "$app"; then
        echo "adaptation" > "/work/state/$app"
    elif [ -d "/port/src/$app" ]; then
        cp -r "/port/src/$app/." "App/apps/$app/"
    fi
done

build_one() {
    [ ! -f "/work/state/$1" ] || return 0          # its adaptation did not fit
    cd "/work/src/App/apps/$1"
    rm -f -- ./*.app
    if sed 's/\r$//' build.sh | bash > "/work/log/$1" 2>&1 && ls ./*.app > /dev/null 2>&1; then
        echo "built" > "/work/state/$1"
    else
        echo "failed" > "/work/state/$1"
    fi
}
export -f build_one
printf '%s\n' "$@" | xargs -P "$jobs" -I{} bash -c 'build_one "$1"' _ {}

same=0; adapted=0; other=0; bad=0
for app in "$@"; do
    case "$(cat "/work/state/$app")" in
        built)
            for file in "App/apps/$app"/*.app; do
                name=$(basename "$file")
                cp -f "$file" /out/
                if [ -f "/port/patches/$app.patch" ]; then
                    note="adapted for KLEANFW"; adapted=$((adapted + 1))
                elif [ -n "$official" ] && cmp -s "$file" "$official/$name"; then
                    note="same as F4HWN's own file"; same=$((same + 1))
                elif [ -n "$official" ] && [ -f "$official/$name" ]; then
                    note="DIFFERS from F4HWN's own file"; other=$((other + 1))
                else
                    note="F4HWN published no file to compare"; other=$((other + 1))
                fi
                printf '  %-18s %7d B  %s\n' "$name" "$(stat -c%s "$file")" "$note"
            done ;;
        adaptation)
            printf '  %-18s FAILED: patches/%s.patch does not fit this version of F4HWN\n' "$app" "$app"
            sed 's/^/      /' "/work/log/$app" | tail -4; bad=$((bad + 1)) ;;
        *)
            printf '  %-18s FAILED:\n' "$app"
            tr '\r' '\n' < "/work/log/$app" | grep -v '^ *$' | tail -4 | cut -c1-200 | sed 's/^/      /'; bad=$((bad + 1)) ;;
    esac
done
echo
echo "$same same as F4HWN's own files (${official##*/}), $adapted adapted, $other other, $bad failed"
[ "$bad" -eq 0 ]
IN

if [ ${#skipped[@]} -gt 0 ]; then
    echo "Left out:"
    for app in "${skipped[@]}"; do printf '  %-10s %s\n' "$app" "$(left_out "$app")"; done
fi
echo "Apps in $output"
exit "$status"
