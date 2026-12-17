import socket
import struct
import time

s = socket.socket(socket.AF_CAN, socket.SOCK_RAW, socket.CAN_RAW)
s.bind(("can0",))
s.settimeout(0.1)

data = {}
last = {}
counts = {}

def show(cid, decode):
    if cid not in data:
        return "ATTENTE"
    if time.monotonic() - last[cid] > 0.15:
        return "TIMEOUT"
    return decode(data[cid])

def value(b):
    return int.from_bytes(b[:2], "little") / 10

def aeb(b):
    return {0:"NORMAL", 1:"BRAKING", 2:"HOLD"}.get(b[0], "INVALIDE")

start = time.monotonic()
refresh = 0

try:
    while True:
        try:
            frame = s.recv(16)
            cid, dlc, b = struct.unpack("=IB3x8s", frame)

            if dlc == 8:
                data[cid] = b
                last[cid] = time.monotonic()
                counts[cid] = counts.get(cid, 0) + 1

        except socket.timeout:
            pass

        now = time.monotonic()

        if now - refresh < 0.25:
            continue

        refresh = now

        print("\033[2J\033[H", end="")
        print("========== ADAS MULTI ECU ==========")
        print(f"DUREE : {now-start:.1f} s")
        print()
        print("FRONT ECU")
        print("Distance :", show(0x100, lambda b:f"{value(b):.1f} cm"))
        print()
        print("CVC - RASPBERRY PI 5")
        print("Target   :", show(0x070, lambda b:f"{value(b):.1f} cm/s"))
        print("AEB      :", show(0x050, aeb))
        print()
        print("POWERTRAIN ECU")
        print("Vitesse  :", show(0x080, lambda b:f"{value(b):.1f} cm/s"))
        print("PWM      :", show(0x081, lambda b:f"{b[2]} %"))
        print("Encodeur :", show(0x081, lambda b:"VALIDE" if b[4] else "NON VALIDE"))
        print("CAN      :", show(0x081, lambda b:"OK" if b[1] else "NON VALIDE"))
        print("Defaut   :", show(0x081, lambda b:"FAULT" if b[5] else "AUCUN"))
        print()
        print("DIAGNOSTIC 082 :", data[0x082].hex(" ") if 0x082 in data else "AUCUN RECU")
        print("Trames RX :", sum(counts.values()))
        print("====================================")

except KeyboardInterrupt:
    print("\nFIN MONITORING")
finally:
    s.close()
