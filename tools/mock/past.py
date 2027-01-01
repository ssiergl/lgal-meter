# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

"""The history of the mock (components/meter_app/src/history_core.cpp). What was before the mock started is made up:
the values go up and down with the light of the day, the probe drifted until it was calibrated two days ago, five days
ago the water became too warm, six days ago the firmware was updated, and twelve days ago the device was without power
for some hours. From then on it is what the mock has measured."""
import math
import pathlib
import re
import time

import params

SOURCE = (pathlib.Path(__file__).resolve().parents[2] / "components/meter_app/src/history_core.cpp").read_text(encoding="utf-8")
TOPICS = {code: topic.lower() for code, topic in re.findall(r'\{"(\w+)", Topic::(\w+)\}', SOURCE)}
KEEP_DAYS, MAX_STEPS = 90, 400  # history_core.h
DAY = 86400


def topic(event):
    return TOPICS.get(event["code"], "settings")


def shape(t):
    """How the values move, each from about -1 to 1: with the day, over a week or two, and all the time"""
    return math.sin(2 * math.pi * (t / DAY - 0.42)), math.sin(t / (2.7 * DAY)), 2 * (abs(math.sin(t // 60 * 12.9898)) * 43758.5453 % 1) - 1


class Past:
    def __init__(self, start, made_up=True):
        self.start, self.made_up = int(start) // 60 * 60, made_up
        self.hot = self.start - 5 * DAY
        self.off = (self.start - 12 * DAY, self.start - 12 * DAY + 5 * 3600)
        self.calibrated = self.start - 2 * DAY
        self.measured = {}  # minute (UTC in s) -> values since the start
        self.events = []    # the oldest first
        self.before = []    # conditions at the last look

    def moved(self, t, day, week, noise):
        """How far a value was from the one of now, for these sizes of shape()"""
        return sum(size * (then - now) for size, then, now in zip((day, week, noise), shape(t), shape(self.start)))

    def begin(self, kind, calibrated, firmware):
        """What has happened before the start"""
        if not self.made_up:
            return
        power = [(self.off[1], "start", "power_on", "device"), (self.off[1] + 420, "settings", "language", "browser"),
                 (self.off[1] + 1300, "settings", "limits", "browser")]
        update = [(self.start - 6 * DAY, "start", "restart", "device"), (self.start - 6 * DAY, "updated", "0.0.9/" + firmware, "device")]
        heat = [(self.hot - 5400, "alarm", "temperature_high", "device"), (self.hot + 7200, "over", "temperature_high", "device")]
        cable = [(self.start - 3 * DAY - 9000, "warning", "temperature_no_sensor", "device"), (self.start - 3 * DAY - 8820, "over", "temperature_no_sensor", "device")]
        probe = [(self.calibrated, "calibration", "good" if kind == "ph" else "", "device")] if calibrated else []
        for utc, code, what, by in sorted(power + update + heat + cable + probe):
            self.note(code, what, by, utc)

    def note(self, code, what="", by="browser", utc=None):
        self.events.append({"utc": int(utc or time.time()), "code": code, "what": what, "by": by})

    def watch(self, conditions, critical, values):
        """Regularly: what has begun or ended (Recorder), and once a minute the values"""
        for name in (c for c in self.before if c not in conditions):
            self.note("over", name, "device")
        for i, name in enumerate(conditions):
            if name not in self.before:
                self.note("alarm" if i < critical else "warning", name, "device")
        self.before = conditions
        if any(v is not None for v in values.values()):
            self.measured.setdefault(int(time.time()) // 60 * 60, values)

    def values(self, t, kind, fresh):
        """Those of a minute, {} without any"""
        if t > self.start:
            return self.measured.get(t, {})
        if not self.made_up or t < self.start - KEEP_DAYS * DAY or self.off[0] <= t < self.off[1]:
            return {}
        values = {"celsius": 25.4 + self.moved(t, 0.3, 0.12, 0.02) + 2.1 * math.exp(-((t - self.hot) / 7000) ** 2)}
        drift = -0.07 * (1 - (self.calibrated - t) / (KEEP_DAYS * DAY)) if t < self.calibrated else 0
        if kind == "ph":
            values["ph"] = (6.84 if fresh else 8.213) + self.moved(t, 0.07, 0.02, 0.004) + drift
        elif kind == "ec":
            values["psu"] = (0.2 if fresh else 35.02) + self.moved(t, *((0, 0.004, 0.001) if fresh else (0.05, 0.25, 0.01)))
            values["us_cm"] = values["psu"] / (0.2 if fresh else 35.02) * (412 if fresh else 53060)
        return values

    def chart(self, q, kind, fresh):
        """GET /api/v1/meter/history"""
        start, end, step = self.asked(q, 5)
        count = -((start - end) // (step * 60))
        if count > MAX_STEPS:
            raise params.Invalid("from before to, at most 400 steps")
        lines = {}
        for i in range(count):
            at = start + i * step * 60
            minutes = range(-(-at // 60) * 60, at + step * 60, max(1, step // 12) * 60)
            for name, v in ((n, v) for t in minutes if t < time.time() for n, v in self.values(t, kind, fresh).items() if v is not None):
                lines.setdefault(name, [[] for _ in range(count)])[i].append(v)
        places = {"ph": 3, "us_cm": 0, "psu": 2, "celsius": 2}
        steps = {name: [[round(x, places[name]) for x in (sum(vs) / len(vs), min(vs), max(vs))] if vs else None for vs in line] for name, line in lines.items()}
        return {"keep_days": KEEP_DAYS, "from": start, "step": step, "count": count, **steps}

    def csv(self, q, kind, fresh):
        """GET /api/v1/meter/history.csv"""
        start, end, _ = self.asked(q, 1440)
        rows = ["utc,time,ph,us_cm,psu,celsius"]
        for t in range(-(-start // 60) * 60, min(end, int(time.time())), 60):
            v = self.values(t, kind, fresh)
            if v:
                cells = [f"{v[n]:.{places}f}" if v.get(n) is not None else "" for n, places in (("ph", 3), ("us_cm", 0), ("psu", 2), ("celsius", 2))]
                rows.append(",".join([str(t), time.strftime("%Y-%m-%d %H:%M", time.localtime(t)), *cells]))
        return "".join(row + "\r\n" for row in rows).encode()

    def list(self, q):
        """GET /api/v1/meter/events"""
        start, end = params.whole(q, "from", 0, 2**32 - 1, 0), params.whole(q, "to", 0, 2**32 - 1, 2**62)
        kind = params.word(q, "kind", ("alarm", "calibration", "settings", "system"))
        limit, offset = params.whole(q, "limit", 1, 200, 50), params.whole(q, "offset", 0, 2**32 - 1, 0)
        found = [{**e, "kind": topic(e)} for e in reversed(sorted(self.events, key=lambda e: e["utc"]))
                 if start <= e["utc"] < end and kind in (None, topic(e))]
        return {"more": len(found) > offset + limit, "events": found[offset:offset + limit]}

    @staticmethod
    def asked(q, step):
        start, end = (params.whole(q, name, 0, 2**32 - 1, params.REQUIRED) for name in ("from", "to"))
        step = params.whole(q, "step", 1, 1440, step)
        if end <= start:
            raise params.Invalid("from before to, at most 400 steps")
        return start, end, step
