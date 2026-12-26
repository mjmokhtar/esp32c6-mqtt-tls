# Panduan Server (Mosquitto, mutual TLS)

Ganti `mqtt.example.com` dengan domain broker dan `<IP_VPS>` dengan IP server.
Semua perintah dijalankan sebagai root di server, kecuali disebut lain.
Kalau CA dan broker sudah ada, langsung ke bagian 3.

## 1. CA dan sertifikat broker
    mkdir -p /root/mqtt-ca/clients && cd /root/mqtt-ca
    openssl genrsa -out ca.key 4096
    openssl req -x509 -new -key ca.key -sha256 -days 3650 -subj "/CN=My MQTT CA" -out ca.crt
    openssl genrsa -out server.key 2048
    openssl req -new -key server.key -subj "/CN=mqtt.example.com" -out server.csr
    openssl x509 -req -in server.csr -CA ca.crt -CAkey ca.key -CAcreateserial \
      -days 1825 -sha256 -out server.crt \
      -extfile <(printf "subjectAltName=DNS:mqtt.example.com\nextendedKeyUsage=serverAuth")
    mkdir -p /etc/mosquitto/certs
    cp ca.crt server.crt server.key /etc/mosquitto/certs/
    chown mosquitto: /etc/mosquitto/certs/server.key
    chmod 600 ca.key /etc/mosquitto/certs/server.key

`ca.key` jangan pernah disalin ke perangkat atau repo.

## 2. Konfigurasi broker
`/etc/mosquitto/conf.d/tls.conf` (jangan menduplikasi setting yang sudah ada):

    listener 8883
    cafile /etc/mosquitto/certs/ca.crt
    certfile /etc/mosquitto/certs/server.crt
    keyfile /etc/mosquitto/certs/server.key
    require_certificate true
    use_identity_as_username true
    acl_file /etc/mosquitto/acl

Buka port 8883 di firewall server dan panel hosting.

## 3. Sertifikat client
Satu sertifikat per identitas. CN menjadi username di broker.

    make_client() {
      mkdir -p /root/mqtt-ca/clients/$1 && cd /root/mqtt-ca/clients/$1 || return
      [ -f certificate.pem.crt ] && { echo "$1 sudah ada"; return; }
      openssl genrsa -traditional -out private.pem.key 2048
      openssl req -new -key private.pem.key -subj "/CN=$1" -out client.csr
      openssl x509 -req -in client.csr -CA ../../ca.crt -CAkey ../../ca.key -CAcreateserial \
        -days 1825 -sha256 -out certificate.pem.crt \
        -extfile <(printf "extendedKeyUsage=clientAuth")
      cp ../../ca.crt root.pem
      openssl verify -CAfile root.pem certificate.pem.crt
    }
    make_client esp32-01     # perangkat
    make_client server-app   # aplikasi server / alat tes

Ambil file perangkat (jalankan di laptop):

    scp root@<IP_VPS>:/root/mqtt-ca/clients/esp32-01/{root.pem,certificate.pem.crt,private.pem.key} .

## 4. Izin topik
`/etc/mosquitto/acl`:

    # berlaku untuk semua perangkat, %u = CN sertifikat
    pattern write %u/data
    pattern read %u/commands

    user server-app
    topic read esp32-01/data
    topic write esp32-01/commands

Terapkan (semua client terputus sebentar lalu konek lagi):

    systemctl restart mosquitto
    systemctl is-active mosquitto

## 5. Tes dua arah
    cd /root/mqtt-ca/clients/server-app
    TLS="-h mqtt.example.com -p 8883 --cafile root.pem --cert certificate.pem.crt --key private.pem.key"
    mosquitto_sub $TLS -t 'esp32-01/#' -v

Klik **Kirim** di menu MQTT: pesan muncul di terminal. Lalu `Ctrl+C`:

    mosquitto_pub $TLS -t esp32-01/commands -m '{"CMD":"halo"}'

Pesan harus muncul di **Pesan Masuk** di web.

## 6. Log
    tail -f /var/log/mosquitto/mosquitto.log

`New client connected ... as esp32-01 (... u'esp32-01')` berarti TLS dan identitas benar.

## Menambah perangkat
`make_client esp32-02`, tambahkan dua baris `topic` untuk `esp32-02` di `user server-app`,
restart, lalu isi Client ID dan topik `esp32-02/...` di web perangkat.