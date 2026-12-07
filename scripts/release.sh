#!/bin/bash -e
# Make a release commit and its tag.
#
# Usage: ./scripts/release.sh <version>   (for example 1.7.0)
#
# Writes <version> to VERSION, commits only that file as "Release <version>"
# and tags the commit v<version>. The bump and the release are one commit, so
# scripts/package.sh builds that commit as <version>-1. Nothing is pushed.

cd "$(dirname "$0")/.."

version=$1
if ! [[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "usage: $0 <major.minor.patch>" >&2
    exit 1
fi
if git rev-parse -q --verify "refs/tags/v$version" >/dev/null; then
    echo "release: tag v$version already exists" >&2
    exit 1
fi
if ! git diff --quiet HEAD -- VERSION; then
    echo "release: VERSION has uncommitted changes" >&2
    exit 1
fi

echo "$version" >VERSION
git commit -m "Release $version" -- VERSION
git tag -a "v$version" -m "Release $version"

echo "Tagged v$version. Publish it with: git push origin $(git branch --show-current) v$version"
