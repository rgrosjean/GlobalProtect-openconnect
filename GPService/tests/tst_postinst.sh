#!/bin/bash
# Tests debian/postinst's restart of gpservice after an upgrade. Runs the script
# with fake systemctl, deb-systemd-invoke, ip, pgrep and nmcli first in PATH, so
# no real service is touched, and checks which commands it ran and what it
# printed.
# Usage: tst_postinst.sh <path to debian/postinst>

postinst=$1

workdir=$(mktemp -d)
trap 'rm -rf "$workdir"' EXIT

# Each fake appends its command line to "log". The state comes from:
# FAKE_ACTIVE: units "systemctl is-active" reports as active;
# FAKE_MAINPID: gpservice's main PID, 0 when it is not running;
# FAKE_GPD0: 1 when the gpd0 interface exists;
# FAKE_OPENCONNECT: 1 when openconnect runs as a child of gpservice;
# FAKE_SHOW_FAILS: 1 when "systemctl show" fails.
for command in systemctl deb-systemd-invoke ip pgrep nmcli; do
    cat >"$workdir/$command" <<EOF
#!/bin/bash
echo "$command \$*" >>"$workdir/log"
EOF
done
cat >>"$workdir/systemctl" <<'EOF'
case "$1" in
is-active) [[ " $FAKE_ACTIVE " == *" ${!#} "* ]] ;;
show) [ "$FAKE_SHOW_FAILS" != 1 ] && echo "${FAKE_MAINPID:-0}" ;;
esac
EOF
cat >>"$workdir/ip" <<'EOF'
[ "$*" = "link show gpd0" ] && [ "$FAKE_GPD0" = 1 ]
EOF
cat >>"$workdir/pgrep" <<'EOF'
[ "$FAKE_OPENCONNECT" = 1 ] && [[ " $* " == *" -P $FAKE_MAINPID "* ]] && [[ " $* " == *" openconnect "* ]]
EOF
chmod +x "$workdir"/*

failures=0

# Runs postinst with the given arguments and prints, on one line, whether it
# restarted gpservice and whether it told the user to restart it:
# "restarted|told" with each part "yes" or "no".
run_postinst() {
    : >"$workdir/log"
    output=$(PATH="$workdir:/usr/bin:/bin" sh "$postinst" "$@" 2>&1) || echo "postinst failed: $output"
    restarted=no told=no
    grep -qx "deb-systemd-invoke restart gpservice.service" "$workdir/log" && restarted=yes
    [[ $output == *"systemctl restart gpservice"* ]] && told=yes
    echo "$restarted|$told"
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

export FAKE_ACTIVE=gpservice.service FAKE_MAINPID=4242 FAKE_GPD0=0 FAKE_OPENCONNECT=0

expect "an upgrade without a Tunnel restarts gpservice" \
    "yes|no" "$(run_postinst configure 1.7.0)"
expect "an upgrade with gpd0 up leaves gpservice running and tells the user" \
    "no|yes" "$(FAKE_GPD0=1 run_postinst configure 1.7.0)"
expect "an upgrade with openconnect running leaves gpservice running and tells the user" \
    "no|yes" "$(FAKE_OPENCONNECT=1 run_postinst configure 1.7.0)"
expect "an upgrade where systemctl cannot tell gpservice's PID leaves it running" \
    "no|yes" "$(FAKE_SHOW_FAILS=1 run_postinst configure 1.7.0)"
expect "an upgrade with gpservice stopped does not restart it" \
    "no|no" "$(FAKE_ACTIVE='' FAKE_MAINPID=0 run_postinst configure 1.7.0)"
expect "a fresh install does not restart gpservice" \
    "no|no" "$(run_postinst configure)"
expect "abort-upgrade does not restart gpservice" \
    "no|no" "$(run_postinst abort-upgrade 1.7.0)"

[ "$failures" -eq 0 ]
