/*
 * Video YouTube (Short): https://youtube.com/shorts/vQ51hW2Ryzo
 * Video tutorial lengkap: https://www.youtube.com/watch?v=-ki0VHDL2zw
 * Channel: Sagalana - https://www.youtube.com/@sagalana8347
 */
/*
 * Alarm Supir Mengantuk — ESP32 + MPU6050 + Buzzer
 *
 * Sensor MPU6050 (modul GY-521) dipasang datar di atas ikat kepala,
 * sumbu X menunjuk ke depan. ESP32 membaca kemiringan kepala dari
 * arah gravitasi. Bila kepala menunduk melewati ambang selama durasi
 * tertentu, buzzer dan LED menyala sampai kepala tegak lagi.
 *
 * PENTING: alat ini hanya pengingat, bukan alat medis dan bukan
 * pengganti tidur. Mengantuk saat menyetir = berhenti dan istirahat.
 *
 * Wiring:
 *   MPU6050 VCC -> ESP32 3V3   (chip MPU-6050 maks 3,46 V, jangan 5V)
 *   MPU6050 GND -> GND bersama
 *   MPU6050 SDA -> ESP32 GPIO21
 *   MPU6050 SCL -> ESP32 GPIO22
 *   MPU6050 AD0 -> GND         (alamat I2C 0x68)
 *   Buzzer pasif + -> ESP32 GPIO25, - -> GND
 *   LED merah anoda -> resistor 220 ohm -> ESP32 GPIO26
 *   LED merah katoda -> GND
 *   Tombol kalibrasi -> ESP32 GPIO32 dan GND (pull-up internal)
 */

#include <Wire.h>
#include <math.h>

// ---------------- Konfigurasi ----------------
constexpr uint8_t PIN_SDA = 21;
constexpr uint8_t PIN_SCL = 22;
constexpr uint8_t PIN_BUZZER = 25;
constexpr uint8_t PIN_LED = 26;
constexpr uint8_t PIN_TOMBOL = 32;

constexpr uint8_t ALAMAT_MPU = 0x68;        // AD0 ke GND
constexpr float AMBANG_MENUNDUK_DERAJAT = 25.0f;  // mulai hitung alarm
constexpr float AMBANG_TEGAK_DERAJAT = 15.0f;     // alarm berhenti
constexpr unsigned long DURASI_MENUNDUK_MS = 1500; // harus terus menunduk
constexpr unsigned long SELANG_SAMPEL_MS = 50;
constexpr float ALPHA_FILTER = 0.25f;       // low-pass sudut
constexpr float ARAH_MENUNDUK = 1.0f;       // ganti -1 bila arah terbalik
constexpr int NADA_ALARM_HZ = 2500;
constexpr unsigned long SELANG_BIP_MS = 300;

// Register MPU-6050 (datasheet InvenSense)
constexpr uint8_t REG_CONFIG = 0x1A;
constexpr uint8_t REG_ACCEL_CONFIG = 0x1C;
constexpr uint8_t REG_ACCEL_XOUT_H = 0x3B;
constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;
constexpr uint8_t REG_WHO_AM_I = 0x75;

// ---------------- Keadaan ----------------
float sudutPatokan = 0.0f;
float sudutTerfilter = 0.0f;
bool sudahKalibrasi = false;
bool alarmAktif = false;
unsigned long mulaiMenundukMs = 0;
unsigned long sampelTerakhirMs = 0;
unsigned long bipTerakhirMs = 0;
bool bipMenyala = false;
int tombolTerakhir = HIGH;
unsigned long tombolBerubahMs = 0;

// ---------------- Akses register MPU6050 ----------------
bool tulisRegister(uint8_t reg, uint8_t nilai) {
  Wire.beginTransmission(ALAMAT_MPU);
  Wire.write(reg);
  Wire.write(nilai);
  return Wire.endTransmission() == 0;
}

bool bacaRegister(uint8_t reg, uint8_t *nilai) {
  Wire.beginTransmission(ALAMAT_MPU);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(ALAMAT_MPU, (uint8_t)1) != 1) return false;
  *nilai = Wire.read();
  return true;
}

bool mulaiSensor() {
  uint8_t id = 0;
  if (!bacaRegister(REG_WHO_AM_I, &id) || id != 0x68) {
    Serial.printf("MPU6050 tidak menjawab WHO_AM_I (dapat 0x%02X)\n", id);
    return false;
  }
  if (!tulisRegister(REG_PWR_MGMT_1, 0x00)) return false;   // bangun
  if (!tulisRegister(REG_CONFIG, 0x03)) return false;       // DLPF 44 Hz
  if (!tulisRegister(REG_ACCEL_CONFIG, 0x00)) return false; // rentang +-2 g
  return true;
}

// Sudut menunduk dalam derajat dari gravitasi: atan2(ax, az).
// Modul datar, sumbu X ke depan: tegak az = +1 g, menunduk ax membesar.
bool bacaSudutMenunduk(float *sudut) {
  Wire.beginTransmission(ALAMAT_MPU);
  Wire.write(REG_ACCEL_XOUT_H);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(ALAMAT_MPU, (uint8_t)6) != 6) return false;
  int16_t ax = (Wire.read() << 8) | Wire.read();
  int16_t ay = (Wire.read() << 8) | Wire.read();
  int16_t az = (Wire.read() << 8) | Wire.read();
  (void)ay;
  *sudut = atan2f((float)ax, (float)az) * 180.0f / PI;
  return true;
}

void bipSingkat(int nadaHz, int durasiMs) {
  tone(PIN_BUZZER, nadaHz, durasiMs);
}

// Kalibrasi: rata-rata 20 bacaan saat kepala tegak.
void kalibrasi() {
  float jumlah = 0.0f;
  int terbaca = 0;
  for (int i = 0; i < 20; i++) {
    float sudut = 0.0f;
    if (bacaSudutMenunduk(&sudut)) {
      jumlah += sudut;
      terbaca++;
    }
    delay(25);
  }
  if (terbaca == 0) {
    Serial.println("Kalibrasi gagal: sensor tidak terbaca");
    return;
  }
  sudutPatokan = jumlah / terbaca;
  sudutTerfilter = sudutPatokan;
  sudahKalibrasi = true;
  alarmAktif = false;
  mulaiMenundukMs = 0;
  Serial.printf("Kalibrasi selesai, patokan tegak %.1f derajat\n", sudutPatokan);
  digitalWrite(PIN_LED, HIGH);
  bipSingkat(1800, 120);
  delay(180);
  digitalWrite(PIN_LED, LOW);
}

void aturAlarm(bool aktif, unsigned long sekarang) {
  if (!aktif) {
    if (alarmAktif) {
      noTone(PIN_BUZZER);
      digitalWrite(PIN_LED, LOW);
      Serial.println("Kepala tegak lagi, alarm berhenti");
    }
    alarmAktif = false;
    bipMenyala = false;
    return;
  }
  if (!alarmAktif) {
    alarmAktif = true;
    bipTerakhirMs = 0;
    Serial.println("ALARM: kepala menunduk terlalu lama");
  }
  // Bip berulang 150 ms nyala, 150 ms mati, LED ikut berkedip.
  if (sekarang - bipTerakhirMs >= SELANG_BIP_MS / 2) {
    bipTerakhirMs = sekarang;
    bipMenyala = !bipMenyala;
    if (bipMenyala) {
      tone(PIN_BUZZER, NADA_ALARM_HZ);
      digitalWrite(PIN_LED, HIGH);
    } else {
      noTone(PIN_BUZZER);
      digitalWrite(PIN_LED, LOW);
    }
  }
}

bool tombolDitekan(unsigned long sekarang) {
  int bacaan = digitalRead(PIN_TOMBOL);
  if (bacaan != tombolTerakhir) {
    tombolTerakhir = bacaan;
    tombolBerubahMs = sekarang;
  }
  static bool sudahDilaporkan = false;
  if (bacaan == LOW && sekarang - tombolBerubahMs > 40 && !sudahDilaporkan) {
    sudahDilaporkan = true;
    return true;
  }
  if (bacaan == HIGH) sudahDilaporkan = false;
  return false;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  digitalWrite(PIN_LED, LOW);

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  if (!mulaiSensor()) {
    // LED berkedip cepat terus = sensor tidak ditemukan.
    while (true) {
      digitalWrite(PIN_LED, HIGH);
      delay(120);
      digitalWrite(PIN_LED, LOW);
      delay(120);
    }
  }
  Serial.println("Alarm supir mengantuk siap");
  Serial.println("Tegakkan kepala lalu tekan tombol kalibrasi");
  // Patokan awal dari posisi saat alat dinyalakan.
  kalibrasi();
}

void loop() {
  unsigned long sekarang = millis();

  if (tombolDitekan(sekarang)) {
    kalibrasi();
    return;
  }

  if (sekarang - sampelTerakhirMs < SELANG_SAMPEL_MS) return;
  sampelTerakhirMs = sekarang;

  float sudut = 0.0f;
  if (!bacaSudutMenunduk(&sudut)) {
    Serial.println("Bacaan MPU6050 gagal");
    return;
  }
  sudutTerfilter += ALPHA_FILTER * (sudut - sudutTerfilter);
  float selisih = ARAH_MENUNDUK * (sudutTerfilter - sudutPatokan);

  if (!sudahKalibrasi) return;

  if (selisih > AMBANG_MENUNDUK_DERAJAT) {
    if (mulaiMenundukMs == 0) mulaiMenundukMs = sekarang;
    if (sekarang - mulaiMenundukMs >= DURASI_MENUNDUK_MS) {
      aturAlarm(true, sekarang);
    }
  } else if (selisih < AMBANG_TEGAK_DERAJAT) {
    mulaiMenundukMs = 0;
    aturAlarm(false, sekarang);
  } else if (alarmAktif) {
    // Di zona histeresis alarm tetap jalan sampai benar-benar tegak.
    aturAlarm(true, sekarang);
  } else {
    mulaiMenundukMs = 0;
  }

  static unsigned long laporanTerakhirMs = 0;
  if (sekarang - laporanTerakhirMs >= 500) {
    laporanTerakhirMs = sekarang;
    Serial.printf("Selisih menunduk %.1f derajat%s\n", selisih,
                  alarmAktif ? " (ALARM)" : "");
  }
}
