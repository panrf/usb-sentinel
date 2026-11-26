# -*- coding: utf-8 -*-
"""装配示意图 v2：盖子翻面展示屏/开关安装位，ESP32板、探头线装盒内"""
import numpy as np
import trimesh
from trimesh.creation import box as B, cylinder as CYL
from trimesh.transformations import rotation_matrix
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from render_box import render_mesh

plt.rcParams["font.sans-serif"] = ["Microsoft YaHei"]

BOT = trimesh.load("out/usb_box_bottom.stl")
LID = trimesh.load("out/usb_box_lid.stl")

def _box(cx, cy, cz, w, d, h):
    return B(extents=[w, d, h]).apply_translation([cx, cy, cz])

def _tube(p0, p1, r=0.9, seg=8):
    p0, p1 = np.array(p0, float), np.array(p1, float)
    d = p1 - p0; L = np.linalg.norm(d)
    m = CYL(radius=r, height=L, sections=seg)
    ax = np.cross([0, 0, 1], d / L)
    n = np.linalg.norm(ax)
    if n > 1e-9:
        m.apply_transform(rotation_matrix(np.arccos(np.dot([0, 0, 1], d / L)), ax / n))
    m.apply_translation((p0 + p1) / 2)
    return m

# ---------- 盖子组（盖子局部坐标：板面 z0..3） ----------
def lid_group_parts():
    parts = []
    parts.append(("lid", LID, "#e0a83c"))
    parts.append(("scr_pcb",  _box(55, 37, 0.7, 62, 50, 1.6), "#c62828"))     # 屏PCB(顶到压边)
    parts.append(("scr_glass", _box(55, 37, 2.2, 50.5, 39, 1.4), "#111111"))  # 玻璃面(与盖面齐平)
    parts.append(("scr_pins", _box(55, 13.5, -1.4, 45, 6, 2.0), "#333333"))   # 背面排针
    parts.append(("btn_body", _box(55, 6, -2.9, 6, 6, 3.2), "#111111"))       # 轻触开关(屏下方)
    parts.append(("btn_pin",  _box(55, 6, -0.7, 3.5, 3.5, 1.6), "#999999"))   # 顶针(入孔)
    return parts

def flip_lid_group(z_at):
    """盖子组整体抬升 z_at（不翻转）"""
    out = []
    for name, m, c in lid_group_parts():
        mm = m.copy()
        mm.apply_translation([0, 0, z_at])
        out.append((mm, c, name))
    return out

# ---------- 盒内件（世界坐标：板躺盒底导轨上，Type-C 朝 x- 端） ----------
def board_parts():
    p = [(_box(55, 25, 8.3, 55, 27, 1.6), "#263238", "esp32_pcb")]
    for yy in (13.0, 37.0):
        p.append((_box(55, yy, 10.8, 55, 2.5, 3.0), "#f2c14e", "hdr"))
    p.append((_box(6.5, 25, 9.2, 7, 9, 2.4), "#4a4a4a", "typec"))
    return p

def pigtail_parts():
    return [(_box(106.5, 40, 13.5, 10, 21, 11), "#1a1a1a", "usb_recept"),
            (_tube([101, 40, 13.5], [80, 40, 12], 1.4), "#1a1a1a", "cable"),
            (_tube([80, 40, 12], [72, 36, 10], 1.4), "#1a1a1a", "cable")]

def wire_parts():
    out = []
    for i in range(9):
        x0 = 40 + i * 2.5
        y1 = 13.0 + (i % 2) * 24
        out.append((_tube([x0, 13.5, 26.0], [x0 - 4, y1, 12.2], 0.8), "#777777", "wire"))
    return out

def btn_parts(z_at=0):
    return []

fig = plt.figure(figsize=(17, 9), facecolor="white")

# ---- 左：爆炸装配图 ----
ax = fig.add_subplot(1, 2, 1)
items = [((BOT, "#9aa0a6", "box"))]
items += board_parts() + pigtail_parts() + wire_parts()
items += [(m, c, n) for m, c, n in flip_lid_group(52)]

for m, c, n in items:
    render_mesh(m, 26, -55, c, ax)
ax.set_xlim(-75, 185); ax.set_ylim(-65, 145); ax.axis("off")
ax.set_title("爆炸装配图（从上往下装）", fontsize=14, fontweight="bold")
ax.annotate("① 屏从盒内顶进盖子腔（压边卡住）", xy=(-72, 118),
            fontsize=11, color="#b71c1c", fontweight="bold")
ax.annotate("② BOOT轻触开关粘盖内屏下方\n    顶针对准按钮孔", xy=(112, 100),
            fontsize=11, color="#33691e", fontweight="bold")
ax.annotate("③ 盖子扣到底盒", xy=(-72, 40),
            fontsize=11, color="#e65100", fontweight="bold")
ax.annotate("④ ESP32板躺盒底导轨\n    Type-C朝左对电源孔", xy=(15, -40),
            fontsize=11, color="#1a237e", fontweight="bold")
ax.annotate("⑤ USB探头线穿右墙孔", xy=(115, -30),
            fontsize=11, color="#4a148c", fontweight="bold")
ax.annotate("⑥ 屏排线/按钮线向下接到板", xy=(-72, -22),
            fontsize=11, color="#37474f", fontweight="bold")

# ---- 右：整机 ----
ax = fig.add_subplot(1, 2, 2)
items = [((BOT, "#9aa0a6", "box"))]
items += board_parts() + pigtail_parts() + wire_parts()
for m, c, n in flip_lid_group(28.0):
    items.append((m, c, n))

for m, c, n in items:
    render_mesh(m, 24, -55, c, ax)
ax.set_xlim(-75, 185); ax.set_ylim(-65, 145); ax.axis("off")
ax.set_title("整机合体（屏朝上 · 按钮在屏下方）", fontsize=14, fontweight="bold")

plt.tight_layout()
plt.savefig("out/box_assembly.png", dpi=130, facecolor="white")
print("saved")
