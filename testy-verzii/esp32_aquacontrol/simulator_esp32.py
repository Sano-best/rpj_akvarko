"""Simulátor ESP32: posiela appke AquaControl teplotu (a voliteľne NO₂) ako skutočná doska.
Hodí sa na vyskúšanie servera a grafov bez hardvéru.

Použitie:  py simulator_esp32.py TOKEN [--url http://127.0.0.1:8080/ingest] [--every 5] [--aquarium 1] [--no2]
"""
import argparse
import json
import math
import random
import time
import urllib.error
import urllib.request

parser = argparse.ArgumentParser(description="Posiela appke AquaControl vymyslené hodnoty ako ESP32.")
parser.add_argument("token", help="token z Nastavení → Senzory ESP32")
parser.add_argument("--url", default="http://127.0.0.1:8080/ingest")
parser.add_argument("--every", type=float, default=5, help="sekundy medzi odoslaniami")
parser.add_argument("--aquarium", type=int, default=1)
parser.add_argument("--no2", action="store_true", help="posielať aj NO₂")
args = parser.parse_args()

step = 0
while True:
    # teplota pomaly kolíše okolo 25 °C (ako ohrievač, ktorý zapína a vypína) + trochu šumu
    data = {"token": args.token, "aquarium": args.aquarium,
            "temp": round(25 + 0.8 * math.sin(step / 12) + random.uniform(-0.05, 0.05), 2)}
    if args.no2:
        data["no2"] = round(max(0.0, 0.3 + 0.3 * math.sin(step / 30)), 2)
    request = urllib.request.Request(args.url, json.dumps(data).encode("utf-8"), {"Content-Type": "application/json"})
    try:
        with urllib.request.urlopen(request, timeout=5) as response:
            print(data, "->", response.status, response.read().decode("utf-8"))
    except urllib.error.HTTPError as exc:
        print(data, "->", exc.code, exc.read().decode("utf-8"))
    except OSError as exc:
        print("Appka neodpovedá:", exc)
    step += 1
    time.sleep(args.every)
