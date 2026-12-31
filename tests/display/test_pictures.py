# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

# The display of the meter with the pictures of the firmware (tools/mock/display) and the readings of the mock:
# where the two buttons lead, that all texts have their place in every language, and that every text is shown
# somewhere. It needs LVGL, which the first build of the firmware puts into managed_components/.
import copy
import json
import os
import pathlib
import re
import subprocess
import sys
import time

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools/mock"), str(ROOT / "components/lgal_core/tools/mock")]
import display  # noqa: E402
import meter  # noqa: E402
import sys_mock  # noqa: E402

LANG = ROOT / "components/meter_display/lang", ROOT / "components/lgal_core/optional/lgal_display/lang"
LANGUAGES = [code for code in sys_mock.LANGUAGES if all((folder / f"{code}.json").is_file() for folder in LANG)]
MODELS = {"ph": "LGAL Meter pH", "ec": "LGAL Meter EC", "temp": "LGAL Meter Temp"}
NOW = 1798714800  # 2026-12-31 11:00 UTC


def texts(language):
    """All of them by their name, those of the meter come before those of every device"""
    device, own = (json.loads((folder / f"{language}.json").read_text(encoding="utf-8")) for folder in reversed(LANG))
    return {**device, **own}


@pytest.fixture(scope="session")
def program(tmp_path_factory):
    out = tmp_path_factory.mktemp("display")
    built = subprocess.run([ROOT / "tools/mock/display/build.sh", out], capture_output=True, text=True)
    if built.returncode == 3 and not os.environ.get("CI"):
        pytest.skip(built.stderr.strip())
    assert built.returncode == 0, built.stderr
    return out


class Device:
    """The meter of the mock and its display, on a clock of their own"""

    def __init__(self, program, clock, kind="ph", language="en", **own):
        self.clock, self.language, self.words = clock, language, texts(language)
        self.meter = sys_mock.DEV = meter.Meter()
        self.own = {"minute": 14 * 60 + 5, **own}  # of the device (display.device), beside what the mock knows
        self.preview = display.Preview(program)
        self.ms, self.left, self.right, self.asked, self.seen = 0, False, False, [], set()
        self.news = True  # shown with the next step
        utc = int(clock.now)
        self.day = self.meter.past.chart({"from": str(utc - 86400), "to": str(utc), "step": "15"}, self.meter.ezo, False)
        self.step()

    def step(self):
        shown = None
        if self.news or self.ms % 250 == 0:  # as often as the device
            self.meter.tick()
            shown = display.model(self.meter, self.day, {**display.device(), **self.own})
        command, self.percent = self.preview.step(self.ms, shown, self.left, self.right, self.language, sys_mock.display_json())
        self.news = command is not None
        if command:
            self.asked.append(command)
            assert self.meter.carry_out(command) is None, command
        there = {tuple(t) for t in self.preview.texts}
        if there - self.seen:
            check(there)
        self.seen |= there

    def go(self, seconds):
        """Time goes on, with the buttons as they are"""
        end = self.ms + int(seconds * 1000)
        step = 250 if seconds > 3 and self.ms % 250 == 0 and not (self.left or self.right) else 50
        while self.ms < end:
            self.ms += step
            self.clock.now += step / 1000
            self.step()

    def press(self, key, seconds=0.1):
        setattr(self, key, True)
        self.go(seconds)
        setattr(self, key, False)
        self.go(0.3)

    def hold(self, key):
        self.press(key, 3.2)

    def enter(self, entry):
        """Into the menu and to one of its entries, from 0"""
        self.press("right")
        for _ in range(entry):
            self.press("left")
        self.press("right")

    def there(self):
        return [t[0] for t in self.preview.texts]

    def shows(self, *names, **values):
        """Are the texts with these names to be seen? values: of their places, for all of them"""
        for name in names:
            text = self.words[name]
            for place, value in values.items():
                text = text.replace(f"{{{place}}}", str(value))
            if text not in self.there():
                return False
        return True

    def large(self):
        """The name of the value that is shown large, it stands right above it"""
        return next(t[0] for t in self.preview.texts if t[1:3] == [20, 44])

    def number(self, value, digits):
        return f"{value:.{digits}f}".replace(".", "." if self.language in ("en", "zh") else ",")


def check(there):
    """Nothing is cut off (LVGL puts "..." there, our own texts have "…"), everything is on the screen, and no two
    texts touch each other"""
    boxes = []
    for text, x, y, w, h in there:
        assert "..." not in text, f"does not fit: {text}"
        assert x >= 12 and x + w <= 480 - 12 and y >= 0 and y + h <= 320, f"outside: {text} {x, y, w, h}"
        boxes.append((x, y + h * 0.2, x + w, y + h * 0.8, text))  # a line has room above and below its letters
    for i, (x0, y0, x1, y1, a) in enumerate(boxes):
        for u0, v0, u1, v1, b in boxes[i + 1:]:
            assert x1 <= u0 or u1 <= x0 or y1 <= v0 or v1 <= y0, f"{a} is on {b}"


# --- what somebody does at the display ------------------------------------------------------------

def values(d):
    """The start, and the readings one after the other"""
    d.go(0.5)
    assert "LGAL Meter pH" in d.there() and sys_mock.SYS["version"] in d.there()
    d.go(2.5)
    assert d.shows("all_ok", "ph", "temperature", "view", "menu") and "LAN · 14:05" in d.there()
    assert d.number(8.21, 2) in d.there() and d.number(25.4, 1) in d.there()
    d.press("left")
    assert d.large() == d.words["temperature"] + "  °C" and d.shows("ph")
    d.press("left")
    assert d.shows("probe", "condition", "good", "slope", "offset", "calibrated_on", "next_on")
    d.press("left")
    assert d.large() == d.words["ph"] and d.shows("temperature")
    d.press("left")
    d.go(121)  # nobody is there: back to the first one
    assert d.large() == d.words["ph"] and d.shows("temperature")
    d.meter.config["temperature_source"] = "fixed"  # nothing to see of a sensor
    d.go(0.5)
    assert d.shows("ph") and not d.shows("temperature")
    d.press("left")
    assert d.shows("condition")
    d.press("left")
    assert not d.shows("condition")


def menu(d):
    """All its entries"""
    d.go(3)
    d.press("right")
    assert d.shows("menu", "next", "hold")
    d.press("right")  # that is not long enough
    assert d.shows("hold") and not d.asked
    for _ in range(4):
        d.press("left")
    assert d.shows("next", "ok", "info")
    d.press("right")
    assert d.shows("info", "device", "name", "network", "address", "firmware", "back") and "192.168.1.50" in d.there()
    d.press("right")
    assert d.shows("ph", "menu") and not d.asked
    d.press("right")
    for _ in range(5):
        d.press("left")
    assert d.shows("back", "ok")
    d.press("left")  # from the last one to the first one
    assert d.shows("hold")
    for _ in range(5):
        d.press("left")
    d.press("right")
    assert d.shows("ph", "view")


def calibrate(d):
    """Two points with a pH probe, everything goes well"""
    d.go(3)
    d.press("right")
    d.hold("right")
    assert d.asked == [{"action": "start", "points": ["mid", "high"]}] and d.shows("calibration", "preparing")
    assert d.percent == 100 and not d.shows("cancel")
    d.go(1)
    assert d.shows("calibrating", n=1, m=2) and d.shows("solution", v="pH " + d.number(7, 2)) and d.shows("do_ph", "waiting", "cancel", "store")
    d.press("right")  # it does not stand still yet
    assert len(d.asked) == 1
    d.go(3)
    assert d.shows("steady")
    d.press("right")
    assert d.asked[1:] == [{"action": "store"}] and d.shows("storing")
    d.go(5)
    assert d.shows("calibrating", n=2, m=2) and d.shows("solution", v="pH " + d.number(10, 2)) and d.shows("steady")
    d.press("right")
    d.go(1)
    assert d.shows("calibrated", "back_to_tank", "result_good", "done") and d.shows("result", v=d.words["good"])
    d.press("left")
    assert d.shows("done") and len(d.asked) == 3
    d.press("right")
    d.go(4)
    assert d.asked[3:] == [{"action": "finish"}] and d.shows("all_ok", "ph", "menu")


def give_up(d):
    """Given up, with a calibration that the EZO can get back and without"""
    d.go(3)
    for restorable in (True, False):
        d.meter.restorable = restorable
        d.press("right")
        d.hold("right")
        d.go(4)
        d.press("right")
        d.go(1)
        d.press("left")
        assert d.shows("give_up", "give_up_back" if restorable else "give_up_lost", "yes", "no")
        d.press("left")
        assert d.shows("calibrating", n=2, m=2)
        d.press("left")
        d.press("right")
        assert d.asked[-1] == {"action": "cancel"} and d.shows("restoring") == restorable
        d.go(3)
        assert d.shows("ph", "menu")


def trouble(d):
    """What can go wrong while calibrating"""
    d.go(3)
    d.press("right")
    d.press("left")
    d.hold("right")
    assert d.asked == [{"action": "start", "points": ["mid", "low", "high"]}]
    d.meter.solution = 4
    d.go(5)
    assert d.shows("no_fit") and d.shows("calibrating", n=1, m=3)
    d.press("right")
    d.meter.solution, d.meter.temperature = None, "no_sensor"
    d.go(1)
    assert d.shows("no_celsius")
    d.press("right")
    assert len(d.asked) == 1
    d.meter.temperature, d.meter.refuse = "ok", True
    d.go(0.5)
    d.press("right")
    d.go(5)
    assert len(d.asked) == 2 and d.shows("not_stored") and d.shows("calibrating", n=1, m=3)
    d.meter.refuse = False
    for step in (2, 3):
        d.press("right")
        d.go(5)
        assert d.shows("calibrating", n=step, m=3) and d.shows("steady")
    d.press("right")
    d.go(1)
    for condition in ("aging", "worn", "doubtful"):
        d.meter.slope = meter.SLOPES[condition]
        d.go(0.5)
        assert d.shows(f"result_{condition}") and d.shows("result", v=d.words[condition])
    d.press("right")
    d.go(3)
    d.press("left")
    d.press("left")
    d.meter.records[0]["calibrated_at"] = None
    for condition in ("aging", "worn", "doubtful"):
        d.meter.slope = meter.SLOPES[condition]
        d.go(0.5)
        assert d.shows("condition", condition, "unknown")
    assert d.meter.start({"action": "clear"}) is None  # in the web pages
    d.go(0.5)
    assert d.shows("clearing")
    d.go(3)
    assert d.shows("probe_uncalibrated")


def alarm(d):
    """A value beyond a limit, and what else there is to report"""
    d.meter.config["limits"].update(ph={"low": 7.8, "high": 8.5}, celsius={"low": 24, "high": 26.25})
    d.go(70)
    assert d.shows("all_ok") and d.percent == 25
    d.meter.bath = 26.5
    d.go(0.5)
    assert d.shows("temperature_high", "details", "ok") and d.shows("limit", v=d.number(26.25, 2) + " °C") and d.percent == 100
    d.press("right")
    assert d.shows("temperature_high", "ph", "menu")  # only at the top now
    d.go(121)
    assert d.shows("ph", "menu") and d.percent == 25
    d.meter.bath = 25
    d.go(1)
    assert d.shows("all_ok")
    d.meter.bath = 23
    d.go(1)
    assert d.shows("temperature_low", "details") and d.shows("limit", v=d.number(24, 1) + " °C")
    d.meter.config["limits"]["ph"]["high"] = 8
    d.go(0.5)
    assert d.shows("more", v=d.words["ph_high"], n=1) and d.shows("ph_high", "limit", v=d.number(8, 2))
    d.press("left")
    assert d.shows("messages", "ph_high", "temperature_low", "back")
    d.press("right")
    d.meter.config["limits"]["ph"] = {"low": 8.5, "high": None}
    d.go(0.5)
    assert d.shows("ph_low")
    d.press("right")
    d.press("right")
    assert f'{d.words["messages"]} (2)' in d.there()
    for _ in range(3):
        d.press("left")
    d.press("right")
    assert d.shows("messages", "ph_low", "temperature_low", "back")


def faults(d):
    """All that is no alarm, beside the longest that can stand in the corner"""
    d.own["net"] = "wifi"
    d.go(3)
    d.meter.records[0]["calibrated_at"] = d.clock.now - 400 * 86400
    d.go(0.5)
    assert d.shows("due")
    for state in ("implausible", "wrong_ezo", "no_ezo", "uncalibrated"):
        d.meter.set_probe(state)
        d.go(0.5)
        assert f"probe_{state}" in d.meter.state_json()["alarms"]["conditions"]
        assert d.shows(f"probe_{state}") or d.shows("more", v=d.words[f"probe_{state}"], n=1)
    d.meter.set_probe("starting")
    d.go(0.5)
    assert d.shows("starting")
    for state in ("no_sensor", "implausible", "no_converter"):
        d.meter.temperature = state
        d.go(0.5)
        assert d.shows(f"temperature_{state}") and "–" in d.there()
    d.own.update(net="none", address="")
    sys_mock.TIME.update(valid=False, rtc_ok=False)
    d.own["minute"] = -1
    d.meter.volts = 9
    d.go(0.5)
    d.enter(3)
    assert d.shows("messages", "supply_low", "rtc_fault", "time_invalid", "temperature_no_converter", "no_network")
    d.press("right")
    d.enter(5)
    assert d.shows("info", "no_network")
    d.meter.volts = 5
    d.go(0.5)
    assert d.shows("supply_missing", "details")


def setup(d):
    """The setup Wi-Fi, and a device that is not set up yet"""
    d.go(3)
    d.press("right")
    for _ in range(3):
        d.press("left")
    assert d.shows("setup", "hold")
    d.hold("right")
    assert d.asked == [{"action": "setup"}] and d.shows("setup_on", "address", "setup_password", "back")
    assert "LG-Aquatic-Life-Setup-E4F5" in d.there() and "http://192.168.4.1" in d.there()
    d.press("right")
    d.press("right")
    for _ in range(3):
        d.press("left")
    assert d.shows("setup_on", "ok")
    d.press("right")
    assert d.shows("setup_password") and len(d.asked) == 1

    sys_mock.SETUP["completed"] = False
    d.own.update(net="none", address="")
    d.press("right")
    assert "LGAL Meter pH" in d.there() and d.shows("ph")  # no fault, it has no network yet
    d.go(121)
    assert d.shows("setup_password")
    sys_mock.SETUP["completed"] = True
    sys_mock.AP["until"] = 0
    d.own.clear()
    d.go(1)
    assert d.shows("ph", "all_ok")


def update(d):
    """A new firmware"""
    d.go(3)
    d.own["update"] = 0
    d.go(0.5)
    assert d.shows("updating", "updating_hint") and "0 %" not in d.there()
    d.own["update"] = 42
    d.press("right")
    assert d.shows("updating") and "42 %" in d.there()


def long_names(d):
    """The longest that a device can have"""
    d.own.update(name="aquarium-technik-keller-messgera", address="192.168.178.123", net="wifi", firmware="10.12.13-rc.14+abcdef0")
    d.go(3)
    d.enter(4)
    assert d.shows("info", "wifi") and "aquarium-technik-keller-messgera" in d.there()


def conductivity(d):
    """Salinity and conductivity, in fresh water only the conductivity"""
    d.go(3)
    assert d.shows("temperature", "all_ok") and d.large() == d.words["salinity"] + "  PSU" and d.number(35.02, 1) in d.there()
    d.press("left")
    assert d.large() == d.words["conductivity"] + "  mS/cm" and d.number(53.1, 1) in d.there()
    d.press("left")
    d.press("left")
    assert d.shows("probe", "k", "calibrated_on") and not d.shows("condition")
    d.press("left")
    d.meter.config["water"] = "fresh"
    d.go(0.5)
    assert d.large() == d.words["conductivity"] + "  µS/cm" and "412" in d.there()
    d.meter.config["limits"]["us_cm"] = {"low": 450, "high": None}
    d.go(0.5)
    assert d.shows("conductivity_low") and d.shows("limit", v="450 µS/cm")
    d.meter.config["limits"]["us_cm"] = {"low": None, "high": 400}
    d.go(0.5)
    assert d.shows("conductivity_high")
    d.meter.config.update(water="sea", limits={**d.meter.config["limits"], "psu": {"low": 36, "high": None}})
    d.go(0.5)
    assert d.shows("salinity_low") and d.shows("limit", v=d.number(36, 1) + " PSU")
    d.meter.config["limits"]["psu"] = {"low": 33, "high": 34}
    d.go(0.5)
    assert d.shows("salinity_high")


def calibrate_conductivity(d):
    """With one solution, and with two"""
    d.go(3)
    d.press("right")
    d.hold("right")
    assert d.asked == [{"action": "start", "points": ["dry", "single"]}]
    d.go(5)
    assert d.shows("dry", "do_dry", "steady") and d.shows("calibrating", n=1, m=2)
    d.press("right")
    d.go(5)
    assert d.shows("do_ec", "steady") and d.shows("solution", v="53 mS/cm")
    d.press("right")
    d.go(1)
    assert d.shows("calibrated", "back_to_tank", "done") and not d.shows("result", v=d.words["good"])
    d.press("right")
    d.go(4)
    d.meter.config["water"] = "fresh"
    d.press("right")
    d.press("left")
    d.hold("right")
    assert d.asked[-1] == {"action": "start", "points": ["dry", "low", "high"]}
    d.go(5)
    for solution in ("84 µS/cm", "1413 µS/cm"):
        d.press("right")
        d.go(5)
        assert d.shows("solution", v=solution), d.there()


def temperature_only(d):
    """An LGAL Meter Temp"""
    d.go(3)
    assert d.shows("temperature", "all_ok", "menu") and not d.shows("view") and "°C" in d.there()
    d.press("left")
    d.press("right")
    assert d.shows("setup", "info", "back")
    d.press("left")
    d.press("left")
    d.press("right")
    assert d.shows("temperature", "all_ok")


WALKS = {walk.__name__: (walk, kind) for kind, walks in {
    "ph": (values, menu, calibrate, give_up, trouble, alarm, faults, setup, update, long_names),
    "ec": (conductivity, calibrate_conductivity), "temp": (temperature_only,)}.items() for walk in walks}


@pytest.fixture
def device(program, monkeypatch):
    """Makes one, and leaves the mock as it was"""
    class Clock:
        now = NOW
    monkeypatch.setattr(time, "time", lambda: Clock.now)
    made, settings = [], [sys_mock.TIME, sys_mock.SETUP, sys_mock.AP, sys_mock.DISPLAY]
    before = copy.deepcopy(settings)

    def reset():
        for now, was in zip(settings, copy.deepcopy(before)):
            now.update(was)

    def make(kind="ph", language="en", **own):
        reset()
        Clock.now = NOW
        monkeypatch.setattr(sys_mock, "KIND", kind)
        monkeypatch.setattr(meter, "KIND", kind)
        monkeypatch.setattr(sys_mock, "MODEL", MODELS[kind])
        made.append(Device(program, Clock, kind, language, **own))
        return made[-1]
    yield make
    reset()
    for d in made:
        d.preview.close()


@pytest.mark.parametrize("language", LANGUAGES)
@pytest.mark.parametrize("name", WALKS)
def test_walk(device, name, language):
    walk, kind = WALKS[name]
    walk(device(kind, language))


def test_every_text_is_shown(device):
    seen = set()
    for walk, kind in WALKS.values():
        d = device(kind)
        walk(d)
        seen |= {t[0] for t in d.seen}
    # one text can be a part of another: "pH 7 and 10" in "Calibrate: pH 7 and 10"
    unseen = [name for name, text in texts("en").items()
              if not any(re.search(re.sub(r"\\{\w+\\}", ".+", re.escape(text)), s) for s in seen)]
    assert not unseen, unseen


def test_dark(device):
    """At night the display may be off: the first press only switches it on"""
    d = device(minute=60)
    sys_mock.DISPLAY["night"].update(enabled=True, brightness=0)
    d.go(30)
    assert d.percent == 100
    d.go(40)
    assert d.percent == 0
    d.press("right")
    assert d.percent == 100 and d.shows("ph", "menu", "view")
    d.press("right")
    assert d.shows("hold")
    d.go(65)
    assert d.percent == 0
    d.meter.config["limits"]["ph"]["high"] = 8  # an alarm is seen at night, too
    d.go(0.5)
    assert d.percent == 100 and d.shows("ph_high")


def test_another_language(device):
    """The one of the web pages, at once"""
    d = device()
    d.go(3)
    d.press("right")
    d.press("left")
    for language in LANGUAGES:
        d.language, d.words = language, texts(language)
        d.go(0.3)
        assert d.shows("menu", "next", "hold") and d.shows("calibrate", v=d.words["points_ph3"].format(a=4, b=7, c=10))
    d.hold("right")
    assert d.asked == [{"action": "start", "points": ["mid", "low", "high"]}]  # still the second one


def test_front(program, monkeypatch):
    """The page of the mock with the front of the device: the program runs by itself, and a new start of the device
    is one of the display as well"""
    monkeypatch.setattr(display, "OUT", program)
    monkeypatch.setattr(sys_mock, "KIND", "ph")
    sys_mock.DEV = meter.Meter()
    front = sys_mock.DEV.front

    def until(what, **keys):
        end = time.monotonic() + 60
        while not what(shown := front.state(keys)):
            assert not shown["error"] and time.monotonic() < end, shown
            time.sleep(0.05)
        return shown
    words = texts("en")
    shown = until(lambda s: words["all_ok"] in s["texts"])
    assert shown["light"] == "idle_lan" and shown["percent"] == 100 and shown["picture"] > 1
    assert display.png(front.preview.rows).startswith(b"\x89PNG")
    front.state({"right": True})
    time.sleep(0.3)
    until(lambda s: words["hold"] in s["texts"])
    until(lambda s: sys_mock.DEV.cal.state == "preparing", right=True)
    sys_mock.DEV.cal.state = "idle"
    monkeypatch.setitem(sys_mock.SYS, "boot", time.time())  # as sys_mock.restart()
    until(lambda s: words["menu"] not in s["texts"])
