param(
  [string]$SdkImage = "openwrt/sdk:bcm27xx-bcm2711-24.10.7"
)

$ErrorActionPreference = "Stop"
$Root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$PackageDir = Join-Path $Root "openwrt\package\tr69d"
$PackageSrc = Join-Path $PackageDir "src"
$CpeDir = Join-Path $Root "cpe"
$Artifacts = Join-Path $Root "artifacts"

New-Item -ItemType Directory -Force -Path $Artifacts | Out-Null
if (Test-Path $PackageSrc) {
  Get-ChildItem -Force $PackageSrc | Remove-Item -Recurse -Force
} else {
  New-Item -ItemType Directory -Force -Path $PackageSrc | Out-Null
}

Copy-Item -Recurse -Force (Join-Path $CpeDir "*") $PackageSrc

docker run --rm `
  -v "${PackageDir}:/work/package/tr69d" `
  -v "${Artifacts}:/work/artifacts" `
  $SdkImage `
  /bin/bash -lc @'
set -euo pipefail
cp -a /work/package/tr69d package/tr69d
./scripts/feeds update -a
./scripts/feeds install -a
make defconfig
make package/tr69d/compile V=s
find bin/packages -name 'tr69d_*.ipk' -exec cp -v {} /work/artifacts/ \;
'@
if ($LASTEXITCODE -ne 0) {
  throw "Docker SDK package build failed with exit code $LASTEXITCODE"
}

Write-Host "Package artifacts:"
Get-ChildItem $Artifacts -Filter "tr69d_*.ipk" | Select-Object FullName,Length
