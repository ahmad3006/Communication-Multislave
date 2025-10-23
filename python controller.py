# controller.py
import requests, time, json

# Ganti sesuai IP gateway (AP default 192.168.4.1) atau IP gateway di network
GATEWAY = "http://192.168.4.1"  
INJECT_URL = f"{GATEWAY}/inject"

def send_batch(seq):
    payload = {"type":"cmd_batch", "seq": seq}
    try:
        r = requests.post(INJECT_URL, json=payload, timeout=2)
        print("Gateway:", r.status_code, r.text)
    except Exception as e:
        print("Error:", e)

def now_ms():
    return int(time.time()*1000)

if __name__ == "__main__":
    # contoh sequence: eksekusi 2 detik dari sekarang
    base = now_ms() + 2000
    seq = [
        {"id":"s1", "cmd":"LED_ON", "ts": base, "dur": 500},
        {"id":"s2", "cmd":"LED_OFF", "ts": base + 800, "dur": 100},
        {"id":"s3", "cmd":"MOVE_LEFT", "ts": base + 1200, "dur": 600},
    ]
    print("Sending batch, will run at", base)
    send_batch(seq)
