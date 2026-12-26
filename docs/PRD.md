# PRD: esp32-mqtt-tls

## Tujuan
Firmware ESP32-C6 sebagai client MQTT TLS yang seluruh settingnya diatur lewat web,
dengan upload sertifikat seperti Teltonika Configurator.

## Target
ESP32-C6, flash 4 MB, ESP-IDF 5.4.1.

## Fitur
1. WiFi AP + STA: scan, konek, lupakan. Kredensial baru disimpan hanya jika berhasil.
2. Upload, cek, dan hapus Root CA, sertifikat device, private key (PEM).
3. Setting broker: host, port, client ID, mode TLS, username/password.
4. Topik subscribe dan publish, masing-masing maksimal 8 (QoS 1).
5. Tes publish dan 10 pesan masuk terakhir.
6. Status perangkat, OTA, restart, ganti password web.
7. Tombol GPIO2 ditahan 3 detik: hapus WiFi tersimpan lalu restart.

## Di luar cakupan
Kontrol GPIO output, sensor, protokol selain MQTT, HTTPS untuk web.

## Status (v0.1.0, 26 Desember 2026)
| Item | Status |
|---|---|
| Build ESP32-C6 | Lolos |
| WiFi, login web, upload sertifikat | Lolos di board |
| Mutual TLS, publish dan subscribe | Lolos di board |
| OTA | Belum diuji |
| Tombol reset WiFi | Belum diuji |
| Mode CA + username/password | Belum diuji |

## Rencana berikutnya (belum diputuskan)
- Data apa yang dikirim otomatis, dari sensor apa, dan intervalnya.
- Perintah dari topik `commands` yang harus dijalankan perangkat.

## Batasan yang diketahui
- Setelah firmware web berubah, browser mungkin perlu hard refresh.
- Payload masuk lebih dari 512 byte dipotong di tampilan web.

## Data di NVS
| Namespace | Isi |
|---|---|
| wifi | ssid, pass |
| mqtt | cfg (struct app_mqtt_config_t) |
| certs | ca, cert, key |
| web | pass |

## API (semua butuh login, selain GET butuh header X-Requested-With)
| Method | URI | Fungsi |
|---|---|---|
| GET | /api/status | Status perangkat |
| GET, POST | /api/mqtt | Baca dan simpan setting |
| POST | /api/mqtt/publish | Tes publish |
| GET | /api/mqtt/messages | Pesan masuk |
| GET | /api/cert | Status sertifikat |
| POST, DELETE | /api/cert/{ca,cert,key} | Upload dan hapus |
| GET | /wifiScan.json, /wifiScanResult.json | Scan |
| POST | /wifiConnect.json | Konek |
| DELETE | /wifiDisconnect.json | Lupakan |
| GET | /wifiConnectStatus, /wifiConnectInfo.json | Status WiFi |
| POST | /OTAupdate | Upload firmware (.bin mentah) |
| POST | /api/system/restart, /api/system/password | Restart, ganti password |