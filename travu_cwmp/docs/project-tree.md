# TRAVU Mock Project - File Tree

Tai lieu nay la ban do nhanh cua project: file/folder nao ton tai, no lam gi,
va vi sao can co trong bai mock TR-069/CWMP.

Mot so anh UML export tu draw.io nam o root repo de xem nhanh flow he thong.

## 1. Root Workspace

```text
<repo-root>
|-- README.md
|-- .gitignore
|-- tr69/
|-- travu_cwmp/
|-- firmware_boot_activity.drawio.png
|-- GetParameterValues_Sequence.png
|-- tr69d_CWMP_Session.png
`-- transformer_SetParameterValues_Activity.png
```

| Path | Tac dung | Ly do ton tai |
| --- | --- | --- |
| `README.md` | Huong dan tong quan repo public. | Diem bat dau cho nguoi clone project. |
| `.gitignore` | Loai tru `.env`, cert/key, artifact build, file generated. | Tranh push secret va binary lon len GitHub. |
| `tr69/` | GenieACS Docker stack chay ACS tren PC. | Reuse bai TR-069 cu, mo rong de chay HTTP va HTTPS song song. |
| `travu_cwmp/` | Source, package OpenWrt, firmware overlay, docs va artifact cua CPE. | Day la phan chinh cua bai mock tren Raspberry Pi 4B. |
| `*.png` UML | Anh minh hoa kien truc/flow. | Dung cho README/report neu can xem nhanh. |

## 2. High-Level File Tree

```text
tr69/
|-- Dockerfile
|-- docker-compose.yml
|-- docker-entrypoint.sh
|-- start-travu-acs.ps1
|-- README.md
|-- assignment.txt
|-- .env.example
`-- certs/.gitkeep

travu_cwmp/
|-- README.md
|-- cpe/
|   |-- CMakeLists.txt
|   |-- include/travu/*.hpp
|   `-- src/
|       |-- tr69d/main.cpp
|       |-- transformer/main.cpp
|       |-- connreqd/main.cpp
|       `-- common/*.cpp
|-- openwrt/package/tr69d/
|   |-- Makefile
|   |-- files/
|   `-- src/
|-- firmware/
|   |-- files/
|   `-- scripts/
|-- docs/
`-- artifacts/
```

## 3. `tr69/` - GenieACS Docker Stack

| File/Folder | Tac dung | Ly do ton tai |
| --- | --- | --- |
| `tr69/Dockerfile` | Build image GenieACS lab. | Dong goi moi thu can cho ACS vao Docker, tranh cai truc tiep len PC. |
| `tr69/docker-compose.yml` | Khai bao service ACS, MongoDB/Redis phu thuoc, port map. | De start/stop ACS bang Docker Compose va expose UI/CWMP/NBI/FS. |
| `tr69/docker-entrypoint.sh` | Entrypoint start nhieu process GenieACS HTTP/HTTPS. | GenieACS mac dinh can cac process rieng: UI, CWMP, NBI, FS; script nay start tat ca. |
| `tr69/start-travu-acs.ps1` | Script PowerShell start ACS tren Windows. | Tu dong phat hien IP PC, cap nhat cert SAN/env va chay Docker Compose. |
| `tr69/.env.example` | Mau env public. | `.env` that duoc tao local va bi ignore de khong leak secret. |
| `tr69/README.md` | Huong dan stack ACS. | De nguoi dung khoi dong/kiem tra ACS rieng voi CPE. |
| `tr69/assignment.txt` | Ghi chu/yeu cau lien quan bai TR-069 cu. | Giu ngu canh cua phan GenieACS da reuse. |
| `tr69/certs/.gitkeep` | Giu folder certs trong Git. | Cert/key that duoc sinh local va bi ignore. |

### GenieACS Port Map

| Thanh phan | HTTP | HTTPS | Vai tro |
| --- | ---: | ---: | --- |
| UI | `3000` | `3443` | Web GUI de xem/set device parameter. |
| CWMP | `7547` | `7548` | Endpoint TR-069 SOAP cho CPE. |
| NBI | `7557` | `7558` | REST API cho GUI/CLI/tooling phia ACS. |
| FS | `7567` | `7568` | File server cho RPC Download/firmware/file transfer. |

## 4. `travu_cwmp/` - CPE Project

| File/Folder | Tac dung | Ly do ton tai |
| --- | --- | --- |
| `travu_cwmp/README.md` | Tong quan project CPE. | Noi nhanh cach build, flash, network, service naming. |
| `travu_cwmp/cpe/` | Source C++17 goc cua 3 service CPE. | Day la source chinh nen sua khi thay doi logic. |
| `travu_cwmp/openwrt/package/tr69d/` | OpenWrt package recipe. | Bien source C++ thanh IPK cai tren OpenWrt. |
| `travu_cwmp/firmware/` | Rootfs overlay va script build firmware. | Nhung config, service, WiFi, SSH, ACS discovery vao image Raspberry Pi. |
| `travu_cwmp/docs/` | Tai lieu design, deploy, test. | De demo va handover bai mock co cau truc ro rang. |
| `travu_cwmp/artifacts/` | Output build: IPK, firmware image, logs. | Generated va bi ignore; co the tai sinh tu source. |

## 5. `travu_cwmp/cpe/` - C++ Source

### Folder Tree

```text
cpe/
|-- CMakeLists.txt
|-- include/travu/
|   |-- config.hpp
|   |-- digest.hpp
|   |-- http_client.hpp
|   |-- json.hpp
|   |-- log.hpp
|   |-- socket.hpp
|   |-- soap.hpp
|   |-- string_util.hpp
|   `-- transformer_client.hpp
`-- src/
    |-- tr69d/main.cpp
    |-- transformer/main.cpp
    |-- connreqd/main.cpp
    `-- common/
        |-- config.cpp
        |-- digest.cpp
        |-- http_client.cpp
        |-- json.cpp
        |-- log.cpp
        |-- socket.cpp
        |-- soap.cpp
        |-- string_util.cpp
        `-- transformer_client.cpp
```

| File/Folder | Tac dung | Ly do ton tai |
| --- | --- | --- |
| `cpe/CMakeLists.txt` | Build `tr69d`, `transformer`, `connreqd` va library `travu_common`. | Dung chung cho local build va OpenWrt package build. |
| `cpe/include/travu/config.hpp` + `src/common/config.cpp` | Doc UCI config, parameter config, runtime config. | Cac service can doc `/etc/config/omdw_cwmpd` va parameter list thong nhat. |
| `cpe/include/travu/digest.hpp` + `src/common/digest.cpp` | HTTP Digest auth helper. | `connreqd` can xac thuc Connection Request tu ACS. |
| `cpe/include/travu/http_client.hpp` + `src/common/http_client.cpp` | HTTP/HTTPS client wrapper dung libcurl. | `tr69d` can POST SOAP toi ACS, tai file Download, bo qua/kiem TLS theo config. |
| `cpe/include/travu/json.hpp` + `src/common/json.cpp` | JSON serialize/parse nhe. | IPC Unix socket giua service dung JSON de don gian va de debug. |
| `cpe/include/travu/log.hpp` + `src/common/log.cpp` | Logging helper. | Tat ca service in log ve `logread` voi format nhat quan. |
| `cpe/include/travu/socket.hpp` + `src/common/socket.cpp` | Unix domain socket helper. | Noi `tr69d`, `transformer`, `connreqd`, `trg`, `trs` khong can mo them TCP port. |
| `cpe/include/travu/soap.hpp` + `src/common/soap.cpp` | Build/parse SOAP XML CWMP. | Lam lop protocol TR-069: Inform, GPV, SPV, Reboot, Download, TransferComplete. |
| `cpe/include/travu/string_util.hpp` + `src/common/string_util.cpp` | String trim/split/join/quote helper. | Giam lap lai code xu ly chuoi va log. |
| `cpe/include/travu/transformer_client.hpp` + `src/common/transformer_client.cpp` | Client noi den `transformer` qua Unix socket. | `tr69d` khong tu quan ly data model, chi goi transformer. |
| `cpe/src/tr69d/main.cpp` | CWMP session daemon. | Quan ly session voi ACS: Inform, periodic, event queue, RPC get/set/reboot/download. |
| `cpe/src/transformer/main.cpp` | Data model service. | Chu so huu `Device.*`, map TR-181/vendor path sang UCI/runtime, xu ly `trg/trs`. |
| `cpe/src/connreqd/main.cpp` | Connection Request HTTP server. | ACS goi vao CPE bang HTTP Digest, service nay trigger `tr69d` tao event `6 CONNECTION REQUEST`. |
| `cpe/src/common/` | Shared implementation. | Tach logic dung chung de 3 binary nho gon, tranh copy paste. |

### Runtime Services

| Service | Binary | OpenWrt init | Chuc nang |
| --- | --- | --- | --- |
| TR-069 daemon | `/usr/sbin/tr69d` | `/etc/init.d/tr69d` | Noi CWMP/SOAP voi ACS qua HTTP/HTTPS. |
| Data model transformer | `/usr/sbin/transformer` | `/etc/init.d/transformer` | Doc/ghi `Device.*`, map UCI, reload service khi set. |
| Connection request daemon | `/usr/sbin/connreqd` | `/etc/init.d/connreqd` | Lang nghe `http://<pi-ip>:30005/` cho ACS Connection Request. |
| Local get CLI | `/usr/sbin/trg` | none | Goi transformer de get data model tren Pi. |
| Local set CLI | `/usr/sbin/trs` | none | Goi transformer de set data model tren Pi. |

## 6. Data Model And UCI Mapping

`transformer` quan ly toan bo data model. `tr69d` chi nhan RPC tu ACS va goi
`transformer` de get/set. Neu set vao parameter map voi UCI, transformer ghi
UCI, commit config va restart service tuong ung.

| Data model | UCI mapping | Service reload |
| --- | --- | --- |
| `Device.ManagementServer.PeriodicInformInterval` | `omdw_cwmpd.main.periodic_interval` | `tr69d` deferred restart |
| `Device.ManagementServer.PeriodicInformEnable` | `omdw_cwmpd.main.periodic_enable` | `tr69d` deferred restart |
| `Device.ManagementServer.Username` | `omdw_cwmpd.main.acs_username` | `tr69d` deferred restart |
| `Device.ManagementServer.Password` | `omdw_cwmpd.main.acs_password` | `tr69d` deferred restart |
| `Device.ManagementServer.ConnectionRequestUsername` | `omdw_cwmpd.main.connection_request_username` | none |
| `Device.ManagementServer.ConnectionRequestPassword` | `omdw_cwmpd.main.connection_request_password` | none |
| `Device.X_TRAVU.TransportMode` | `omdw_cwmpd.main.acs_transport` | `tr69d` deferred restart |
| `Device.Travu_wifi.Global.enabled` | `travu_wifi.main.enabled` | `travu-wifi-select` |
| `Device.Travu_wifi.Global.interval` | `travu_wifi.main.interval` | `travu-wifi-select` |
| `Device.Travu_wifi.Global.connect_timeout` | `travu_wifi.main.connect_timeout` | `travu-wifi-select` |
| `Device.Travu_wifi.Global.country` | `travu_wifi.main.country` | `travu-wifi-select` |
| `Device.Travu_wifi.Global.band` | `travu_wifi.main.band` | `travu-wifi-select` |
| `Device.Travu_wifi.Profile.1.ssid` | `travu_wifi.profile1.ssid` | `travu-wifi-select` |
| `Device.Travu_wifi.Profile.1.password` | `travu_wifi.profile1.key` | `travu-wifi-select` |
| `Device.Travu_wifi.Profile.1.encryption` | `travu_wifi.profile1.encryption` | `travu-wifi-select` |
| `Device.Travu_wifi.Profile.2.ssid` | `travu_wifi.profile2.ssid` | `travu-wifi-select` |
| `Device.Travu_wifi.Profile.2.password` | `travu_wifi.profile2.key` | `travu-wifi-select` |
| `Device.Travu_wifi.Profile.2.encryption` | `travu_wifi.profile2.encryption` | `travu-wifi-select` |
| `Device.Travu_wifi.Profile.3.ssid` | `travu_wifi.profile3.ssid` | `travu-wifi-select` |
| `Device.Travu_wifi.Profile.3.password` | `travu_wifi.profile3.key` | `travu-wifi-select` |
| `Device.Travu_wifi.Profile.3.encryption` | `travu_wifi.profile3.encryption` | `travu-wifi-select` |
| `Device.Travu_acs_discover.Enabled` | `travu_acs_discover.main.enabled` | `travu-acs-discover` |
| `Device.Travu_acs_discover.Interval` | `travu_acs_discover.main.interval` | `travu-acs-discover` |
| `Device.Travu_acs_discover.Transport` | `travu_acs_discover.main.transport` | `travu-acs-discover` |
| `Device.Travu_acs_discover.CwmpHttpPort` | `travu_acs_discover.main.cwmp_http_port` | `travu-acs-discover` |
| `Device.Travu_acs_discover.CwmpHttpsPort` | `travu_acs_discover.main.cwmp_https_port` | `travu-acs-discover` |
| `Device.Travu_acs_discover.NbiHttpPort` | `travu_acs_discover.main.nbi_http_port` | `travu-acs-discover` |
| `Device.Travu_network.Lan.ipaddr` | `network.lan.ipaddr` | `network` |
| `Device.Travu_network.Lan.netmask` | `network.lan.netmask` | `network` |
| `Device.Travu_network.Wwan.proto` | `network.wwan.proto` | `network` |
| `Device.Travu_dropbear.PasswordAuth` | `dropbear.@dropbear[0].PasswordAuth` | `dropbear` |
| `Device.Travu_dropbear.RootPasswordAuth` | `dropbear.@dropbear[0].RootPasswordAuth` | `dropbear` |
| `Device.Travu_dropbear.Port` | `dropbear.@dropbear[0].Port` | `dropbear` |

## 7. `openwrt/package/tr69d/` - OpenWrt Package

```text
openwrt/package/tr69d/
|-- Makefile
|-- files/
|   |-- omdw_cwmpd.config
|   |-- tr69d.init
|   |-- transformer.init
|   |-- connreqd.init
|   |-- trg
|   `-- trs
`-- src/
    `-- copy cua travu_cwmp/cpe/ tai thoi diem build package
```

| File/Folder | Tac dung | Ly do ton tai |
| --- | --- | --- |
| `Makefile` | OpenWrt package recipe `tr69d`. | Khai bao dependency, cach build bang CMake, install binary/init/config vao IPK. |
| `files/omdw_cwmpd.config` | Default UCI config cua TR-069 service. | Cung cap ACS URL, transport, periodic interval, connection request credential, data model parameter goc. |
| `files/tr69d.init` | procd init script cho `tr69d`. | Cho OpenWrt start/respawn TR-069 daemon nhu service chuan. |
| `files/transformer.init` | procd init script cho `transformer`. | Dam bao data model service chay truoc `tr69d`. |
| `files/connreqd.init` | procd init script cho `connreqd`. | Mo Connection Request server rieng, restart rieng khi loi. |
| `files/trg` | CLI get local. | Test data model tren Pi khong can ACS. |
| `files/trs` | CLI set local. | Test ghi data model/UCI tren Pi khong can ACS. |
| `src/` | Ban copy cua `cpe/` do script build tao ra. | OpenWrt SDK can source nam trong package directory; khong nen sua truc tiep o day. |

## 8. `firmware/` - OpenWrt Firmware Overlay And Build

```text
firmware/
|-- scripts/
|   |-- build-all.ps1
|   |-- build-all.sh
|   |-- build-package.ps1
|   |-- build-firmware.ps1
|   |-- imagebuilder-inner.sh
|   `-- start-docker-desktop.ps1
`-- files/
    |-- etc/config/
    |-- etc/init.d/
    |-- etc/uci-defaults/
    `-- usr/sbin/
```

### Build Scripts

| File | Tac dung | Ly do ton tai |
| --- | --- | --- |
| `firmware/scripts/build-all.ps1` | Chay build package roi build firmware tren Windows. | Lenh build chinh cho user dung PowerShell. |
| `firmware/scripts/build-all.sh` | Ban shell Linux cua build-all. | Dung khi build trong moi truong Linux/WSL/container. |
| `firmware/scripts/build-package.ps1` | Copy `cpe/` sang package src va build IPK trong OpenWrt SDK Docker. | Tao `tr69d_*.ipk` sach, khong cai toolchain len PC. |
| `firmware/scripts/build-firmware.ps1` | Goi OpenWrt ImageBuilder Docker de tao image Raspberry Pi 4. | Nhung IPK + overlay vao firmware. |
| `firmware/scripts/imagebuilder-inner.sh` | Script chay ben trong ImageBuilder container. | Chon package firmware: `tr69d`, `opkg`, WiFi driver, `wpad-openssl`, `curl`, `tcpdump`, cert libs. |
| `firmware/scripts/start-docker-desktop.ps1` | Thu khoi dong Docker Desktop. | Tien loi khi Docker chua chay truoc luc build. |

### Firmware Overlay Files

| File | Tac dung | Ly do ton tai |
| --- | --- | --- |
| `firmware/files/etc/config/travu_wifi` | Luu 3 profile WiFi mau `profile1..3`. | Nguoi dung thay placeholder bang SSID/password lab cua minh. |
| `firmware/files/etc/config/travu_acs_discover` | Cau hinh scan ACS NBI trong local /24. | De CPE tu cap nhat PC IP khi ACS doi mang/IP. |
| `firmware/files/etc/config/network` | Cau hinh LAN rescue `192.168.88.1/24` va `wwan` DHCP. | Pi vua co WiFi client di ACS, vua co Ethernet LAN de SSH cuu ho. |
| `firmware/files/etc/config/firewall` | Mo SSH va Connection Request tren WAN/WiFi, NAT LAN->WAN. | Cho ACS goi `connreqd`, user SSH qua WiFi, va PC LAN rescue co internet qua Pi neu can. |
| `firmware/files/etc/config/dhcp` | DHCP server tren LAN, tat DHCP tren WWAN. | May cam Ethernet vao Pi se nhan IP de SSH `192.168.88.1`. |
| `firmware/files/etc/config/dropbear` | Bat SSH password/root, port 22. | Cho phep user/debug SSH vao Pi nhanh. |
| `firmware/files/etc/config/system` | Hostname/system defaults. | Nhan dien CPE trong lab. |
| `firmware/files/etc/uci-defaults/60-travu-root-password` | Set root password lab mac dinh. | Dang nhap ban dau bang `changeme`, hoac custom qua `/etc/travu-root-password`. |
| `firmware/files/etc/uci-defaults/70-travu-wireless` | Tao/cau hinh radio WiFi lan boot dau, chay WiFi select once. | Dam bao firmware moi flash co WiFi client ngay neu SSID ton tai. |
| `firmware/files/etc/uci-defaults/80-travu-enable-services` | Enable services: dropbear, firewall, WiFi select, ACS discover, transformer, tr69d, connreqd. | Firmware tu khoi dong day du sau khi flash. |
| `firmware/files/etc/init.d/travu-wifi-select` | Init service cho WiFi selector. | Chay daemon lap lai de tu thu cac profile WiFi. |
| `firmware/files/etc/init.d/travu-acs-discover` | Init service cho ACS discovery. | Chay daemon tim GenieACS NBI va update ACS URL. |
| `firmware/files/usr/sbin/travu-wifi-select` | Script runtime chon SSID kha dung. | Doc `/etc/config/travu_wifi`, ghi `/etc/config/wireless`, reload WiFi. |
| `firmware/files/usr/sbin/travu-acs-discover` | Script runtime tim ACS. | Probe `http://<ip>:7557/devices`, update `/etc/config/omdw_cwmpd`, restart service. |
| `firmware/files/usr/sbin/trg` | Local get wrapper trong firmware overlay. | Co san CLI get ngay ca khi IPK chua cai lai. |
| `firmware/files/usr/sbin/trs` | Local set wrapper trong firmware overlay. | Co san CLI set ngay ca khi IPK chua cai lai. |

## 9. `docs/`, `artifacts/`

| File/Folder | Tac dung | Ly do ton tai |
| --- | --- | --- |
| `docs/deployment.md` | Huong dan deploy router/ACS/firmware/Pi. | Lam checklist khi nap firmware va dua lab len. |
| `docs/manual-test-guide.md` | Huong dan test tay ngan gon. | Dung khi demo tren ACS GUI va `logread`. |
| `docs/mock-project-report.md` | Bao cao ngan gon ve bai lab. | Dung doc/source Markdown public, co the export sang PDF/DOCX rieng neu can. |
| `docs/project-tree.md` | File hien tai. | Ban do source tree va tac dung tung phan. |
| `artifacts/` | IPK, firmware image, log build sinh ra sau khi build. | Khong commit; da duoc ignore trong `.gitignore`. |

## 10. What To Say In Demo

- `tr69d` is not the data model owner. It is the CWMP transport/session daemon.
- `transformer` owns all `Device.*` logic, including `trg`, `trs`, ACS
  `GetParameterValues`, and ACS `SetParameterValues`.
- `connreqd` exists because ACS Connection Request is inbound HTTP Digest and
  has a different security/lifecycle boundary from outbound CWMP.
- `Device.Travu_*` paths expose OpenWrt configs that are useful in the lab.
- When ACS refreshes a parameter already included in `Inform`, ACS may not send
  separate `GetParameterValues`; it can satisfy the read from the `Inform`
  payload. Refresh `Device.Travu_wifi.Profile.1.password` to clearly see GPV.
- HTTP and HTTPS are both running on ACS. CPE switches transport using
  `Device.X_TRAVU.TransportMode` or `omdw_cwmpd.main.acs_transport`.
