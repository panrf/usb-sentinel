// usb_types.h —— 共用类型定义（避免 Arduino .ino 自动原型重排问题）
#pragma once

enum Risk { RISK_SAFE = 0, RISK_WARN = 1, RISK_BAD = 2 };

struct Verdict {
  Risk risk;
  const char *title;
  const char *reason;
};

struct DevView {
  uint16_t vid, pid;
  uint8_t  cls;
  uint8_t  ifCount;
  uint8_t  ifCls[6];
  uint8_t  maxPowerMa;
  uint8_t  ep0;
  usb_speed_t speed;
  const char *product;
  const char *manufacturer;
};

enum Phase { PH_IDLE = 0, PH_ARMED = 1, PH_DONE = 2 };
enum DVerdict { V_SAFE = 0, V_WARN = 1, V_BAD = 2 };
