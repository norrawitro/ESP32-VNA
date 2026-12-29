# เป้าหมายและฮาร์ดแวร์ที่มี

## เป้าหมาย (คำผู้ใช้)
- "ทำให้ c28p เป็นเหมือนเครื่อง keysight vna"
- ถ้าความสามารถฮาร์ดแวร์ไม่พอ ใช้ FPGA EP4CE6 ช่วย
- ใช้เป็นออสซิโลสโคปได้ด้วย (เพิ่ม 2026-12-29) → [04-oscilloscope.md](04-oscilloscope.md)
- "คุยกันก่อน ยังไม่สร้างตอนนี้"

## รีโปที่ใช้
| รีโป | ใช้ทำอะไร |
|---|---|
| [ESP32-VNA](https://github.com/norrawitro/ESP32-VNA) | เก็บ git และไฟล์ของงานนี้ |
| ESP-32-s3-c28p- (private) | ข้อมูลฮาร์ดแวร์บอร์ดและผลทดลองเดิม |

## บอร์ด c28p (ES3C28P) — จากรีโปฮาร์ดแวร์
- ESP32-S3R8 · Flash 16 MB · PSRAM 8 MB (8MB ในตัวชิป)
- จอสัมผัส 2.8" **ILI9341V** 320x240 + จอสัมผัส FT6336G (ชิปจอตระกูลเดียวกับ NanoVNA: <https://github.com/ttrftech/NanoVNA>) · ต้อง `invertDisplay(true)`
- codec เสียง **ES8311** + ขยายเสียง SC8002B · ADC ช่องเดียว ต่อกับไมค์บนบอร์ด (ทดสอบแล้ว ช่อง L และ R ได้ข้อมูลเท่ากัน) → **ใช้เป็นตัวรับ 2 ช่องของ VNA ไม่ได้**
- ไฟ RGB WS2812B ที่ IO42

| ส่วน | ขา (ยืนยันกับบอร์ดจริงแล้ว ยกเว้นที่ระบุ) |
|---|---|
| I2C (codec 0x18 · จอสัมผัส 0x38) | SDA IO16 · SCL IO15 |
| จอ ILI9341V | CS IO10 · DC IO46 · SCK IO12 · MOSI IO11 · MISO IO13 · ไฟจอ IO45 |
| จอสัมผัส | RST IO18 · INT IO17 |
| เสียง I2S | MCLK IO4 · BCLK IO5 · LRCK IO7 · ส่งออก IO8 · ไมค์ IO6 · เปิดลำโพง IO1 (LOW) |
| การ์ด SD (ยังไม่ได้ทดสอบ) | CLK IO38 · CMD IO40 · D0 IO39 · D1 IO41 · D2 IO48 · D3 IO47 |
| แบตเตอรี่ (ADC) | IO9 |
| **ขาว่างต่อเพิ่ม** | **IO2, IO3, IO14, IO21** (จากตารางเอกสาร GitHub ชุมชน ยังไม่ตรวจกับแผงวงจร) |

- ADC ในตัว ESP32-S3: ช้า (หลักหมื่นถึงแสนตัวอย่างต่อวินาที) · บทความ Espressif ให้ 100 ksps <https://developer.espressif.com/blog/2025/08/adc-performance/> · หน้า soc_caps <https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/api-reference/system/soc_caps.html> มีชื่อค่า `SOC_ADC_SAMPLE_FREQ_THRES_HIGH` แต่ไม่แสดงตัวเลข

## สรุป
c28p ทำ VNA เองคนเดียวไม่ได้ เพราะไม่มีแหล่งสัญญาณ RF และตัวรับ แต่**เหมาะเป็นจอ + สมอง** (แทน MCU STM32 ของ NanoVNA)

## FPGA EP4CE6 (Intel Cyclone IV E)
- 6,272 LE · หน่วยความจำ 270 Kbit · ตัวคูณ 18x18 จำนวน 15 · PLL 2 ตัว
  (Intel Cyclone IV Handbook ตาราง 1–1, cyiv-51001: <https://cdrdv2-public.intel.com/654630/cyiv-51001.pdf> · สำเนาที่เปิดอ่าน: <https://www.ecb.torontomu.ca/~courses/coe718/Data-Sheets/sopc/cyiv-51001.pdf>)
- **ไอเดีย (ยังไม่ยืนยัน):** ให้ FPGA จับข้อมูลจาก ADC ความเร็วสูงและคำนวณ IQ (ขนาด/เฟส) แล้วส่งผลให้ ESP32 ทาง SPI ผ่านขาว่าง 4 ขา · ยังต้องมีชิป ADC แยกอีกตัว
