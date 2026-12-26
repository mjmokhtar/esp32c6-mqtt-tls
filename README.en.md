# esp32-mqtt-tls

[Bahasa Indonesia](README.md) | **English**

MQTT TLS client firmware for ESP32-C6. WiFi, broker, topics, and certificates are all
configured from a web page, with no code changes.

The web interface is in Indonesian. Labels in **bold** below are written as they appear on
screen.

## Features
- WiFi AP + STA: scan, connect, forget
- Upload Root CA, device certificate, and private key (PEM) from the web
- MQTT TLS: mutual TLS, or CA + username/password
- Up to 8 subscribe topics and 8 publish topics (QoS 1)
- Test publish and the last 10 incoming messages
- Device status, firmware update (OTA), restart, web password change
- WiFi reset button

## Web interface

### Dashboard
WiFi, broker, certificate, and device information. When everything is ready: 5 of 5.

![Dashboard](docs/images/01-dashboard.png)

### WiFi
Scan, connect, and view the current connection.

![WiFi](docs/images/02-wifi.png)

### MQTT: broker and topic settings
Host, port, client ID, TLS mode, subscribe and publish topics.

![MQTT: broker and topic settings](docs/images/03-mqtt-setting.png)

### MQTT: test publish and incoming messages
Send a test message and see messages from subscribed topics.

![MQTT: test publish and incoming messages](docs/images/04-mqtt-tes.png)

### Certificates (**Sertifikat**)
Upload or delete the three PEM files.

![Certificates](docs/images/05-sertifikat.png)

### Update
OTA, web password change, restart.

![Update](docs/images/06-update.png)

## Publish and subscribe test results

### ESP32 side (web)
Left: the message the ESP32 publishes to `esp32-01/data`. Right: messages from the server
received on `esp32-01/commands`.

![Pub and sub on the ESP32](docs/images/08-esp32-pubsub.png)

### Server side
On the server, using the `server-app` certificate (full setup in `docs/SERVER.md`, in
Indonesian):

    cd /root/mqtt-ca/clients/server-app
    TLS="-h mqtt.example.com -p 8883 --cafile root.pem --cert certificate.pem.crt --key private.pem.key"

**ESP32 to server** (subscribe, then click **Kirim** (Send) on the web page):

    mosquitto_sub $TLS -t 'esp32-01/#' -v
    esp32-01/data {"status":"ok"}
    esp32-01/data {"status":"woiiii"}

**Server to ESP32** (press Ctrl+C first; the message appears under **Pesan Masuk**):

    mosquitto_pub $TLS -t esp32-01/commands -m '{"CMD":"halo"}'

![Pub and sub on the server](docs/images/07-server-pubsub.png)

## Requirements
- ESP32-C6 with 4 MB flash
- ESP-IDF 5.4.1
- MQTT TLS broker (see `docs/SERVER.md`)
- Optional: push button between GPIO2 and GND

## Build and flash
    idf.py set-target esp32c6
    idf.py build
    idf.py -p PORT flash monitor

`sdkconfig.defaults` must exist in the project root, containing:

    CONFIG_IDF_TARGET="esp32c6"
    CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y
    CONFIG_PARTITION_TABLE_CUSTOM=y
    CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="partitions.csv"
    CONFIG_HTTPD_MAX_REQ_HDR_LEN=1024

If you change this file, delete `sdkconfig` and `build/`, then build again.

## First use
1. Connect a phone or laptop to the `ESP32-MQTT-TLS` WiFi (password `esp32setup`).
2. Open `http://192.168.4.1`. The browser shows a login box: username `admin`,
   password `admin1234`.
3. **Update** menu, **Password Web** card: enter a new password, click **Ganti Password**.
4. **WiFi** menu: **Scan**, pick a network, **Hubungkan** (Connect). 2.4 GHz only.
5. **Sertifikat** menu: upload `root.pem`, `certificate.pem.crt`, `private.pem.key`.
6. **MQTT** menu: fill in the fields below, then **Simpan Setting** (Save).

| Field | Example |
|---|---|
| Host | `mqtt.example.com` |
| Port | `8883` |
| Client ID | `esp32-01` (same as the certificate CN) |
| Mode TLS | Mutual TLS |
| Subscribe | `esp32-01/commands` |
| Publish | `esp32-01/data` |
| Aktifkan MQTT (Enable) | checked |

The Dashboard should show the broker as **Terhubung** (Connected).

## Usernames and passwords

| Login | Default | Where to change |
|---|---|---|
| Web | `admin` / `admin1234` | **Update** menu, **Password Web** card (password only) |
| WiFi AP `ESP32-MQTT-TLS` | `esp32setup` | Code: `components/wifi_app/wifi_app.h`, then rebuild |
| MQTT broker (optional) | empty | **MQTT** menu, Username and Password fields |

![Change the web password](docs/images/06-update.png)

- A new web password must be 8 to 63 characters. The browser asks you to log in again.
- With mutual TLS, leave the MQTT username and password empty.
- Forgot the web password: `idf.py -p PORT erase-flash flash` (erases all settings).

### Changing the default login in code
Username, in `components/http_server/web_auth.c` line 12:

    #define WEB_USER "admin"

Default password, in `components/app_nvs/app_nvs.h` line 13:

    #define APP_WEB_PASS_DEFAULT "admin1234"   /* ganti sebelum dipakai di lapangan */

Change the value inside the quotes, then run `idf.py -p PORT flash`.

- The username changes as soon as you flash.
- The default password applies only if the password was never changed from the web. If it
  was, the password stored on the device still applies. To go back to the default:
  `idf.py -p PORT erase-flash flash` (WiFi, certificates, and MQTT settings are erased too).

## Files to upload
Three files go into the **Sertifikat** menu, taken from `clients/esp32-01` on the server:

![The three files to upload](docs/images/09-file-sertifikat.png)

| File | Upload to card |
|---|---|
| `root.pem` | Root CA |
| `certificate.pem.crt` | Sertifikat Device (device certificate) |
| `private.pem.key` | Private Key (secret: do not share or commit) |

Windows hides the `.crt` extension, so `certificate.pem.crt` shows up as `certificate.pem`
with a certificate icon.

## Troubleshooting

| Symptom | Cause and fix |
|---|---|
| `app partition is too small`, `Part 'factory'` | `partitions.csv` is not used. Check `sdkconfig.defaults`, delete `sdkconfig` and `build/`. |
| `does not fit in configured flash size 2MB` | Set flash size to 4 MB (`idf.py menuconfig`, Serial flasher config). |
| Web changes not visible or a button does nothing | Web files are embedded in the firmware: rebuild, flash, then hard refresh (Ctrl+F5). |
| WiFi will not connect | Check the monitor: `Terputus, reason N`. 15/204 password, 201 SSID not found, 210/211 security type. |
| `Gagal publish: MQTT belum terhubung` | Not connected to the broker. See **Status MQTT** on the Dashboard. |

| Status MQTT | Meaning | What to check |
|---|---|---|
| Dimatikan | Disabled | Check **Aktifkan MQTT**, save |
| Host belum diisi | Host is empty | MQTT menu |
| Sertifikat belum lengkap | Certificates incomplete | Sertifikat menu must show 3 / 3 |
| Ditolak broker | Refused by broker | Username, password, ACL |
| Gagal konek | Connection failed | Host, port, firewall, certificates; the monitor prints `tls=... stack=... sock=...` |
| Terputus, mencoba lagi | Disconnected, retrying | Reconnects automatically |

## Reset
- **WiFi:** hold the push button (GPIO2 to GND) for 3 seconds. Only WiFi is erased.
- **All settings** (including web password and certificates): `idf.py -p PORT erase-flash flash`

## Project layout
    main/                       start-up order
    components/app_nvs/         settings in NVS (WiFi, MQTT, web password)
    components/wifi_app/        AP + STA, scan, reconnect
    components/wifi_reset_btn/  WiFi reset button
    components/cert_store/      stores and validates PEM
    components/mqtt_app/        MQTT TLS client
    components/http_server/     web server and API
    web/                        pages, CSS, JS (embedded in the firmware)
    docs/                       PRD and server guide (in Indonesian)

## Test status (26 December 2026)
- **Working on an ESP32-C6 board:** build, web login, WiFi connection, certificate upload,
  mutual TLS to Mosquitto, publish and subscribe in both directions.
- **Not tested yet:** OTA, reset button, CA + username/password mode.

## Security
- The web interface uses HTTP. Upload the private key over the `ESP32-MQTT-TLS` AP, not a
  shared network.
- NVS is not encrypted: whoever holds the board can read the private key from flash.
- Change the AP password in `components/wifi_app/wifi_app.h` before field use.
- Do not commit `.pem`, `.key`, or `.crt` files (already in `.gitignore`).