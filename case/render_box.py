# -*- coding: utf-8 -*-
"""渲染清晰的产品预览图：分解等轴测 + 盖子俯视 + 底盒俯视，带中文标注"""
import numpy as np
import trimesh
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon as MPl
from matplotlib.collections import PatchCollection

plt.rcParams["font.sans-serif"] = ["Microsoft YaHei"]
plt.rcParams["axes.unicode_minus"] = False

BOT = trimesh.load("out/usb_box_bottom.stl")
LID = trimesh.load("out/usb_box_lid.stl")

def render_mesh(mesh, elev_deg, azim_deg, color, ax, light=(0.3, -0.5, 0.8)):
    """手工投影 + 画家算法，带简单兰伯特光照"""
    e, a = np.radians(elev_deg), np.radians(azim_deg)
    # 视线方向（从相机指向原点）
    view = np.array([np.cos(e)*np.cos(a), np.cos(e)*np.sin(a), np.sin(e)])
    right = np.array([-np.sin(a), np.cos(a), 0.0])
    up = np.cross(view, right); up /= np.linalg.norm(up)
    V = mesh.vertices
    xy = np.stack([V @ right, V @ up], axis=1)
    depth = V @ view
    tris = mesh.faces
    tz = depth[tris].mean(axis=1)
    order = np.argsort(tz)             # 远的先画
    # 光照
    n = mesh.face_normals
    lam = np.clip(n @ np.array(light), 0, 1) * 0.75 + 0.25
    base = np.array(matplotlib.colors.to_rgb(color))
    patches, colors = [], []
    for i in order:
        f = tris[i]
        patches.append(MPl(xy[f], closed=True))
        colors.append(base * lam[i])
    ax.add_collection(PatchCollection(patches, facecolor=colors,
                                      edgecolor="none", antialiased=False))
    ax.set_aspect("equal"); ax.axis("off")

def exploded(ax):
    """分解图：底盒在下，盖子斜上浮起"""
    bot = BOT.copy(); lid = LID.copy()
    lid.apply_translation([0, 0, 34])
    lid.apply_transform(trimesh.transformations.rotation_matrix(np.radians(-12), [1, 0, 0]))
    render_mesh(bot, 32, -55, "#9aa0a6", ax)
    render_mesh(lid, 32, -55, "#e0a83c", ax)

fig = plt.figure(figsize=(16, 10), facecolor="white")

# 1) 分解等轴测
ax = fig.add_subplot(2, 2, (1, 2))
exploded(ax)
ax.set_xlim(-70, 180); ax.set_ylim(-55, 130)
ax.annotate("盖子：屏窗口 + BOOT按钮孔", xy=(95, 108), fontsize=13, color="#a06a00",
            ha="center", fontweight="bold")
ax.annotate("底盒：ESP32导轨 + USB探头孔 + 电源孔", xy=(55, -42), fontsize=13,
            color="#3c4043", ha="center", fontweight="bold")

# 2) 盖子俯视（顶面朝上）
ax = fig.add_subplot(2, 2, 3)
render_mesh(LID, 90, -90, "#e0a83c", ax)
ax.set_xlim(-10, 120); ax.set_ylim(-10, 84)
ax.annotate("屏窗口 50.5×39", xy=(55, 37), fontsize=11, ha="center", va="center",
            color="white", fontweight="bold")
ax.annotate("BOOT按钮 D7\n(屏下方,内粘开关)", xy=(55, 15), fontsize=10, ha="center",
            color="#7a5200")
ax.annotate("排线槽40×6", xy=(55, 20.5), fontsize=9, ha="center", color="white")
ax.set_title("盖子（顶面）· 110×74", fontsize=13, fontweight="bold")

# 3) 底盒俯视（内部朝上）
ax = fig.add_subplot(2, 2, 4)
render_mesh(BOT, 90, -90, "#9aa0a6", ax)
ax.set_xlim(-10, 120); ax.set_ylim(-10, 84)
ax.annotate("导轨（卡ESP32板）", xy=(55, 9.3), fontsize=10, ha="center", color="#2f3337")
ax.annotate("USB探头孔 24×13", xy=(109, 40), fontsize=10, ha="center", va="center",
            rotation=90, color="white", fontweight="bold")
ax.annotate("电源孔 12×9", xy=(1, 25), fontsize=9, ha="center", va="center",
            rotation=90, color="white")
ax.set_title("底盒（内部朝上）", fontsize=13, fontweight="bold")

plt.tight_layout()
plt.savefig("out/box_render.png", dpi=130, facecolor="white")
print("saved out/box_render.png")
