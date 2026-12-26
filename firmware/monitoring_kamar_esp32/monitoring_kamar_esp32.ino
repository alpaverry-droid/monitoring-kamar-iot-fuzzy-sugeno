
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

#include <Wire.h>
#include <DHT.h>
#include <BH1750.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// =====================================
// 1. WIFI
// =====================================

const char* ssid = "<NAMA_WIFI>";
const char* password = "<PASSWORD_WIFI>";

// =====================================
// 2. TELEGRAM
// =====================================

// Gunakan token baru dari BotFather
#define BOT_TOKEN "<TOKEN_BOT_TELEGRAM>"

#define CHAT_ID "<CHAT_ID_TELEGRAM>"

// =====================================
// 3. FIREBASE REALTIME DATABASE
// =====================================

const char* FIREBASE_API_KEY = "<API_KEY_FIREBASE>";

const char* FIREBASE_DATABASE_URL =
  "https://<PROJECT_ID>-default-rtdb.<REGION>.firebasedatabase.app";

WiFiClientSecure firebaseClient;

String firebaseIdToken = "";
String firebaseRefreshToken = "";

unsigned long firebaseTokenExpiry = 0;
unsigned long waktuFirebase = 0;

const unsigned long INTERVAL_FIREBASE = 3000;

WiFiClientSecure secured_client;

UniversalTelegramBot bot(BOT_TOKEN, secured_client);

// =====================================
// 4. SENSOR DHT22
// =====================================

#define DHTPIN 4
#define DHTTYPE DHT22

DHT dht(DHTPIN, DHTTYPE);

// =====================================
// 5. SENSOR BH1750
// =====================================

BH1750 lightMeter;

// =====================================
// 6. OLED DISPLAY
// =====================================

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

TwoWire I2C_OLED = TwoWire(1);

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &I2C_OLED,
  OLED_RESET
);

bool oledReady = false;

// =====================================
// 7. RELAY
// =====================================

#define RELAY_IN1 27
#define RELAY_IN2 25

#define RELAY_ON HIGH
#define RELAY_OFF LOW

bool statusKipas = false;
bool statusLampu = false;

// =====================================
// 8. MODE SISTEM
// =====================================

enum SystemMode {
  MODE_AUTO,
  MODE_MANUAL,
  MODE_OFF
};

SystemMode modeSistem = MODE_AUTO;

// =====================================
// 9. BATAS SENSOR
// =====================================

const float BATAS_SUHU_NYALA = 22.0;
const float BATAS_SUHU_MATI = 21.0;

const float BATAS_CAHAYA = 10.0;

// =====================================
// 10. DATA SENSOR
// =====================================

float suhu = NAN;
float kelembaban = NAN;
float cahaya = NAN;

bool suhuValid = false;
bool cahayaValid = false;

// HASIL FUZZY SUGENO (IKT)

float indeksKenyamanan = NAN;
String kategoriKenyamanan = "DATA TIDAK VALID";
bool iktValid = false;

// =====================================
// 11. TIMER
// =====================================

unsigned long waktuSensor = 0;
unsigned long waktuTelegram = 0;
unsigned long waktuOLED = 0;
unsigned long waktuWiFi = 0;

const unsigned long INTERVAL_SENSOR = 5000;
const unsigned long INTERVAL_TELEGRAM = 1000;
const unsigned long INTERVAL_OLED = 1000;
const unsigned long INTERVAL_WIFI = 10000;

// =====================================
// 12. KONTROL RELAY
// =====================================

void kontrolRelay() {

  digitalWrite(
    RELAY_IN1,
    statusKipas ? RELAY_ON : RELAY_OFF
  );

  digitalWrite(
    RELAY_IN2,
    statusLampu ? RELAY_ON : RELAY_OFF
  );
}

// =====================================
// 13. KONEKSI WIFI
// =====================================

void koneksiWiFi() {

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.print("Menghubungkan WiFi");

  unsigned long mulai = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - mulai < 20000
  ) {

    delay(500);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WiFi berhasil terhubung!");

    Serial.print("IP ESP32: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("WiFi belum terhubung.");

  }
}

// =====================================
// 13A. FUNGSI KEANGGOTAAN FUZZY
// =====================================

float bahuKiri(float x, float batasAtas, float batasTurun) {

  if (x <= batasAtas) return 1.0;
  if (x >= batasTurun) return 0.0;

  return (batasTurun - x) / (batasTurun - batasAtas);
}

float bahuKanan(float x, float batasNaik, float batasAtas) {

  if (x <= batasNaik) return 0.0;
  if (x >= batasAtas) return 1.0;

  return (x - batasNaik) / (batasAtas - batasNaik);
}

float segitiga(float x, float a, float b, float c) {

  if (x <= a || x >= c) return 0.0;
  if (x == b) return 1.0;

  if (x < b) {
    return (x - a) / (b - a);
  }

  return (c - x) / (c - b);
}

// =====================================
// 13B. PERHITUNGAN INDEKS KENYAMANAN
// =====================================

bool hitungIKT() {

  if (!suhuValid || !cahayaValid || isnan(kelembaban)) {

    indeksKenyamanan = NAN;
    kategoriKenyamanan = "DATA TIDAK VALID";
    iktValid = false;

    return false;
  }

  // SUHU
  // Dingin 15-20
  // Nyaman 17-24
  // Panas 21-35

  float suhuDingin = bahuKiri(suhu, 15.0, 20.0);
  float suhuNyaman = segitiga(suhu, 17.0, 20.0, 24.0);
  float suhuPanas = bahuKanan(suhu, 21.0, 35.0);

  // KELEMBABAN
  // Kering 20-50
  // Ideal 40-65
  // Lembab 55-90

  float lembabKering = bahuKiri(kelembaban, 20.0, 50.0);
  float lembabIdeal = segitiga(kelembaban, 40.0, 50.0, 65.0);
  float lembabLembab = bahuKanan(kelembaban, 55.0, 90.0);

  // CAHAYA
  // Redup 0-15 lux
  // Terang 8-100 lux

  float cahayaRedup = bahuKiri(cahaya, 0.0, 15.0);
  float cahayaTerang = bahuKanan(cahaya, 8.0, 100.0);

  // URUTAN INDEKS SUHU:
  // Nyaman, Panas, Dingin

  float mfSuhu[3] = {
    suhuNyaman,
    suhuPanas,
    suhuDingin
  };

  // URUTAN INDEKS KELEMBABAN:
  // Ideal, Kering, Lembab

  float mfKelembaban[3] = {
    lembabIdeal,
    lembabKering,
    lembabLembab
  };

  // URUTAN INDEKS CAHAYA:
  // Redup, Terang

  float mfCahaya[2] = {
    cahayaRedup,
    cahayaTerang
  };

  // KONSTANTA OUTPUT TABEL 3.3
  // [SUHU][KELEMBABAN][CAHAYA]

  const float outputRule[3][3][2] = {

    {{90, 70}, {72, 55}, {65, 45}},

    {{62, 42}, {50, 30}, {35, 15}},

    {{68, 50}, {55, 38}, {48, 25}}

  };

  float totalBobot = 0.0;
  float totalHasil = 0.0;

  // OPERATOR AND MENGGUNAKAN PERKALIAN

  for (int i = 0; i < 3; i++) {

    for (int j = 0; j < 3; j++) {

      for (int k = 0; k < 2; k++) {

        float bobot =
          mfSuhu[i] *
          mfKelembaban[j] *
          mfCahaya[k];

        totalBobot += bobot;

        totalHasil +=
          bobot * outputRule[i][j][k];
      }
    }
  }

  if (totalBobot <= 0.0) {

    indeksKenyamanan = NAN;
    kategoriKenyamanan = "DATA TIDAK VALID";
    iktValid = false;

    return false;
  }

  indeksKenyamanan = constrain(
    totalHasil / totalBobot,
    0.0,
    100.0
  );

  // KATEGORI KENYAMANAN

  if (indeksKenyamanan <= 40.0) {

    kategoriKenyamanan = "Tidak Nyaman";

  } else if (indeksKenyamanan <= 70.0) {

    kategoriKenyamanan = "Cukup Nyaman";

  } else {

    kategoriKenyamanan = "Nyaman";
  }

  iktValid = true;

  return true;
}

// =====================================
// 14. MEMBACA SENSOR
// =====================================

void bacaSensor() {

  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (!isnan(t) && !isnan(h)) {

    suhu = t;
    kelembaban = h;

    suhuValid = true;

  } else {

    suhuValid = false;
  }

  float l = lightMeter.readLightLevel();

  if (!isnan(l) && l >= 0) {

    cahaya = l;
    cahayaValid = true;

  } else {

    cahayaValid = false;
  }

  hitungIKT();

  Serial.println();
  Serial.println("========== DATA SENSOR ==========");

  Serial.print("Suhu: ");

  if (suhuValid) {

    Serial.print(suhu, 1);
    Serial.println(" C");

  } else {

    Serial.println("ERROR");
  }

  Serial.print("Kelembaban: ");

  if (suhuValid) {

    Serial.print(kelembaban, 1);
    Serial.println(" %");

  } else {

    Serial.println("ERROR");
  }

  Serial.print("Cahaya: ");

  if (cahayaValid) {

    Serial.print(cahaya, 1);
    Serial.println(" Lux");

  } else {

    Serial.println("ERROR");
  }

  Serial.print("Indeks Kenyamanan (IKT): ");

  if (iktValid) {

    Serial.print(indeksKenyamanan, 2);
    Serial.print(" - ");
    Serial.println(kategoriKenyamanan);

  } else {

    Serial.println("DATA TIDAK VALID");
  }

  Serial.println("=================================");
}

// =====================================
// 15. MODE OTOMATIS + HYSTERESIS
// =====================================

void jalankanOtomatis() {

  // KONTROL KIPAS DENGAN HYSTERESIS
  //
  // Suhu >= 22 C : Kipas ON
  // Suhu <= 21 C : Kipas OFF
  // Suhu > 21 dan < 22 C : Status tetap

  if (suhuValid) {

    if (suhu >= BATAS_SUHU_NYALA) {

      statusKipas = true;

    } else if (suhu <= BATAS_SUHU_MATI) {

      statusKipas = false;
    }

  } else {

    statusKipas = false;
  }

  // KONTROL LAMPU

  if (cahayaValid) {

    statusLampu = (cahaya <= BATAS_CAHAYA);

  } else {

    statusLampu = false;
  }

  kontrolRelay();
}

// =====================================
// 16. NAMA MODE
// =====================================

String namaMode() {

  if (modeSistem == MODE_AUTO) {

    return "OTOMATIS";
  }

  if (modeSistem == MODE_MANUAL) {

    return "MANUAL";
  }

  return "OFF";
}

// =====================================
// 17. STATUS SISTEM
// =====================================

String statusSistem() {

  String pesan = "";

  pesan += "MONITORING KAMAR ESP32\n";
  pesan += "========================\n";

  pesan += "Mode: " + namaMode() + "\n";

  pesan += "Suhu: ";

  if (suhuValid) {

    pesan += String(suhu, 1) + " C\n";

  } else {

    pesan += "ERROR\n";
  }

  pesan += "Kelembaban: ";

  if (suhuValid) {

    pesan += String(kelembaban, 1) + " %\n";

  } else {

    pesan += "ERROR\n";
  }

  pesan += "Cahaya: ";

  if (cahayaValid) {

    pesan += String(cahaya, 1) + " Lux\n";

  } else {

    pesan += "ERROR\n";
  }

  pesan += "IKT: ";

  if (iktValid) {

    pesan +=
      String(indeksKenyamanan, 2) +
      " - " +
      kategoriKenyamanan +
      "\n";

  } else {

    pesan += "DATA TIDAK VALID\n";
  }

  pesan += "\nKipas: ";
  pesan += statusKipas ? "ON\n" : "OFF\n";

  pesan += "Lampu: ";
  pesan += statusLampu ? "ON\n" : "OFF\n";

  pesan += "WiFi: ";

  pesan +=
    WiFi.status() == WL_CONNECTED
    ? "TERHUBUNG\n"
    : "TERPUTUS\n";

  return pesan;
}

// =====================================
// 18. KIRIM PESAN TELEGRAM
// =====================================

void kirimPesan(String pesan) {

  if (WiFi.status() == WL_CONNECTED) {

    bot.sendMessage(
      CHAT_ID,
      pesan,
      ""
    );
  }
}

// =====================================
// 19. PROSES PERINTAH TELEGRAM
// =====================================

void prosesTelegram(int jumlahPesan) {

  for (int i = 0; i < jumlahPesan; i++) {

    String chat_id = bot.messages[i].chat_id;
    String perintah = bot.messages[i].text;

    perintah.trim();
    perintah.toLowerCase();

    if (chat_id != CHAT_ID) {

      bot.sendMessage(
        chat_id,
        "Akses ditolak.",
        ""
      );

      continue;
    }

    Serial.println("Perintah: " + perintah);

    // START DAN HELP

    if (
      perintah == "/start" ||
      perintah == "/help"
    ) {

      String pesan = "";

      pesan += "MONITORING KAMAR ESP32\n\n";

      pesan += "KONTROL KIPAS:\n";
      pesan += "/fan on\n";
      pesan += "/fan off\n\n";

      pesan += "KONTROL LAMPU:\n";
      pesan += "/lamp on\n";
      pesan += "/lamp off\n\n";

      pesan += "MODE SISTEM:\n";
      pesan += "/auto\n";
      pesan += "/manual\n";
      pesan += "/off\n\n";

      pesan += "INFORMASI:\n";
      pesan += "/status\n";

      kirimPesan(pesan);
    }

    // MODE OTOMATIS

    else if (perintah == "/auto") {

      modeSistem = MODE_AUTO;

      jalankanOtomatis();

      kirimPesan(
        "Mode OTOMATIS aktif.\n\n" +
        statusSistem()
      );
    }

    // MODE MANUAL

    else if (perintah == "/manual") {

      modeSistem = MODE_MANUAL;

      kirimPesan(
        "Mode MANUAL aktif.\n"
        "Silakan kendalikan kipas dan lampu."
      );
    }

    // MODE OFF

    else if (perintah == "/off") {

      modeSistem = MODE_OFF;

      statusKipas = false;
      statusLampu = false;

      kontrolRelay();

      kirimPesan(
        "Mode OFF aktif.\n"
        "Kipas dan lampu sudah dimatikan."
      );
    }

    // KIPAS ON

    else if (perintah == "/fan on") {

      modeSistem = MODE_MANUAL;

      statusKipas = true;

      kontrolRelay();

      kirimPesan(
        "Kipas ON.\n"
        "Kipas berhasil dinyalakan."
      );
    }

    // KIPAS OFF

    else if (perintah == "/fan off") {

      modeSistem = MODE_MANUAL;

      statusKipas = false;

      kontrolRelay();

      kirimPesan(
        "Kipas OFF.\n"
        "Kipas berhasil dimatikan."
      );
    }

    // LAMPU ON

    else if (perintah == "/lamp on") {

      modeSistem = MODE_MANUAL;

      statusLampu = true;

      kontrolRelay();

      kirimPesan(
        "Lampu ON.\n"
        "Lampu berhasil dinyalakan."
      );
    }

    // LAMPU OFF

    else if (perintah == "/lamp off") {

      modeSistem = MODE_MANUAL;

      statusLampu = false;

      kontrolRelay();

      kirimPesan(
        "Lampu OFF.\n"
        "Lampu berhasil dimatikan."
      );
    }

    // STATUS SISTEM

    else if (perintah == "/status") {

      kirimPesan(statusSistem());
    }

    // PERINTAH TIDAK DIKENAL

    else {

      kirimPesan(
        "Perintah tidak dikenali.\n"
        "Ketik /help untuk melihat daftar perintah."
      );
    }
  }
}

// =====================================
// 20. CEK TELEGRAM
// =====================================

void cekTelegram() {

  if (WiFi.status() != WL_CONNECTED) {

    return;
  }

  int jumlahPesan = bot.getUpdates(
    bot.last_message_received + 1
  );

  while (jumlahPesan) {

    prosesTelegram(jumlahPesan);

    jumlahPesan = bot.getUpdates(
      bot.last_message_received + 1
    );
  }
}

// =====================================
// 21. FIREBASE: LOGIN ANONIM
// =====================================

bool firebaseLogin() {

  if (WiFi.status() != WL_CONNECTED) {

    return false;
  }

  HTTPClient http;

  firebaseClient.setInsecure();

  String url =
    String("https://identitytoolkit.googleapis.com/v1/accounts:signUp?key=")
    + FIREBASE_API_KEY;

  http.begin(firebaseClient, url);

  http.addHeader(
    "Content-Type",
    "application/json"
  );

  int httpCode = http.POST(
    "{\"returnSecureToken\":true}"
  );

  String response = http.getString();

  http.end();

  if (httpCode != 200) {

    Serial.print("Firebase login gagal. HTTP: ");
    Serial.println(httpCode);
    Serial.println(response);

    return false;
  }

  StaticJsonDocument<2048> doc;

  DeserializationError error =
    deserializeJson(doc, response);

  if (
    error ||
    !doc["idToken"].is<const char*>()
  ) {

    Serial.println("Gagal membaca token Firebase.");

    return false;
  }

  firebaseIdToken =
    doc["idToken"].as<String>();

  firebaseRefreshToken =
    doc["refreshToken"].as<String>();

  unsigned long expiresIn =
    doc["expiresIn"].as<String>().toInt();

  firebaseTokenExpiry =
    millis() +
    ((expiresIn > 60 ? expiresIn - 60 : expiresIn) * 1000UL);

  Serial.println(
    "Firebase berhasil login (anonymous)."
  );

  return true;
}

// =====================================
// 22. FIREBASE: PERBARUI TOKEN
// =====================================

bool firebaseRefreshAuth() {

  if (WiFi.status() != WL_CONNECTED) {

    return false;
  }

  if (firebaseRefreshToken.length() == 0) {

    return firebaseLogin();
  }

  HTTPClient http;

  firebaseClient.setInsecure();

  String url =
    String("https://securetoken.googleapis.com/v1/token?key=")
    + FIREBASE_API_KEY;

  String body =
    "grant_type=refresh_token&refresh_token=" +
    firebaseRefreshToken;

  http.begin(firebaseClient, url);

  http.addHeader(
    "Content-Type",
    "application/x-www-form-urlencoded"
  );

  int httpCode = http.POST(body);

  String response = http.getString();

  http.end();

  if (httpCode != 200) {

    Serial.print(
      "Refresh token Firebase gagal. HTTP: "
    );

    Serial.println(httpCode);
    Serial.println(response);

    firebaseIdToken = "";

    return firebaseLogin();
  }

  StaticJsonDocument<2048> doc;

  DeserializationError error =
    deserializeJson(doc, response);

  if (
    error ||
    !doc["id_token"].is<const char*>()
  ) {

    Serial.println(
      "Gagal membaca token Firebase yang baru."
    );

    return false;
  }

  firebaseIdToken =
    doc["id_token"].as<String>();

  if (doc["refresh_token"].is<const char*>()) {

    firebaseRefreshToken =
      doc["refresh_token"].as<String>();
  }

  unsigned long expiresIn =
    doc["expires_in"].as<String>().toInt();

  firebaseTokenExpiry =
    millis() +
    ((expiresIn > 60 ? expiresIn - 60 : expiresIn) * 1000UL);

  Serial.println(
    "Token Firebase berhasil diperbarui."
  );

  return true;
}

// =====================================
// 23. FIREBASE: MEMASTIKAN TOKEN AKTIF
// =====================================

bool firebasePastikanLogin() {

  if (firebaseIdToken.length() == 0) {

    return firebaseLogin();
  }

  if (
    (long)(millis() - firebaseTokenExpiry) >= 0
  ) {

    return firebaseRefreshAuth();
  }

  return true;
}

// =====================================
// 24. FIREBASE: KIRIM DATA SENSOR
// =====================================

void kirimDataFirebase() {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println(
      "Firebase: WiFi belum terhubung."
    );

    return;
  }

  if (
    String(FIREBASE_API_KEY).indexOf("ISI_") >= 0 ||
    String(FIREBASE_API_KEY).indexOf("KAMU") >= 0 ||
    String(FIREBASE_API_KEY).length() == 0 ||
    String(FIREBASE_DATABASE_URL).length() == 0
  ) {

    Serial.println(
      "Firebase belum dikonfigurasi."
    );

    return;
  }

  if (!firebasePastikanLogin()) {

    Serial.println(
      "Firebase: autentikasi belum berhasil."
    );

    return;
  }

  // SIAPKAN DATA SENSOR

  StaticJsonDocument<512> doc;

  if (suhuValid) {

    doc["suhu"] = suhu;
    doc["kelembaban"] = kelembaban;

  } else {

    doc["suhu"] = nullptr;
    doc["kelembaban"] = nullptr;
  }

  if (cahayaValid) {

    doc["cahaya"] = cahaya;

  } else {

    doc["cahaya"] = nullptr;
  }

  doc["kipas"] = statusKipas ? "ON" : "OFF";
  doc["lampu"] = statusLampu ? "ON" : "OFF";
  doc["mode"] = namaMode();

  if (iktValid) {

    doc["indeksKenyamanan"] = indeksKenyamanan;
    doc["kategoriKenyamanan"] = kategoriKenyamanan;

  } else {

    doc["indeksKenyamanan"] = nullptr;
    doc["kategoriKenyamanan"] = "DATA TIDAK VALID";
  }

  // TIMESTAMP SERVER FIREBASE

  doc["updatedAt"][".sv"] = "timestamp";

  String jsonMonitoring;

  serializeJson(doc, jsonMonitoring);

  firebaseClient.setInsecure();

  // =====================================
  // 1. PERBARUI DATA TERKINI (PUT)
  // =====================================

  HTTPClient httpMonitoring;

  String urlMonitoring =
    String(FIREBASE_DATABASE_URL) +
    "/monitoring.json?auth=" +
    firebaseIdToken;

  Serial.println();
  Serial.println(
    "Mengirim kondisi terkini ke Firebase..."
  );

  if (
    !httpMonitoring.begin(
      firebaseClient,
      urlMonitoring
    )
  ) {

    Serial.println(
      "Gagal memulai koneksi monitoring Firebase."
    );

    return;
  }

  httpMonitoring.setTimeout(15000);

  httpMonitoring.addHeader(
    "Content-Type",
    "application/json"
  );

  int codeMonitoring =
    httpMonitoring.PUT(jsonMonitoring);

  Serial.print("HTTP Monitoring: ");
  Serial.println(codeMonitoring);

  if (codeMonitoring > 0) {

    Serial.print("Response monitoring: ");
    Serial.println(httpMonitoring.getString());

  } else {

    Serial.print("Penyebab: ");

    Serial.println(
      httpMonitoring.errorToString(codeMonitoring)
    );
  }

  httpMonitoring.end();

  if (codeMonitoring != 200) {

    Serial.println(
      "Gagal memperbarui data monitoring."
    );

    if (
      codeMonitoring == 401 ||
      codeMonitoring == 403
    ) {

      firebaseIdToken = "";
      firebaseTokenExpiry = 0;
    }

    return;
  }

  Serial.println(
    "Data monitoring berhasil diperbarui."
  );

  // =====================================
  // 2. TAMBAHKAN DATA RIWAYAT (POST)
  // =====================================

  doc["waktu"][".sv"] = "timestamp";

  String jsonRiwayat;

  serializeJson(doc, jsonRiwayat);

  HTTPClient httpRiwayat;

  String urlRiwayat =
    String(FIREBASE_DATABASE_URL) +
    "/riwayat.json?auth=" +
    firebaseIdToken;

  Serial.println(
    "Menyimpan riwayat pembacaan sensor..."
  );

  if (
    !httpRiwayat.begin(
      firebaseClient,
      urlRiwayat
    )
  ) {

    Serial.println(
      "Gagal memulai koneksi riwayat Firebase."
    );

    return;
  }

  httpRiwayat.setTimeout(15000);

  httpRiwayat.addHeader(
    "Content-Type",
    "application/json"
  );

  int codeRiwayat =
    httpRiwayat.POST(jsonRiwayat);

  Serial.print("HTTP Riwayat: ");
  Serial.println(codeRiwayat);

  if (codeRiwayat > 0) {

    Serial.print("Response riwayat: ");
    Serial.println(httpRiwayat.getString());

    if (codeRiwayat == 200) {

      Serial.println(
        "Riwayat sensor berhasil disimpan."
      );

    } else {

      Serial.println(
        "Gagal menyimpan riwayat sensor."
      );

      if (
        codeRiwayat == 401 ||
        codeRiwayat == 403
      ) {

        firebaseIdToken = "";
        firebaseTokenExpiry = 0;
      }
    }

  } else {

    Serial.print(
      "Penyebab kegagalan riwayat: "
    );

    Serial.println(
      httpRiwayat.errorToString(codeRiwayat)
    );
  }

  httpRiwayat.end();
}

// =====================================
// 25. TAMPILAN OLED
// =====================================

void tampilkanOLED() {

  if (!oledReady) return;

  display.clearDisplay();

  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(15, 0);
  display.println("MONITORING KAMAR");

  display.drawLine(
    0, 9, 127, 9,
    SSD1306_WHITE
  );

  display.setCursor(0, 10);
  display.print("Suhu: ");

  if (suhuValid) {

    display.print(suhu, 1);
    display.println(" C");

  } else {

    display.println("ERROR");
  }

  display.setCursor(0, 19);
  display.print("Lembab: ");

  if (suhuValid) {

    display.print(kelembaban, 1);
    display.println(" %");

  } else {

    display.println("ERROR");
  }

  display.setCursor(0, 28);
  display.print("Cahaya: ");

  if (cahayaValid) {

    display.print(cahaya, 1);
    display.println(" Lux");

  } else {

    display.println("ERROR");
  }

  display.setCursor(0, 37);
  display.print("IKT: ");

  if (iktValid) {

    display.print(indeksKenyamanan, 1);

  } else {

    display.print("INVALID");
  }

  display.setCursor(0, 46);

  if (iktValid) {

    display.println(kategoriKenyamanan);

  } else {

    display.println("DATA TIDAK VALID");
  }

  display.setCursor(0, 55);

  display.print("Kipas:");
  display.print(statusKipas ? "ON" : "OFF");

  display.print(" Lampu:");
  display.print(statusLampu ? "ON" : "OFF");

  display.display();
}

// =====================================
// 26. SETUP
// =====================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();

  Serial.println("================================");
  Serial.println("SISTEM MONITORING KAMAR");
  Serial.println("ESP32 + TELEGRAM + FIREBASE");
  Serial.println("================================");

  // RELAY

  pinMode(RELAY_IN1, OUTPUT);
  pinMode(RELAY_IN2, OUTPUT);

  statusKipas = false;
  statusLampu = false;

  kontrolRelay();

  Serial.println(
    "RELAY BERHASIL DIINISIALISASI"
  );

  // DHT22

  dht.begin();

  Serial.println("DHT22 AKTIF");

  // BH1750

  Wire.begin(21, 22);

  if (lightMeter.begin()) {

    Serial.println("BH1750 BERHASIL");

  } else {

    Serial.println(
      "BH1750 GAGAL TERDETEKSI"
    );
  }

  // OLED

  I2C_OLED.begin(18, 19, 400000);

  if (
    display.begin(
      SSD1306_SWITCHCAPVCC,
      OLED_ADDRESS
    )
  ) {

    oledReady = true;

    Serial.println("OLED BERHASIL");

  } else {

    oledReady = false;

    Serial.println(
      "OLED GAGAL TERDETEKSI!"
    );
  }

  // TAMPILAN AWAL

  tampilkanOLED();

  // WIFI

  koneksiWiFi();

  // LOGIN FIREBASE

  if (WiFi.status() == WL_CONNECTED) {

    firebaseLogin();
  }

  // HTTPS TELEGRAM

  secured_client.setInsecure();

  // BACA SENSOR AWAL

  bacaSensor();

  // MODE AWAL OTOMATIS

  modeSistem = MODE_AUTO;

  jalankanOtomatis();

  tampilkanOLED();

  // PESAN TELEGRAM

  if (WiFi.status() == WL_CONNECTED) {

    kirimPesan(
      "ESP32 MONITORING KAMAR AKTIF!\n\n"
      "WiFi berhasil terhubung.\n"
      "Mode: OTOMATIS\n\n"
      "Ketik /start untuk melihat perintah."
    );
  }

  Serial.println(
    "SISTEM BERHASIL DIMULAI"
  );
}

// =====================================
// 27. LOOP UTAMA
// =====================================

void loop() {

  unsigned long sekarang = millis();

  // WIFI RECONNECT

  if (
    WiFi.status() != WL_CONNECTED &&
    sekarang - waktuWiFi >= INTERVAL_WIFI
  ) {

    waktuWiFi = sekarang;

    Serial.println(
      "Mencoba menghubungkan ulang WiFi..."
    );

    WiFi.disconnect();
    WiFi.begin(ssid, password);
  }

  // PEMBACAAN SENSOR

  if (
    sekarang - waktuSensor >= INTERVAL_SENSOR
  ) {

    waktuSensor = sekarang;

    bacaSensor();

    if (modeSistem == MODE_AUTO) {

      jalankanOtomatis();
    }
  }

  // CEK TELEGRAM

  if (
    sekarang - waktuTelegram >= INTERVAL_TELEGRAM
  ) {

    waktuTelegram = sekarang;

    cekTelegram();
  }

  // UPDATE OLED

  if (
    sekarang - waktuOLED >= INTERVAL_OLED
  ) {

    waktuOLED = sekarang;

    tampilkanOLED();
  }

  // KIRIM DATA KE FIREBASE

  if (
    sekarang - waktuFirebase >= INTERVAL_FIREBASE
  ) {

    waktuFirebase = sekarang;

    kirimDataFirebase();
  }
}
