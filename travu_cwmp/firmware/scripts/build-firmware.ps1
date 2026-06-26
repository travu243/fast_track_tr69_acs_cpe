param(
  [string]$ImageBuilderImage = "openwrt/imagebuilder:bcm27xx-bcm2711-24.10.7",
  [string]$Profile = "rpi-4"
)

$ErrorActionPreference = "Stop"
$Root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$Artifacts = Join-Path $Root "artifacts"
$Files = Join-Path $Root "firmware\files"
$Scripts = Join-Path $Root "firmware\scripts"
$Package = Get-ChildItem $Artifacts -Filter "tr69d_*.ipk" | Sort-Object LastWriteTime -Descending | Select-Object -First 1

if (-not $Package) {
  throw "No tr69d_*.ipk found in $Artifacts. Run firmware\scripts\build-package.ps1 first."
}

docker run --rm `
  -v "${Artifacts}:/work/artifacts" `
  -v "${Files}:/work/files" `
  -v "${Scripts}:/work/scripts" `
  -e "TRAVU_PROFILE=${Profile}" `
  $ImageBuilderImage `
  /bin/bash /work/scripts/imagebuilder-inner.sh
if ($LASTEXITCODE -ne 0) {
  throw "Docker ImageBuilder firmware build failed with exit code $LASTEXITCODE"
}

Write-Host "Firmware artifacts:"
Get-ChildItem (Join-Path $Artifacts "firmware") | Select-Object FullName,Length
