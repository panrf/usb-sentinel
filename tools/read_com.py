import sys, time, re, serial

port = sys.argv[1] if len(sys.argv) > 1 else "COM5"
dur = float(sys.argv[2]) if len(sys.argv) > 2 else 12.0

try:
    s = serial.Serial(port, 115200, timeout=0.3)
except Exception as e:
    print("打开失败:", e)
    sys.exit(1)

s.dtr = False
s.rts = False
time.sleep(0.3)
s.reset_input_buffer()

t0 = time.time()
buf = b""
while time.time() - t0 < dur:
    try:
        data = s.read(4096)
    except Exception as e:
        print("读取出错:", e)
        break
    if data:
        buf += data

s.close()

txt = buf.decode("utf-8", errors="replace")
txt = re.sub(r"[\x00-\x08\x0b-\x1f\x7f]", "", txt)
print(f"--- {port} 收到 {len(buf)} 字节 ---")
print(txt)
