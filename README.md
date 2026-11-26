# USB Sentinel · USB 安检/诱捕器

基于 ESP32-S3 的双形态 USB 安全检测器：

1. **安检模式（Host）**：枚举插入的 USB 设备，接口级判定并三级分级（安全 / 注意 / 高危·典型 BadUSB），ILI9341 彩屏直观显示
2. **诱捕模式（Device）**：伪装成诱饵（U 盘 / Android 手机 ADB 钩子），插到可疑充电口或陌生电脑，15 秒监听判定"纯充电口 / 有主机识别 / 数据被窃取"

配套 Raspberry Pi Pico 靶机（CircuitPython）：伪装"存储+键盘复合设备"用于验证安检判定。

![外壳装配](case/out/box_assembly.png)

## 功能

| 模式 | 功能 | 判定 |
|---|---|---|
| 安检（Host） | 枚举 VID/PID、接口类、供电 | 三级：安全/注意/高危 |
| 安检·演示 | BOOT 短按切 5 个内置案例 | 无需真设备 |
| 诱捕·U 盘诱饵 | 64×512B RAM 盘，统计读/写 | 纯充电/被识别/被读数据 |
| 诱捕·手机诱饵 | Google Pixel 描述符 + ADB 接口钩子 | ADB 包即现形 |
| 模式切换 | 长按 1.2s，NVS 断电记忆 | 双击换诱饵 |

## 仓库结构

```
firmware/usb_dual/      ESP32-S3 双形态定稿固件（Arduino/ESP32 core 3.x）
firmware/pico_target/   Pico 靶机（CircuitPython 10，零依赖 SSD1306 驱动 + 中文点阵）
case/usb_box.py         外壳参数化建模（trimesh + manifold3d，布尔运算出 STL）
case/out/               可打印 STL、装配图、三视图
tools/read_com.py       串口日志读取
```

详细接线表、烧录命令、按键操作见 [`package/README.md`](package/README.md)。

## 硬件清单

- YD-ESP32-S3（N16R8）
- 2.4" ILI9341 TFT（软 SPI 接线，避开硬件 SPI 兼容问题）
- USB-A 母座探头线（A 母 + 4 根杜邦）
- Raspberry Pi Pico + 0.96" SSD1306 OLED（靶机，可选）
- 6×6 轻触开关（外接 BOOT）
- 充电宝（板载 Type-C 供电）

## 烧录

```bash
FQBN="esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=default,PartitionScheme=huge_app,PSRAM=opi,FlashSize=16M"
arduino-cli compile --fqbn "$FQBN" --output-dir build firmware/usb_dual
arduino-cli upload  -p COM5   --fqbn "$FQBN" --input-dir build
```

## 外壳

参数化生成：改 `case/usb_box.py` 顶部尺寸常量 → `python case/usb_box.py` 重出 STL。
打印：PLA/PETG，层高 0.2，壁 3 圈，填充 20%，无支撑（底盒口朝下、盖面朝下）。

## License

MIT
