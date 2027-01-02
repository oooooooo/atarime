#!/bin/bash
# usage: check_signature.sh PKG CERT_SHA1
#
# Checks that macOS identifies the applications in PKG by the certificate. The
# permissions that the user gave to an application stay after an update only if
# the designated requirement is the same.
# https://developer.apple.com/documentation/technotes/tn3127-inside-code-signing-requirements
set -euo pipefail

pkg=$1
cert_sha1=$(tr '[:upper:]' '[:lower:]' <<<"$2")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
pkgutil --expand-full "$pkg" "$work/pkg"

failures=0
apps=0
while IFS= read -r -d '' app; do
  apps=$((apps + 1))
  requirement=$(codesign --display --requirements - "$app" 2>/dev/null)
  if codesign --verify --strict "$app" && [[ $requirement == *"certificate "*"= H\"$cert_sha1\""* ]]; then
    result=ok
  else
    result=FAIL
    failures=$((failures + 1))
  fi
  printf '%-4s %s: %s\n' "$result" "${app##*/}" "$requirement"
done < <(find "$work/pkg" -type d -name '*.app' -print0)

if ((apps == 0 || failures > 0)); then
  echo "check_signature: $pkg: $failures of $apps applications are not signed with the certificate" >&2
  exit 1
fi
