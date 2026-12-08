#!/bin/bash -e
# Configure and build into build/.
# The full output goes to build/build.log and the terminal shows only the
# warnings and errors. With CI set (GitHub Actions sets it) or VERBOSE=1, the
# full output goes to the terminal instead.

cd "$(dirname "$0")/.."

# Use the repo's git hooks (scripts/hooks), unless another hooks folder is set.
if [ -z "$CI" ] && [ -d .git ] && [ -z "$(git config core.hooksPath)" ]; then
    git config core.hooksPath scripts/hooks
    echo "Git hooks: scripts/hooks (pre-commit checks the staged whitespace)"
fi

build() {
    ./cmakew -B build \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_CXX_FLAGS_RELEASE=-s &&
    MAKEFLAGS=-j$(nproc) ./cmakew --build build
}

if [ -n "$CI" ] || [ -n "$VERBOSE" ]; then
    build
    exit
fi

mkdir -p build
log=build/build.log
problems='\berror\b|warning:|undefined reference'

echo "Building... (full output: $log)"
if build >"$log" 2>&1; then
    grep -iE 'warning:' "$log" || true
    echo "Build OK (full output: $log)"
else
    if grep -qiE "$problems" "$log"; then
        grep -iE "$problems" "$log" | head -n 50
    else
        tail -n 30 "$log"
    fi
    echo "Build FAILED (full output: $log)" >&2
    exit 1
fi
