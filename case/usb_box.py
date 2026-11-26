# -*- coding: utf-8 -*-
"""
USB 安检仪外壳（参数化，3D 打印用）
生成：out/usb_box_bottom.stl  底盒
      out/usb_box_lid.stl     盖子（含屏窗口 + BOOT 按钮孔）
布局：
  - 盖子装 ILI9341 屏（沉入式，屏面与盖面几乎齐平）
  - 底盒内 ESP32 板放在两根导轨上，Type-C 电源口朝左端
  - 右侧墙开矩形孔装 USB-A 母头探头线
  - 盖上 BOOT 按钮孔（⌀7，贴 6x6 轻触开关，从里面顶出来按）
单位 mm，Z 向上。
"""
import os
import numpy as np
import trimesh
from trimesh.creation import box as B
from trimesh.creation import cylinder as CYL
from trimesh.transformations import rotation_matrix

# ---------------- 参数（不合适改这里重跑即可） ----------------
# 外壳
BOX_W, BOX_D, BOX_H = 110.0, 74.0, 28.0   # 外形 长(x) 宽(y) 高(z)
WALL, FLOOR = 2.5, 2.5
LID_PLATE = 3.0                            # 盖板厚
LID_SKIRT = 8.0                            # 盖裙边深（套在底盒外壁上）
FIT = 0.4                                  # 盖裙边与底盒外壁的间隙（单边）

# 屏幕 ILI9341 2.4寸（红板）
SCR_PCB_W, SCR_PCB_H = 62.0, 50.0          # PCB 尺寸（待用户实测确认）
SCR_WIN_W, SCR_WIN_H = 50.5, 39.0          # 显示窗口（2.4寸 4:3 48.6x36.7 稍放大）
SCR_BEZEL_W, SCR_BEZEL_H = 58.0, 46.0      # 盖面开孔（压边每边盖住 PCB 2mm）
SCR_WIRE_SLOT = (40.0, 6.0)                # 屏排线过线槽（长x宽）

# ESP32 主板（YD-ESP32-S3，待确认）
ESP_W, ESP_D, ESP_H = 55.0, 27.0, 12.0     # 板长 板宽 带元件高
RAIL_GAP = ESP_D + 1.4                     # 导轨内侧间距（留 0.7 单边）

# 开孔
USB_HOLE_W, USB_HOLE_H = 24.0, 13.0        # USB-A 母头面板孔（探头线）
PWR_HOLE_W, PWR_HOLE_H = 12.0, 9.0         # Type-C 电源线孔
BTN_D = 7.0                                # BOOT 按钮孔径（6mm 开关）
BTN_X, BTN_Y = 55.0, 6.0                   # 按钮位置：盖面屏下方居中

def _box(cx, cy, cz, w, d, h):
    return B(extents=[w, d, h]).apply_translation([cx, cy, cz])

def _cyl(cx, cy, z0, z1, r, seg=64):
    m = CYL(radius=r, height=z1 - z0, sections=seg)
    m.apply_translation([cx, cy, (z0 + z1) / 2])
    return m

def build_bottom():
    cx, cy = BOX_W / 2, BOX_D / 2
    outer = _box(cx, cy, BOX_H / 2, BOX_W, BOX_D, BOX_H)
    cav = _box(cx, cy, FLOOR + (BOX_H - FLOOR) / 2,
               BOX_W - 2 * WALL, BOX_D - 2 * WALL, BOX_H - FLOOR)
    tray = trimesh.boolean.difference([outer, cav])

    # ESP32 导轨（板躺盒底、正面朝上，Type-C 朝 x- 端）
    by = 25.0
    half = RAIL_GAP / 2
    for yy in (by - half - 1.5, by + half + 1.5):
        tray = trimesh.boolean.union(
            [tray, _box(cx, yy, FLOOR + 2.5, 58.0, 3.0, 5.0)])

    # 右墙 USB 探头线孔（z 7~20）
    usb = _box(BOX_W - WALL / 2, 40.0, 13.5, WALL + 2, USB_HOLE_W, USB_HOLE_H)
    tray = trimesh.boolean.difference([tray, usb])
    # 左墙电源孔（对准板子 Type-C，z 7~16）
    pwr = _box(WALL / 2, by, 11.5, WALL + 2, PWR_HOLE_W, PWR_HOLE_H)
    tray = trimesh.boolean.difference([tray, pwr])

    return tray

def build_lid():
    cx, cy = BOX_W / 2, BOX_D / 2
    ow, od = BOX_W + 2 * FIT, BOX_D + 2 * FIT   # 裙边外形（套在外面）
    plate = _box(cx, cy, LID_PLATE / 2, BOX_W, BOX_D, LID_PLATE)
    skirt_o = _box(cx, cy, -LID_SKIRT / 2, ow, od, LID_SKIRT)
    skirt_i = _box(cx, cy, -LID_SKIRT / 2, ow - 2 * WALL, od - 2 * WALL, LID_SKIRT + 1)
    lid = trimesh.boolean.union([plate, trimesh.boolean.difference([skirt_o, skirt_i])])

    # 屏安装腔分两段：下段全宽（屏PCB推入），上段收窄成压边
    cav_lo = _box(cx, cy, 0.7, SCR_PCB_W + 1, SCR_PCB_H + 1, 1.7)          # z -0.15..1.55
    lid = trimesh.boolean.difference([lid, cav_lo])
    bezel = _box(cx, cy, 2.3, SCR_BEZEL_W, SCR_BEZEL_H, 1.7)               # z 1.45..3.15
    lid = trimesh.boolean.difference([lid, bezel])
    # 显示窗口（穿过玻璃位置）
    win = _box(cx, cy, LID_PLATE / 2, SCR_WIN_W, SCR_WIN_H, LID_PLATE + 1)
    lid = trimesh.boolean.difference([lid, win])
    # 屏排线过线槽（下缘，全贯通）
    sw, sh = SCR_WIRE_SLOT
    slot = _box(cx, cy - (SCR_PCB_H + 1) / 2 + sh / 2 + 0.5, LID_PLATE / 2, sw, sh, LID_PLATE + 1)
    lid = trimesh.boolean.difference([lid, slot])

    # BOOT 按钮孔（盖面屏下方）+ 内导向圈（胶粘 6x6 开关）
    lid = trimesh.boolean.difference([lid, _cyl(BTN_X, BTN_Y, -LID_SKIRT, LID_PLATE + 0.5, BTN_D / 2)])
    collar_o = _cyl(BTN_X, BTN_Y, -4.5, 0, 5.5)
    collar_i = _cyl(BTN_X, BTN_Y, -5.0, 0.5, 3.7)
    lid = trimesh.boolean.union([lid, trimesh.boolean.difference([collar_o, collar_i])])
    return lid

def main():
    os.makedirs("out", exist_ok=True)
    bottom, lid = build_bottom(), build_lid()
    bottom.export("out/usb_box_bottom.stl")
    lid.export("out/usb_box_lid.stl")
    print("bottom bounds", bottom.bounds.round(2).tolist(),
          "watertight", bottom.is_watertight, "vol", int(bottom.volume))
    print("lid    bounds", lid.bounds.round(2).tolist(),
          "watertight", lid.is_watertight, "vol", int(lid.volume))

if __name__ == "__main__":
    main()
