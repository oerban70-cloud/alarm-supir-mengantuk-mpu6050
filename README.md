# Alarm Supir Mengantuk — ESP32 + MPU6050 + Buzzer

Kepala menunduk saat menyetir, alarm ini langsung bunyi. Sensor
MPU6050 dipasang datar di ikat kepala dan membaca kemiringan kepala
dari arah gravitasi. Bila kepala menunduk melewati 25 derajat
terus-menerus selama 1,5 detik, buzzer dan LED menyala sampai
kepala tegak lagi di bawah 15 derajat.

Video Short: https://youtube.com/shorts/vQ51hW2Ryzo
Video tutorial lengkap: https://www.youtube.com/watch?v=-ki0VHDL2zw

**Penting:** alat ini hanya pengingat, bukan alat medis dan bukan
pengganti tidur. Mengantuk saat menyetir = berhenti dan istirahat.

## Cara kerja

- Modul MPU6050 (GY-521) dipasang datar di atas ikat kepala, sumbu X
  menunjuk ke depan. Sudut menunduk dihitung dari gravitasi:
  `atan2(ax, az)`.
- Tekan tombol sekali saat kepala tegak. ESP32 mengambil rata-rata
  20 bacaan sebagai patokan posisi tegak.
- Sampel dibaca tiap 50 ms dan dihaluskan filter low-pass, jadi
  guncangan sesaat tidak langsung memicu alarm.
- Menunduk lewat 25 derajat selama 1,5 detik terus-menerus =
  buzzer 2500 Hz dan LED berkedip. Kepala kembali di bawah
  15 derajat, alarm berhenti sendiri. Selisih ambang 25/15 derajat
  (histeresis) mencegah alarm bunyi-putus di batas.
- Bila arah alarm terbalik (bunyi saat mendongak), ubah
  `ARAH_MENUNDUK` di sketch menjadi `-1.0f`.

## Komponen

| Komponen | Keterangan |
|---|---|
| ESP32 DevKit | otak penghitung sudut |
| Modul MPU6050 GY-521 | akselerometer + giroskop, alamat I2C 0x68 |
| Buzzer pasif | nada alarm 2500 Hz |
| LED merah | indikator alarm |
| Resistor 220 ohm | pembatas arus LED, sekitar 5,9 mA |
| Tombol tekan | kalibrasi posisi tegak |
| Adaptor USB 5V | catu daya alat |

## Wiring

| Dari | Ke |
|---|---|
| MPU6050 VCC | ESP32 3V3 |
| MPU6050 GND | GND bersama |
| MPU6050 SDA | ESP32 GPIO21 |
| MPU6050 SCL | ESP32 GPIO22 |
| MPU6050 AD0 | GND (alamat 0x68) |
| Buzzer pasif + | ESP32 GPIO25 |
| Buzzer pasif - | GND bersama |
| LED merah anoda | resistor 220 ohm ke ESP32 GPIO26 |
| LED merah katoda | GND bersama |
| Tombol kaki 1 | ESP32 GPIO32 (pull-up internal) |
| Tombol kaki 2 | GND bersama |
| Adaptor USB 5V | VIN dan GND ESP32 |

Skema lengkap ada di `schematic.png`.

Penting soal suplai sensor: chip MPU-6050 bekerja pada
2,375-3,46 V, jadi VCC modul disuplai 3V3 dari ESP32, bukan 5V.
Sketch membaca register MPU6050 langsung lewat library Wire bawaan
(WHO_AM_I 0x75 harus menjawab 0x68, rentang akselerometer ±2 g),
jadi tidak ada library tambahan yang perlu dipasang.

## Konfigurasi

Semua pengaturan ada di bagian atas sketch
`AlarmSupirMengantuk/AlarmSupirMengantuk.ino`:

```cpp
constexpr float AMBANG_MENUNDUK_DERAJAT = 25.0f;
constexpr float AMBANG_TEGAK_DERAJAT = 15.0f;
constexpr unsigned long DURASI_MENUNDUK_MS = 1500;
constexpr float ARAH_MENUNDUK = 1.0f;  // ganti -1 bila arah terbalik
```

## Verifikasi compile

Sketch terverifikasi compile 16 Des 2026 dengan arduino-cli 1.6.0,
ESP32 core 4.0.0: sketch 326.907 byte (24%), RAM global
24.844 byte (7%). Catatan jujur: ini desain dan kode yang
terverifikasi compile, belum dites fisik sebagai satu alat jadi.

## Lisensi

MIT, lihat `LICENSE`.
