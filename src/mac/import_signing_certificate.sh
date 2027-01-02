#!/bin/bash
# usage: import_signing_certificate.sh CERT_SHA1
#
# Lets codesign use the certificate in the environment variables
# MACOS_SIGNING_CERT (PKCS #12 in Base64) and MACOS_SIGNING_CERT_PASSWORD.
# For GitHub Actions, where the computer is thrown away after the job.
set -euo pipefail

cert_sha1=$1
if [[ ! $cert_sha1 =~ ^[0-9A-F]{40}$ ]]; then
  echo "import_signing_certificate: not a SHA-1 hash in upper case: '$cert_sha1'" >&2
  exit 2
fi
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
keychain="$RUNNER_TEMP/signing.keychain-db"
keychain_password=$(openssl rand -hex 16)

base64 --decode <<<"$MACOS_SIGNING_CERT" >"$work/cert.p12"
security create-keychain -p "$keychain_password" "$keychain"
# Without this, the keychain is locked again after a few minutes.
security set-keychain-settings "$keychain"
security unlock-keychain -p "$keychain_password" "$keychain"
security import "$work/cert.p12" -k "$keychain" -f pkcs12 -P "$MACOS_SIGNING_CERT_PASSWORD" -T /usr/bin/codesign
security set-key-partition-list -S apple-tool:,apple:,codesign: -s -k "$keychain_password" "$keychain" >/dev/null

keychains=("$keychain")
while IFS= read -r line; do
  line=${line#*\"}
  keychains+=("${line%\"}")
done < <(security list-keychains -d user)
security list-keychains -d user -s "${keychains[@]}"

identities=$(security find-identity -p codesigning "$keychain")
if [[ $identities != *"$cert_sha1"* ]]; then
  echo "import_signing_certificate: the certificate is not $cert_sha1" >&2
  exit 1
fi
