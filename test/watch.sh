#!/usr/bin/env bash
# Rebuild and rerun the host unit tests whenever a source file changes.
# Run from the project root (the "Watch Host Tests" VS Code task does this).
# Polls once a second, so it needs no extra tools.

cd "$(dirname "$0")/.." || exit 1

cmake -S test -B build-host -G Ninja >/dev/null || exit 1

snapshot() {
    find . -path ./build -prune -o -path ./build-host -prune -o -path ./.git -prune -o \
        \( -name '*.c' -o -name '*.h' -o -name 'CMakeLists.txt' \) -printf '%p %T@\n' |
        sort | md5sum
}

last=""
while true; do
    current=$(snapshot)
    if [[ "$current" != "$last" ]]; then
        last=$current
        clear
        echo "=== Running tests ($(date +%T))"
        cmake --build build-host && ctest --test-dir build-host --output-on-failure
        echo "=== Done"
    fi
    sleep 1
done
