#!/usr/bin/env bash
# Takes screenshots of the pages with the real catalogues, in an isolated session (sandbox.sh) with network.
#
#   scripts/shots.sh <folder> [page...]
#
# Without pages: the most important ones. SHOTS_AFTER=8 is how many seconds each one runs before the screenshot; the first
# time the catalogues are downloaded, which takes longer. They are kept in <folder>/flatpak for the next time. If the folder has a <page>.rc, those are the settings it opens with.
# Everything else works as in sandbox.sh.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

if [[ "${1:-}" != "--inside" ]]; then
  OUT="$1"
  shift
  [[ $# -gt 0 ]] || set -- home apps games system library settings app/org.kde.krita
  export SANDBOX_NETWORK=1 SANDBOX_SCALE="${SANDBOX_SCALE:-2}"
  exec "${ROOT}/scripts/sandbox.sh" "${OUT}" env SHOTS_AFTER="${SHOTS_AFTER:-8}" /tmp/app/scripts/shots.sh --inside "$@"
fi
shift
# All at once, each with its own settings.
running=()
for page in "$@"; do
  name="${page//[\/:]/-}"
  mkdir -p "/tmp/config/${name}"
  # KWin creates and deletes its lock files there during the copy.
  cp -r "${HOME}/.config/." "/tmp/config/${name}/" 2>/dev/null || true
  [[ -e "/tmp/out/${name}.rc" ]] && cp "/tmp/out/${name}.rc" "/tmp/config/${name}/appstorerc"
  XDG_CONFIG_HOME="/tmp/config/${name}" /tmp/app/build/bin/appstore --screenshot "/tmp/out/${name}.png" --after "${SHOTS_AFTER}" "${page}" 2>"/tmp/out/${name}.log" &
  running+=($!)
done
status=0
for pid in "${running[@]}"; do
  wait "${pid}" || status=1
done
exit "${status}"
