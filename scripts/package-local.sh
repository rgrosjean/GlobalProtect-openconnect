#!/bin/bash -e
# Build the Debian package and run CI's package-check on it, each in a fresh
# ubuntu:26.04 container, so a workstation without the Build-Depends can check
# the package before pushing. Builds the working tree, uncommitted changes
# included; untracked files are left out.
#
# Usage: ./scripts/package-local.sh   (needs docker; writes the .deb to artifacts/)

cd "$(dirname "$0")/.."

image=ubuntu:26.04
command -v docker >/dev/null || { echo "package-local: docker is required" >&2; exit 1; }

# The same packages as CI's build job, plus what ./scripts/package.sh needs.
build_deps="build-essential git wget ca-certificates openssl cmake dpkg-dev debhelper qt6-base-dev qt6-websockets-dev qt6-webengine-dev qt6-svg-dev qt6-svg-plugins qtkeychain-qt6-dev"

# Only tracked files go into the build: a new source not yet added would be left
# out without a word, and the package would not be the working tree.
untracked=$(git ls-files --others --exclude-standard)
if [ -n "$untracked" ]; then
    echo "package-local: untracked files would be left out of the build; git add them or move them away:" >&2
    echo "$untracked" >&2
    exit 1
fi

mkdir -p artifacts
rm -f artifacts/globalprotect-openconnect-qt_*

# Tracked files and .git (for the version from the tags), not the build trees.
{ git ls-files --recurse-submodules; echo .git; } |
    tar -cf - -T - |
    docker run --rm -i -v "$PWD/artifacts:/out" "$image" bash -ec "
        apt-get update
        DEBIAN_FRONTEND=noninteractive apt-get install -y $build_deps
        mkdir /src
        tar -xf - -C /src
        cd /src
        git config --global --add safe.directory '*'
        ./scripts/package.sh
        cp artifacts/globalprotect-openconnect-qt_*_amd64.deb /out/
        chown $(id -u):$(id -g) /out/*
    "

deb=$(ls artifacts/globalprotect-openconnect-qt_*_amd64.deb)
repository=$(git remote get-url origin | sed -E 's#^.*github\.com[:/]##; s#\.git$##')

docker run --rm \
    -v "$PWD/artifacts:/pkg:ro" -v "$PWD/scripts:/scripts:ro" \
    -e GITHUB_REPOSITORY="$repository" -e GH_TOKEN \
    "$image" /scripts/package-check.sh "/pkg/$(basename "$deb")"

echo "package-local: OK ($deb)"
