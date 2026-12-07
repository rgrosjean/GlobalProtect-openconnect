#!/bin/bash -e
# Build the Debian package (binary only, unsigned) into artifacts/.
#
# Needs dpkg-dev and the Build-Depends listed in debian/control.
#
# A build of a release commit (tagged v<VERSION>) is <VERSION>-1. Any other
# build is <last tag>+git<commit date>.<commits since the tag>.<commit>-1,
# which sorts after that release and before the next one. It starts from the
# last tag, not from VERSION, because VERSION can change before the release
# commit (it did for 1.5.5; ./scripts/release.sh now bumps it in that commit).

cd "$(dirname "$0")/.."

package=$(sed -n 's/^Source: //p' debian/control)
maintainer=$(sed -n 's/^Maintainer: //p' debian/control)

tag=$(git describe --tags --abbrev=0 --match 'v[0-9]*' HEAD) || {
    echo "package: no v<version> tag found; fetch the tags (git fetch --tags)" >&2
    exit 1
}
since_tag=$(git rev-list --count "$tag..HEAD")
if [ "$since_tag" -eq 0 ]; then
    version=$(cat VERSION)
    if [ "$tag" != "v$version" ]; then
        echo "package: tag $tag does not match VERSION $version" >&2
        exit 1
    fi
else
    version="${tag#v}+git$(git log -1 --format=%cd --date=format:%Y%m%d).$since_tag.$(git rev-parse --short=7 HEAD)"
fi
version="$version-1"

# debian/changelog is generated, so it never disagrees with the version above.
{
    echo "$package ($version) unstable; urgency=medium"
    echo
    echo "  * Build of commit $(git rev-parse HEAD)."
    echo
    echo " -- $maintainer  $(git log -1 --format=%cD)"
} >debian/changelog

dpkg-buildpackage -us -uc -b

# dpkg-buildpackage writes its output next to the source tree.
mkdir -p artifacts
arch=$(dpkg-architecture -qDEB_HOST_ARCH)
mv "../${package}_${version}_${arch}.deb" \
    "../${package}_${version}_${arch}.buildinfo" \
    "../${package}_${version}_${arch}.changes" \
    artifacts/
# The debug symbols package, when dh_strip makes one.
mv ../"${package}"-dbgsym_"${version}"_"${arch}".*deb artifacts/ 2>/dev/null || true

echo "Package: artifacts/${package}_${version}_${arch}.deb"
