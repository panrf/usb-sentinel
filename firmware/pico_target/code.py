# Pico 靶机 · code.py（CircuitPython，Raspberry Pi Pico / RP2040）
#
# 两个作用：
#   1. 在 0.96" OLED 上显示"我现在扮演什么设备"（仅在 USE_OLED=True 时）
#   2. DO_PAYLOAD=True 时，上电 5 秒后模拟 Rubber Ducky：Win+R → notepad → 打一行字
#
# 默认 DO_PAYLOAD=False —— 只当"假设备"，不真的打字。
# 因为安检仪判定 BadUSB 靠的是接口描述符，不需要真的敲键盘，
# 这样插到任何电脑上都零风险。
#
# 依赖库（拷到 Pico 的 lib/ 目录）：
#   adafruit_hid/                     ← 键盘 payload 要用（已装）
#   OLED 用内置 oled_min.py 驱动，不需要任何第三方库
#
# OLED 上只用英文：CircuitPython 内置字体不含中文，硬写会变方块。

import time
import usb_hid
from config import SCENARIO, DO_PAYLOAD, USE_OLED

SCEN_NAMES = {
    1: "存储+键盘",
    2: "纯键盘",
    3: "纯U盘",
    4: "键盘x3",
}

# ---------------- OLED 状态屏 ----------------
oled = None
oled_row = 4
try:
    if not USE_OLED:
        raise RuntimeError("disabled by config")

    import board
    import busio
    from oled_min import OledMini

    # I2C0：SCL=GP1，SDA=GP0（VCC→3V3, GND→GND, SDA→GP0, SCL→GP1）
    i2c = busio.I2C(board.GP1, board.GP0)
    oled = OledMini(i2c)
    oled.clear()
    oled.text(0, 0, "USB 靶机")
    oled.text(0, 2, SCEN_NAMES.get(SCENARIO, "?"))
    oled.text(0, 4, "就绪 不打字")
    oled.text(0, 6, "VID 239A")
    oled.show()
except Exception as e:
    print("oled skipped:", e)


def show(msg):
    if oled is not None:
        oled.clear()
        oled.text(0, 0, "USB 靶机")
        oled.text(0, 2, SCEN_NAMES.get(SCENARIO, "?"))
        oled.text(0, 4, msg)
        oled.text(0, 6, "VID 239A")
        oled.show()


# ---------------- 恶意 payload（默认关闭）----------------
if SCENARIO == 3:
    show("MSC only")
elif not DO_PAYLOAD:
    # 最常用状态：只装设备，不打字
    show("armed (no typing)")
    print("[target] scenario", SCENARIO, "- device only, payload disabled")
else:
    try:
        from adafruit_hid.keyboard import Keyboard
        from adafruit_hid.keycode import Keycode
        from adafruit_hid.keyboard_layout_us import KeyboardLayoutUS

        show("arming 5s...")
        # 等主机枚举完，同时给"插错电脑"留 5 秒拔线时间
        time.sleep(5)

        kbd = Keyboard(usb_hid.devices)
        layout = KeyboardLayoutUS(kbd)

        show("Win+R")
        kbd.press(Keycode.GUI, Keycode.R)
        kbd.release_all()
        time.sleep(1.2)

        show("notepad")
        layout.write("notepad")
        kbd.send(Keycode.ENTER)
        time.sleep(2.5)

        show("typing...")
        layout.write("BADUSB TARGET DEMO - Pico acting like a Rubber Ducky.")
        time.sleep(0.3)
        kbd.send(Keycode.ENTER)
        layout.write("No command was executed. Only keystrokes.")

        show("done")
    except Exception as e:
        print("payload skipped:", e)
        show("lib missing")
