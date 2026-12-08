#!/usr/bin/env bash
# Run clang-tidy (configured by .clang-tidy) over the project's own C files.
#
# Firmware sources are checked with the Pico build's flags (build/), and
# anything only in the host test build (build-host/) with those flags.
# Both builds must have been configured first; run the firmware build and
# the host tests at least once.
#
# Uses $CLANG_TIDY, else clang-tidy on PATH, else the copy bundled with
# the VS Code C/C++ extension.

set -u
cd "$(dirname "$0")/.." || exit 1
root=$(pwd)

find_clang_tidy() {
    if [[ -n "${CLANG_TIDY:-}" ]]; then echo "$CLANG_TIDY"; return; fi
    if command -v clang-tidy >/dev/null; then command -v clang-tidy; return; fi
    ls -d "$HOME"/.vscode/extensions/ms-vscode.cpptools-*/LLVM/bin/clang-tidy 2>/dev/null | sort -V | tail -1
}
clang_tidy=$(find_clang_tidy)
if [[ -z "$clang_tidy" ]]; then
    echo "clang-tidy not found; install it or set CLANG_TIDY" >&2
    exit 1
fi

# Project-owned .c files listed in a compile_commands.json.
project_files() {
    python3 - "$1" "$root" <<'EOF'
import json, os, sys
db, root = sys.argv[1], sys.argv[2]
for entry in json.load(open(db)):
    path = os.path.normpath(os.path.join(entry["directory"], entry["file"]))
    rel = os.path.relpath(path, root)
    if not rel.startswith(("..", "build")) and rel.endswith(".c"):
        print(rel)
EOF
}

# The compiler named in a compile_commands.json (first entry).
db_compiler() {
    python3 - "$1" <<'EOF'
import json, shlex, sys
entry = json.load(open(sys.argv[1]))[0]
args = entry.get("arguments") or shlex.split(entry["command"])
print(args[0])
EOF
}

status=0
declare -A complete=()

for build in build build-host; do
    db="$build/compile_commands.json"
    if [[ ! -f "$db" ]]; then
        echo "skipping $build: no $db (configure that build first)" >&2
        continue
    fi

    files=()
    while read -r f; do
        [[ -n "${complete[$f]:-}" ]] && continue
        complete[$f]=1
        files+=("$f")
    done < <(project_files "$db" | sort -u)
    [[ ${#files[@]} -eq 0 ]] && continue

    # clang-tidy needs the compiler's own builtin headers (stddef.h etc.).
    builtin_include=$("$(db_compiler "$db")" -print-file-name=include)

    echo "== $build: ${files[*]}"
    "$clang_tidy" --quiet -p "$build" \
        --extra-arg="-isystem$builtin_include" \
        "${files[@]}" 2>&1 | grep -v '^[0-9]* warnings\? generated\.$'
    [[ ${PIPESTATUS[0]} -ne 0 ]] && status=1
done

exit $status
