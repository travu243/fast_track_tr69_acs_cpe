param(
  [string]$SdkImage = "openwrt/sdk:bcm27xx-bcm2711-24.10.7",
  [string]$ImageBuilderImage = "openwrt/imagebuilder:bcm27xx-bcm2711-24.10.7",
  [string]$Profile = "rpi-4"
)

$ErrorActionPreference = "Stop"
& (Join-Path $PSScriptRoot "build-package.ps1") -SdkImage $SdkImage
& (Join-Path $PSScriptRoot "build-firmware.ps1") -ImageBuilderImage $ImageBuilderImage -Profile $Profile
