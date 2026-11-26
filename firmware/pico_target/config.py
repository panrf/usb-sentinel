# Pico 靶机 · config.py
# 改这一个数字就换一台"坏设备"，boot.py 和 code.py 都读这里
#
#   1 = 存储 + 键盘复合   → 安检仪应判【高危 · 典型 BadUSB】
#   2 = 纯键盘            → 安检仪应判【高危 · 伪装键盘】（见下方说明）
#   3 = 纯 U 盘（对照组） → 安检仪应判【安全/注意】
#   4 = 键盘+鼠标+多媒体  → 安检仪应判【高危】
SCENARIO = 1

# 是否真的敲键盘（默认 False）
# 靶机被判定成 BadUSB 靠的是"接口描述符里有 HID 键盘"，
# 不需要真的打字。保持 False ⇒ 插到任何电脑上都绝对安全。
# 只有想现场演示"它真的在替你打字"时才改成 True（改完 5 秒后开始敲）。
DO_PAYLOAD = False

# OLED 是否启用。没接那 4 根线时保持 False，免得每次启动都报错。
USE_OLED = True

# 说明：CircuitPython 默认总会挂载 CIRCUITPY 盘（MSC），
# 所以 SCENARIO 2「纯键盘」实际会带上存储，判定结果多半仍是"复合"。
# 要真正的纯键盘，需在 settings.toml 里加 CIRCUITPY_STORAGE = 0 并重启。
