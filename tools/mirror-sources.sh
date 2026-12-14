#!/usr/bin/env bash
# Copies the copyleft sources the packages name (the mirror-*.txt lists tools/package.sh
# writes) to the release "sources", so they stay available as long as the packages
# are offered. Archives the release has already are skipped.
#
#   GH_TOKEN=... GITHUB_REPOSITORY=owner/repo tools/mirror-sources.sh LIST...
set -euo pipefail

[ $# -gt 0 ] || { echo "usage: tools/mirror-sources.sh LIST..." >&2; exit 1; }
repo=${GITHUB_REPOSITORY:?mirror-sources.sh: set GITHUB_REPOSITORY}

# a pre-release that is never the latest, so the updates and RecompLauncher pass it by
if ! gh release view sources --repo "$repo" >/dev/null 2>&1; then
    gh release create sources --repo "$repo" --prerelease --latest=false --target "${GITHUB_SHA:-main}" \
        --title "Toolchain sources" \
        --notes "The sources of the GPL and LGPL compilers and libraries in the packages, as each package's licenses/*/sources.txt names them. Not a version of ReSettlered IV."
fi

declare -A have
while IFS= read -r name; do
    have[$name]=1
done < <(gh release view sources --repo "$repo" --json assets --jq '.assets[].name')

scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
added=0
while read -r url name; do
    [ -n "$url" ] || continue
    [ -z "${have[$name]:-}" ] || continue
    curl -fsSL --retry 3 -o "$scratch/$name" "$url"
    # --clobber: a release and a nightly run can bring the same archive at once
    gh release upload sources --repo "$repo" --clobber "$scratch/$name"
    rm -f "$scratch/$name"
    have[$name]=1
    added=$((added + 1))
done < <(cat "$@" | sort -u)
echo "mirror-sources.sh: $added new, ${#have[@]} in the release sources"
