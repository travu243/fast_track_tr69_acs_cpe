param(
  [string]$HostIp = "",
  [switch]$NoBuild
)

$ErrorActionPreference = "Stop"

function Get-PreferredIPv4 {
  $routes = Get-NetRoute -DestinationPrefix "0.0.0.0/0" -ErrorAction Stop |
    Where-Object { $_.NextHop -and $_.NextHop -ne "0.0.0.0" } |
    Sort-Object InterfaceMetric, RouteMetric

  foreach ($route in $routes) {
    $addresses = Get-NetIPAddress -AddressFamily IPv4 -InterfaceIndex $route.InterfaceIndex -ErrorAction SilentlyContinue |
      Where-Object {
        $_.IPAddress -notlike "127.*" -and
        $_.IPAddress -notlike "169.254.*" -and
        $_.InterfaceAlias -notmatch "vEthernet|WSL|Docker|Loopback"
      } |
      Sort-Object PrefixLength -Descending
    if ($addresses) {
      return $addresses[0].IPAddress
    }
  }

  $fallback = Get-NetIPAddress -AddressFamily IPv4 |
    Where-Object {
      $_.IPAddress -notlike "127.*" -and
      $_.IPAddress -notlike "169.254.*" -and
      $_.InterfaceAlias -notmatch "vEthernet|WSL|Docker|Loopback"
    } |
    Sort-Object InterfaceMetric, InterfaceAlias
  if ($fallback) {
    return $fallback[0].IPAddress
  }

  throw "Cannot detect a usable LAN IPv4 address. Pass -HostIp x.x.x.x explicitly."
}

function Get-EnvValue {
  param(
    [string]$Path,
    [string]$Key
  )

  if (-not (Test-Path $Path)) {
    return ""
  }

  foreach ($line in Get-Content $Path) {
    if ($line -match "^\s*$([regex]::Escape($Key))\s*=(.*)$") {
      return $Matches[1].Trim()
    }
  }
  return ""
}

function Set-EnvValue {
  param(
    [string]$Path,
    [string]$Key,
    [string]$Value
  )

  $lineValue = "$Key=$Value"
  $lines = @()
  if (Test-Path $Path) {
    $lines = @(Get-Content $Path)
  }

  $found = $false
  $changed = $false
  for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match "^\s*$([regex]::Escape($Key))\s*=") {
      $found = $true
      if ($lines[$i] -ne $lineValue) {
        $lines[$i] = $lineValue
        $changed = $true
      }
    }
  }

  if (-not $found) {
    $lines += $lineValue
    $changed = $true
  }

  if ($changed) {
    Set-Content -Path $Path -Value $lines -Encoding ascii
  }
  return $changed
}

function New-RandomHex {
  param([int]$ByteCount = 32)
  $bytes = New-Object byte[] $ByteCount
  [System.Security.Cryptography.RandomNumberGenerator]::Fill($bytes)
  return (($bytes | ForEach-Object { $_.ToString("x2") }) -join "")
}

if (-not $HostIp) {
  $HostIp = Get-PreferredIPv4
}

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$envPath = Join-Path $root ".env"
$envExamplePath = Join-Path $root ".env.example"
$certPath = Join-Path $root "certs\genieacs.crt"
$keyPath = Join-Path $root "certs\genieacs.key"

if (-not (Test-Path $envPath)) {
  if (Test-Path $envExamplePath) {
    Copy-Item $envExamplePath $envPath
  } else {
    New-Item -ItemType File -Path $envPath | Out-Null
  }
}

$certSan = "IP:$HostIp,DNS:travu-acs.local"
$fsUrl = "http://${HostIp}:7567/"
$certEnvChanged = Set-EnvValue -Path $envPath -Key "GENIEACS_CERT_EXTRA_SAN" -Value $certSan
$fsEnvChanged = Set-EnvValue -Path $envPath -Key "GENIEACS_FS_URL_PREFIX" -Value $fsUrl

$jwtSecret = Get-EnvValue -Path $envPath -Key "GENIEACS_UI_JWT_SECRET"
if (-not $jwtSecret -or $jwtSecret -like "change-me*") {
  Set-EnvValue -Path $envPath -Key "GENIEACS_UI_JWT_SECRET" -Value (New-RandomHex 32) | Out-Null
  Write-Host "Generated GENIEACS_UI_JWT_SECRET in .env."
}

if ($certEnvChanged -or $fsEnvChanged) {
  Remove-Item -Force -LiteralPath $certPath, $keyPath -ErrorAction SilentlyContinue
  Write-Host "Updated .env for host IP $HostIp and removed old generated cert if present."
} else {
  Write-Host ".env already matches host IP $HostIp."
}

$composeArgs = @("compose", "up", "-d")
if (-not $NoBuild) {
  $composeArgs += "--build"
}

Push-Location $root
try {
  docker @composeArgs
} finally {
  Pop-Location
}

Write-Host ""
Write-Host "GenieACS endpoints for CPE:"
Write-Host "  CWMP HTTP : http://${HostIp}:7547/"
Write-Host "  CWMP HTTPS: https://${HostIp}:7548/"
Write-Host "  FS HTTP   : http://${HostIp}:7567/"
Write-Host "  FS HTTPS  : https://${HostIp}:7568/"
Write-Host ""
Write-Host "If the CPE is already flashed and uses a different ACS IP, run on the Pi:"
Write-Host "  uci set omdw_cwmpd.main.acs_url_http='http://${HostIp}:7547/'"
Write-Host "  uci set omdw_cwmpd.main.acs_url_https='https://${HostIp}:7548/'"
Write-Host "  uci set omdw_cwmpd.main.acs_transport='https'"
Write-Host "  uci commit omdw_cwmpd"
Write-Host "  /etc/init.d/transformer restart; /etc/init.d/tr69d restart"

