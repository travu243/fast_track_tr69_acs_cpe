#!/usr/bin/env bash
set -euo pipefail

profile="${TRAVU_PROFILE:-rpi-4}"
rm -rf /tmp/travu-files
cp -a /work/files /tmp/travu-files
find /tmp/travu-files/etc/init.d /tmp/travu-files/etc/uci-defaults /tmp/travu-files/usr/sbin \
  -type f -exec chmod 0755 {} \; 2>/dev/null || true

ipk="$(ls /work/artifacts/tr69d_*.ipk | head -n1)"
packages=(
  tr69d
  opkg
  dropbear
  kmod-brcmfmac
  cypress-firmware-43455-sdio
  brcmfmac-nvram-43455-sdio
  iw
  iwinfo
  wireless-regdb
  wpad-openssl
  -wpad-basic-mbedtls
  -wpad-basic-wolfssl
  curl
  uclient-fetch
  tcpdump
  openssl-util
  ca-bundle
  ca-certificates
  libcurl4
  libxml2-16
  libopenssl3
  libstdcpp6
  "$ipk"
)

make image PROFILE="$profile" PACKAGES="${packages[*]}" FILES=/tmp/travu-files

mkdir -p /work/artifacts/firmware
find bin/targets -type f \( -name '*rpi-4*' -o -name '*.manifest' -o -name 'sha256sums' \) \
  -print -exec cp -v {} /work/artifacts/firmware/ \;
