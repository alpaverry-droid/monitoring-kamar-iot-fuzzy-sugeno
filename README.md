# Manajemen Kondisi Ruang Tidur Menggunakan Indikator Kualitas Tidur Berbasis IoT dan Logika Fuzzy

Kode program lengkap untuk skripsi **"Manajemen Kondisi Ruang Tidur Menggunakan Indikator Kualitas Tidur Berbasis IoT dan Logika Fuzzy"**.

- Penulis: Alpara Verriyanta (NIM 2308561018)
- Program Studi Informatika, FMIPA, Universitas Udayana

Sistem memantau suhu, kelembaban, dan intensitas cahaya ruang tidur, menghitung **Indikator Kualitas Tidur (IKT)** dengan logika fuzzy Sugeno orde nol (18 aturan), mengendalikan kipas dan lampu (simulasi), serta menampilkan hasilnya pada layar OLED, website, dan Telegram Bot.

## Isi repositori

| Folder / berkas | Isi |
|---|---|
| `firmware/monitoring_kamar_esp32/monitoring_kamar_esp32.ino` | Firmware ESP32 (Arduino IDE, C++): pembacaan sensor, fuzzy Sugeno, kendali relay, OLED, Firebase, dan Telegram Bot |
| `website/index.html` | Website monitoring (HTML, CSS, JavaScript) yang membaca data dari Firebase Realtime Database |
| `pembanding/algoritma_pembanding_fuzzy_sugeno.py` | Algoritma pembanding (Python) untuk uji akurasi IKT dan validasi 18 aturan |

## Perangkat keras

| Komponen | Sambungan pada ESP32 |
|---|---|
| Sensor suhu dan kelembaban DHT22 | GPIO4 |
| Sensor cahaya BH1750 | I2C: GPIO21 (SDA), GPIO22 (SCL) |
| Layar OLED SSD1306 128 x 64 (alamat 0x3C) | I2C terpisah: GPIO18 (SDA), GPIO19 (SCL) |
| Relay 2 kanal, kipas (IN1) | GPIO27 |
| Relay 2 kanal, lampu (IN2) | GPIO25 |

Kendali kipas dan lampu pada penelitian ini bersifat simulasi (kipas mini DC 5 V dan lampu LED).

## Logika sistem singkat

- IKT = Σ(w · z) / Σw, dengan w = μ suhu × μ kelembaban × μ cahaya untuk setiap dari 18 aturan.
- Kategori: IKT ≤ 40 Tidak Nyaman, 41-70 Cukup Nyaman, > 70 Nyaman.
- Kipas menyala saat suhu ≥ 22 °C dan mati saat suhu ≤ 21 °C (hysteresis). Lampu menyala saat cahaya ≤ 10 lux.
- Mode sistem: OTOMATIS, MANUAL, dan OFF (diatur lewat Telegram).
- Perintah Telegram: `/start`, `/help`, `/status`, `/auto`, `/manual`, `/off`, `/fan on`, `/fan off`, `/lamp on`, `/lamp off`.

## Cara memakai

### 1. Firmware ESP32

1. Pasang pustaka berikut melalui Library Manager Arduino IDE: `UniversalTelegramBot`, `ArduinoJson`, `DHT sensor library`, `BH1750`, `Adafruit GFX Library`, dan `Adafruit SSD1306`. Pasang juga dukungan board ESP32.
2. Buka `firmware/monitoring_kamar_esp32/monitoring_kamar_esp32.ino`.
3. Ganti seluruh nilai bertanda kurung sudut dengan nilai milik Anda:

   | Placeholder | Keterangan |
   |---|---|
   | `<NAMA_WIFI>` dan `<PASSWORD_WIFI>` | Nama dan kata sandi Wi-Fi |
   | `<TOKEN_BOT_TELEGRAM>` | Token bot dari BotFather |
   | `<CHAT_ID_TELEGRAM>` | ID obrolan Telegram yang boleh mengirim perintah |
   | `<API_KEY_FIREBASE>` | Web API Key proyek Firebase |
   | `<PROJECT_ID>` dan `<REGION>` | ID proyek dan lokasi Realtime Database |

4. Pilih board ESP32 DevKit V1, lalu unggah program.

### 2. Website

1. Buka `website/index.html` dan ganti nilai pada `firebaseConfig` (apiKey, authDomain, databaseURL, projectId, storageBucket, messagingSenderId, appId, measurementId) dengan konfigurasi aplikasi web dari proyek Firebase Anda.
2. Di Firebase, aktifkan **Authentication** dengan metode **Anonymous** dan buat **Realtime Database**.
3. Buka berkas `index.html` pada peramban, atau unggah ke layanan hosting statis.

### 3. Algoritma pembanding

```bash
python3 pembanding/algoritma_pembanding_fuzzy_sugeno.py
```

Program mencetak ukuran akurasi IKT (selisih maksimum, MAE, RMSE, MAPE, akurasi nilai, dan akurasi kategori) pada 18 data uji, lalu memvalidasi 18 aturan dengan masukan terkontrol.

## Catatan keamanan

Nilai rahasia (sandi Wi-Fi, token bot Telegram, ID obrolan, API key, dan konfigurasi Firebase) **tidak disertakan** dan diganti placeholder. Jangan mengunggah nilai asli ke repositori publik. Bila token atau kunci pernah terlanjur dibagikan, buat ulang melalui BotFather dan Firebase Console.
