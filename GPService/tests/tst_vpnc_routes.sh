#!/bin/bash
# Tests the vpnc-script hook GPService/vpnc/gpservice-routes by sourcing it the
# way vpnc-script does, with a fake "ip" command that keeps its routing table in
# a file, and calling the set_vpngateway_route and del_vpngateway_route
# functions the hook leaves behind.
# Usage: tst_vpnc_routes.sh <path to gpservice-routes>

hook=$1

workdir=$(mktemp -d)
trap 'rm -rf "$workdir"' EXIT

# The fake "ip" keeps one route per line in "routes", IPv4 only, and handles:
# - "route get <address>": the covering route with the longest prefix, then the
#   lowest metric, printed the way ip(8) does ("<address> via ... uid 0" and a
#   "cache" line);
# - "route show to <address> root 0/0": every route that covers the address;
# - "route add <route>": appends the route, fails when it already exists;
# - "route del <address>": removes the first route to exactly that address;
#   "route del <address> <attribute> <value>..." removes the first route to that
#   address that has every attribute; both fail when there is none;
# - "route flush cache": does nothing.
# A leading -4 is ignored.
cat >"$workdir/ip" <<'EOF'
#!/bin/bash
table=$(dirname "$0")/routes
[ "$1" = -4 ] && shift

to_int() {
    local IFS=.
    set -- $1
    echo $(((($1 * 256 + $2) * 256 + $3) * 256 + $4))
}

# Prints the prefix length of the route if it covers the address, else nothing.
covers() {
    local route=$1 address=$2 destination length mask
    destination=${route%% *}
    case $destination in
        default) echo 0; return ;;
        */*) length=${destination#*/}; destination=${destination%/*} ;;
        *) length=32 ;;
    esac
    mask=$(((0xffffffff << (32 - length)) & 0xffffffff))
    if [ $(($(to_int "$destination") & mask)) -eq $(($(to_int "$address") & mask)) ]; then
        echo "$length"
    fi
}

metric() {
    if [[ $1 =~ metric\ ([0-9]+) ]]; then echo "${BASH_REMATCH[1]}"; else echo 0; fi
}

case "$1 $2" in
"route get")
    best= best_length=-1 best_metric=0
    while read -r route; do
        length=$(covers "$route" "$3")
        [ -n "$length" ] || continue
        if [ "$length" -gt "$best_length" ] ||
            { [ "$length" -eq "$best_length" ] && [ "$(metric "$route")" -lt "$best_metric" ]; }; then
            best=$route best_length=$length best_metric=$(metric "$route")
        fi
    done <"$table"
    [ -n "$best" ] || exit 2
    path=$(echo "$best" | sed -e 's/^[^ ]* //' -e 's/ *metric [0-9]*//')
    printf '%s %s uid 0 \n    cache \n' "$3" "$path"
    ;;
"route show")
    while read -r route; do
        [ -n "$(covers "$route" "$4")" ] && echo "$route"
    done <"$table"
    ;;
"route add")
    shift 2
    grep -qxF "$*" "$table" && exit 2
    echo "$*" >>"$table"
    ;;
"route del")
    address=$3
    shift 3
    attributes=("$@")
    line= number=0
    while read -r route; do
        number=$((number + 1))
        [[ "$route " == "$address "* ]] || continue
        match=1
        for ((i = 0; i < ${#attributes[@]}; i += 2)); do
            [[ " $route " == *" ${attributes[i]} ${attributes[i + 1]} "* ]] || match=
        done
        if [ -n "$match" ]; then
            line=$number
            break
        fi
    done <"$table"
    [ -n "$line" ] || exit 2
    sed -i "${line}d" "$table"
    ;;
esac
exit 0
EOF
chmod +x "$workdir/ip"

failures=0

# Runs vpnc-script's step ($1: set_vpngateway_route or del_vpngateway_route) for
# the Gateway 203.0.113.7 with the given TUNDEV ($2), on the routing table given
# by the remaining arguments, and prints the table left behind. The hook is
# sourced in a subshell after vpnc-script's own functions, as vpnc-script does.
run_step() {
    local step=$1 tundev=$2
    shift 2
    printf '%s\n' "$@" >"$workdir/routes"
    (
        IPROUTE=$workdir/ip
        route_syntax_del=del
        VPNGATEWAY=203.0.113.7
        TUNDEV=$tundev
        # vpnc-script's own set_vpngateway_route: a host route to the Gateway
        # through every route that covers it, except those through TUNDEV.
        set_vpngateway_route() {
            $IPROUTE -4 route show to "$VPNGATEWAY" root 0/0 | grep -v "dev $TUNDEV" |
                while read -r route; do
                    # shellcheck disable=SC2046 # one word per attribute
                    $IPROUTE -4 route add "$VPNGATEWAY" $(echo "$route" | cut -d' ' -f2-) 2>/dev/null
                done
        }
        del_vpngateway_route() {
            $IPROUTE route $route_syntax_del "$VPNGATEWAY"
        }
        # shellcheck source=GPService/vpnc/gpservice-routes
        . "$hook"
        $step
    )
    paste -sd'|' "$workdir/routes"
}

run_connect() {
    run_step set_vpngateway_route "$@"
}

run_disconnect() {
    run_step del_vpngateway_route "$@"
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

# A LAN, and another VPN (GoodAccess) that sends 0.0.0.0/1 and 128.0.0.0/1
# through tun0.
lan='default via 192.168.1.1 dev wlan0 metric 600'
other_vpn_low='0.0.0.0/1 via 172.20.0.1 dev tun0'
other_vpn_high='128.0.0.0/1 via 172.20.0.1 dev tun0'

expect "connect keeps the leftover route the handshake used and adds none" \
    "203.0.113.7 via 192.168.1.1 dev wlan0 metric 600|$lan|$other_vpn_low|$other_vpn_high" \
    "$(run_connect gpd0 \
        '203.0.113.7 via 192.168.1.1 dev wlan0 metric 600' \
        "$lan" "$other_vpn_low" "$other_vpn_high")"
expect "connect removes leftover routes to the Gateway the handshake did not use" \
    "$lan|203.0.113.7 via 172.20.0.1 dev tun0 metric 50|$other_vpn_low" \
    "$(run_connect gpd0 \
        '203.0.113.7 via 192.168.1.1 dev wlan0 metric 600' \
        "$lan" \
        '203.0.113.7 via 172.20.0.1 dev tun0 metric 50' \
        '203.0.113.7 via 172.20.0.1 dev tun0 metric 900' \
        "$other_vpn_low")"
expect "connect removes a leftover route that ip prints with flags" \
    "$lan|203.0.113.7 via 172.20.0.1 dev tun0 metric 50" \
    "$(run_connect gpd0 \
        '203.0.113.7 via 10.9.9.1 dev eth0 proto static src 10.9.9.20 metric 9999 linkdown' \
        "$lan" '203.0.113.7 via 172.20.0.1 dev tun0 metric 50')"
expect "connect without a leftover route pins the path through the covering route" \
    "$lan|$other_vpn_low|$other_vpn_high|203.0.113.7 via 172.20.0.1 dev tun0" \
    "$(run_connect gpd0 "$lan" "$other_vpn_low" "$other_vpn_high")"
expect "connect on a LAN alone pins the path through the LAN" \
    "$lan|203.0.113.7 via 192.168.1.1 dev wlan0" \
    "$(run_connect gpd0 "$lan")"
expect "connect keeps routes to other addresses" \
    "203.0.113.70 via 192.168.1.1 dev wlan0|$lan|203.0.113.7 via 192.168.1.1 dev wlan0" \
    "$(run_connect gpd0 '203.0.113.70 via 192.168.1.1 dev wlan0' "$lan")"
expect "connect without a route to the Gateway adds none" \
    "10.0.0.0/8 via 192.168.1.1 dev wlan0" \
    "$(run_connect gpd0 '10.0.0.0/8 via 192.168.1.1 dev wlan0')"
expect "a reconnect attempt keeps the pinned route" \
    "203.0.113.7 via 192.168.1.1 dev wlan0|$lan|$other_vpn_high|203.0.113.0/24 dev gpd0" \
    "$(run_connect gpd0 \
        '203.0.113.7 via 192.168.1.1 dev wlan0' \
        "$lan" "$other_vpn_high" '203.0.113.0/24 dev gpd0')"
expect "a reconnect attempt after the pinned route is gone pins a path outside the Tunnel" \
    "$lan|$other_vpn_high|203.0.113.0/24 dev gpd0|203.0.113.7 via 172.20.0.1 dev tun0" \
    "$(run_connect gpd0 "$lan" "$other_vpn_high" '203.0.113.0/24 dev gpd0')"
expect "connect on another interface keeps vpnc-script's behaviour" \
    "203.0.113.7 via 192.168.1.1 dev wlan0 metric 600|$lan|$other_vpn_high|203.0.113.7 via 172.20.0.1 dev tun0" \
    "$(run_connect tun1 \
        '203.0.113.7 via 192.168.1.1 dev wlan0 metric 600' \
        "$lan" "$other_vpn_high")"

expect "disconnect removes every route to the Gateway, not only the first" \
    "default via 192.168.1.1 dev wlan0 metric 600|0.0.0.0/1 via 172.20.0.1 dev tun0" \
    "$(run_disconnect gpd0 \
        '203.0.113.7 via 172.20.0.1 dev tun0' \
        'default via 192.168.1.1 dev wlan0 metric 600' \
        '203.0.113.7 via 192.168.1.1 dev wlan0 src 192.168.1.20 metric 600' \
        '0.0.0.0/1 via 172.20.0.1 dev tun0')"
expect "disconnect keeps routes to other addresses" \
    "203.0.113.70 via 192.168.1.1 dev wlan0" \
    "$(run_disconnect gpd0 \
        '203.0.113.7 via 192.168.1.1 dev wlan0' \
        '203.0.113.70 via 192.168.1.1 dev wlan0')"
expect "disconnect without a route to the Gateway is not an error" \
    "default via 192.168.1.1 dev wlan0" \
    "$(run_disconnect gpd0 'default via 192.168.1.1 dev wlan0')"
expect "disconnect on another interface keeps vpnc-script's behaviour" \
    "203.0.113.7 via 192.168.1.1 dev wlan0" \
    "$(run_disconnect tun1 \
        '203.0.113.7 via 172.20.0.1 dev tun0' \
        '203.0.113.7 via 192.168.1.1 dev wlan0')"

[ "$failures" -eq 0 ]
