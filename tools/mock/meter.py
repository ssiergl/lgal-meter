#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

"""Mock of the LGAL Meter for its web pages: what the meter adds to the mock of the core
(components/lgal_core/tools/mock/server.py). Water, probe and temperature are made up, a calibration
follows the rules of the firmware (components/meter_app/src/cal_core.cpp), only faster.

  python3 tools/mock/meter.py [port]     -> http://127.0.0.1:8767/, password test-admin-pw

http://127.0.0.1:8767/mock/display is the front of the device: its display, the two buttons and the status
light (tools/mock/display.py).

The environment sets the state it starts in, besides the variables of the core:

  MOCK_KIND=ec                 which device it is: ph (default), ec or temp, empty = none stored
  MOCK_WATER=fresh             water of the tank, default sea
  MOCK_PROBE=no_ezo            state of the probe (docs/technical.md 7.1), default ok
  MOCK_TEMPERATURE=no_sensor   state of the temperature (7.5), default ok
  MOCK_PAST=none               a new device, its history is empty
  MOCK_STEADY=30               seconds until a reading stands still, default 3 (on the device 30)

POST /mock/meter changes something while it runs, one or more of:

  {"probe": "implausible", "temperature": "no_sensor"}   states as above
  {"condition": "worn"}       of the pH probe: good, aging, worn, doubtful
  {"bath": 12.5}              °C that the temperature sensor measures, at the start 25.4
  {"days": 400}               so long ago is the last calibration, null: nobody knows when it was
  {"solution": 4.0}           the probe is in this one, whatever the meter waits for; null: in the right one
  {"refuse": true}            the EZO does not take over a point
  {"result": "doubtful"}      so the next calibrations of a pH probe turn out, default good
  {"restorable": false}       the EZO does not give its old calibration out, so it cannot get it back
  {"failure": "forgotten"}    why the last calibration did not come to its end
  {"volts": 9.4}              supply voltage: below 10 V it is too low, below 7 V there is none
"""
import calendar
import datetime
import math
import os
import pathlib
import re
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parents[2]
os.environ.setdefault("MOCK_KIND", "ph")
sys.path.append(str(ROOT / "components/lgal_core/tools/mock"))
import server  # noqa: E402
import sys_mock  # noqa: E402
from display import Front  # noqa: E402
from past import Past  # noqa: E402
from sys_mock import DEMO, KIND, TIME, env, err, supply_state  # noqa: E402

DAY = 86400
WORK_S = 0.6  # the EZO takes so long for its work: reading out, storing, giving back, deleting
STEADY_S = max(0.1, float(env("STEADY") or 3))

# From the firmware, so that the mock has the same: the points in the order in which the EZO wants them,
# {"ph": {"mid": (usual solution for sea water, for fresh water, smallest, largest)}}, and why it refuses
# a request, {"no_ezo": "There is …"}
CAL = (ROOT / "components/meter_app/src/cal_core.cpp").read_text(encoding="utf-8")
POINTS = {}
for kind, point, *values in re.findall(r"\{Kind::(\w+), Point::(\w+), (\d+), (\d+), (\d+), (\d+)\}", CAL):
    POINTS.setdefault(kind.lower(), {})[point.lower()] = tuple(map(int, values))
REFUSED = dict(re.findall(r'\{"(\w+)", "([^"]+)"\}', CAL))
BUFFERS = [tuple(map(float, row)) for row in re.findall(r"\{([\d.]+)f, (-?[\d.]+)f, ([\d.]+)f\}", CAL)]
# The same for adjusting the temperature
ADJUST = dict(re.findall(r'\{"(\w+)", "([^"]+)"\}', (ROOT / "components/meter_app/src/adjust_core.cpp").read_text(encoding="utf-8")))

# Slope in % and offset in mV that lead to a rating (condition_core.cpp)
SLOPES = {"good": (97.3, -4.2), "aging": (88.1, -12.6), "worn": (79.4, -33.0), "doubtful": (106.8, 3.1)}


# The largest limits (config_core.cpp), the smallest are 0
LIMITS = {"ph": 14, "psu": 50, "us_cm": 500000, "celsius": 50}


def change(ph, celsius):
    """How much the pH of a solution differs from that at 25 °C (change() in cal_core.cpp)"""
    at = next((i for i, row in enumerate(BUFFERS[1:-1]) if ph <= row[0]), len(BUFFERS) - 2)
    (ph1, a1, b1), (ph2, a2, b2) = BUFFERS[at:at + 2]
    part, d = max(0, min(1, (ph - ph1) / (ph2 - ph1))), celsius - 25
    return d * (a1 + part * (a2 - a1) + d * (b1 + part * (b2 - b1)))


def at_celsius(kind, value, bottle, celsius):
    """What a solution has at this temperature, from the value on its bottle and the °C that it is for (cal::at_celsius)"""
    def to_15(t):
        return 0.6766097 + t * (2.00564e-2 + t * (1.104259e-4 + t * (-6.9698e-7 + t * 1.0031e-9)))
    if kind == "ph":
        return value + change(value, celsius) - change(value, bottle)
    return value * to_15(celsius) / to_15(bottle)


def digits(us_cm):
    """Conductivity with as many digits as the EZO EC gives (ezo::decimals)"""
    return round(us_cm, 2 if us_cm < 100 else 1 if us_cm < 1000 else None)


def number(v, lo, hi):
    return isinstance(v, (int, float)) and not isinstance(v, bool) and lo <= v <= hi


def months_later(at, months):
    """The same day so many months later, in a shorter month its last one (condition::due_at)"""
    day = datetime.datetime.fromtimestamp(at)
    year, month = divmod(day.year * 12 + day.month - 1 + months, 12)
    return int(day.replace(year, month + 1, min(day.day, calendar.monthrange(year, month + 1)[1])).timestamp())


class Calibration:
    """One that is running, or why the last one was not completed (cal::Run)"""

    def __init__(self, state="idle", kind=None, points=(), water="sea", k=None, bottle=25):
        self.kind, self.k, self.failure = kind, k, None
        solution = lambda p: {"value": POINTS[kind][p][water == "fresh"], "bottle_celsius": bottle}  # noqa: E731
        dry = {"value": None, "bottle_celsius": None}
        self.steps = [{"point": p, **(dry if p == "dry" else solution(p)), "stored": False} for p in points]
        self.at = 0
        self.typed = None         # temperature of the solution, only counts without a sensor
        self.can_restore = False  # the EZO can get back what it had
        self.changed = False      # and it has to
        self.go(state)

    def go(self, state):
        self.state, self.since = state, time.time()

    def age(self):
        return time.time() - self.since

    def busy(self):
        return self.state not in ("idle", "restoring")

    def step(self):
        return self.steps[self.at]


class Meter(server.Device):
    volts, limits = 23.9, (7, 10)  # kSupplyLimits of the board
    display = True
    texts = (ROOT / "components/webui/core_i18n.js").read_text(encoding="utf-8")

    def __init__(self):
        super().__init__()
        self.config = {"temperature_source": "sensor", "fixed_celsius": 25.0, "remind_months": 12, "water": env("WATER") or "sea",
                       "limits": {name: {"low": None, "high": None} for name in LIMITS}}
        self.temperature = env("TEMPERATURE") or "ok"
        self.had_sensor = self.temperature == "ok"
        self.adjustment = {"adjusted_at": None, "points": []}
        self.points, self.slope, self.k = 2, SLOPES["good"], 1.0
        self.set_probe(env("PROBE") or "ok")
        if self.probe == "no_ezo":  # it never answered, so nothing is known about it
            self.ezo = None
        self.records = []
        if self.ezo in POINTS and self.points:
            self.records = [self.record(time.time() - 2 * DAY), self.record(time.time() - 374 * DAY, slope=(98.9, -3.0))]
        self.past = Past(time.time(), env("PAST") != "none")
        self.past.begin(self.ezo, self.records, sys_mock.SYS["version"])
        self.cal = Calibration()
        self.solution, self.refuse, self.result, self.restorable = None, False, "good", True
        self.bath = 25.4  # °C, what the PT-1000 is in
        self.news = None  # after a calibration: what the EZO has now, until the meter has asked for it
        self.back_at = 0  # the probe is in the water of the tank again
        led_json = sys_mock.led_json  # the light of the core shows a warning all the time
        sys_mock.led_json = lambda: {**led_json(), "shown": self.light()}
        self.front = Front(self)

    def set_probe(self, state):
        # an EZO of the other kind is the wrong one, in a device without a kind only one for something else
        self.ezo = {"ph": "ph", "ec": "ec", "temp": None}.get(KIND, "ph")
        if state == "wrong_ezo":
            self.ezo = {"ph": "ec", "ec": "ph"}.get(KIND, "other")
        if state == "uncalibrated":
            self.points = 0
        self.probe = "ok" if state == "uncalibrated" else state

    # --- readings ---

    def wave(self, size):
        """The water moves a little all the time"""
        return 0 if DEMO else size * math.sin(int(time.time() / 2) / 3)

    def measured(self):
        """The PT-1000 is in the solution during a calibration"""
        return 22.0 if self.cal.busy() and self.cal.state != "done" else round(self.bath + self.wave(0.04), 2)

    def celsius(self):
        """The same as it is adjusted (adjust::Adjustment::apply)"""
        t, points = self.measured(), [(p["measured"], p["actual"]) for p in self.adjustment["points"]]
        if not points:
            return t
        (m, a), (m2, a2) = points[0], points[-1]
        return round(a + (t - m) * ((a2 - a) / (m2 - m) if len(points) == 2 else 1), 2)

    def water(self):
        """What the probe shows in the water of the tank"""
        fresh = self.config["water"] == "fresh"
        if self.ezo == "ph":
            return round((6.84 if fresh else 8.213) + self.wave(0.01), 3)
        return digits((412 if fresh else 53060) * (1 + self.wave(0.001)))

    def probe_state(self):
        if KIND == "temp" or supply_state() == "missing":
            return "off"
        if (self.cal.state != "idle" or self.news is not None) and self.probe != "no_ezo":
            return "calibrating"
        if self.probe == "ok" and time.time() < self.back_at:
            return "starting"
        return "uncalibrated" if self.probe == "ok" and not self.points else self.probe

    def sensor_state(self):
        if supply_state() == "missing" or KIND != "temp" and self.config["temperature_source"] == "fixed":
            return "off"
        return self.temperature

    def temperature_state(self):
        """What that means for the water of the tank (temperature::of_water)"""
        state = self.sensor_state()
        return "calibrating" if state == "ok" and self.probe_state() == "calibrating" else state

    def slope_json(self, points, slope):
        return {"acid": slope[0] if "low" in points else None, "base": slope[0] if "high" in points else None, "offset_mv": slope[1]}

    def condition(self):
        """None without a calibration and for conductivity"""
        if self.ezo != "ph" or not self.points:
            return None
        return next(name for name, slope in SLOPES.items() if slope == self.slope)

    def calibration_json(self):
        at = next((r["calibrated_at"] for r in self.records if r["kind"] == self.ezo), None) if self.points else None
        months = self.config["remind_months"]
        due_at = months_later(at, months) if self.ezo == "ph" and at and months else None
        return {"points": self.points, "calibrated_at": at, "due_at": due_at, "due": due_at is not None and time.time() >= due_at}

    def compensation_json(self):
        if self.config["temperature_source"] == "fixed" or not self.had_sensor:
            return {"celsius": self.config["fixed_celsius"], "source": "fixed"}
        return {"celsius": self.celsius(), "source": "sensor" if self.temperature == "ok" else "last"}

    def limit(self, name, value):
        """Which limit it is beyond: here at once, on the device after a minute"""
        low, high = (self.config["limits"][name][side] for side in ("low", "high"))
        if value is None:
            return None
        return "low" if low is not None and value < low else "high" if high is not None and value > high else None

    def probe_json(self):
        state = self.probe_state()
        if state == "off" or not self.ezo:
            return {"state": state, "kind": None}
        firmware = {"ph": "2.17", "ec": "2.16", "other": "1.98"}[self.ezo]
        if state == "wrong_ezo":
            return {"state": state, "kind": self.ezo, "firmware": firmware}
        there = state in ("ok", "uncalibrated")
        values = {"ph": self.water() if there else None}
        if self.ezo == "ec":
            psu = 0.2 if self.config["water"] == "fresh" else 35.02
            values = {"us_cm": self.water() if there else None, "psu": round(psu + self.wave(0.02), 2) if there else None}
        name = "ph" if self.ezo == "ph" else "us_cm" if self.config["water"] == "fresh" else "psu"
        limit = self.limit(name, values[name] if state == "ok" else None)
        return {"state": state, "kind": self.ezo, **values, "condition": self.condition(), "limit": limit, "calibration": self.calibration_json(),
                "compensation": self.compensation_json(), "firmware": firmware}

    def temperature_json(self):
        state, measured = self.temperature_state(), self.measured()
        ohms = round(1000 * (1 + measured * (3.9083e-3 - 5.775e-7 * measured)), 1)
        ohms = {"ok": ohms, "calibrating": ohms, "implausible": 452.3}.get(state)
        t, measured = (self.celsius(), measured) if state == "ok" else (None, None)
        return {"state": state, "celsius": t, "measured": measured, "limit": self.limit("celsius", t), "ohms": ohms}

    def alarms_json(self, probe, temperature):
        """What there is to report (alarms.cpp)"""
        value = {"psu": "salinity", "us_cm": "conductivity", "ph": "ph"}[
            "ph" if probe["kind"] != "ec" else "us_cm" if self.config["water"] == "fresh" else "psu"]
        supply = supply_state()
        critical = ["supply_missing"] if supply == "missing" else []
        critical += [f"{name}_{part['limit']}" for name, part in ((value, probe), ("temperature", temperature)) if part.get("limit")]
        warning = ["supply_low"] if supply == "low" else []
        warning += ["rtc_fault"] if not TIME["rtc_ok"] and supply != "missing" else []
        warning += ["time_invalid"] if not TIME["valid"] else []
        warning += [f"{name}_{part['state']}" for name, part in (("probe", probe), ("temperature", temperature))
                    if part["state"] not in ("ok", "starting", "off", "calibrating")]
        self.critical = len(critical)
        return {"critical": bool(critical), "warning": bool(warning), "conditions": critical + warning}

    def state_json(self):
        probe, temperature = self.probe_json(), self.temperature_json()
        return {"probe": probe, "temperature": temperature, "alarms": self.alarms_json(probe, temperature)}

    def light(self):
        """What the status light shows (report() in main.cpp)"""
        alarms = self.state_json()["alarms"]
        if alarms["critical"]:
            return "critical"
        if sys_mock.ota_status()["state"] in ("running", "rebooting"):
            return "ota"
        if self.probe_state() == "calibrating":
            return "service"
        if sys_mock.net_status()["ap"]["active"]:
            return "setup_ap"
        return "warning" if alarms["warning"] else "idle_lan"

    def live(self):
        return {**self.state_json(), "cal": self.cal_json()}

    def keep(self):
        """For the history (history::watch); there is nothing without a valid time"""
        state = self.state_json()
        if not TIME["valid"]:
            return
        there = {"probe": ("ph", "us_cm", "psu"), "temperature": ("celsius",)}
        values = {name: state[part].get(name) if state[part]["state"] == "ok" else None for part, names in there.items() for name in names}
        self.past.watch(state["alarms"]["conditions"], self.critical, values)

    def record(self, at, steps=None, slope=SLOPES["good"], condition="good"):
        """A calibration that was completed"""
        ph = self.ezo == "ph"
        steps = steps or Calibration(kind=self.ezo, points=("mid", "high") if ph else ("dry", "single")).steps
        return {"calibrated_at": int(at), "kind": self.ezo, "steps": [{k: v for k, v in s.items() if k != "stored"} for s in steps],
                "slope": self.slope_json([s["point"] for s in steps], slope) if ph else None, "condition": condition if ph else None}

    def details_json(self):
        """GET /api/v1/meter/probe"""
        slope = None
        if self.ezo == "ph" and self.points:
            slope = self.slope_json([s["point"] for s in self.records[0]["steps"]], self.slope)
        return {"slope": slope, "k": self.k if self.ezo == "ec" else None, "calibrations": self.records}

    # --- calibrating ---

    def solution_celsius(self):
        """Temperature of the solution: from the sensor, without one as it was typed in, or None"""
        return self.celsius() if self.sensor_state() == "ok" else self.cal.typed

    def expected(self):
        """What the solution has at its temperature, None for the dry probe"""
        kind, step, celsius = self.cal.kind, self.cal.step(), self.solution_celsius()
        if step["value"] is None or celsius is None:
            return step["value"]
        value = at_celsius(kind, step["value"], step["bottle_celsius"], celsius)
        return round(value, 2) if kind == "ph" else digits(value)

    def reading(self):
        """What the EZO shows. In a solution it comes closer to its value, but not quite there, as the probe
        is not calibrated yet"""
        c, t = self.cal, self.cal.age() / STEADY_S
        if c.state not in ("waiting", "done") or self.probe == "no_ezo" or t < 0.1:
            return None
        if c.state == "done":
            return self.water()
        there = self.solution if self.solution is not None else self.expected()
        if there is None:
            return 0.0
        if c.kind == "ec":
            return digits(there * 0.92 * (1 - 0.5 * math.exp(-8 * t)))
        return round(there + (0.04 if there < 8 else -0.06) + 0.6 * math.exp(-8 * t), 3)

    def steady(self):
        """How far the reading stands still, in %"""
        return 0 if self.reading() is None else max(0, min(100, int((self.cal.age() / STEADY_S - 0.1) / 0.9 * 15) * 100 // 15))

    def fits(self):
        reading, expected = self.reading(), self.expected()
        if expected is None:
            return reading <= 100
        if self.cal.kind == "ec":
            return abs(reading / expected - 1) <= 0.5
        if self.cal.step()["point"] == "mid":
            return abs(reading - expected) <= 1
        return 0.7 <= (reading - 7) / (expected - 7) <= 1.2

    def cal_json(self):
        c = self.cal
        head = {"state": c.state, "failure": c.failure}
        if c.state == "idle":
            return head
        waiting, reading, celsius = c.state == "waiting", self.reading(), self.solution_celsius()
        return {**head, "kind": c.kind, "can_restore": c.can_restore, "steps": c.steps, "step": c.at if waiting else None,
                "expected": self.expected() if waiting else None, "reading": reading, "steady": self.steady() if waiting else None,
                "fits": self.fits() if waiting and reading is not None else None,
                "solution": {"celsius": celsius, "source": None if celsius is None else "sensor" if self.sensor_state() == "ok" else "typed"}}

    def to_tank(self, **news):
        """The probe is back in its water. Like the firmware the meter still has what was before, until it has asked
        the EZO, and then it takes a moment until there is a value again"""
        self.cal.go("idle")
        self.news = {**(self.news or {}), **news}

    def give_up(self, why=None):
        if self.cal.state == "done":
            self.records.pop(0)
            self.past.note("restored", by="device")
        lost = self.cal.changed and not self.cal.can_restore
        if self.cal.changed and not lost:
            self.cal.go("restoring")
        else:
            self.to_tank()
        self.cal.failure = "not_restored" if lost else why

    def finish(self):
        c = self.cal
        points = len(c.steps) if c.steps[0]["point"] in ("mid", "dry") else self.points  # the first one deletes the others
        self.to_tank(points=points, slope=SLOPES[self.result], k=c.k or self.k)

    def tick(self):
        """The EZO has done its work"""
        self.keep()
        c = self.cal
        if c.age() < WORK_S or self.probe == "no_ezo":
            return
        if c.state == "preparing":
            c.can_restore = self.restorable
            c.go("waiting")
        elif c.state == "storing" and self.refuse:
            c.failure = "not_stored"
            c.go("waiting")
        elif c.state == "storing":
            c.step()["stored"] = True
            c.at += 1
            c.go("waiting" if c.at < len(c.steps) else "done")
            if c.state == "done":
                self.records = [self.record(time.time(), c.steps, SLOPES[self.result], self.result), *self.records][:8]
                self.past.note("calibration", self.result if self.ezo == "ph" else "", "device")
        elif c.state in ("restoring", "clearing"):
            if c.state == "clearing":
                self.past.note("cleared", by="device")
            self.to_tank(**({"points": 0} if c.state == "clearing" else {}))
        elif self.news is not None:
            vars(self).update(self.news)
            self.news, self.back_at = None, time.time() + 1

    def busy(self):
        return "calibration_running" if self.cal.busy() else None

    def stop(self):
        """A restart in the middle: the EZO gets back what it had"""
        if self.cal.state == "done":
            self.finish()
        elif self.cal.changed:
            self.give_up("interrupted")
        else:
            self.cal = Calibration()

    def start(self, body):
        """The actions start and clear. Returns None, a code of REFUSED or the member that is wrong"""
        kind = self.ezo if self.probe_state() in ("ok", "starting", "calibrating", "uncalibrated", "implausible") else None
        if self.cal.state != "idle":
            return "calibration_running"
        if kind not in POINTS:
            return "no_ezo"
        if body["action"] == "clear":
            self.cal = Calibration("clearing", kind)
            return None
        water, first = body.get("water", self.config["water"]), next(iter(POINTS[kind]))
        points = body.get("points") or [first, "single" if kind == "ec" else "low" if water == "fresh" else "high"]
        rest = set(points) - {first}
        possible = rest <= {"low", "high"} if kind == "ph" else rest in ({"single"}, {"low", "high"})
        if not possible or first not in points and not self.points:
            return "points"
        if "k" in body and (kind != "ec" or first not in points):
            return "k"
        last = next((r["steps"][-1]["bottle_celsius"] for r in self.records if r["kind"] == kind), 25)  # mostly the same maker again
        self.cal = Calibration("preparing", kind, [p for p in POINTS[kind] if p in points], water, body.get("k"), body.get("bottle_celsius", last))
        return None

    def go_on(self, body):
        """The other actions. Returns the same"""
        c, action = self.cal, body["action"]
        if c.state in ("idle", "clearing"):
            return "no_calibration"
        if c.state not in ("waiting", "done") and not (action == "cancel" and c.state == "preparing"):
            return "busy"
        if action == "cancel":
            return self.give_up()
        if action == "finish":
            return self.finish() if c.state == "done" else "points_missing"
        if c.state == "done":
            return "all_stored"
        return self.set(body) or (self.store(body) if action == "store" else None)

    def carry_out(self, command):
        """What the user wants at the display. Returns the same as start(), None without a command"""
        if not command:
            return None
        if command["action"] == "setup":
            sys_mock.AP["until"] = time.time() + 30 * 60  # CONFIG_LGAL_SETUP_AP_TIMEOUT_MIN
            return None
        return self.start(command) if command["action"] == "start" else self.go_on(command)

    def set(self, body):
        step, value = self.cal.step(), body.get("value")
        lo, hi = POINTS[self.cal.kind][step["point"]][2:]
        if self.cal.kind == "ec" and step["point"] == "high":
            lo = 2 * self.cal.steps[self.cal.at - 1]["value"]
        if value is not None and not lo <= value <= hi:
            return "value"
        if value is not None and step["point"] != "dry":
            step["value"] = value
        if "bottle_celsius" in body:
            for s in self.cal.steps[self.cal.at:]:
                s["bottle_celsius"] = None if s["point"] == "dry" else body["bottle_celsius"]
        if "celsius" in body:
            self.cal.typed = body["celsius"]
        return None

    def store(self, body):
        c = self.cal
        if self.solution_celsius() is None and c.step()["point"] != "dry":
            return "no_temperature"
        if self.reading() is None or self.steady() < 100:
            return "not_steady"
        if not self.fits():
            return "wrong_solution"
        c.failure, c.changed = None, True
        return c.go("storing")

    # --- requests ---

    def other_limits(self, given):
        """The limits with the given ones in them, and the one that is wrong"""
        limits = {name: dict(both) for name, both in self.config["limits"].items()}
        if not isinstance(given, dict):
            return limits, "limits"
        for name in (name for name in LIMITS if name in given):
            if not isinstance(given[name], dict):
                return limits, name
            both = limits[name]
            both.update({side: v for side, v in given[name].items() if side in both})
            if not all(v is None or number(v, 0, LIMITS[name]) for v in both.values()) or None not in both.values() and both["low"] >= both["high"]:
                return limits, name
        return limits, None

    def put_config(self, h, body):
        allowed = {"temperature_source": lambda v: v in ("sensor", "fixed"), "fixed_celsius": lambda v: number(v, 0, 50),
                   "remind_months": lambda v: number(v, 0, 24) and v == int(v), "water": lambda v: v in ("sea", "fresh")}
        wrong = next((k for k, valid in allowed.items() if k in body and not valid(body[k])), None)
        limits, wrong_limit = self.other_limits(body.get("limits", {}))
        if wrong or wrong_limit:
            return err(h, 400, "invalid_param", wrong or wrong_limit)
        self.config.update({k: v for k, v in body.items() if k in allowed}, limits=limits)
        self.past.note("settings", "limits" if "limits" in body else "measuring")
        return h.send(200, self.config)

    def post_cal(self, h, body):
        names = {p for points in POINTS.values() for p in points}
        allowed = {"action": lambda v: v in ("start", "set", "store", "cancel", "finish", "clear"),
                   "points": lambda v: isinstance(v, list) and v and set(v) <= names, "water": lambda v: v in ("sea", "fresh"),
                   "k": lambda v: number(v, 0.1, 10), "value": lambda v: number(v, 0, 1e6), "bottle_celsius": lambda v: v in (20, 25),
                   "celsius": lambda v: v is None or number(v, 0, 50)}
        wrong = next((k for k, valid in allowed.items() if (k in body or k == "action") and not valid(body.get(k))), None)
        wrong = wrong or (self.start(body) if body["action"] in ("start", "clear") else self.go_on(body))
        if wrong in REFUSED:
            return err(h, 409, wrong, REFUSED[wrong])
        return err(h, 400, "invalid_param", wrong) if wrong else h.send(200, self.cal_json())

    def adjust(self, h, body):
        """POST /api/v1/meter/temp/cal (adjust_core.cpp)"""
        points = body.get("points")
        if not isinstance(points, list) or len(points) > 2 or not all(
                isinstance(p, dict) and number(p.get("measured"), -200, 200) and number(p.get("actual"), 0, 50) for p in points):
            return err(h, 400, "invalid_param", "points")
        wrong = "too_far" if any(abs(p["actual"] - p["measured"]) > 5.001 for p in points) else None
        if len(points) == 2 and not wrong:
            (m, a), (m2, a2) = ((p["measured"], p["actual"]) for p in points)
            wrong = "too_close" if abs(m2 - m) < 9.999 else "points_differ" if abs((a2 - a) / (m2 - m) - 1) > 0.1 else None
        if wrong:
            return err(h, 409, wrong, ADJUST[wrong])
        self.adjustment = {"adjusted_at": int(time.time()) if points and TIME["valid"] else None,
                           "points": [{"measured": p["measured"], "actual": p["actual"]} for p in points]}
        self.past.note("adjusted" if points else "unadjusted")
        return h.send(200, self.adjustment)

    def change(self, h, body):
        """POST /mock/meter"""
        if "probe" in body:
            self.set_probe(body["probe"])
        if "temperature" in body:
            self.temperature = body["temperature"]
            self.had_sensor = self.had_sensor or self.temperature == "ok"
        if "condition" in body:
            self.slope = SLOPES[body["condition"]]
        if "days" in body:
            days = body["days"]
            self.records[0]["calibrated_at"] = None if days is None else int(time.time() - days * DAY)
        if "failure" in body:
            self.cal.failure = body["failure"]
        for name in ("solution", "refuse", "result", "restorable", "bath", "volts"):
            setattr(self, name, body.get(name, getattr(self, name)))
        h.send(200, {})

    def route(self, h, method, path, q, body):
        water = self.ezo, self.config["water"] == "fresh"
        answers = {
            ("GET", "/api/v1/meter/history"): lambda: h.send(200, self.past.chart(q, *water)),
            ("GET", "/api/v1/meter/history.csv"): lambda: h.send(200, self.past.csv(q, *water), "text/csv; charset=utf-8",
                                                                  [("Content-Disposition", 'attachment; filename="lgal-meter.csv"')]),
            ("GET", "/api/v1/meter/events"): lambda: h.send(200, self.past.list(q)),
            ("GET", "/api/v1/meter/state"): lambda: h.send(200, self.state_json()),
            ("GET", "/api/v1/meter/probe"): lambda: h.send(200, self.details_json()),
            ("GET", "/api/v1/meter/config"): lambda: h.send(200, self.config),
            ("PUT", "/api/v1/meter/config"): lambda: self.put_config(h, body),
            ("GET", "/api/v1/meter/cal"): lambda: h.send(200, self.cal_json()),
            ("POST", "/api/v1/meter/cal"): lambda: self.post_cal(h, body),
            ("GET", "/api/v1/meter/temp/cal"): lambda: h.send(200, self.adjustment),
            ("POST", "/api/v1/meter/temp/cal"): lambda: self.adjust(h, body),
            ("POST", "/mock/meter"): lambda: self.change(h, body),
        }
        if (method, path) not in answers:
            return self.front.route(h, method, path, body)
        with server.LOCK:
            answers[method, path]()
        return True


if __name__ == "__main__":
    server.serve(Meter())
