// sweep_pwm — ชิ้นแรกของ ESP32-VNA บนบอร์ด c28p (ES3C28P) อย่างเดียว
//
// ทำอะไร: ปล่อยคลื่นสี่เหลี่ยม (LEDC PWM, duty 50%) ที่ IO21 กวาดความถี่จาก 20 Hz ถึง 40 MHz
//         วัดแรงดันขาเข้าอุปกรณ์ (REF, IO2) กับขาออกอุปกรณ์ (DUT, IO3) ด้วย ADC1
//         คิด gain = Vrms(DUT) / Vrms(REF) เป็น dB แล้ววาดกราฟ gain–ความถี่ บนจอ + ส่ง CSV ทาง USB
//
// วิธีวัด: สุ่มเวลาเก็บตัวอย่าง (random-time sampling) แล้วคิดค่า RMS ของส่วนที่เปลี่ยนแปลง (AC)
//         ค่า RMS ไม่ต้องเห็นรูปคลื่นครบ จึงไม่ติดขีดจำกัด Nyquist ของ ADC
//         แต่ความแม่นที่ความถี่สูงขึ้นกับแบนด์วิดท์ขาเข้าของ ADC ซึ่ง Espressif ไม่ได้ระบุ → ใช้ CAL THRU แก้
//
// ต่อสาย (ดู README.md):  IO21 ─ R 10k ─┬─ IO2 (REF) ─ อุปกรณ์ที่วัด ─ IO3 (DUT)
//                                        └─ R 10k ─ GND
// ⚠️ แรงดันทุกขาต้องอยู่ระหว่าง 0–3.3 V
//
// คำสั่ง USB (115200): c = CAL THRU · x = ล้าง CAL · h = หยุด/กวาดต่อ · s = กวาด 1 รอบ
// จอสัมผัส: ปุ่ม HOLD/RUN และ CAL ที่แถบบน

#include <SPI.h>
#include <Wire.h>
#include <Preferences.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "esp_timer.h"
#include "esp_random.h"

// ---------- ขา ----------
// ขาว่าง IO2, IO3, IO21 มาจากตารางของชุมชน ยังไม่ได้เทียบกับแผงวงจรผู้ผลิต
const int PIN_PWM = 21;   // ปล่อยคลื่นสี่เหลี่ยม (ไม่มี ADC)
const int PIN_REF = 2;    // ADC1_CH1 — แรงดันขาเข้าอุปกรณ์
const int PIN_DUT = 3;    // ADC1_CH2 — แรงดันขาออกอุปกรณ์

const int LCD_CS = 10, LCD_DC = 46, LCD_SCK = 12, LCD_MOSI = 11, LCD_MISO = 13, LCD_BL = 45;
const int TP_SDA = 16, TP_SCL = 15, TP_RST = 18, TP_INT = 17, TP_ADDR = 0x38;
const int PIN_AMP_EN = 1, PIN_RGB = 42;

// ---------- การกวาด ----------
const double F_MIN = 20.0;          // Hz
const double F_MAX = 40e6;          // Hz — สูงสุดของ LEDC (1 บิต, duty 50%) ตามเอกสาร Espressif
const int PPD = 10;                 // จุดต่อทศวรรษ
const int NPTS = 64;                // = round(log10(F_MAX/F_MIN) * PPD) + 1
const int NSAMP = 400;              // คู่ตัวอย่างต่อจุด
const double APB_HZ = 80e6;         // นาฬิกา LEDC (APB_CLK)
const int LEDC_MAX_BITS = 14;       // SOC_LEDC_TIMER_BIT_WIDTH ของ ESP32-S3
const float REF_MIN_MV = 20.0f;     // REF ต่ำกว่านี้ = ไม่ได้ต่อสาย

// ---------- จอ ----------
Adafruit_ILI9341 tft(&SPI, LCD_DC, LCD_CS, -1);
const int PX0 = 34, PX1 = 316, PY0 = 28, PY1 = 210;   // กรอบกราฟ
const float DB_TOP = 10, DB_BOT = -50;                // แกน dB

struct Point { double fset; uint32_t fact; float ref, dut, db; };
Point pts[NPTS];
float cal[NPTS];
bool calOk = false, hold = false, calPending = false, singlePending = false;
Preferences prefs;

double freqAt(int i) { return F_MIN * pow(10.0, (double)i / PPD); }

int xOf(double f) {
  double t = log10(f / F_MIN) / log10(F_MAX / F_MIN);
  return PX0 + (int)lround(t * (PX1 - PX0));
}
int yOf(float db) {
  if (db > DB_TOP) db = DB_TOP;
  if (db < DB_BOT) db = DB_BOT;
  return PY0 + (int)lround((DB_TOP - db) / (DB_TOP - DB_BOT) * (PY1 - PY0));
}

// ---------- จอสัมผัส FT6336G ----------
int tpRead(uint8_t reg, uint8_t *buf, int n) {
  Wire.beginTransmission(TP_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  return Wire.requestFrom((uint8_t)TP_ADDR, (uint8_t)n) == n ? Wire.readBytes(buf, n) : 0;
}
// แนวนอน setRotation(1): sx = y_raw, sy = 239 − x_raw (เหมือน rec_s3 — ยังไม่ได้ยืนยันกับบอร์ด)
bool touchScreen(int &sx, int &sy) {
  uint8_t d[5];
  if (tpRead(0x02, d, 5) != 5) return false;
  int n = d[0] & 0x0F;
  if (n == 0 || n > 2) return false;
  int x = ((d[1] & 0x0F) << 8) | d[2];
  int y = ((d[3] & 0x0F) << 8) | d[4];
  sx = y; sy = 239 - x;
  return true;
}

// ---------- หน้าจอ ----------
void drawTopBar(const char *status) {
  tft.fillRect(0, 0, 320, 24, ILI9341_NAVY);
  tft.setTextSize(1); tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(4, 4);  tft.print("ESP32-VNA  S21 gain (sq wave)");
  tft.setCursor(4, 14); tft.print(status);
  tft.fillRoundRect(206, 2, 54, 20, 4, hold ? ILI9341_ORANGE : ILI9341_DARKGREEN);
  tft.setCursor(218, 8); tft.print(hold ? "RUN" : "HOLD");
  tft.fillRoundRect(264, 2, 54, 20, 4, calOk ? ILI9341_DARKGREEN : ILI9341_MAROON);
  tft.setCursor(270, 8); tft.print(calOk ? "CAL ON" : "CAL");
}

void drawGrid() {
  tft.fillRect(0, 24, 320, 216, ILI9341_BLACK);
  tft.setTextSize(1); tft.setTextColor(ILI9341_LIGHTGREY);
  for (int db = (int)DB_TOP; db >= (int)DB_BOT; db -= 10) {
    int y = yOf(db);
    tft.drawFastHLine(PX0, y, PX1 - PX0, db == 0 ? ILI9341_DARKGREY : 0x2104);
    tft.setCursor(2, y - 3); tft.printf("%3d", db);
  }
  const double dec[] = {100, 1e3, 1e4, 1e5, 1e6, 1e7};
  const char *lab[] = {"100", "1k", "10k", "100k", "1M", "10M"};
  for (int k = 0; k < 6; k++) {
    int x = xOf(dec[k]);
    tft.drawFastVLine(x, PY0, PY1 - PY0, 0x2104);
    tft.setCursor(x - 6, PY1 + 3); tft.print(lab[k]);
  }
  tft.drawRect(PX0, PY0, PX1 - PX0 + 1, PY1 - PY0 + 1, ILI9341_DARKGREY);
  tft.setCursor(2, PY0 - 3); tft.print("dB");
  tft.setCursor(PX1 - 10, PY1 + 3); tft.print("Hz");
}

void drawStatus(const char *s) {
  tft.fillRect(0, 226, 320, 14, ILI9341_BLACK);
  tft.setTextSize(1); tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(4, 229); tft.print(s);
}

// ---------- PWM ----------
uint32_t setFreq(double f) {
  int bits = (int)floor(log2(APB_HZ / f));     // ความละเอียดสูงสุดที่ความถี่นี้ทำได้
  if (bits > LEDC_MAX_BITS) bits = LEDC_MAX_BITS;
  if (bits < 1) bits = 1;
  uint32_t fa = ledcChangeFrequency(PIN_PWM, (uint32_t)lround(f), bits);
  ledcWrite(PIN_PWM, 1u << (bits - 1));         // duty 50%
  return fa;
}

// ---------- วัด 1 จุด ----------
inline float frand() { return (esp_random() >> 8) * (1.0f / 16777216.0f); }

void measure(Point &p) {
  p.fact = setFreq(p.fset);
  double period_us = 1e6 / p.fset;
  uint32_t settle_ms = (uint32_t)fmin(600.0, fmax(5.0, 10.0 * period_us / 1000.0));
  delay(settle_ms);

  // เก็บตัวอย่างกระจายตลอดช่วงเวลา (อย่างน้อย 40 ms หรือ 20 รอบคลื่น) + สุ่มตำแหน่งในแต่ละช่อง
  double window_us = fmin(1e6, fmax(40000.0, 20.0 * period_us));
  double dt = window_us / NSAMP;
  double sr = 0, sr2 = 0, sd = 0, sd2 = 0;
  int64_t t0 = esp_timer_get_time();
  for (int i = 0; i < NSAMP; i++) {
    int64_t target = t0 + (int64_t)((i + frand()) * dt);
    while (esp_timer_get_time() < target) {}
    double r = analogReadMilliVolts(PIN_REF);
    double d = analogReadMilliVolts(PIN_DUT);
    sr += r; sr2 += r * r; sd += d; sd2 += d * d;
  }
  double mr = sr / NSAMP, md = sd / NSAMP;
  p.ref = sqrt(fmax(0.0, sr2 / NSAMP - mr * mr));   // Vrms ของส่วน AC (mV)
  p.dut = sqrt(fmax(0.0, sd2 / NSAMP - md * md));
  p.db = (p.ref < REF_MIN_MV || p.dut <= 0) ? NAN : 20.0f * log10f(p.dut / p.ref);
}

// ---------- CAL THRU ----------
void loadCal() {
  prefs.begin("vna", true);
  calOk = prefs.getBytes("cal", cal, sizeof(cal)) == sizeof(cal);
  prefs.end();
}
void saveCal() {
  prefs.begin("vna", false);
  prefs.putBytes("cal", cal, sizeof(cal));
  prefs.end();
}
void clearCal() {
  prefs.begin("vna", false);
  prefs.remove("cal");
  prefs.end();
  calOk = false;
}

// ---------- รับคำสั่ง ----------
void pollInput() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'c') calPending = true;
    else if (c == 'x') { clearCal(); Serial.println("# cal cleared"); drawTopBar("cal cleared"); }
    else if (c == 'h') { hold = !hold; drawTopBar(hold ? "hold" : "run"); }
    else if (c == 's') singlePending = true;
  }
  static uint32_t lastTouch = 0;
  int sx, sy;
  if (millis() - lastTouch > 400 && touchScreen(sx, sy) && sy < 26) {
    lastTouch = millis();
    if (sx >= 206 && sx < 262) { hold = !hold; drawTopBar(hold ? "hold" : "run"); }
    else if (sx >= 262) calPending = true;
  }
}

// ---------- กวาด 1 รอบ ----------
void sweep(bool calibrating) {
  drawTopBar(calibrating ? "CAL THRU: IO3 -> same node as IO2" : (calOk ? "sweep (cal applied)" : "sweep (no cal)"));
  drawGrid();
  Serial.printf("# %s\n# i,f_set_Hz,f_actual_Hz,ref_mVrms,dut_mVrms,gain_dB,gain_cal_dB\n",
                calibrating ? "CAL THRU sweep" : "sweep");
  int px = -1, py = -1;
  for (int i = 0; i < NPTS; i++) {
    pollInput();
    Point &p = pts[i];
    p.fset = freqAt(i);
    measure(p);
    if (calibrating) cal[i] = isnan(p.db) ? 0.0f : p.db;
    float shown = p.db;
    if (!calibrating && calOk && !isnan(p.db)) shown = p.db - cal[i];
    Serial.printf("%d,%.1f,%lu,%.1f,%.1f,%.2f,%.2f\n", i, p.fset, (unsigned long)p.fact,
                  p.ref, p.dut, p.db, shown);

    char s[64];
    if (isnan(shown)) {
      snprintf(s, sizeof(s), "%.0f Hz  REF %.0f mV  (no signal on IO2)", p.fset, p.ref);
      px = -1;
    } else {
      snprintf(s, sizeof(s), "%.0f Hz  %+.1f dB  REF %.0f mV", p.fset, shown, p.ref);
      int x = xOf(p.fset), y = yOf(shown);
      uint16_t col = calibrating ? ILI9341_MAGENTA : ILI9341_YELLOW;
      if (px >= 0) tft.drawLine(px, py, x, y, col);
      tft.fillCircle(x, y, 1, col);
      px = x; py = y;
    }
    drawStatus(s);
  }
  if (calibrating) {
    saveCal(); calOk = true;
    Serial.println("# cal saved");
  }
  drawTopBar(calibrating ? "cal saved" : "done");
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_AMP_EN, OUTPUT); digitalWrite(PIN_AMP_EN, HIGH);   // ปิดลำโพง
  rgbLedWrite(PIN_RGB, 0, 0, 0);
  delay(500);
  Serial.println("# === ESP32-VNA sweep_pwm (c28p) ===");

  pinMode(LCD_BL, OUTPUT); digitalWrite(LCD_BL, HIGH);
  SPI.begin(LCD_SCK, LCD_MISO, LCD_MOSI, LCD_CS);
  tft.begin(40000000);
  tft.setRotation(1);          // แนวนอน 320x240
  tft.invertDisplay(true);     // จอรุ่นนี้สีกลับด้าน (ทดสอบแล้วใน disp_s3)

  pinMode(TP_RST, OUTPUT);
  digitalWrite(TP_RST, LOW); delay(10); digitalWrite(TP_RST, HIGH); delay(300);
  pinMode(TP_INT, INPUT_PULLUP);
  Wire.begin(TP_SDA, TP_SCL, 400000);

  analogReadResolution(12);
  analogSetPinAttenuation(PIN_REF, ADC_11db);   // ช่วงวัด 0–3100 mV (เอกสาร Espressif)
  analogSetPinAttenuation(PIN_DUT, ADC_11db);

  if (!ledcAttach(PIN_PWM, 1000, 10)) Serial.println("# ERROR: ledcAttach failed");
  loadCal();
  Serial.printf("# cal %s\n", calOk ? "loaded" : "none");
}

void loop() {
  pollInput();
  if (calPending) { calPending = false; sweep(true); }
  else if (singlePending) { singlePending = false; sweep(false); }
  else if (!hold) sweep(false);
  else delay(20);
}
