# Báo Cáo Mock Project TRAVU TR-069/CWMP

## 1. Giới Thiệu

Mock project này xây dựng một hệ thống quản lý CPE theo TR-069/CWMP. Máy
Windows chạy GenieACS bằng Docker, còn Raspberry Pi 4B chạy OpenWrt làm CPE.
CPE có thể kết nối ACS qua cả HTTP và HTTPS, gửi Inform định kỳ, nhận lệnh
get/set data model, nhận Connection Request, reboot an toàn theo mặc định, download file và
gửi TransferComplete.

Mục tiêu chính của bài là chứng minh một kiến trúc CPE rõ ràng, không chỉ là
script demo. Phần giao tiếp CWMP, phần data model và phần Connection Request
được tách thành các service riêng để dễ debug, dễ mở rộng và dễ giải thích.

## 2. Reference

| Nguồn | Nội dung dùng trong bài |
| --- | --- |
| Assignment brief | Yêu cầu mock project TR-069/CWMP ban đầu. |
| `travu_cwmp/README.md` | Tổng quan project, service naming, build và network plan. |
| `travu_cwmp/docs/deployment.md` | Quy trình deploy ACS, build firmware và flash Raspberry Pi. |
| `travu_cwmp/docs/manual-test-guide.md` | Hướng dẫn test tay bằng ACS GUI, `logread`, `trg`, `trs`. |
| Broadband Forum TR-069 | Chuẩn CWMP giữa ACS và CPE: https://www.broadband-forum.org/pdfs/tr-069-1-6-0.pdf |
| Broadband Forum TR-181 | Data model `Device.` cho CPE: https://device-data-model.broadband-forum.org/ |
| GenieACS Documentation | Tài liệu GenieACS UI, CWMP, NBI, API: https://docs.genieacs.com/ |
| OpenWrt ImageBuilder | Cách build firmware OpenWrt bằng ImageBuilder: https://openwrt.org/docs/guide-user/additional-software/imagebuilder |

## 3. Tổng Quan Hệ Thống

Hệ thống có 2 phía chính:

| Thành phần | Vai trò |
| --- | --- |
| Windows PC | Chạy GenieACS Docker stack, web GUI, CWMP endpoint, NBI API và file server. |
| Raspberry Pi 4B | Chạy OpenWrt firmware tùy biến, đóng vai trò CPE. |
| Router WiFi riêng | Cho PC và Pi cùng mạng LAN. Pi tự bắt một trong các SSID đã cấu hình. |
| GenieACS | ACS để quản lý thiết bị, gửi RPC và xem data model trên GUI. |
| OpenWrt CPE services | `tr69d`, `transformer`, `connreqd`, `trg`, `trs`. |

Các port ACS:

| Service | HTTP | HTTPS |
| --- | ---: | ---: |
| GenieACS UI | `3000` | `3443` |
| CWMP | `7547` | `7548` |
| NBI | `7557` | `7558` |
| File Server | `7567` | `7568` |

## 4. Chi Tiết Từng Phần

### 4.1 GenieACS Docker Stack

Thư mục `tr69/` chứa Docker stack để chạy GenieACS. Stack này expose đồng thời
HTTP và HTTPS cho UI, CWMP, NBI và file server. Script
`start-travu-acs.ps1` hỗ trợ phát hiện IP LAN của Windows và cập nhật
certificate SAN khi IP thay đổi.

Các file chính:

| File | Tác dụng |
| --- | --- |
| `docker-compose.yml` | Khai báo container ACS và các port. |
| `Dockerfile` | Build image GenieACS lab. |
| `docker-entrypoint.sh` | Start các process GenieACS UI/CWMP/NBI/FS. |
| `start-travu-acs.ps1` | Start ACS thuận tiện trên Windows. |
| `certs/genieacs.crt`, `certs/genieacs.key` | Self-signed certificate cho HTTPS lab. |

### 4.2 OpenWrt Firmware Cho Raspberry Pi 4B

Thư mục `travu_cwmp/firmware/` chứa overlay và script build firmware. Firmware
được build bằng Docker ImageBuilder, không cài toolchain OpenWrt trực tiếp lên
máy Windows.

Firmware đã nhúng:

- `opkg` để cài/cập nhật package.
- Driver và package WiFi cho Raspberry Pi 4B.
- `dropbear` SSH mở trên LAN và WiFi/WAN.
- `tr69d`, `transformer`, `connreqd`, `trg`, `trs`.
- `curl`, `tcpdump`, certificate bundle và thư viện cần cho CWMP HTTPS.
- LAN rescue `192.168.88.1/24` qua cổng Ethernet.

WiFi profile mặc định là placeholder public. Trước khi build firmware, thay
SSID/password bằng giá trị lab của bạn và bật `travu_wifi.main.enabled=1` nếu
muốn Pi tự join WiFi:

| SSID | Password |
| --- | --- |
| `CHANGE_ME_SSID_1` | `CHANGE_ME_PASSWORD_1` |
| `CHANGE_ME_SSID_2` | `CHANGE_ME_PASSWORD_2` |
| `CHANGE_ME_SSID_3` | `CHANGE_ME_PASSWORD_3` |

### 4.3 `tr69d`

`tr69d` là CWMP session daemon. Nó chịu trách nhiệm giao tiếp SOAP với ACS qua
HTTP/HTTPS.

Nhiệm vụ chính:

- Gửi `Inform` khi boot, periodic hoặc Connection Request.
- Nhận RPC từ ACS.
- Gọi `transformer` để xử lý data model.
- Gửi response SOAP về ACS.
- Tải file khi nhận `Download`.
- Gửi `TransferComplete` sau khi download xong.

Các RPC hiện hỗ trợ:

| RPC | Trạng thái |
| --- | --- |
| `GetParameterValues` | OK |
| `SetParameterValues` | OK |
| `GetParameterNames` | OK |
| `Reboot` | OK dạng safe/mock mặc định; bật `allow_real_reboot=1` nếu muốn reboot thật |
| `Download` | OK dạng download file |
| `ScheduleInform` | OK cơ bản |
| `TransferComplete` | OK, CPE gửi lên ACS sau `Download` |

### 4.4 `transformer`

`transformer` là service sở hữu toàn bộ data model `Device.`. `tr69d` không tự
đọc/ghi data model mà gọi `transformer` qua Unix socket.

Nhiệm vụ chính:

- Trả lời `trg Device...`.
- Xử lý `trs Device.Path=value`.
- Trả lời ACS `GetParameterValues`.
- Xử lý ACS `SetParameterValues`.
- Map một số data model sang UCI config OpenWrt.
- Reload/restart service liên quan khi UCI thay đổi.

Ví dụ mapping:

| Data model | UCI config |
| --- | --- |
| `Device.ManagementServer.URL` | `omdw_cwmpd.main.acs_url_http/https` và `acs_transport` |
| `Device.ManagementServer.Username` | `omdw_cwmpd.main.acs_username` |
| `Device.ManagementServer.Password` | `omdw_cwmpd.main.acs_password` |
| `Device.ManagementServer.PeriodicInformEnable` | `omdw_cwmpd.main.periodic_enable` |
| `Device.ManagementServer.PeriodicInformInterval` | `omdw_cwmpd.main.periodic_interval` |
| `Device.Travu_wifi.Profile.1.password` | `travu_wifi.profile1.key` |
| `Device.Travu_network.Lan.ipaddr` | `network.lan.ipaddr` |
| `Device.Travu_dropbear.Port` | `dropbear.@dropbear[0].Port` |

### 4.5 `connreqd`

`connreqd` là HTTP Digest server cho Connection Request. GenieACS gọi vào CPE
qua URL:

```text
http://<pi-ip>:30005/
```

Sau khi xác thực đúng `ConnectionRequestUsername/Password`, `connreqd` gửi
trigger qua Unix socket cho `tr69d`. `tr69d` sau đó mở CWMP session mới với
event:

```text
6 CONNECTION REQUEST
```

Hai data model liên quan:

| Data model | Ý nghĩa |
| --- | --- |
| `Device.ManagementServer.ConnectionRequestURL` | URL ACS dùng để gọi ngược vào CPE. |
| `Device.ManagementServer.ConnectionRequestUsername/Password` | Credential ACS dùng để xác thực khi gọi vào CPE. |

### 4.6 `trg` Và `trs`

`trg` và `trs` là CLI local trên Pi để test data model không cần ACS.

Ví dụ:

```sh
trg Device.DeviceInfo.SerialNumber
trs Device.DeviceInfo.SerialNumber=TRAVU-RPI4-0001
trg Device.
```

`trg Device.` sẽ in ra toàn bộ data model hiện có bắt đầu bằng `Device.`.

### 4.7 Build Và Deploy

Build toàn bộ:

```powershell
cd <repo-root>\travu_cwmp
.\firmware\scripts\build-all.ps1
```

Kết quả:

| Artifact | Tác dụng |
| --- | --- |
| `artifacts/tr69d_*.ipk` | Package cài nhanh lên Pi đang chạy. |
| `artifacts/firmware/*ext4-factory.img.gz` | Firmware ext4 để flash mới. |
| `artifacts/firmware/*ext4-sysupgrade.img.gz` | Firmware ext4 để sysupgrade. |
| `artifacts/firmware/*squashfs-*.img.gz` | Firmware squashfs nếu muốn dùng overlay kiểu OpenWrt truyền thống. |

## 5. UML

Các ảnh UML dưới đây được export từ draw.io và đặt ở root repo.

### 5.1 Firmware Boot Activity

![Firmware Boot Activity](../../firmware_boot_activity.drawio.png)

Sơ đồ này mô tả quá trình Pi boot, chạy `uci-defaults`, bật WiFi, chọn SSID,
tìm ACS và start các service CPE.

### 5.2 GetParameterValues Sequence

![GetParameterValues Sequence](../../GetParameterValues_Sequence.png)

Sơ đồ này mô tả luồng ACS GUI refresh parameter, GenieACS gọi Connection
Request, CPE gửi Inform, ACS gửi `GetParameterValues`, `tr69d` gọi
`transformer` và trả response.

### 5.3 tr69d CWMP Session Activity

![tr69d CWMP Session](../../tr69d_CWMP_Session.png)

Sơ đồ này mô tả vòng đời một CWMP session: event được queue, gửi Inform, poll
ACS RPC, xử lý RPC, gửi response hoặc đóng session khi ACS trả empty response.

### 5.4 transformer SetParameterValues Activity

![Transformer SetParameterValues Activity](../../transformer_SetParameterValues_Activity.png)

Sơ đồ này mô tả cách `transformer` xử lý set parameter: kiểm tra path, map sang
UCI, commit config và restart service liên quan.

## 6. Những Gì Đã Làm Được

- Build firmware OpenWrt cho Raspberry Pi 4B bằng Docker, không cài toolchain
  lên Windows.
- Firmware có WiFi client, SSH, `opkg`, LAN rescue và các service CPE.
- GenieACS chạy bằng Docker, có HTTP và HTTPS cho UI/CWMP/NBI/FS.
- CPE gửi Inform boot, periodic và Connection Request.
- ACS GUI có thể get/set parameter qua CWMP.
- `transformer` quản lý data model `Device.` và map UCI cho các path quan trọng.
- `trg/trs` chạy local trên Pi để test data model.
- `connreqd` nhận Connection Request bằng HTTP Digest.
- `Download` tải file về `/tmp` và gửi `TransferComplete`.
- Có log rõ ở CPE qua `logread` và có SOAP/XML debug ở ACS.

## 7. Limitation

- Chưa implement firmware upgrade thật bằng `sysupgrade`; `Download` hiện mới
  tải file và báo `TransferComplete`.
- `Reboot` thật bị tắt mặc định để tránh reboot ngoài ý muốn; bật
  `allow_real_reboot=1` khi cần test reboot thật.
- Chưa hỗ trợ các RPC nâng cao như `FactoryReset`, `Upload`, `AddObject`,
  `DeleteObject`, `GetParameterAttributes`, `SetParameterAttributes`.
- Data model mới chỉ cover các path cần cho mock project, chưa phải TR-181 đầy
  đủ.
- HTTPS lab đang dùng self-signed certificate và mặc định `tls_verify=0` để dễ
  bring-up.
- WiFi profile đang hard-code theo môi trường lab; khi đổi môi trường cần sửa
  `/etc/config/travu_wifi` hoặc set qua data model.

## 8. Firmware Upgrade Nếu Muốn Làm Thật

Hiện tại `Download` chưa flash firmware. Nếu muốn nâng cấp firmware thật, nên
thêm cơ chế an toàn:

```text
omdw_cwmpd.main.allow_real_firmware_upgrade=0|1
```

Quy trình đề xuất:

1. ACS gửi `Download` với `FileType = 1 Firmware Upgrade Image`.
2. CPE tải firmware xuống `/tmp/travu-firmware.img.gz`.
3. CPE kiểm tra file:

```sh
sysupgrade -T /tmp/travu-firmware.img.gz
```

4. Nếu file hợp lệ, CPE gửi `TransferComplete`.
5. Nếu `allow_real_firmware_upgrade=1`, CPE chạy:

```sh
sysupgrade /tmp/travu-firmware.img.gz
```

6. Pi reboot và firmware mới gửi Inform boot về ACS.

Trong mock hiện tại, phần này nên giữ ở limitation để tránh flash nhầm thiết bị.

## 9. Kết Luận

Bài mock đã hoàn thành phần lõi của một CPE TR-069/CWMP chạy trên OpenWrt:
CPE giao tiếp được với GenieACS, có service boundary rõ ràng, có data model do
`transformer` quản lý, có mapping UCI, có Connection Request và có quy trình
build firmware sạch bằng Docker. Hệ thống đủ để demo quản lý thiết bị, get/set
data model, xem log SOAP/XML và giải thích kiến trúc theo UML.
