# Pico 靶机 · boot.py（CircuitPython，Raspberry Pi Pico / RP2040）
# 作用：决定 Pico 插到主机上时暴露哪些 USB 接口
# 剧本编号统一在 config.py 里改（SCENARIO = 1~4）
#
# 注意：CircuitPython 的 VID/PID 固定为 Adafruit 的 0x239A，改不了。
# 想伪造 VID/PID（比如冒充 Apple）必须改走 Arduino-Pico + TinyUSB 方案。

import usb_hid
from config import SCENARIO

if SCENARIO == 1:
    # 存储由 CircuitPython 默认提供（CIRCUITPY 盘），这里再加 HID
    usb_hid.enable((
        usb_hid.Device.KEYBOARD,
        usb_hid.Device.MOUSE,
    ))
elif SCENARIO == 2:
    usb_hid.enable((usb_hid.Device.KEYBOARD,))
elif SCENARIO == 3:
    usb_hid.disable()          # 关掉全部 HID，只留存储 + 串口
elif SCENARIO == 4:
    usb_hid.enable((
        usb_hid.Device.KEYBOARD,
        usb_hid.Device.MOUSE,
        usb_hid.Device.CONSUMER_CONTROL,
    ))
