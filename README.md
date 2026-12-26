# esp32-mqtt-tls

**Bahasa Indonesia** | [English](README.en.md)

Firmware ESP32-C6 sebagai client MQTT TLS. WiFi, broker, topik, dan sertifikat diatur
seluruhnya lewat web, tanpa mengubah kode.

## Fitur
- WiFi AP + STA: scan, konek, lupakan
- Upload Root CA, sertifikat device, dan private key (PEM) lewat web
- MQTT TLS: mutual TLS, atau CA + username/password
- Maksimal 8 topik subscribe dan 8 topik publish (QoS 1)
- Tes publish dan 10 pesan masuk terakhir
- Status perangkat, update firmware (OTA), restart, ganti password web
- Tombol reset WiFi

## Tampilan web

### Dashboard
Ringkasan WiFi, broker, sertifikat, dan info perangkat. Kalau semua beres: 5 dari 5.

![Dashboard](docs/images/01-dashboard.png)

### WiFi
Scan, hubungkan, dan lihat koneksi saat ini.

![WiFi](docs/images/02-wifi.png)

### MQTT: setting broker dan topik
Host, port, client ID, mode TLS, topik subscribe dan publish.

![MQTT: setting broker dan topik](docs/images/03-mqtt-setting.png)

### MQTT: tes publish dan pesan masuk
Kirim pesan uji dan lihat pesan dari topik yang di-subscribe.

![MQTT: tes publish dan pesan masuk](docs/images/04-mqtt-tes.png)

### Sertifikat
Upload atau hapus tiga file PEM.

![Sertifikat](docs/images/05-sertifikat.png)

### Update
OTA, ganti password web, restart.

![Update](docs/images/06-update.png)

## Hasil tes pub dan sub

### Sisi ESP32 (web)
Kiri: pesan yang di-publish ESP32 ke `esp32-01/data`. Kanan: pesan dari server yang
diterima di `esp32-01/commands`.

![Pub dan sub di ESP32](docs/images/08-esp32-pubsub.png)

### Sisi server
Di server, memakai sertifikat `server-app` (setup lengkap di `docs/SERVER.md`):

    cd /root/mqtt-ca/clients/server-app
    TLS="-h mqtt.example.com -p 8883 --cafile root.pem --cert certificate.pem.crt --key private.pem.key"

**ESP32 ke server** (subscribe, lalu klik Kirim di web):

    mosquitto_sub $TLS -t 'esp32-01/#' -v
    esp32-01/data {"status":"ok"}
    esp32-01/data {"status":"woiiii"}

**Server ke ESP32** (tekan Ctrl+C dulu, pesan muncul di Pesan Masuk):

    mosquitto_pub $TLS -t esp32-01/commands -m '{"CMD":"halo"}'

![Pub dan sub di server](docs/images/07-server-pubsub.png)

## Kebutuhan
- ESP32-C6, flash 4 MB
- ESP-IDF 5.4.1
- Broker MQTT TLS (lihat `docs/SERVER.md`)
- Opsional: push button di GPIO2 ke GND

## Build dan flash
    idf.py set-target esp32c6
    idf.py build
    idf.py -p PORT flash monitor

`sdkconfig.defaults` wajib ada di root proyek. Isinya:

    CONFIG_IDF_TARGET="esp32c6"
    CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y
    CONFIG_PARTITION_TABLE_CUSTOM=y
    CONFIG_PARTITION_TABLE_CUSTOM_FILENAME="partitions.csv"
    CONFIG_HTTPD_MAX_REQ_HDR_LEN=1024

Kalau file ini diubah, hapus `sdkconfig` dan `build/` lalu build ulang.

## Pertama kali dipakai
1. Sambungkan HP atau laptop ke WiFi `ESP32-MQTT-TLS` (password `esp32setup`).
2. Buka `http://192.168.4.1`. Browser memunculkan kotak login: username `admin`,
   password `admin1234`.
3. Menu **Update**, kartu **Password Web**: isi password baru, klik **Ganti Password**.
4. Menu **WiFi**: Scan, pilih jaringan, **Hubungkan** (hanya 2,4 GHz).
5. Menu **Sertifikat**: upload `root.pem`, `certificate.pem.crt`, `private.pem.key`.
6. Menu **MQTT**: isi tabel di bawah, lalu **Simpan Setting**.

| Field | Contoh |
|---|---|
| Host | `mqtt.example.com` |
| Port | `8883` |
| Client ID | `esp32-01` (samakan dengan CN sertifikat) |
| Mode TLS | Mutual TLS |
| Subscribe | `esp32-01/commands` |
| Publish | `esp32-01/data` |
| Aktifkan MQTT | dicentang |

Dashboard harus menunjukkan broker **Terhubung**.

## Username dan password

| Login | Bawaan | Diganti di |
|---|---|---|
| Web | `admin` / `admin1234` | Menu **Update**, kartu **Password Web** (hanya password) |
| WiFi AP `ESP32-MQTT-TLS` | `esp32setup` | Kode: `components/wifi_app/wifi_app.h`, lalu build ulang |
| Broker MQTT (opsional) | kosong | Menu **MQTT**, kolom Username dan Password |

![Ganti password web](docs/images/06-update.png)

- Password web baru 8 sampai 63 karakter. Sesudah diganti, browser meminta login lagi.
- Dengan Mutual TLS, username dan password MQTT dibiarkan kosong.
- Lupa password web: `idf.py -p PORT erase-flash flash` (semua setting ikut terhapus).

### Mengubah login bawaan di kode
Username, di `components/http_server/web_auth.c` baris 12:

    #define WEB_USER "admin"

Password bawaan, di `components/app_nvs/app_nvs.h` baris 13:

    #define APP_WEB_PASS_DEFAULT "admin1234"   /* ganti sebelum dipakai di lapangan */

Ubah nilai di dalam tanda kutip, lalu `idf.py -p PORT flash`.

- Username langsung berubah sesudah flash.
- Password bawaan hanya berlaku kalau password belum pernah diganti lewat web. Kalau sudah,
  yang dipakai tetap password yang tersimpan di perangkat. Untuk kembali ke bawaan:
  `idf.py -p PORT erase-flash flash` (WiFi, sertifikat, dan setting MQTT ikut terhapus).

## File yang di-upload
Tiga file di menu **Sertifikat**, diambil dari `clients/esp32-01` di server:

![Tiga file yang di-upload](docs/images/09-file-sertifikat.png)

| File | Upload di kartu |
|---|---|
| `root.pem` | Root CA |
| `certificate.pem.crt` | Sertifikat Device |
| `private.pem.key` | Private Key (rahasia, jangan dibagikan atau di-commit) |

Windows menyembunyikan ekstensi `.crt`, jadi `certificate.pem.crt` tampil sebagai
`certificate.pem` dengan ikon sertifikat.

## Troubleshooting

| Gejala | Penyebab dan solusi |
|---|---|
| `app partition is too small`, `Part 'factory'` | `partitions.csv` tidak terpakai. Cek `sdkconfig.defaults`, hapus `sdkconfig` dan `build/`. |
| `does not fit in configured flash size 2MB` | Set Flash size ke 4 MB (`idf.py menuconfig`, Serial flasher config). |
| Perubahan web tidak terlihat atau tombol tidak berfungsi | File web tertanam di firmware: build dan flash ulang, lalu hard refresh (Ctrl+F5). |
| WiFi gagal konek | Cek monitor: `Terputus, reason N`. 15/204 password, 201 SSID tidak ketemu, 210/211 jenis keamanan. |
| `Gagal publish: MQTT belum terhubung` | Broker belum tersambung. Lihat **Status MQTT** di Dashboard. |

| Status MQTT | Yang dicek |
|---|---|
| Dimatikan | Centang Aktifkan MQTT, Simpan |
| Host belum diisi | Menu MQTT |
| Sertifikat belum lengkap | Menu Sertifikat harus 3 / 3 |
| Ditolak broker | Username, password, ACL |
| Gagal konek | Host, port, firewall, sertifikat; monitor mencetak `tls=... stack=... sock=...` |
| Terputus, mencoba lagi | Koneksi putus, tersambung ulang otomatis |

## Reset
- **WiFi:** tahan push button GPIO2 ke GND selama 3 detik. Hanya WiFi yang dihapus.
- **Semua setting** (termasuk password web dan sertifikat): `idf.py -p PORT erase-flash flash`

## Struktur
    main/                    urutan start
    components/app_nvs/      setting di NVS (WiFi, MQTT, password web)
    components/wifi_app/     AP + STA, scan, reconnect
    components/wifi_reset_btn/  tombol reset WiFi
    components/cert_store/   simpan dan validasi PEM
    components/mqtt_app/     client MQTT TLS
    components/http_server/  server web dan API
    web/                     halaman, CSS, JS (tertanam ke firmware)
    docs/                    PRD dan panduan server

## Status pengujian (26 Desember 2026)
- **Sudah jalan di board ESP32-C6:** build, login web, konek WiFi, upload sertifikat,
  mutual TLS ke Mosquitto, publish dan subscribe dua arah.
- **Belum diuji:** OTA, tombol reset, mode CA + username/password.

## Keamanan
- Web memakai HTTP. Upload private key lewat AP `ESP32-MQTT-TLS`, bukan jaringan bersama.
- NVS tidak dienkripsi: yang memegang board bisa membaca private key dari flash.
- Ganti password AP di `components/wifi_app/wifi_app.h` sebelum dipakai di lapangan.
- Jangan commit file `.pem`, `.key`, `.crt` (sudah ada di `.gitignore`).