# GenieACS Docker Stack

This folder contains an all-in-one GenieACS lab stack for local TR-069/CWMP testing.

The container runs:

- MongoDB, bound to `127.0.0.1` inside the container
- GenieACS CWMP over HTTP `7547` and HTTPS `7548`
- GenieACS NBI over HTTP `7557` and HTTPS `7558`
- GenieACS file server over HTTP `7567` and HTTPS `7568`
- GenieACS UI over HTTP `3000` and HTTPS `3443`

This layout is convenient for a local lab. For production, split MongoDB and GenieACS services into separate managed components.

## Start

```powershell
cd tr69
Copy-Item .env.example .env -Force
.\start-travu-acs.ps1
docker compose ps
```

`start-travu-acs.ps1` detects the current LAN IPv4 address, updates `.env`, regenerates the self-signed lab certificate when the IP/SAN changes, and starts Docker Compose.

Override the detected IP when needed:

```powershell
.\start-travu-acs.ps1 -HostIp 192.168.1.10
```

Skip image rebuild:

```powershell
.\start-travu-acs.ps1 -NoBuild
```

## Environment

Use `.env.example` as the template. The real `.env` is ignored by Git.

Important values:

```text
GENIEACS_VERSION=1.2.16
GENIEACS_UI_JWT_SECRET=<generated-or-custom-secret>
GENIEACS_CERT_EXTRA_SAN=IP:<pc-ip>,DNS:travu-acs.local
GENIEACS_FS_URL_PREFIX=http://<pc-ip>:7567/
```

The start script preserves existing `.env` values and only updates the generated lab IP/SAN values. If `GENIEACS_UI_JWT_SECRET` is missing or still starts with `change-me`, the script writes a random secret.

## Endpoints

From the host PC:

- UI HTTP: `http://localhost:3000`
- UI HTTPS: `https://localhost:3443`
- NBI HTTP: `http://localhost:7557`
- NBI HTTPS: `https://localhost:7558`

From a CPE on the same LAN:

- CWMP HTTP: `http://<pc-ip>:7547/`
- CWMP HTTPS: `https://<pc-ip>:7548/`
- File server HTTP: `http://<pc-ip>:7567/`
- File server HTTPS: `https://<pc-ip>:7568/`

## Logs And Debug

Container logs:

```powershell
docker compose logs -f acs
```

Open a shell inside the container:

```powershell
docker compose exec acs sh
```

Enable GenieACS CWMP SOAP/XML debug from inside the container:

```sh
mongosh --quiet genieacs
```

Then in `mongosh`:

```javascript
db.config.updateOne({_id:"cwmp.debug"}, {$set:{value:"true"}}, {upsert:true})
db.cache.deleteMany({_id:"cwmp-local-cache-hash"})
exit
```

Watch the debug file:

```sh
tail -f /var/log/genieacs/genieacs-debug.yaml
```

## TLS Certificate

`docker-entrypoint.sh` creates a self-signed certificate under `certs/` if no cert/key pair exists. Generated certificates and keys are ignored by Git.

To use your own certificate, place files in `certs/` and point these variables to them:

```text
GENIEACS_SSL_CERT=/certs/your-cert.crt
GENIEACS_SSL_KEY=/certs/your-key.key
```

The certificate should include SAN entries for the hostname or IP used by the browser and CPE.

## Stop Or Reset

```powershell
docker compose down
docker compose down -v
```

The second command removes the MongoDB Docker volume.

