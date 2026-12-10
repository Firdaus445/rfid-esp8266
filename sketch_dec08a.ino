#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- KONFIGURASI PIN ---
#define SS_PIN D4   // SDA RFID
#define RST_PIN D3  // RST RFID
#define BUZZER_PIN D8 // Buzzer

// --- KONFIGURASI WIFI & API ---
const char* ssid = "POCO X3 NFC";
const char* password = "Uss12345";
const char* serverHost = "basic.tailfee0e5.ts.net"; // GANTI DENGAN IP LAPTOP ANDA

// --- INISIALISASI LCD & RFID ---
// Ganti 0x27 dengan 0x3F jika LCD tidak menyala
LiquidCrystal_I2C lcd(0x27, 16, 2); 
MFRC522 mfrc522(SS_PIN, RST_PIN);
WiFiClientSecure wifiClient;

void setup() {
  Serial.begin(115200);
  SPI.begin();
  mfrc522.PCD_Init();
  pinMode(BUZZER_PIN, OUTPUT);

  wifiClient.setInsecure();

  // Inisialisasi LCD
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Sistem Absensi");
  lcd.setCursor(0, 1);
  lcd.print("BCI Kampus...");

  // Koneksi WiFi
  lcd.clear();
  WiFi.begin(ssid, password);
  lcd.setCursor(0, 0);
  lcd.print("Connect WiFi...");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    lcd.print(".");
  }

  Serial.println("\nWiFi Terhubung! IP NodeMCU: " + WiFi.localIP().toString());

  // Tes koneksi BASIC Server
  testServerConnection();

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("WiFi Terhubung!");
  lcd.setCursor(0, 1);
  lcd.print("Siap Scan Kartu");

  beep(500);
  delay(2000);
  showIdleScreen();
}

void loop() {
  if (!mfrc522.PICC_IsNewCardPresent()) return;
  if (!mfrc522.PICC_ReadCardSerial()) return;

  String uid = "";
  for (byte i = 0; i < mfrc522.uid.size; i++) {
    uid += String(mfrc522.uid.uidByte[i] < 0x10 ? "0" : "");
    uid += String(mfrc522.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  
  Serial.println("Kartu terdeteksi: " + uid);
  
  // Tampilkan di LCD saat membaca
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Membaca Kartu...");
  lcd.setCursor(0, 1);
  lcd.print(uid);

  if (WiFi.status() == WL_CONNECTED) {
    // 1. Kirim ke endpoint SCAN (untuk pendaftaran di web)
    sendToServer("/api/iot/scan", "uid=" + uid);
    
    // 2. Kirim ke endpoint TAP (untuk absensi)
    String response = sendToServer("/api/attendance/tap", "uid=" + uid);
    
    // Proses Respon untuk LCD
    if (response.indexOf("\"success\"") > -1) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Absen Berhasil!");
      lcd.setCursor(0, 1);
      lcd.print("Selamat Datang!");
      beep(200);
    } else if (response.indexOf("\"info\"") > -1) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Absen Berhasil");
      lcd.setCursor(0, 1);
      lcd.print("Selamat Jalan");
      beep(100); beep(100);
    } else {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Kartu Tidak Ter-");
      lcd.setCursor(0, 1);
      lcd.print("daftar di Sistem!");
      beep(100); beep(100); beep(100);
    }
  } else {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("WiFi Terputus!");
    beep(100); beep(100); beep(100);
  }
  
  delay(3000); // Tampilkan pesan selama 3 detik
  showIdleScreen();
  delay(1000); 
}

void testServerConnection() {
  HTTPClient http;

  String url = "https://" + String(serverHost) + "/health";
  http.setTimeout(5000);

  if (http.begin(wifiClient, url)) {
    int code = http.GET();

    Serial.printf("Server HTTP code: %d\n", code);

    if (code > 0) {
      Serial.println(http.getString());
    } else {
      Serial.println(http.errorToString(code));
    }

    http.end();
  } else {
    Serial.println("Gagal memulai koneksi ke server");
  }
}

void showIdleScreen() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Tempelkan Kartu");
  lcd.setCursor(0, 1);
  lcd.print("  untuk Absen");
}

String sendToServer(String path, String postData) {
  HTTPClient http;
  String url = "https://" + String(serverHost) + path;
  
  http.begin(wifiClient, url);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  
  int httpResponseCode = http.POST(postData);
  String response = "";
  
  if (httpResponseCode > 0) {
    response = http.getString();
    Serial.println("[" + path + "] " + response);
  } else {
    Serial.println("Error " + path + ": " + String(httpResponseCode));
  }
  
  http.end();
  return response;
}

void beep(int duration) {
  digitalWrite(BUZZER_PIN, HIGH);
  delay(duration);
  digitalWrite(BUZZER_PIN, LOW);
  delay(100);
}
