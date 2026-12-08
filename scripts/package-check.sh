#!/bin/bash -e
# Install a built package the way a colleague would and check it. Run as root on
# a fresh Ubuntu 26.04 that has never seen the build tree (a container): CI's
# package-check job, or ./scripts/package-local.sh on a workstation. It changes
# the system it runs on, so never run it on a real machine.
#
# Usage: ./scripts/package-check.sh <globalprotect-openconnect-qt_*_amd64.deb>
# Environment: GITHUB_REPOSITORY (owner/name) for the previous release to
# upgrade from; GH_TOKEN, optional, to avoid the GitHub API's rate limit.

deb=$(realpath "$1")
package=globalprotect-openconnect-qt
export DEBIAN_FRONTEND=noninteractive

[ -f /.dockerenv ] || [ -n "$GITHUB_ACTIONS" ] || {
    echo "package-check: run this in a container only" >&2
    exit 1
}

fail() {
    echo "package-check: $*" >&2
    exit 1
}

work=$(mktemp -d)
cd "$work"
apt-get update

# A dummy "globalprotect" stands in for Palo Alto's client, which the package
# must remove.
mkdir -p dummy/DEBIAN
printf 'Package: globalprotect\nVersion: 6.2.1-276\nArchitecture: all\nMaintainer: CI <ci@example.invalid>\nDescription: dummy\n' >dummy/DEBIAN/control
dpkg-deb --root-owner-group --build dummy globalprotect.deb
dpkg -i globalprotect.deb
apt-get install -y "$deb"
if dpkg -s globalprotect >/dev/null 2>&1; then
    fail "globalprotect is still installed"
fi

if ldd /usr/bin/gpclient /usr/bin/gpservice | grep 'not found'; then
    fail "missing libraries"
fi
[ -f /usr/lib/systemd/system/gpservice.service ] || fail "gpservice.service not installed"
grep -qx /etc/gpservice/gp.conf "/var/lib/dpkg/info/$package.conffiles" || fail "gp.conf is not a conffile"
for reason in connect attempt-reconnect disconnect; do
    [ -f "/etc/vpnc/$reason.d/gpservice-routes" ] || fail "gpservice-routes not installed in $reason.d"
done
dpkg-deb -f "$deb" Conflicts | tr ',' '\n' | grep -qx ' *globalprotect *' || fail "Conflicts does not list globalprotect"

# Upgrade over the previous release without a Tunnel. No systemd runs here: fake
# systemctl, deb-systemd-invoke and pgrep report a running gpservice without
# openconnect, and log what postinst asks. dpkg -i, unlike apt, also configures
# the package again when the build has the same version as the previous release.
[ -n "$GITHUB_REPOSITORY" ] || fail "GITHUB_REPOSITORY is not set"
apt-get install -y curl
auth=()
[ -n "$GH_TOKEN" ] && auth=(-H "Authorization: Bearer $GH_TOKEN")
url=$(curl -sfL "${auth[@]}" "https://api.github.com/repos/$GITHUB_REPOSITORY/releases/latest" |
    grep -o '"browser_download_url": *"[^"]*_amd64\.deb"' | cut -d'"' -f4)
[ -n "$url" ] || fail "no .deb in the latest release of $GITHUB_REPOSITORY"
curl -sfL -o previous.deb "$url"
apt-get install -y --allow-downgrades ./previous.deb
for command in systemctl deb-systemd-invoke pgrep; do
    printf '#!/bin/sh\necho "%s $*" >>%s/fake.log\n' "$command" "$work" >"/usr/local/bin/$command"
done
# shellcheck disable=SC2016 # the fake expands "$1" when it runs
printf '[ "$1" = show ] && echo 4242\nexit 0\n' >>/usr/local/bin/systemctl
echo 'exit 1' >>/usr/local/bin/pgrep
chmod +x /usr/local/bin/systemctl /usr/local/bin/deb-systemd-invoke /usr/local/bin/pgrep
dpkg -i "$deb"
cat fake.log
grep -qx "deb-systemd-invoke restart gpservice.service" fake.log || fail "postinst did not restart gpservice"
rm /usr/local/bin/systemctl /usr/local/bin/deb-systemd-invoke /usr/local/bin/pgrep

# Report only.
apt-get install -y lintian
lintian "$deb" || true

echo "package-check: OK"
