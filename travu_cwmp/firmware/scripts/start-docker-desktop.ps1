$ErrorActionPreference = "Stop"
$DockerDesktop = "C:\Program Files\Docker\Docker\Docker Desktop.exe"

if (-not (Test-Path $DockerDesktop)) {
  throw "Docker Desktop executable was not found at $DockerDesktop"
}

Start-Process -FilePath $DockerDesktop -WindowStyle Hidden
Write-Host "Docker Desktop start requested. Wait until `docker ps` succeeds, then run build-all.ps1."
