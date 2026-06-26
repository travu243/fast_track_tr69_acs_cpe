# Deployment Guide

## 1. Router/AP

Configure a normal router/AP with one or more of:

- SSID/password: your own local lab WiFi
- Band: 2.4 GHz
- Client isolation: disabled

Connect the Windows PC and the Raspberry Pi to this router. Reserve DHCP leases
if possible so the Windows PC IP is stable.

## 2. GenieACS

```powershell
cd <repo-root>\tr69
Copy-Item .env.example .env -Force
notepad .env
```

The start script updates the PC LAN IP in `.env` automatically. If you want to
edit manually, use:

```text
GENIEACS_CERT_EXTRA_SAN=IP:<pc-ip>,DNS:travu-acs.local
GENIEACS_FS_URL_PREFIX=http://<pc-ip>:7567/
```

Start:

```powershell
.\start-travu-acs.ps1
docker compose ps
```

The startup script detects the current Windows LAN IPv4, updates `.env`, and
regenerates the generated lab certificate if the IP changed.

Check endpoints:

```powershell
curl.exe -I http://localhost:3000/
curl.exe -k -I https://localhost:3443/
curl.exe -I http://localhost:7557/
curl.exe -k -I https://localhost:7558/
```

## 3. Build Firmware

```powershell
cd <repo-root>\travu_cwmp
.\firmware\scripts\build-all.ps1
```

Flash the generated Raspberry Pi 4 factory image from:

```text
<repo-root>\travu_cwmp\artifacts\firmware
```

## 4. First Boot Access

If WiFi joins successfully, find the Pi IP from the router DHCP leases and SSH:

```powershell
ssh root@<pi-wifi-ip>
```

If WiFi does not join, connect a PC to the Pi Ethernet port and SSH:

```powershell
ssh root@192.168.88.1
```

Default lab password:

```text
changeme
```

Change it:

```sh
passwd
```

The firmware runs `/etc/init.d/travu-wifi-select`, which tries the SSIDs listed
in `/etc/config/travu_wifi`. Public defaults are placeholders and WiFi auto
connect is disabled until you set real credentials and enable it:

```sh
uci set travu_wifi.main.enabled='1'
uci set travu_wifi.profile1.ssid='<your-ssid>'
uci set travu_wifi.profile1.key='<your-password>'
uci set travu_wifi.main.country='<your-country-code>'
uci commit travu_wifi
/etc/init.d/travu-wifi-select restart
```

If you want to manually edit `/etc/config/wireless` for another lab, stop it
first:

```sh
/etc/init.d/travu-wifi-select disable
/etc/init.d/travu-wifi-select stop
```

The firmware also runs `/etc/init.d/travu-acs-discover`. It discovers GenieACS
from NBI `http://<pc-ip>:7557/devices` on the local /24 and updates
`/etc/config/omdw_cwmpd` automatically when the PC IP changes.

## 5. Set ACS IP On CPE

```sh
uci set omdw_cwmpd.main.acs_url_http='http://<pc-ip>:7547/'
uci set omdw_cwmpd.main.acs_url_https='https://<pc-ip>:7548/'
uci set omdw_cwmpd.main.acs_transport='https'
uci commit omdw_cwmpd

/etc/init.d/transformer restart
/etc/init.d/tr69d restart
/etc/init.d/connreqd restart
```

Logs:

```sh
logread -f | grep -E 'tr69d|transformer|connreqd'
```

Switch ACS transport:

```sh
uci set omdw_cwmpd.main.acs_transport='http'
uci commit omdw_cwmpd
/etc/init.d/tr69d restart
```

## 6. Useful Debug Commands

On Pi:

```sh
wifi status
ifstatus wwan
ip addr
opkg update
curl -k https://<pc-ip>:7548/
/etc/init.d/tr69d status
/etc/init.d/transformer status
/etc/init.d/connreqd status
```

On Windows:

```powershell
docker compose logs -f acs
docker exec -it tr69-genieacs-acs-1 sh
```

Inside the ACS container:

```sh
tail -f /var/log/genieacs/genieacs-debug.yaml
```
