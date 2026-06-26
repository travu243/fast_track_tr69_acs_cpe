# Huong Dan Test Manual Ngan Gon

Muc tieu: test bang tay cac phan chinh cua mock project: khoi tao session,
Periodic Inform, ACS get/set parameter, data model `Device.`, va log RPC/SOAP.

## 1. Chuan Bi

Tren PC chay ACS:

```powershell
$PI="<pi-ip>"
cd tr69
.\start-travu-acs.ps1
docker compose ps
ssh root@$PI
```

ACS GUI:

```text
http://localhost:3000
https://localhost:3443
```

Tren Pi:

```sh
/etc/init.d/transformer status
/etc/init.d/connreqd status
/etc/init.d/tr69d status
```

## 2. Xem Log CPE

Mo mot SSH terminal rieng vao Pi va giu lenh nay:

```sh
logread -f | grep -E 'tr69d|transformer|connreqd|CWMP session|Inform|RPC|GetParameter|SetParameter|CONNECTION REQUEST'
```

Can nhin thay cac dong kieu nay:

```text
CWMP session start transport=https acs_url=https://<pc-ip>:7548/ events=[1 BOOT]
CPE->ACS Inform events=[1 BOOT]
CPE->ACS Inform events=[2 PERIODIC]
CPE->ACS Inform events=[6 CONNECTION REQUEST]
ACS->CPE RPC method=GetParameterValues id=...
RPC GetParameterValues request parameterNames=[Device.DeviceInfo.SerialNumber]
RPC GetParameterValues response Device.DeviceInfo.SerialNumber='TRAVU-RPI4-0001' type=xsd:string writable=1
ACS->CPE RPC method=SetParameterValues id=...
RPC SetParameterValues request Device.DeviceInfo.ModelName='TRAVU-CPE-RPI4B-TEST'
RPC SetParameterValues response Status=0
```

## 3. Test Data Model Tren Pi

`trg` la get data model. `trs` la set data model. Toan bo path bat dau bang
`Device.` va deu do service `transformer` xu ly.

```sh
trg Device.
trg Device.DeviceInfo.SerialNumber
trs Device.DeviceInfo.SerialNumber='aaa'
trg Device.DeviceInfo.SerialNumber
trs Device.DeviceInfo.SerialNumber='TRAVU-RPI4-0001'
```

Test UCI mapping WiFi:

```sh
trg Device.Travu_wifi.Profile.1.password
uci -q get travu_wifi.profile1.key
trs Device.Travu_wifi.Profile.1.password='newpass12345'
trg Device.Travu_wifi.Profile.1.password
uci -q get travu_wifi.profile1.key
trs Device.Travu_wifi.Profile.1.password='CHANGE_ME_PASSWORD_1'
```

Khi `trs` vao path map voi UCI, `transformer` se `uci set`, `uci commit`, roi
reload/restart service lien quan. Vi du `Device.Travu_wifi.Profile.1.password`
map toi `travu_wifi.profile1.key` va reload `travu-wifi-select`.

## 4. Test Session Va Inform

Gui BOOTSTRAP/BOOT thu cong:

```sh
tr69d -b
```

Doi HTTP/HTTPS:

```sh
trs Device.X_TRAVU.TransportMode='http'
sleep 4
tr69d -p

trs Device.X_TRAVU.TransportMode='https'
sleep 4
tr69d -p
```

Trong `logread`, HTTP dung port `7547`, HTTPS dung port `7548`.

Periodic Inform:

```sh
trs Device.ManagementServer.PeriodicInformInterval='60'
```

Cho khoang 60 giay, `logread` phai co:

```text
CPE->ACS Inform events=[2 PERIODIC]
```

## 5. Test Tren ACS GUI

Mo device trong ACS GUI, vao `All parameters`.

- Bam nut refresh tron o mot parameter: ACS se trigger Connection Request toi
  CPE, CPE mo CWMP session va bat buoc gui `Inform` truoc. Sau
  `InformResponse`, neu ACS can gia tri moi, no moi gui `GetParameterValues`.
  Vi vay tren CPE thay event `[6 CONNECTION REQUEST]` truoc la dung.
- Neu log chi co `Inform` roi `CWMP session closed by ACS`, nghia la ACS da
  mo session nhung khong gui RPC nao xuong CPE. Khi do se khong co dong
  `GetParameterValues` vi that su khong co ban tin `GetParameterValues` trong
  session do.
- Cac parameter nam san trong `Inform`, vi du `Device.DeviceInfo.SerialNumber`
  hoac `Device.DeviceInfo.ModelName`, co the khong sinh `GetParameterValues`
  rieng vi ACS da nhan gia tri ngay trong ban tin `Inform`.
- De test get co SOAP `GetParameterValues`, refresh parameter khong nam trong
  `Inform`, vi du `Device.Travu_wifi.Profile.1.password`, roi bam `Commit`.
  Neu chua thay nhanh `Device.Travu_wifi`, refresh `Device.` mot lan de ACS lay
  danh sach ten parameter truoc.
- Thu set `Device.DeviceInfo.ModelName = TRAVU-CPE-RPI4B-TEST`, commit, roi
  kiem tra lai tren Pi:

```sh
trg Device.DeviceInfo.ModelName
```

## 6. Xem SOAP/XML Tren Docker ACS

Mo terminal container ACS. Lenh nay chay duoc o bat ky thu muc nao tren
PowerShell:

```powershell
docker exec -it tr69-genieacs-acs-1 sh
```

Trong container, bat debug CWMP:

```sh
mongosh --quiet genieacs
```

Trong prompt `mongosh`, chay 2 lenh:

```javascript
db.config.updateOne({_id:"cwmp.debug"}, {$set:{value:"true"}}, {upsert:true})
db.cache.deleteMany({_id:"cwmp-local-cache-hash"})
exit
```

Xem SOAP/XML ACS:

```sh
tail -f /var/log/genieacs/genieacs-debug.yaml
```

Khi CPE Inform, refresh parameter, hoac set parameter tren GUI, log ACS se in
SOAP/XML cua `Inform`, `GetParameterValues`, `SetParameterValues`, va response
tu CPE. Bam `Ctrl+C` de thoat `tail -f`.

Doc nhanh file debug ma khong follow live:

```sh
cat /var/log/genieacs/genieacs-debug.yaml
```

Xoa noi dung file debug neu muon xem lai tu dau:

```sh
: > /var/log/genieacs/genieacs-debug.yaml
```

Tat debug khi test xong:

```sh
mongosh --quiet genieacs
```

Trong prompt `mongosh`, chay 2 lenh:

```javascript
db.config.updateOne({_id:"cwmp.debug"}, {$set:{value:"false"}}, {upsert:true})
db.cache.deleteMany({_id:"cwmp-local-cache-hash"})
exit
```

Ghi chu: `docker compose exec -T acs ...` chi chay duoc khi PowerShell dang o
thu muc `<repo-root>\tr69` hoac co truyen `-f` toi file compose.
Neu dang o thu muc khac, hay dung `docker exec -it tr69-genieacs-acs-1 sh`
nhu tren.

## 7. Chinh Quyen Doc/Ghi Data Model

Voi data model tinh trong `/etc/config/omdw_cwmpd`, quyen ghi nam o option
`writable` cua tung `config parameter`.

Vi du tren Pi:

```sh
uci show omdw_cwmpd | grep -n "Device.DeviceInfo.ModelName"
uci set omdw_cwmpd.@parameter[6].writable='1'
uci commit omdw_cwmpd
/etc/init.d/transformer restart
```

Voi data model map UCI nhu `Device.Travu_wifi.*`, quyen doc/ghi nam trong bang
mapping o source:

```text
travu_cwmp/cpe/src/transformer/main.cpp
```

Cot can sua la `writable` trong `UciMapping`.

## 8. NBI La Gi

NBI la Northbound Interface cua GenieACS, tuc HTTP API cho tool/GUI/CLI o phia
tren ACS. Mac dinh lab nay dung `7557` HTTP va `7558` HTTPS. CPE khong noi
chuyen voi NBI; CPE noi CWMP/SOAP voi ACS qua `7547` HTTP hoac `7548` HTTPS.
