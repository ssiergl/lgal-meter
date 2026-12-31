# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

"""The front of the meter for its mock, http://127.0.0.1:8767/mock/display: the display with the pictures of
the firmware, the two buttons and the status light. The pictures come from a program that tools/mock/display/build.sh
makes out of the source of the firmware (components/meter_display) when the page is opened. It needs a C++ compiler
and LVGL, which the first build of the firmware (idf.py build) puts into managed_components/."""

import json
import pathlib
import struct
import subprocess
import threading
import time
import traceback
import zlib

import server
import sys_mock

ROOT = pathlib.Path(__file__).resolve().parents[2]
HERE = ROOT / "tools/mock/display"
OUT = ROOT / "build-display"
WIDTH, HEIGHT = 480, 320
DAY = 86400
POINTS = 96  # of a curve, a quarter of an hour each


def png(rows):
    """rows: as Computer::picture() gives them"""
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    head = struct.pack(">2I5B", WIDTH, HEIGHT, 8, 2, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", zlib.compress(rows, 1)) + chunk(b"IEND", b"")


def day(utc):
    return list(time.localtime(utc)[:3]) if utc else [0, 0, 0]


def curve(chart, name):
    return [step or [None] * 3 for step in chart.get(name) or []]


def model(meter, chart, device):
    """What feed.cpp makes out of the meter (components/meter_display/include/meter/display/model.h)"""
    state, cal, config = meter.state_json(), meter.cal_json(), meter.config
    probe, temperature, limits = state["probe"], state["temperature"], config["limits"]
    slope = meter.details_json()["slope"] or {}
    fresh, kind = config["water"] == "fresh", sys_mock.KIND or probe["kind"] or "unknown"
    counts = "ph" if kind != "ec" else "us_cm" if fresh else "psu"

    def reading(name, value, part):
        beyond = part.get("limit") is not None and name in (counts, "celsius")
        return {"value": value, **limits[name], "beyond": beyond}

    waiting = cal["state"] == "waiting"
    step = cal["steps"][cal["step"]] if waiting else {}
    calibration = probe.get("calibration") or {}
    fault = probe["state"] in ("implausible", "wrong_ezo", "no_ezo")
    return {
        "device": device, "kind": kind, "fresh": fresh, "probe": "fault" if fault else probe["state"],
        "ph": reading("ph", probe.get("ph"), probe), "salinity": reading("psu", probe.get("psu"), probe),
        "conductivity": reading("us_cm", probe.get("us_cm"), probe), "celsius": reading("celsius", temperature["celsius"], temperature),
        "has_sensor": temperature["state"] != "off", "probe_curve": curve(chart, "us_cm" if kind == "ec" else "ph"),
        "salinity_curve": curve(chart, "psu"), "celsius_curve": curve(chart, "celsius"),
        "conditions": state["alarms"]["conditions"], "alarms": meter.critical,
        "condition": probe.get("condition") or "unknown", "slope_acid": slope.get("acid"), "slope_base": slope.get("base"),
        "offset_mv": slope.get("offset_mv"), "k": meter.k, "calibrated": day(calibration.get("calibrated_at")),
        "next": day(calibration.get("due_at")), "due": bool(calibration.get("due")),
        "cal": {"state": cal["state"], "step": cal.get("step"), "steps": len(cal.get("steps", ())), "dry": step.get("point") == "dry",
                "solution": step.get("value"), "reading": cal.get("reading"), "celsius": cal.get("solution", {}).get("celsius"),
                "steady": cal.get("steady"), "fits": cal.get("fits"), "refused": cal["failure"] == "not_stored",
                "can_restore": cal.get("can_restore", True)},
    }


def device():
    """What every device knows about itself (lgal::display::this_device)"""
    net, now, update = sys_mock.net_status(), sys_mock.time_json(), sys_mock.ota_status()
    running, clock = update["state"] == "running", time.localtime(now["utc"])
    return {
        "model": sys_mock.MODEL, "name": sys_mock.hostname(), "firmware": sys_mock.SYS["version"],
        "net": {"lan": "lan", "wlan": "wifi"}[net["active"]], "address": net[net["active"]]["ip"], "setup": net["ap"]["active"],
        "setup_name": "LG-Aquatic-Life-Setup-" + sys_mock.MAC.replace(":", "")[-4:], "setup_address": "http://192.168.4.1",
        "configured": sys_mock.SETUP["completed"], "minute": clock.tm_hour * 60 + clock.tm_min if now["valid"] else -1,
        "update": int(100 * update["received"] / update["total"]) if running and update["total"] else 0 if running else -1,
    }


class Preview:
    """The program, one moment after the other"""

    def __init__(self, out):
        self.process = subprocess.Popen([out / "preview"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.rows, self.number = b"", 0  # the picture, and how many there were
        self.texts = []  # that can be seen, each with left, top, width and height

    def step(self, ms, shown=None, left=False, right=False, language="en", light=None):
        """What the user wants, and how bright the display is. light: as in /api/v1/system/display"""
        moment = {"ms": int(ms), "language": language, "left": left, "right": right,
                  **({"model": shown} if shown else {}), **({"light": light} if light else {})}
        self.process.stdin.write(json.dumps(moment).encode() + b"\n")
        self.process.stdin.flush()
        answer = json.loads(self.process.stdout.readline())
        if answer["bytes"]:
            self.rows, self.number = self.process.stdout.read(answer["bytes"]), self.number + 1
        self.texts = answer["texts"]
        return answer["command"], answer["percent"]

    def close(self):
        self.process.stdin.close()
        self.process.wait(5)


class Front:
    """The display as long as the mock runs, from the first time that somebody opens its page"""

    def __init__(self, meter):
        self.meter, self.preview, self.error, self.thread = meter, None, None, None
        self.keys, self.asked, self.percent = (False, False), 0, 0  # down now, when the page last said so

    def open(self):
        """Starts it, but not again and again when it does not work"""
        if not self.error and not (self.thread and self.thread.is_alive()):
            self.thread = threading.Thread(target=self.run, daemon=True)
            self.thread.start()

    def run(self):
        built = subprocess.run([HERE / "build.sh", OUT], capture_output=True, text=True)
        if built.returncode:
            self.error = built.stderr.strip()[-2000:] or "The program could not be built."
            return
        try:
            while True:
                self.device()
        except Exception:  # whatever it is, the page has to show it
            self.error, self.preview = traceback.format_exc(), None

    def device(self):
        """From one start of the device to the next"""
        boot, start = sys_mock.SYS["boot"], time.monotonic()
        while sys_mock.down():
            time.sleep(0.1)
        self.preview = Preview(OUT)
        read, chart = 0, {}
        while sys_mock.SYS["boot"] == boot:
            now, shown = time.monotonic(), None
            looking = now - self.asked < 2
            left, right = self.keys if looking else (False, False)
            with server.LOCK:
                if now - read > 0.25:
                    if not chart or now - chart["read"] > 60:
                        utc = int(time.time())
                        span = {"from": str(utc - DAY), "to": str(utc), "step": str(DAY // 60 // POINTS)}
                        chart = {"read": now, **self.meter.past.chart(span, self.meter.ezo, self.meter.config["water"] == "fresh")}
                    read, shown = now, model(self.meter, chart, device())
                light, language = sys_mock.display_json(), sys_mock.LANG["code"]
            command, self.percent = self.preview.step((now - start) * 1000, shown, left, right, language, light)
            with server.LOCK:
                self.meter.shown = self.percent
                self.meter.carry_out(command)
            if command:
                read = 0  # it shows at once
            time.sleep(0.03 if looking else 0.3)
        self.preview.close()
        self.preview, self.percent = None, 0

    def state(self, body):
        """For the page: it says what is down and gets what there is to see"""
        self.keys, self.asked = (bool(body.get("left")), bool(body.get("right"))), time.monotonic()
        self.open()
        meter = self.meter
        with server.LOCK:
            return {"picture": self.preview.number if self.preview else 0, "texts": [t[0] for t in self.preview.texts] if self.preview else [],
                    "percent": self.percent, "light": meter.light(), "error": self.error,
                    "plays": {"probe": meter.probe_state(), "temperature": meter.sensor_state(), "condition": meter.condition(),
                              "result": meter.result, "supply": sys_mock.supply_state()}}

    def route(self, h, method, path, body):
        if (method, path) == ("GET", "/mock/display"):
            self.error = None
            h.send(200, (HERE / "front.html").read_bytes(), "text/html; charset=utf-8")
        elif (method, path) == ("GET", "/mock/display.png"):
            h.send(200, png(self.preview.rows) if self.preview else b"", "image/png")
        elif (method, path) == ("POST", "/mock/display"):
            h.send(200, self.state(body))
        else:
            return False
        return True
