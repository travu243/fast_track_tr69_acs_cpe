# TRAVU CWMP Mock Project

This workspace implements a TR-069/CWMP CPE lab running on
OpenWrt/Raspberry Pi 4B and talking to GenieACS over both HTTP and HTTPS.

## Directory Layout

```text
travu_cwmp/
  cpe/                         C++17 source for CPE services
    src/tr69d/                 CWMP session daemon
    src/transformer/           TR-181 data model transformer
    src/connreqd/              Connection Request HTTP Digest server
    src/common/                Shared SOAP/XML, curl, UCI and socket helpers
  openwrt/package/tr69d/       OpenWrt package definition
  firmware/
    files/                     ImageBuilder rootfs overlay
    scripts/                   Docker-based OpenWrt build scripts
  docs/                        Design, deployment and test notes
```

The existing `../tr69` GenieACS Docker stack is reused and extended to expose
HTTP and HTTPS for UI, CWMP, NBI and file server.

## Service Naming

- Binary CPE: `tr69d`
- Data model service: `transformer`
- Connection Request service: `connreqd`
- OpenWrt package: `tr69d`
- Init services: `/etc/init.d/tr69d`, `/etc/init.d/transformer`, `/etc/init.d/connreqd`
- UCI config: `/etc/config/omdw_cwmpd`
- Vendor data model: `Device.X_TRAVU.*` and selected `Device.Travu_*` paths

## Network Plan

Use a dedicated router/AP:

```text
Router/AP SSIDs, 2.4 GHz:
  Configure your own SSID/password in firmware/files/etc/config/travu_wifi

PC / workstation
  GenieACS Docker:
    UI HTTP:    http://<pc-ip>:3000
    UI HTTPS:   https://<pc-ip>:3443
    CWMP HTTP:  http://<pc-ip>:7547/
    CWMP HTTPS: https://<pc-ip>:7548/
    NBI HTTP:   http://<pc-ip>:7557
    NBI HTTPS:  https://<pc-ip>:7558
    FS HTTP:    http://<pc-ip>:7567
    FS HTTPS:   https://<pc-ip>:7568

Raspberry Pi 4B OpenWrt
  WiFi client: joins the first available configured SSID as wwan
  Ethernet LAN rescue: 192.168.88.1/24 with DHCP server
  SSH: open on LAN and WiFi/WAN
  Connection Request: http://<pi-wifi-ip>:30005/
```

If WiFi does not connect, plug another PC into the Pi Ethernet port. The PC will
receive DHCP from the Pi and can SSH to `root@192.168.88.1`. Default lab root
password in the image is `changeme`; change it after first login.

The WiFi selector is managed by `/etc/init.d/travu-wifi-select` and profiles are
stored in `/etc/config/travu_wifi`. Public defaults are placeholders and WiFi
auto-connect is disabled until you set real credentials and enable it. Disable
that service before manually taking over `/etc/config/wireless`.

The ACS discovery service is managed by `/etc/init.d/travu-acs-discover`. It
checks the local /24 network for GenieACS NBI on port 7557 and updates
`/etc/config/omdw_cwmpd` to the discovered host IP.

## Build

Docker Desktop must be running. Build everything from PowerShell:

```powershell
cd <repo-root>\travu_cwmp
.\firmware\scripts\build-all.ps1
```

Artifacts are written to:

```text
travu_cwmp/artifacts/
travu_cwmp/artifacts/firmware/
```

If Docker Desktop is closed, you can request startup:

```powershell
.\firmware\scripts\start-docker-desktop.ps1
```

Then wait until `docker ps` succeeds and run `build-all.ps1`.

## Configure GenieACS

Start ACS. The helper detects the current host LAN IP, updates `.env`, and
regenerates the lab cert when the IP changes:

```powershell
cd <repo-root>\tr69
.\start-travu-acs.ps1
```

## Configure CPE After Flash

SSH into the Pi:

```powershell
ssh root@192.168.88.1
```

Set ACS URLs to the real Windows LAN IP:

```sh
uci set omdw_cwmpd.main.acs_url_http='http://<pc-ip>:7547/'
uci set omdw_cwmpd.main.acs_url_https='https://<pc-ip>:7548/'
uci set omdw_cwmpd.main.acs_transport='https'
uci commit omdw_cwmpd
/etc/init.d/transformer restart
/etc/init.d/tr69d restart
/etc/init.d/connreqd restart
```

Switch to HTTP mode when needed:

```sh
uci set omdw_cwmpd.main.acs_transport='http'
uci commit omdw_cwmpd
/etc/init.d/tr69d restart
```

## Manual Test Examples

On the Pi:

```sh
logread -f | grep -E 'tr69d|transformer|connreqd'
trg Device.
trg Device.ManagementServer.URL
trs Device.ManagementServer.PeriodicInformInterval 60
trg Device.ManagementServer.PeriodicInformInterval
```

In GenieACS GUI:

- Open the CPE device, then open `All parameters`.
- Press refresh on a parameter, then commit the task to trigger `GetParameterValues`.
- Edit a writable parameter, then commit the task to trigger `SetParameterValues`.
- Use the GUI buttons/tasks for `Reboot` and `Download` tests.

On the ACS container:

```powershell
docker exec -it tr69-genieacs-acs-1 sh
```

Inside the container:

```sh
tail -f /var/log/genieacs/genieacs-debug.yaml
```

See `docs/deployment.md` and `docs/manual-test-guide.md` for the full workflow.
