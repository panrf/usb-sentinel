# USB 安检仪 · 定稿工程包（2026-11-26）

YD-ESP32-S3 双形态 USB 安检/诱捕器 + Pico 靶机 + 3D 打印外壳。

## 目录结构

```
firmware/usb_dual/      双形态定稿固件（安检 + 诱捕，含手机ADB诱饵）
firmware/pico_target/   Pico 靶机（CircuitPython：假U盘+假键盘，中文OLED）
case/usb_box.py         外壳参数化建模脚本（trimesh + manifold3d）
case/out/               可打印 STL + 渲染图
tools/read_com.py       串口读取工具
```

## 烧录

```
FQBN: esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,PartitionScheme=huge_app,PSRAM=opi,FlashSize=16M
arduino-cli compile --fqbn "<FQBN>" --output-dir build firmware/usb_dual
arduino-cli upload -p COM5 --fqbn "<FQBN>" --input-dir firmware/usb_dual/build
```

## 接线表（定稿）

① USB-A 母座探头线 → ESP32：红→5V、黑→GND、白→GPIO19(D−)、绿→GPIO20(D+)
② ILI9341 屏（软SPI）：VCC→3V3、GND→GND、CS→10、RESET→4、DC→5、SDI→11、SCK→12、LED→6、SDO→13
③ Pico 靶机 OLED：VCC→3V3(36)、GND→GND、SDA→GP0、SCL→GP1
④ 外接 BOOT 按钮：6×6 轻触开关 → BOOT 脚 + GND
⑤ 供电：充电宝 → 板上 Type-C（烧固件时接电脑 COM 口）

## 按键操作

| 操作 | 效果 |
|---|---|
| 短按 | 安检：切演示案例 ／ 诱捕：开始 15 秒监听 |
| 双击 | 换诱饵：U 盘 ↔ Android 手机(ADB) |
| 长按 1.2 秒 | 切模式：安检 ↔ 诱捕（NVS 断电记忆） |

## 外壳打印

- 材料 PLA/PETG，层高 0.2，壁 3 圈，填充 20%，无支撑
- 底盒口朝下、盖面朝下打印
- 打印前核实三个尺寸（改 case/usb_box.py 顶部参数重跑）：
  1. 屏 PCB 长×宽（当前按 62×50）
  2. ESP32 板长×宽（当前按 55×27）
  3. USB 母头金属段外宽×高（当前孔 24×13）
