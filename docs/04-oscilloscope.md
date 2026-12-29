# โหมดออสซิโลสโคป

ความต้องการ (คำผู้ใช้ 2026-12-29): "เครื่องที่เรากำลังจะทำนี้ สามารถใช้เป็นออสซิโลสโคปได้ด้วย"

## ADC ที่มี/จะมี ได้แค่ช่วงเสียง
| ADC | อัตราสุ่ม | ดูสัญญาณได้ถึง (Nyquist) | ที่มา |
|---|---|---|---|
| TLV320AIC3204 (ตัวรับของ VNA) | 8 – 192 kHz | ต่ำกว่า ~96 kHz | <https://ti.com/document-viewer/TLV320AIC3204/datasheet/adc-slos6319696> |
| ADC ในตัว ESP32-S3 | ~100 ksps (บทความ Espressif) | ต่ำกว่า ~50 kHz | <https://developer.espressif.com/blog/2025/08/adc-performance/> |

## ถ้าต้องการสโคปที่เร็วกว่านี้
- ใช้ FPGA EP4CE6 + ชิป ADC ที่เร็วกว่า + วงจรหน้าอินพุต (ตัวลดทอน, วงจรป้องกัน)
- ตัวอย่าง: โปรเจกต์ Cornell ECE5760 ทำสโคปบน FPGA ได้ 471 kSPS ด้วย LTC2308 — <https://people.ece.cornell.edu/land/courses/ece5760/FinalProjects/s2017/ijt5_jgf82_jls633/ijt5_jgf82_jls633/sillyscope/>

## รอผู้ใช้ตัดสินใจ
แบนด์วิดท์เป้าหมายของโหมดสโคป
