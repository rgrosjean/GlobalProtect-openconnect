#!/bin/bash
# Tests the vpnc-script hook GPService/vpnc/gpservice-resolved by sourcing it the
# way vpnc-script does and checking the variables it leaves behind.
# Usage: tst_vpnc_resolved.sh <path to gpservice-resolved>
# Exits 77 (skipped) when systemd-resolved is not running, because the hook only
# acts then.

hook=$1

if ! [ -x /usr/bin/resolvectl ] || ! /usr/bin/resolvectl status >/dev/null 2>&1; then
    echo "SKIP: systemd-resolved is not running"
    exit 77
fi

failures=0

# Sources the hook in a subshell with the given TUNDEV, CISCO_SPLIT_DNS and
# GPSERVICE_DNS_DOMAINS and prints the resulting "MODIFYRESOLVCONF|CISCO_SPLIT_DNS".
run_hook() {
    # The hook reads these variables.
    # shellcheck disable=SC2034
    (
        MODIFYRESOLVCONF=modify_resolvconf_generic
        TUNDEV=$1
        CISCO_SPLIT_DNS=$2
        GPSERVICE_DNS_DOMAINS=$3
        # shellcheck source=GPService/vpnc/gpservice-resolved
        . "$hook"
        echo "$MODIFYRESOLVCONF|$CISCO_SPLIT_DNS"
    )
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

expect "no split DNS domains routes every query to the VPN" \
    "modify_resolved_manager|~." "$(run_hook gpd0 '')"
expect "split DNS domains from the Gateway are kept" \
    "modify_resolved_manager|corp.example,lab.example" "$(run_hook gpd0 corp.example,lab.example)"
expect "another interface is left alone" \
    "modify_resolvconf_generic|" "$(run_hook tun1 '')"
expect "configured DNS domains become routing domains next to ~." \
    "modify_resolved_manager|~.,~corp.example,~lab.example" "$(run_hook gpd0 '' 'corp.example, ~lab.example')"
expect "configured DNS domains are added to the Gateway's" \
    "modify_resolved_manager|gw.example,~corp.example" "$(run_hook gpd0 gw.example corp.example)"
expect "configured DNS domains leave another interface alone" \
    "modify_resolvconf_generic|" "$(run_hook tun1 '' corp.example)"

[ "$failures" -eq 0 ]
