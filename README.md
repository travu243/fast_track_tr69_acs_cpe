# TRAVU TR-069/CWMP Lab

This repository contains a small TR-069/CWMP lab:

- `tr69/`: an all-in-one GenieACS Docker stack that exposes UI, CWMP, NBI and file-server endpoints over both HTTP and HTTPS.
- `travu_cwmp/`: OpenWrt/Raspberry Pi 4 CPE services, OpenWrt package files, firmware overlay, build scripts and documentation.

The project is intended for local lab and learning use. It is not a production ACS/CPE implementation.

## Requirements

- Docker Desktop or Docker Engine
- PowerShell on Windows, or Bash on Linux/WSL
- A Raspberry Pi 4B if you want to flash and test the OpenWrt CPE image

## Quick Start

Start GenieACS:

```powershell
cd tr69
Copy-Item .env.example .env -Force
.\start-travu-acs.ps1
```

Build the CPE package and firmware:

```powershell
cd travu_cwmp
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\firmware\scripts\build-all.ps1
```

Firmware and package outputs are generated under `travu_cwmp/artifacts/`. That directory is ignored by Git because the files are reproducible build artifacts.

## Before Building Firmware

Edit `travu_cwmp/firmware/files/etc/config/travu_wifi`:

- Set `main.enabled` to `1` if you want the Pi to join WiFi automatically.
- Replace `CHANGE_ME_SSID_*` and `CHANGE_ME_PASSWORD_*` with your local lab WiFi values.
- Set the correct regulatory `country`.

The generated image sets the lab root password to `changeme` unless you add
`travu_cwmp/firmware/files/etc/travu-root-password` before building. Change the
password immediately after first login:

```sh
passwd
```

## Default Network Shape

- GenieACS UI: `http://<pc-ip>:3000` and `https://<pc-ip>:3443`
- GenieACS CWMP: `http://<pc-ip>:7547/` and `https://<pc-ip>:7548/`
- GenieACS NBI: `http://<pc-ip>:7557` and `https://<pc-ip>:7558`
- CPE Connection Request: `http://<pi-ip>:30005/`
- Pi Ethernet rescue LAN: `192.168.88.1/24`

The CPE includes an ACS discovery helper that can scan the local `/24` network for GenieACS NBI and update CWMP URLs automatically.

## Security Notes

This is a lab setup. Defaults are intentionally convenient:

- ACS HTTPS uses a generated self-signed certificate.
- CPE TLS verification defaults to off for bring-up.
- Dropbear SSH password login is enabled in the firmware overlay.
- The default root password is public and must be changed.
- Real reboot through CWMP is disabled by default with `allow_real_reboot=0`.

Review these defaults before using the project outside a closed lab network.
