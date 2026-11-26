/* ============================================
   USB 哨兵 · 双形态定稿版（安检 + 诱捕，一键切换）
   ---------------------------------------------
   模式 0 = USB 安检仪（Host 枚举，判 BadUSB）
   模式 1 = USB 哨兵（Device 诱饵，抓数据窃取口）
   模式存 NVS，断电记忆；长按 BOOT 1.2s 切换并重启。

   短按 BOOT：
     安检模式 → 演示案例 0..5 循环（无 U 盘也能看结果页）
     诱捕模式 → 开始/再来一轮 15 秒监听

   屏：软件 SPI  CS10 DC5 MOSI11 SCK12 RST4 LED6
   USB: GPIO19=D-  GPIO20=D+   串口日志走 COM(FTDI)
   ============================================ */
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <U8g2_for_Adafruit_GFX.h>
#include <Fonts/FreeMonoBold12pt7b.h>
#include <Preferences.h>
#include "EspUsbHost.h"
#include "USB.h"
#include "USBMSC.h"
#include "esp32-hal-tinyusb.h"
#include "usb_types.h"

#define RGB_PIN   48
#define BTN_PIN    0

Adafruit_ILI9341 tft = Adafruit_ILI9341(10, 5, 11, 12, 4, 13);
U8G2_FOR_ADAFRUIT_GFX u8g2;
Preferences prefs;

// ---------- 配色 ----------
#define C_BG      0x0000
#define C_BAR     0x2104
#define C_TXT     0xFFFF
#define C_DIM     0x8C63
#define C_SAFE    0x05C0
#define C_WARN    0xFD20
#define C_BAD     0xD800
#define C_LINE    0x3186
#define C_ID      0x5FF9
#define C_DEMO    0xFBE0

// ---------- 模式 ----------
static uint8_t g_mode = 0;          // 0=安检 1=诱捕，NVS 持久化
static uint8_t g_bait = 0;          // 诱捕诱饵角色：0=U盘 1=Android手机(ADB)，NVS 持久化

static void rgb(uint8_t r, uint8_t g, uint8_t b) { neopixelWrite(RGB_PIN, r, g, b); }

static void topBar(const char *title, const char *status, uint16_t dot) {
  tft.fillRoundRect(0, 0, 320, 26, 4, C_BAR);
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setForegroundColor(0xCE79);
  u8g2.setBackgroundColor(C_BAR);
  u8g2.setCursor(8, 18); u8g2.print(title);
  tft.fillCircle(262, 13, 4, dot);
  u8g2.setCursor(274, 18); u8g2.print(status);
}

/* =========================================================
   模式 0 · USB 安检仪（接口级判定 + 演示模式）
   ========================================================= */
static const char *classCN(uint8_t cls) {
  switch (cls) {
    case 0x00: return "接口级定义";
    case 0x02: return "调制解调器";
    case 0x03: return "键盘/鼠标 HID";
    case 0x05: return "物理接口";
    case 0x08: return "U 盘/存储";
    case 0x09: return "USB 集线器";
    case 0x0A: return "CDC 数据";
    case 0x0B: return "智能卡";
    case 0x0E: return "摄像头";
    case 0xEF: return "复合设备";
    case 0xE0: return "蓝牙无线";
    case 0xFF: return "厂商自定义";
    default:   return "其他类别";
  }
}

static const char *speedCN(usb_speed_t s) {
  switch (s) {
    case USB_SPEED_LOW:  return "低速 1.5M";
    case USB_SPEED_FULL: return "全速 12M";
    case USB_SPEED_HIGH: return "高速 480M";
    default:             return "未知";
  }
}

static bool hasIf(const DevView &v, uint8_t want) {
  for (uint8_t i = 0; i < v.ifCount; i++) if (v.ifCls[i] == want) return true;
  return false;
}

static Verdict judge(const DevView &v) {
  bool storage = hasIf(v, 0x08) || v.cls == 0x08;
  bool hid     = hasIf(v, 0x03) || v.cls == 0x03;
  bool vendor  = hasIf(v, 0xFF) || v.cls == 0xFF;
  bool fakeId  = (v.vid == 0xFFFF || v.vid == 0x0000 ||
                  v.pid == 0xFFFF || v.pid == 0x0000);

  if (hid && storage)  return {RISK_BAD, "高危", "存储+键盘复合，典型 BadUSB"};
  if (hid)             return {RISK_BAD, "高危", "伪装键盘，无存储接口"};
  if (vendor && fakeId) return {RISK_BAD, "高危", "自定义类 + 伪造厂商ID"};
  if (v.cls == 0xEF && fakeId) return {RISK_BAD, "高危", "异常设备类 + 伪造厂商ID"};
  if (storage || v.cls == 0x00) {
    if (fakeId) return {RISK_WARN, "注意", "厂商ID未注册(FFFF)，无法核实来源"};
    return {RISK_SAFE, "安全", "仅存储接口，未发现窃密特征"};
  }
  return {RISK_WARN, "注意", "非常见设备类别，请确认预期"};
}

static const uint8_t IF_08[] = {0x08};
static const uint8_t IF_03[] = {0x03};
static const uint8_t IF_0803[] = {0x08, 0x03};
static const uint8_t IF_0E[] = {0x0E};

static DevView demoCase(uint8_t n) {
  DevView v{}; v.speed = USB_SPEED_FULL; v.ep0 = 64;
  switch (n) {
    case 1:
      v.vid = 0x0951; v.pid = 0x1666; v.cls = 0x00;
      v.ifCount = 1; memcpy(v.ifCls, IF_08, 1);
      v.maxPowerMa = 100;
      v.product = "DataTraveler 3.0"; v.manufacturer = "Kingston";
      break;
    case 2:
      v.vid = 0xFFFF; v.pid = 0x5678; v.cls = 0x00;
      v.ifCount = 1; memcpy(v.ifCls, IF_08, 1);
      v.maxPowerMa = 100;
      v.product = "Disk 2.0"; v.manufacturer = "USB";
      break;
    case 3:
      v.vid = 0x1234; v.pid = 0xABCD; v.cls = 0x03;
      v.ifCount = 1; memcpy(v.ifCls, IF_03, 1);
      v.maxPowerMa = 100;
      v.product = "USB Keyboard"; v.manufacturer = "(未提供)";
      break;
    case 4:
      v.vid = 0x0781; v.pid = 0x5567; v.cls = 0x00;
      v.ifCount = 2; memcpy(v.ifCls, IF_0803, 2);
      v.maxPowerMa = 200;
      v.product = "Cruzer Blade"; v.manufacturer = "SanDisk";
      break;
    case 5:
      v.vid = 0x046D; v.pid = 0x0825; v.cls = 0x0E;
      v.ifCount = 1; memcpy(v.ifCls, IF_0E, 1);
      v.maxPowerMa = 500;
      v.product = "HD WebCam"; v.manufacturer = "Logitech";
      break;
    default: break;
  }
  return v;
}

static EspUsbHost usb;
static DevView  g_view;
static Verdict  g_verdict = {RISK_WARN, "", ""};
static bool     hasDevice = false;
static bool     screenDirty = true;
static uint8_t  demoCaseIdx = 0;
static uint32_t recognCount = 0;
static uint32_t lastPollMs = 0;

static const uint8_t DEMO_MAX = 5;

static void scannerRgb(Risk r) {
  if (!hasDevice)  { rgb(20, 3, 0); return; }
  if (r == RISK_SAFE)      rgb(0, 40, 0);
  else if (r == RISK_WARN) rgb(40, 26, 0);
  else                     rgb(60, 0, 0);
}

static void drawWait() {
  tft.fillScreen(C_BG);
  topBar("USB 安检仪", "待机", 0x7BEF);
  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  u8g2.setForegroundColor(C_TXT);
  u8g2.setBackgroundColor(C_BG);
  u8g2.setCursor(96, 108); u8g2.print("请插入 U 盘");
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setForegroundColor(C_DIM);
  char buf[44];
  snprintf(buf, sizeof(buf), "累计识别 %u 次", (unsigned)recognCount);
  u8g2.setCursor(112, 146); u8g2.print(buf);
  u8g2.setForegroundColor(C_LINE);
  u8g2.setCursor(36, 200); u8g2.print("短按看演示 · 长按2.5s切诱捕");
  scannerRgb(RISK_SAFE);
}

static void drawDevice() {
  tft.fillScreen(C_BG);
  uint16_t banCol = g_verdict.risk == RISK_SAFE ? C_SAFE
                  : g_verdict.risk == RISK_WARN ? C_WARN : C_BAD;
  topBar("USB 安检仪", demoCaseIdx ? "演示" : "在线", banCol);

  tft.fillRect(0, 30, 320, 40, banCol);
  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  u8g2.setForegroundColor(0x0000);
  u8g2.setBackgroundColor(banCol);
  u8g2.setCursor(10, 57); u8g2.print(g_verdict.title);
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(70, 55); u8g2.print(g_verdict.reason);

  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  u8g2.setForegroundColor(C_TXT);
  u8g2.setBackgroundColor(C_BG);
  u8g2.setCursor(10, 98);
  u8g2.print(g_view.product && g_view.product[0] ? g_view.product : "(未提供产品名)");

  tft.setTextColor(C_ID, C_BG);
  tft.setFont(&FreeMonoBold12pt7b);
  tft.setTextSize(1);
  char idbuf[16];
  snprintf(idbuf, sizeof(idbuf), "%04X:%04X", g_view.vid, g_view.pid);
  tft.setCursor(10, 134);
  tft.print(idbuf);
  tft.setFont();

  tft.drawFastHLine(0, 150, 320, C_LINE);
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setForegroundColor(C_DIM);
  u8g2.setBackgroundColor(C_BG);
  char row[48];
  u8g2.setCursor(10, 172);
  snprintf(row, sizeof(row), "类别  %s", classCN(g_view.cls));
  u8g2.print(row);
  u8g2.setCursor(176, 172);
  snprintf(row, sizeof(row), "速度  %s", speedCN(g_view.speed));
  u8g2.print(row);

  u8g2.setCursor(10, 194);
  if (g_view.ifCount == 0) {
    u8g2.print("接口  无(设备级定义)");
  } else {
    char ifs[24] = "";
    for (uint8_t i = 0; i < g_view.ifCount && strlen(ifs) < 20; i++) {
      char t[6];
      snprintf(t, sizeof(t), "%s%02X", i ? "+" : "", g_view.ifCls[i]);
      strncat(ifs, t, sizeof(ifs) - strlen(ifs) - 1);
    }
    snprintf(row, sizeof(row), "接口  %u 个  %s", g_view.ifCount, ifs);
    u8g2.print(row);
  }
  u8g2.setCursor(176, 194);
  snprintf(row, sizeof(row), "供电  %u mA", g_view.maxPowerMa);
  u8g2.print(row);

  tft.drawFastHLine(0, 206, 320, C_LINE);
  u8g2.setCursor(10, 226);
  if (demoCaseIdx) {
    u8g2.setForegroundColor(C_DEMO);
    snprintf(row, sizeof(row), "演示案例 %u/%u · 短按切换",
             demoCaseIdx, DEMO_MAX);
  } else {
    snprintf(row, sizeof(row), "厂商  %s",
             g_view.manufacturer && g_view.manufacturer[0] ? g_view.manufacturer
                                                          : "(未提供)");
  }
  u8g2.print(row);

  scannerRgb(g_verdict.risk);
}

static void refreshScreen() {
  if (!screenDirty) return;
  screenDirty = false;
  if (hasDevice) drawDevice(); else drawWait();
}

static void viewFromUsb(const EspUsbHostDeviceInfo &d, DevView &v) {
  v = DevView{};
  v.vid = d.vid; v.pid = d.pid; v.cls = d.deviceClass;
  v.maxPowerMa = d.configurationMaxPower * 2;
  v.ep0 = d.maxPacketSize0;
  v.speed = d.speed;
  v.product = d.product;
  v.manufacturer = d.manufacturer;
  EspUsbHostInterfaceInfo arr[6];
  size_t n = usb.getInterfaces(d.address, arr, sizeof(arr) / sizeof(arr[0]));
  for (size_t i = 0; i < n && v.ifCount < 6; i++)
    v.ifCls[v.ifCount++] = arr[i].interfaceClass;
}

static void applyDemo() {
  if (demoCaseIdx == 0) {
    hasDevice = false;
    screenDirty = true;
    Serial.println("[demo] 退出演示，回到真实检测");
    return;
  }
  g_view = demoCase(demoCaseIdx);
  g_verdict = judge(g_view);
  hasDevice = true;
  screenDirty = true;
  Serial.printf("[demo] 案例 %u/%u  产品=%s  VID:PID=%04X:%04X  接口%u个  判定=%s：%s\n",
                demoCaseIdx, DEMO_MAX,
                g_view.product ? g_view.product : "?",
                g_view.vid, g_view.pid, g_view.ifCount,
                g_verdict.title, g_verdict.reason);
}

static const char *speedName(usb_speed_t s) {
  switch (s) {
    case USB_SPEED_LOW:  return "Low (1.5 Mbps)";
    case USB_SPEED_FULL: return "Full (12 Mbps)";
    case USB_SPEED_HIGH: return "High (480 Mbps)";
    default:             return "unknown";
  }
}

static void setupScanner() {
  prefs.begin("usbsec", false);
  recognCount = prefs.getUInt("count", 0);

  usb.onDeviceConnected([](const EspUsbHostDeviceInfo &d) {
    if (demoCaseIdx) return;
    viewFromUsb(d, g_view);
    g_verdict = judge(g_view);
    hasDevice = true;
    screenDirty = true;
    recognCount++;
    prefs.putUInt("count", recognCount);

    Serial.println();
    Serial.println("[+] ====== 设备接入 ======");
    Serial.printf("    VID:PID      = %04X:%04X\n", d.vid, d.pid);
    Serial.printf("    厂商         = %s\n", d.manufacturer[0] ? d.manufacturer : "(未提供)");
    Serial.printf("    产品         = %s\n", d.product[0] ? d.product : "(未提供)");
    Serial.printf("    速度         = %s\n", speedName(d.speed));
    Serial.printf("    设备类       = 0x%02X  子类 0x%02X  协议 0x%02X\n",
                  d.deviceClass, d.deviceSubClass, d.deviceProtocol);
    Serial.printf("    供电需求     = %u mA\n", d.configurationMaxPower * 2);
    Serial.printf("    接口         = %u 个：", g_view.ifCount);
    for (uint8_t i = 0; i < g_view.ifCount; i++) Serial.printf("0x%02X ", g_view.ifCls[i]);
    Serial.println();
    Serial.printf("    判定         = %s：%s\n", g_verdict.title, g_verdict.reason);
    Serial.println("[+] ========================");
  });

  usb.onDeviceDisconnected([](const EspUsbHostDeviceInfo &d) {
    if (demoCaseIdx) return;
    hasDevice = false;
    screenDirty = true;
    Serial.printf("[-] 设备断开 VID:PID=%04X:%04X\n", d.vid, d.pid);
  });

  if (!usb.begin()) {
    Serial.printf("!! usb.begin 失败: %s\n", usb.lastErrorName());
    tft.fillScreen(C_BAD);
  }
  screenDirty = true;
  Serial.println("[scanner] USB Host 已启动。短按 BOOT 看演示案例，长按 1.2s 切诱捕。");
}

static void loopScanner() {
  uint32_t now = millis();
  if (now - lastPollMs >= 2000) {
    lastPollMs = now;
    if (!demoCaseIdx) {
      size_t n = usb.deviceCount();
      if (n == 0 && hasDevice) { hasDevice = false; screenDirty = true; }
      if (n > 0 && !hasDevice) { hasDevice = true; screenDirty = true; }
      Serial.println(n ? "[poll] 设备在线" : "[poll] 等待设备...");
    }
  }
  refreshScreen();
}

/* =========================================================
   模式 1 · USB 哨兵（诱饵存储设备，抓数据窃取口）
   ========================================================= */
USBMSC msc;

static const uint32_t BLOCK_COUNT = 64;
static const uint16_t BLOCK_SIZE  = 512;
static uint8_t ramdisk[BLOCK_COUNT * BLOCK_SIZE];

static volatile uint32_t readCnt = 0, writeCnt = 0, startStopCnt = 0;
static volatile uint32_t readBytes = 0;
static volatile uint32_t firstReadMs = 0;

// ---- 手机形态（ADB 陷阱）统计 ----
static volatile uint32_t adbPkts = 0, adbBytes = 0;

// ADB 接口描述符：0xFF/0x42/0x01 + 一对 bulk 端点
// —— adb.exe 扫描 USB 总线就是认这个签名，看到就试图 adb connect
static uint16_t adb_load_desc(uint8_t *dst, uint8_t *itf) {
  uint8_t str_index = tinyusb_add_string_descriptor("ADB");
  uint8_t ep = tinyusb_get_free_duplex_endpoint();
  uint8_t d[23] = {
    9, 0x04, *itf, 0, 2, 0xFF, 0x42, 0x01, str_index,   // 接口描述符
    7, 0x05, ep, 0x02, 64, 0, 0,                        // EP OUT bulk
    7, 0x05, (uint8_t)(0x80 | ep), 0x02, 64, 0, 0,      // EP IN bulk
  };
  memcpy(dst, d, sizeof d);
  *itf += 1;
  return sizeof d;
}

static int32_t cbRead(uint32_t lba, uint32_t offset, void *buffer, uint32_t bufsize) {
  if (readCnt == 0) firstReadMs = millis();
  readCnt++;
  readBytes += bufsize;
  memset(buffer, 0, bufsize);
  uint32_t pos = lba * BLOCK_SIZE + offset;
  if (pos + bufsize <= sizeof(ramdisk)) memcpy(buffer, ramdisk + pos, bufsize);
  return bufsize;
}

static int32_t cbWrite(uint32_t lba, uint32_t offset, uint8_t *buffer, uint32_t bufsize) {
  writeCnt++;
  uint32_t pos = lba * BLOCK_SIZE + offset;
  if (pos + bufsize <= sizeof(ramdisk)) memcpy(ramdisk + pos, buffer, bufsize);
  return bufsize;
}

static bool cbStartStop(uint8_t powerCondition, bool start, bool loadEject) {
  startStopCnt++;
  return true;
}

static Phase  phase = PH_IDLE;
static DVerdict dVerdict = V_SAFE;
static uint32_t armMs = 0;
static const uint32_t WINDOW_MS = 15000;
static int32_t lastShownSec = -1;

static const char *verdictTitle(int v) {
  if (g_bait == 1) {
    return v == V_SAFE ? "纯充电口 · 安全" : "有人试图 ADB 访问";
  }
  return v == V_SAFE ? "纯充电口 · 安全"
       : v == V_WARN ? "有主机在识别我"
                     : "有人在读我的数据";
}
static const char *verdictReason(int v) {
  if (g_bait == 1) {
    return v == V_SAFE ? "15 秒内零 ADB 访问，此口只供电"
                       : "收到 ADB 请求包，疑似套取手机数据";
  }
  return v == V_SAFE ? "15 秒内零数据访问，此口只供电"
       : v == V_WARN ? "收到少量读取，不是纯充电口"
                     : "持续读取扇区，疑似数据窃取";
}

static void drawIdle() {
  tft.fillScreen(C_BG);
  topBar("USB 哨兵 · 诱捕", "待机", 0x7BEF);
  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  u8g2.setForegroundColor(C_TXT);
  u8g2.setBackgroundColor(C_BG);
  u8g2.setCursor(28, 96);
  u8g2.print(g_bait == 1 ? "本机已伪装成 Android 手机" : "本机已伪装成 U 盘");
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setForegroundColor(C_DIM);
  if (g_bait == 1) {
    u8g2.setCursor(28, 126); u8g2.print("钩子：ADB 接口，谁连谁现形");
    u8g2.setCursor(28, 150); u8g2.print("插到可疑充电口，短按 BOOT 监听 15 秒");
  } else {
    u8g2.setCursor(28, 126); u8g2.print("1. 插到可疑充电口 / 陌生电脑");
    u8g2.setCursor(28, 150); u8g2.print("2. 短按 BOOT 开始 15 秒监听");
  }
  u8g2.setForegroundColor(C_LINE);
  u8g2.setCursor(16, 200);
  u8g2.print("双击换诱饵 · 长按1.2s切安检");
  rgb(20, 3, 0);
}

static void drawArmed() {
  tft.fillScreen(C_BG);
  topBar("USB 哨兵 · 诱捕", "监听中", C_ID);
  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  u8g2.setForegroundColor(C_TXT);
  u8g2.setBackgroundColor(C_BG);
  u8g2.setCursor(20, 76);
  u8g2.print(g_bait == 1 ? "等待 adb 客户端上钩…" : "等待主机搭话…");
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setForegroundColor(C_DIM);
  u8g2.setCursor(20, 106);
  u8g2.print(g_bait == 1 ? "纯充电口不会发任何 ADB 数据" : "纯充电口全程不会发任何数据");
  tft.drawFastHLine(0, 130, 320, C_LINE);
  rgb(0, 0, 40);
  lastShownSec = -1;
}

static void tickArmed() {
  uint32_t el = millis() - armMs;
  int32_t sec = (int32_t)((WINDOW_MS - el + 999) / 1000);
  if (sec == lastShownSec) return;
  lastShownSec = sec;

  tft.fillRect(0, 132, 320, 100, C_BG);
  tft.setTextColor(C_ID, C_BG);
  tft.setFont(&FreeMonoBold12pt7b);
  char buf[12];
  snprintf(buf, sizeof(buf), "%2d s", (int)sec);
  tft.setCursor(20, 178);
  tft.print(buf);
  tft.setFont();

  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setForegroundColor(C_DIM);
  u8g2.setBackgroundColor(C_BG);
  char row[40];
  u8g2.setCursor(140, 160);
  snprintf(row, sizeof(row), "读取 %u 次", (unsigned)readCnt);
  u8g2.print(row);
  u8g2.setCursor(140, 184);
  snprintf(row, sizeof(row), "写入 %u 次", (unsigned)writeCnt);
  u8g2.print(row);
}

static void drawResult() {
  tft.fillScreen(C_BG);
  uint16_t col = dVerdict == V_SAFE ? C_SAFE : dVerdict == V_WARN ? C_WARN : C_BAD;
  topBar("USB 哨兵 · 诱捕", "判定", col);

  tft.fillRect(0, 30, 320, 56, col);
  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  u8g2.setForegroundColor(0x0000);
  u8g2.setBackgroundColor(col);
  u8g2.setCursor(12, 56); u8g2.print(verdictTitle(dVerdict));
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setCursor(12, 78); u8g2.print(verdictReason(dVerdict));

  tft.drawFastHLine(0, 96, 320, C_LINE);
  u8g2.setFont(u8g2_font_wqy12_t_gb2312);
  u8g2.setForegroundColor(C_DIM);
  u8g2.setBackgroundColor(C_BG);
  char row[44];
  if (g_bait == 1) {
    u8g2.setCursor(12, 124);
    snprintf(row, sizeof(row), "ADB包  %u 次", (unsigned)adbPkts);
    u8g2.print(row);
    u8g2.setCursor(176, 124);
    snprintf(row, sizeof(row), "字节  %u", (unsigned)adbBytes);
    u8g2.print(row);
    u8g2.setCursor(12, 150);
    snprintf(row, sizeof(row), "诱饵  Android 手机 (ADB)");
    u8g2.print(row);
    u8g2.setCursor(176, 150);
    snprintf(row, sizeof(row), "伪装  %04X:%04X", 0x18D1, 0x4EE7);
    u8g2.print(row);
  } else {
    u8g2.setCursor(12, 124);
    snprintf(row, sizeof(row), "读取  %u 次", (unsigned)readCnt);
    u8g2.print(row);
    u8g2.setCursor(176, 124);
    snprintf(row, sizeof(row), "写入  %u 次", (unsigned)writeCnt);
    u8g2.print(row);

    u8g2.setCursor(12, 150);
    snprintf(row, sizeof(row), "传输  %u 字节", (unsigned)readBytes);
    u8g2.print(row);
    u8g2.setCursor(176, 150);
    snprintf(row, sizeof(row), "启停  %u 次", (unsigned)startStopCnt);
    u8g2.print(row);
  }

  if (readCnt > 0) {
    u8g2.setCursor(12, 176);
    uint32_t d = (firstReadMs > armMs) ? (firstReadMs - armMs) : 0;
    snprintf(row, sizeof(row), "首次访问在开始后 %u ms", (unsigned)d);
    u8g2.print(row);
  }

  tft.drawFastHLine(0, 196, 320, C_LINE);
  u8g2.setForegroundColor(C_LINE);
  u8g2.setCursor(12, 222);
  u8g2.print("短按下一轮 · 双击换诱饵 · 长按切安检");

  if (dVerdict == V_SAFE)      rgb(0, 40, 0);
  else if (dVerdict == V_WARN) rgb(40, 26, 0);
  else                         rgb(60, 0, 0);
}

static void armRound() {
  readCnt = writeCnt = startStopCnt = 0;
  readBytes = 0;
  firstReadMs = 0;
  adbPkts = 0;
  adbBytes = 0;
  armMs = millis();
  phase = PH_ARMED;
  drawArmed();
  Serial.println();
  Serial.printf("[sentinel] ==== 开始监听 15 秒（诱饵=%s）====\n",
                g_bait == 1 ? "Android手机/ADB" : "U盘/MSC");
}

static void finishRound() {
  phase = PH_DONE;
  if (g_bait == 1) {
    dVerdict = (adbPkts == 0) ? V_SAFE : V_BAD;
  } else {
    if (readCnt == 0)                 dVerdict = V_SAFE;
    else if (readCnt <= 2 && writeCnt == 0) dVerdict = V_WARN;
    else                              dVerdict = V_BAD;
  }
  drawResult();
  if (g_bait == 1) {
    Serial.printf("[sentinel] 结果=%s  ADB包=%u  字节=%u\n",
                  verdictTitle(dVerdict), (unsigned)adbPkts, (unsigned)adbBytes);
  } else {
    Serial.printf("[sentinel] 结果=%s  读%u次/%u字节  写%u次  启停%u次\n",
                  verdictTitle(dVerdict), (unsigned)readCnt, (unsigned)readBytes,
                  (unsigned)writeCnt, (unsigned)startStopCnt);
  }
}

static void setupDecoy() {
  if (g_bait == 1) {
    // ===== 手机形态：伪装 Google Pixel，钩子是标准 ADB 接口 =====
    tinyusb_enable_interface(USB_INTERFACE_VENDOR, 23, adb_load_desc);
    USB.VID(0x18D1);              // Google
    USB.PID(0x4EE7);              // Nexus/Pixel 复合设备
    USB.manufacturerName("Google");
    USB.productName("Pixel");
    USB.serialNumber("TRAP-0001");
    USB.begin();
    phase = PH_IDLE;
    drawIdle();
    rgb(20, 3, 0);
    Serial.println("[sentinel] 已伪装成 Android 手机（ADB 钩子）。短按 BOOT 开始监听。");
    return;
  }

  // ===== U 盘形态：伪装成存储设备 =====
  memset(ramdisk, 0, sizeof(ramdisk));
  const char *tag = "USB SENTINEL DECOY - no real data here";
  memcpy(ramdisk, tag, strlen(tag));

  msc.vendorID("USB");
  msc.productID("Sentinel Decoy");
  msc.productRevision("1.0");
  msc.onRead(cbRead);
  msc.onWrite(cbWrite);
  msc.onStartStop(cbStartStop);
  msc.mediaPresent(true);
  msc.isWritable(true);
  msc.begin(BLOCK_COUNT, BLOCK_SIZE);

  USB.VID(0x1209);
  USB.PID(0x0001);
  USB.manufacturerName("USB Sentinel");
  USB.productName("Sentinel Decoy");
  USB.serialNumber("SNT-0001");
  USB.begin();

  phase = PH_IDLE;
  drawIdle();
  rgb(20, 3, 0);
  Serial.println("[sentinel] 已枚举为存储设备（哨兵诱饵）。短按 BOOT 开始一轮检测。");
}

static void loopDecoy() {
  if (g_bait == 1 && phase == PH_ARMED) {
    // 轮询 ADB 通道：主机 adb daemon 一连就会 bulk 发包（CNXN 等）
    uint32_t n = tud_vendor_n_available(0);
    if (n) {
      uint8_t buf[64];
      uint32_t r = tud_vendor_n_read(0, buf, sizeof buf);
      if (r) { adbPkts++; adbBytes += r; }
    }
  }
  if (phase == PH_ARMED) {
    tickArmed();
    if (readCnt > 0 && dVerdict != V_BAD) {
      rgb(40, 26, 0);
    }
    if (millis() - armMs >= WINDOW_MS) finishRound();
  }
}

/* =========================================================
   公共部分：按键（短按=当前模式功能，长按 1.2s=切换模式）
   ========================================================= */
static void switchMode() {
  uint8_t nm = g_mode ? 0 : 1;
  prefs.putUChar("mode", nm);
  tft.fillScreen(C_BAR);
  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  u8g2.setForegroundColor(C_TXT);
  u8g2.setBackgroundColor(C_BAR);
  u8g2.setCursor(70, 110);
  u8g2.print(nm ? "切换到 诱捕模式…" : "切换到 安检模式…");
  Serial.printf("[mode] 切换到 %s 模式，重启生效\n", nm ? "诱捕" : "安检");
  delay(400);
  ESP.restart();
}

static void switchBait() {
  uint8_t nb = g_bait ? 0 : 1;
  prefs.putUChar("bait", nb);
  tft.fillScreen(C_BAR);
  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  u8g2.setForegroundColor(C_TXT);
  u8g2.setBackgroundColor(C_BAR);
  u8g2.setCursor(56, 110);
  u8g2.print(nb ? "诱饵切换为 手机(ADB)…" : "诱饵切换为 U 盘…");
  Serial.printf("[bait] 诱饵切换为 %s，重启生效\n", nb ? "Android手机/ADB" : "U盘/MSC");
  delay(400);
  ESP.restart();
}

static void handleBootKey() {
  static bool     down = false;
  static uint32_t tDown = 0;
  static bool     longFired = false;
  static uint8_t  clicks = 0;          // 松手计次，350ms 内第二下 = 双击
  static uint32_t tRelease = 0;

  bool pressed = (digitalRead(BTN_PIN) == LOW);
  uint32_t now = millis();

  if (pressed && !down) { down = true; tDown = now; longFired = false; return; }

  if (pressed && down) {
    if (!longFired && (now - tDown) >= 1200) {   // 长按 1.2s：切模式（通用）
      longFired = true;
      clicks = 0;
      switchMode();
    }
    return;
  }

  if (!pressed && down) {                        // 松手
    down = false;
    if (longFired) return;
    if ((now - tDown) < 60) return;
    clicks++;
    tRelease = now;
    return;
  }

  // 空闲态：等待判定单击还是双击
  if (clicks > 0 && (now - tRelease) >= 350) {
    if (clicks >= 2) {                           // 双击：换诱饵
      clicks = 0;
      if (g_mode == 1) switchBait();
      return;
    }
    clicks = 0;                                  // 单击：原有功能
    if (g_mode == 0) {
      demoCaseIdx = (demoCaseIdx + 1 > DEMO_MAX) ? 0 : demoCaseIdx + 1;
      applyDemo();
    } else {
      if (phase == PH_IDLE || phase == PH_DONE) armRound();
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("==== USB 哨兵 · 双形态定稿版（安检 + 诱捕）====");

  pinMode(BTN_PIN, INPUT_PULLUP);
  pinMode(6, OUTPUT);
  digitalWrite(6, HIGH);          // 屏背光，必须全程拉高

  tft.begin();
  tft.setRotation(1);
  u8g2.begin(tft);
  tft.fillScreen(C_BG);

  prefs.begin("usbsec", false);
  g_mode = prefs.getUChar("mode", 0);
  if (g_mode > 1) g_mode = 0;
  g_bait = prefs.getUChar("bait", 0);
  if (g_bait > 1) g_bait = 0;
  Serial.printf("[mode] 当前模式 = %u（%s）  诱饵 = %u（%s）\n",
                g_mode, g_mode ? "诱捕" : "安检",
                g_bait, g_bait ? "Android手机/ADB" : "U盘/MSC");

  if (g_mode == 0) setupScanner();
  else             setupDecoy();
}

void loop() {
  handleBootKey();
  if (g_mode == 0) loopScanner();
  else             loopDecoy();
  delay(10);
}
