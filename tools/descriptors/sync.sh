#!/usr/bin/env sh
# Runs sync.py (Linux, macOS, Git Bash on Windows) with, in this order: $PYTHON, the repository's .venv, the active virtualenv,
# the first python3 / python with jsonschema, else the first Python 3.8+ (sync.py then says what is missing).
#   tools/descriptors/sync.sh [--check] [--out DIR] [--boards DIR]
set -e
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
if [ -n "$PYTHON" ]; then exec "$PYTHON" "$here/sync.py" "$@"; fi
for py in "$root/.venv/bin/python" "$root/.venv/Scripts/python.exe" \
          "${VIRTUAL_ENV:+$VIRTUAL_ENV/bin/python}" "${VIRTUAL_ENV:+$VIRTUAL_ENV/Scripts/python.exe}"; do
    if [ -n "$py" ] && [ -x "$py" ]; then exec "$py" "$here/sync.py" "$@"; fi
done
fallback=
for py in python3 python; do
    command -v "$py" >/dev/null 2>&1 || continue
    "$py" -c "import sys; sys.exit(sys.version_info < (3, 8))" >/dev/null 2>&1 || continue
    if "$py" -c "import jsonschema" >/dev/null 2>&1; then exec "$py" "$here/sync.py" "$@"; fi
    [ -n "$fallback" ] || fallback="$py"
done
if [ -n "$fallback" ]; then exec "$fallback" "$here/sync.py" "$@"; fi
echo "sync.sh: Python 3.8+ not found (python3 or python, or a .venv in $root)" >&2
exit 1
