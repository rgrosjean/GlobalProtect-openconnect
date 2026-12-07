#!/bin/bash
# Tests the vpnc-script hook GPService/vpnc/gpservice-routes by sourcing it the
# way vpnc-script does, with a fake "ip" command that keeps its routing table in
# a file, and calling the del_vpngateway_route function the hook leaves behind.
# Usage: tst_vpnc_routes.sh <path to gpservice-routes>

hook=$1

workdir=$(mktemp -d)
trap 'rm -rf "$workdir"' EXIT

# The fake "ip": "route del <address>" removes the first route to exactly that
# address and fails when there is none, like ip(8); "route flush cache" does
# nothing.
cat >"$workdir/ip" <<'EOF'
#!/bin/bash
table=$(dirname "$0")/routes
if [ "$1 $2" = "route del" ]; then
    line=$(grep -n -m1 "^$3 " "$table" | cut -d: -f1)
    [ -n "$line" ] || exit 2
    sed -i "${line}d" "$table"
fi
exit 0
EOF
chmod +x "$workdir/ip"

failures=0

# Writes the routing table, sources the hook in a subshell with the given TUNDEV,
# runs del_vpngateway_route for 203.0.113.7 and prints the table left behind.
run_disconnect() {
    local tundev=$1
    shift
    printf '%s\n' "$@" >"$workdir/routes"
    (
        IPROUTE=$workdir/ip
        route_syntax_del=del
        VPNGATEWAY=203.0.113.7
        TUNDEV=$tundev
        del_vpngateway_route() {
            $IPROUTE route $route_syntax_del "$VPNGATEWAY"
        }
        . "$hook"
        del_vpngateway_route
    )
    paste -sd'|' "$workdir/routes"
}

expect() {
    local name=$1 expected=$2 actual=$3
    if [ "$actual" = "$expected" ]; then
        echo "PASS: $name"
    else
        echo "FAIL: $name: expected '$expected', got '$actual'"
        failures=$((failures + 1))
    fi
}

expect "every route to the Gateway is removed, not only the first" \
    "default via 192.168.1.1 dev wlan0 metric 600|0.0.0.0/1 via 172.20.0.1 dev tun0" \
    "$(run_disconnect gpd0 \
        '203.0.113.7 via 172.20.0.1 dev tun0' \
        'default via 192.168.1.1 dev wlan0 metric 600' \
        '203.0.113.7 via 192.168.1.1 dev wlan0 src 192.168.1.20 metric 600' \
        '0.0.0.0/1 via 172.20.0.1 dev tun0')"
expect "routes to other addresses are kept" \
    "203.0.113.70 via 192.168.1.1 dev wlan0" \
    "$(run_disconnect gpd0 \
        '203.0.113.7 via 192.168.1.1 dev wlan0' \
        '203.0.113.70 via 192.168.1.1 dev wlan0')"
expect "no route to the Gateway is not an error" \
    "default via 192.168.1.1 dev wlan0" \
    "$(run_disconnect gpd0 'default via 192.168.1.1 dev wlan0')"
expect "another interface keeps vpnc-script's behaviour" \
    "203.0.113.7 via 192.168.1.1 dev wlan0" \
    "$(run_disconnect tun1 \
        '203.0.113.7 via 172.20.0.1 dev tun0' \
        '203.0.113.7 via 192.168.1.1 dev wlan0')"

[ "$failures" -eq 0 ]
