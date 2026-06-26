#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
SDK_IMAGE="${SDK_IMAGE:-openwrt/sdk:bcm27xx-bcm2711-24.10.7}"
IB_IMAGE="${IB_IMAGE:-openwrt/imagebuilder:bcm27xx-bcm2711-24.10.7}"
PROFILE="${PROFILE:-rpi-4}"
PACKAGE_DIR="$ROOT/openwrt/package/tr69d"
ARTIFACTS="$ROOT/artifacts"

mkdir -p "$PACKAGE_DIR/src" "$ARTIFACTS"
rm -rf "$PACKAGE_DIR/src"/*
cp -a "$ROOT/cpe"/. "$PACKAGE_DIR/src"/

docker run --rm \
  -v "$PACKAGE_DIR:/work/package/tr69d" \
  -v "$ARTIFACTS:/work/artifacts" \
  "$SDK_IMAGE" \
  /bin/bash -lc 'set -euo pipefail
cp -a /work/package/tr69d package/tr69d
./scripts/feeds update -a
./scripts/feeds install -a
make defconfig
make package/tr69d/compile V=s
find bin/packages -name "tr69d_*.ipk" -exec cp -v {} /work/artifacts/ \;'

PACKAGES="tr69d opkg dropbear kmod-brcmfmac cypress-firmware-43455-sdio brcmfmac-nvram-43455-sdio iw iwinfo wireless-regdb wpad-openssl -wpad-basic-mbedtls -wpad-basic-wolfssl curl uclient-fetch tcpdump openssl-util ca-bundle ca-certificates libcurl4 libxml2-16 libopenssl3 libstdcpp6"

docker run --rm \
  -v "$ARTIFACTS:/work/artifacts" \
  -v "$ROOT/firmware/files:/work/files" \
  -v "$ROOT/firmware/scripts:/work/scripts" \
  -e "TRAVU_PROFILE=$PROFILE" \
  "$IB_IMAGE" \
  /bin/bash /work/scripts/imagebuilder-inner.sh
