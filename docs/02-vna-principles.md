# หลักการ VNA

## บล็อกของเครื่อง Keysight E5071C
ตามเอกสาร Keysight <https://helpfiles.keysight.com/csg/e5071c/product_information/general_principles_of_operation/system_description.htm> แบ่งเป็น 4 บล็อก:

1. **Synthesized Source** — สร้างสัญญาณ RF กวาดความถี่ ล็อกกับคริสตัลอ้างอิงเพื่อให้ความถี่และเฟสแม่น
2. **Source Switcher** — สลับว่าจะส่งสัญญาณออกพอร์ตไหน
3. **Signal Separator** — directional coupler แยกสัญญาณที่ขาออกและขาเข้าแต่ละพอร์ต (สัญญาณอ้างอิง R และสัญญาณทดสอบ T)
4. **Receiver** — mixer แปลงเป็นความถี่ IF → ADC แปลงเป็นดิจิทัล → ไมโครโปรเซสเซอร์คำนวณ **ขนาดและเฟส** (S11, S21) แล้วแสดงผล

## การคาลิเบรต
- ใช้มาตรฐาน **Open / Short / Load (50 โอห์ม)**
- NanoVNA แถม SMA 3 ตัว (open, closed, 50Ω) และต้องใช้คาลิเบรต — Silicon Chip เม.ย. 2020: <https://www.siliconchip.com.au/Issue/SC/2020/April/900MHz+Touchscreen+Vector+Network+Analyser>

## หน้าจอแบบ Keysight
แผงหน้าเครื่อง ENA (E5063A) <https://helpfiles.keysight.com/csg/e5063a/quick_start/overview/front_panel.htm>:
- **STIMULUS:** Start · Stop · Center · Span · Sweep Setup · Trigger
- **RESPONSE:** Channel Max · Trace Max · Meas · Format · Scale · Display · Avg · Cal
- **MKR/ANALYSIS:** Marker · Marker Search · Marker Fctn · Analysis
- (มีบล็อก ACTIVE CH/TRACE · ENTRY · INSTR STATE · NAVIGATION ด้วย)

แผน: ย่อเหลือแถบเมนูสัมผัสบนจอ 2.8" (Stimulus / Response / Marker)

## เทียบกับ NanoVNA
NanoVNA ทำ 4 บล็อกนี้ให้เล็กลง: Si5351 เป็นแหล่งสัญญาณ · บริดจ์ตัวต้านทานแทน coupler · SA612 เป็น mixer · codec เสียง 2 ช่องเป็น ADC · STM32 คำนวณและแสดงผล → ดู [03-parts-needed.md](03-parts-needed.md)
