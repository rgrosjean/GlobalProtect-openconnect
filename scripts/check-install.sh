#!/bin/bash -e
# Install an existing build (see ./scripts/build.sh) into a temporary directory
# and check the configuration files it installs, so a broken gp.conf, vpnc-script
# hook or NetworkManager drop-in fails CI instead of a user's VPN.

cd "$(dirname "$0")/.."

destdir=$(mktemp -d)
trap 'rm -rf "$destdir"' EXIT

fail() {
    echo "check-install: $*" >&2
    exit 1
}

# An install with sudo leaves the manifest owned by root, and CMake then fails
# to write it with a bare "Permission denied".
manifest=build/install_manifest.txt
if [ -e "$manifest" ] && [ ! -w "$manifest" ]; then
    fail "$manifest is not writable; run: sudo chown $(id -u):$(id -g) $manifest"
fi

DESTDIR="$destdir" ./cmakew --install build >/dev/null

gp_conf="$destdir/etc/gpservice/gp.conf"
[ -f "$gp_conf" ] || fail "gp.conf not installed"
[ "$(grep -c '^\[\*\]$' "$gp_conf")" -eq 1 ] || fail "gp.conf must have exactly one [*] section"
grep -q '^openconnect-args=.*--interface=gpd0' "$gp_conf" || fail "gp.conf must start the Tunnel on gpd0"

for reason in connect disconnect; do
    for name in gpservice-resolved gpservice-routes; do
        hook="$destdir/etc/vpnc/$reason.d/$name"
        [ -f "$hook" ] || fail "vpnc-script hook $name not installed in $reason.d"
        sh -n "$hook" || fail "vpnc-script hook $name in $reason.d is not valid sh"
    done
done
# vpnc-script calls set_vpngateway_route on connect and before each reconnect
# attempt, and sources only that reason's hooks: a hook that redefines it must be
# installed for both.
for hook in GPService/vpnc/*; do
    grep -q '^[[:space:]]*set_vpngateway_route()' "$hook" || continue
    for reason in connect attempt-reconnect; do
        [ -f "$destdir/etc/vpnc/$reason.d/$(basename "$hook")" ] ||
            fail "$(basename "$hook") redefines set_vpngateway_route but is not installed in $reason.d"
    done
done

nm_conf="$destdir/usr/lib/NetworkManager/conf.d/90-gpservice.conf"
[ -f "$nm_conf" ] || fail "NetworkManager drop-in not installed"
grep -q '^match-device=interface-name:gpd0$' "$nm_conf" || fail "NetworkManager drop-in must match gpd0"
# A [keyfile] unmanaged-devices line would replace the distribution's list.
! grep -q '^[[:space:]]*unmanaged-devices' "$nm_conf" || fail "NetworkManager drop-in must not set keyfile.unmanaged-devices"

echo "check-install: OK"
