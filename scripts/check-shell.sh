#!/bin/bash -e
# Lint the shell code: shellcheck on the scripts, tests, vpnc-script hooks and
# maintainer scripts, and actionlint (which runs shellcheck on every "run:"
# step) on the GitHub workflows. Both run from pinned Docker images, so the
# results do not depend on what is installed.
#
# Usage: ./scripts/check-shell.sh

cd "$(dirname "$0")/.."

shellcheck_image=koalaman/shellcheck:v0.10.0
actionlint_image=rhysd/actionlint:1.7.7

command -v docker >/dev/null || { echo "check-shell: docker is required" >&2; exit 1; }

# cmakew is CMake's own wrapper, kept as shipped.
mapfile -t files < <(git ls-files '*.sh' 'scripts/hooks/*' 'GPService/vpnc/*' debian/postinst debian/postrm)

shellcheck() {
    docker run --rm -v "$PWD:/mnt:ro" -w /mnt "$shellcheck_image" -f gcc "$@"
}

failed=0
shellcheck --severity=warning "${files[@]}" || failed=1
# SC2251 ("!" on a plain command skips errexit) is only an info, but under
# "bash -e" it turns a failing check into a passing one.
shellcheck --include=SC2251 "${files[@]}" || failed=1
docker run --rm -v "$PWD:/repo:ro" -w /repo "$actionlint_image" -no-color -oneline || failed=1

[ "$failed" -eq 0 ] && echo "check-shell: OK"
exit "$failed"
