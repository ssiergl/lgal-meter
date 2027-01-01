# SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
# SPDX-License-Identifier: GPL-3.0-or-later

# The contract between the firmware, its web pages and its mock (tests/tools/api_contract.py of the core)
# for the meter, and what the meter adds: the states of its readings, its settings and calibrating.
import pathlib
import re
import sys
import time

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.append(str(ROOT / "components/lgal_core/tests/tools"))
pytest.register_assert_rewrite("api_contract")
import api_contract  # noqa: E402
from api_contract import *  # noqa: E402, F403 - the tests every device takes over

STATE, CONFIG, CAL, ADJUST, HISTORY, EVENTS = (f"/api/v1/meter/{name}" for name in ("state", "config", "cal", "temp/cal", "history", "events"))


@pytest.fixture(scope="module")
def contract():
    return api_contract.Contract(ROOT, ROOT / "tools/mock/meter.py")


def source(name):
    return (ROOT / "components/meter_app/src" / name).read_text(encoding="utf-8")


def names(file, enum):
    """The names the firmware gives the values of an enum: case State::NoEzo: return "no_ezo";"""
    found = re.findall(rf'case (?:\w+::)*{enum}::\w+: return "(\w+)";', source(file))
    assert found, f"no {enum} in {file}"
    return found


PROBE, TEMPERATURE = names("probe_core.cpp", "State"), names("temperature_core.cpp", "State")


def test_pages_have_a_text_for_every_name(contract):
    wanted = [f"st.{name}" for name in {*PROBE, *TEMPERATURE}]
    wanted += [f"{page}.{name}" for name in names("condition_core.cpp", "Rating") for page in ("pr", "pb")]
    wanted += [f"pb.{name}" for name in names("probe_core.cpp", "Source")]
    wanted += [f"cf.{name}" for name in names("cal_core.cpp", "Failure")]
    wanted += [f"cs.{name}" for name in names("cal_core.cpp", "State") if name not in ("idle", "waiting", "done")]
    wanted += [f"ce.{name}" for name in ("value", "k", "celsius", "busy")]
    wanted += [f"err.{code}" for code in re.findall(r'= \{"(\w+)", "', source("adjust_core.cpp"))]
    # the history: its events, those of the core as well, and what they are about
    wanted += [f"ev.{name}" for name in {*re.findall(r'\bnote\("(\w+)"', contract.firmware), "alarm", "warning", "over"}]
    wanted += [f"ew.{name}" for name in re.findall(r': return "(\w+)";', source("history.cpp"))]
    wanted += [f"ew.{name}" for name in re.findall(r'(?:alarm|warn)\("(\w+)"\)', source("alarms.cpp"))]
    wanted += [f"eb.{name}" for name in names("history_core.cpp", "By") if name != "device"]
    wanted += [f"hk.{name}" for name in names("history_core.cpp", "Topic")]
    assert [key for key in wanted if f"'{key}': '" not in contract.pages] == []


@pytest.mark.parametrize("kind", ["ph", "ec", "temp", ""])
def test_states(contract, kind):
    with contract.running(MOCK_KIND=kind) as client:
        for what, states in (("probe", PROBE), ("temperature", TEMPERATURE)):
            for state in states:
                assert client.code("POST", "/mock/meter", {what: state}) == 200
                answer = client.json("GET", STATE)[1]
                assert contract.unknown_fields(answer) == []
                reading = answer[what]
                assert reading["state"] == ("off" if what == "probe" and kind == "temp" else state)
                values = [v for k, v in reading.items() if k in ("ph", "us_cm", "psu", "celsius")]
                assert all((v is not None) == (reading["state"] in ("ok", "uncalibrated")) for v in values)


def test_settings(mock):
    none = {"low": None, "high": None}
    config = {"temperature_source": "sensor", "fixed_celsius": 25, "remind_months": 12, "water": "sea",
              "limits": {"ph": none, "psu": none, "us_cm": none, "celsius": none}}
    assert mock.json("GET", CONFIG) == (200, config)
    for wrong in ({"temperature_source": "x"}, {"fixed_celsius": 51}, {"remind_months": 25}, {"remind_months": 1.5}, {"water": "tap"}):
        assert mock.json("PUT", CONFIG, wrong)[1]["error"] == {"code": "invalid_param", "message": next(iter(wrong))}
    fixed = {"temperature_source": "fixed", "fixed_celsius": 24.5}
    assert mock.json("PUT", CONFIG, fixed) == (200, {**config, **fixed})
    state = mock.json("GET", STATE)[1]
    assert state["temperature"] == {"state": "off", "celsius": None, "measured": None, "limit": None, "ohms": None}
    assert state["probe"]["compensation"] == {"celsius": 24.5, "source": "fixed"}
    assert mock.json("PUT", CONFIG, config) == (200, config)


def test_limits(contract, mock):
    table = re.findall(r'\{"(\w+)", &Limits::\w+, (\w+), \d\}', source("config_core.cpp"))
    largest = {name: int(value) if value.isdigit() else 50 for name, value in table}
    assert set(largest) == {"ph", "psu", "us_cm", "celsius"}
    put = lambda name, **both: mock.json("PUT", CONFIG, {"limits": {name: both}})  # noqa: E731
    for name, top in largest.items():
        assert put(name, low=0, high=top)[1]["limits"][name] == {"low": 0, "high": top}
        assert put(name, low=None)[1]["limits"][name] == {"low": None, "high": top}
        for wrong in ({"high": top + 1}, {"low": -0.1}, {"low": top}, {"low": "1"}):
            assert put(name, **wrong)[1]["error"] == {"code": "invalid_param", "message": name}
        assert put(name, high=None)[1]["limits"][name] == {"low": None, "high": None}
    assert mock.json("PUT", CONFIG, {"limits": None})[1]["error"]["message"] == "limits"
    # a value beyond them
    put("ph", low=8.5)
    put("celsius", high=24)
    state = mock.json("GET", STATE)[1]
    assert contract.unknown_fields(state) == []
    assert (state["probe"]["limit"], state["temperature"]["limit"]) == ("low", "high")
    assert state["alarms"] == {"critical": True, "warning": False, "conditions": ["ph_low", "temperature_high"]}
    # a value that cannot be relied on has no limit
    mock.json("POST", "/mock/meter", {"probe": "uncalibrated", "temperature": "no_sensor"})
    state = mock.json("GET", STATE)[1]
    assert (state["probe"]["limit"], state["temperature"]["limit"]) == (None, None)
    assert state["alarms"] == {"critical": False, "warning": True, "conditions": ["probe_uncalibrated", "temperature_no_sensor"]}


@pytest.mark.parametrize("kind", ["ph", "ec", "temp"])
def test_history(contract, kind):
    now, values = int(time.time()), {"ph": ["ph", "celsius"], "ec": ["us_cm", "psu", "celsius"], "temp": ["celsius"]}[kind]
    with contract.running(MOCK_KIND=kind) as client:
        day = client.json("GET", f"{HISTORY}?from={now - 86400}&to={now}")[1]
        assert contract.unknown_fields(day) == []
        assert (day["keep_days"], day["from"], day["step"], day["count"]) == (90, now - 86400, 5, 288)
        assert sorted(day.keys() - {"keep_days", "from", "step", "count"}) == sorted(values)
        for name in values:
            assert len(day[name]) == 288
            assert all(low <= mean <= high for mean, low, high in filter(None, day[name]))
        month = client.json("GET", f"{HISTORY}?from={now - 30 * 86400}&to={now}&step=120")[1]
        assert None in month["celsius"]  # it was off for some hours
        for wrong in ("", f"?from={now}", f"?from={now}&to={now}", f"?from=0&to={now}&step=5", "?from=1&to=60&step=0", "?from=a&to=60"):
            assert client.code("GET", HISTORY + wrong) == "invalid_param"
        status, headers, csv = client.call("GET", f"{HISTORY}.csv?from={now - 600}&to={now}")
        rows = csv.decode().splitlines()
        assert (status, headers["Content-Type"], len(rows)) == (200, "text/csv; charset=utf-8", 11)
        assert rows[0] == re.search(r'kCsvHead = "([^"\\]+)', contract.firmware)[1]


def test_events(contract):
    with contract.running() as client:
        ask = lambda more="": client.json("GET", EVENTS + more)[1]  # noqa: E731
        everything = ask()
        assert contract.unknown_fields(everything) == []
        assert not everything["more"] and [e["utc"] for e in everything["events"]] == sorted((e["utc"] for e in everything["events"]), reverse=True)
        kinds = names("history_core.cpp", "Topic")
        assert {e["kind"] for e in everything["events"]} == set(kinds)
        for kind in kinds:
            assert ask(f"?kind={kind}")["events"] == [e for e in everything["events"] if e["kind"] == kind]
        first = ask("?limit=2")
        assert first == {"more": True, "events": everything["events"][:2]}
        assert ask("?limit=2&offset=2")["events"] == everything["events"][2:4]
        oldest = everything["events"][-1]["utc"]
        assert ask(f"?to={oldest}")["events"] == [] and ask(f"?from={oldest}&to={oldest + 1}")["events"] == everything["events"][-1:]
        for wrong in ("?kind=other", "?limit=0", "?limit=201", "?offset=-1", "?from=x"):
            assert client.code("GET", EVENTS + wrong) == "invalid_param"
        # what happens now
        client.json("PUT", CONFIG, {"limits": {"ph": {"low": 9}}})
        end = time.monotonic() + 5
        while time.monotonic() < end and ask()["events"][0]["code"] != "alarm":
            time.sleep(0.05)
        alarm, change = ask()["events"][:2]
        assert (alarm["code"], alarm["what"], alarm["by"]) == ("alarm", "ph_low", "device")
        assert (change["code"], change["what"], change["by"]) == ("settings", "limits", "browser")


def test_adjusting(contract):
    def adjust(*points):
        """-> 200, or why it is refused"""
        status, answer = client.json("POST", ADJUST, {"points": [{"measured": m, "actual": a} for m, a in points]})
        return status if status == 200 else answer["error"]["code"] if status == 409 else answer["error"]["message"]

    temperature = lambda: client.json("GET", STATE)[1]["temperature"]  # noqa: E731
    with contract.running(MOCK_DEMO="1") as client:
        none = {"adjusted_at": None, "points": []}
        assert client.json("GET", ADJUST) == (200, none)
        assert adjust((25.4, 25)) == 200
        now = client.json("GET", ADJUST)[1]
        assert contract.unknown_fields(now) == []
        assert now["points"] == [{"measured": 25.4, "actual": 25}] and abs(now["adjusted_at"] - time.time()) < 5
        assert (temperature()["celsius"], temperature()["measured"]) == (25, 25.4)
        assert adjust((25.4, 25), (10, 10.6)) == 200
        client.json("POST", "/mock/meter", {"bath": 17.7})
        assert (temperature()["celsius"], temperature()["measured"]) == (17.8, 17.7)
        refused = {"too_far": [(25, 30.01)], "too_close": [(25, 25), (34.99, 35)], "points_differ": [(20, 20), (30, 31.1)]}
        assert set(refused) == set(re.findall(r'= \{"(\w+)", "', source("adjust_core.cpp")))
        for code, points in refused.items():
            assert adjust(*points) == code
        for wrong in (None, {}, {"points": 1}, {"points": [1]}, {"points": [{"measured": 25}]}):
            assert client.json("POST", ADJUST, wrong)[1]["error"]["code"] in ("invalid_param", "bad_json")
        assert adjust((49, 50.01)) == "points" and adjust((1, 1), (20, 20), (40, 40)) == "points"
        assert len(client.json("GET", ADJUST)[1]["points"]) == 2
        assert adjust() == 200 and client.json("GET", ADJUST)[1] == none
        assert [e["code"] for e in client.json("GET", EVENTS + "?limit=2")[1]["events"]] == ["unadjusted", "adjusted"]


class Calibrating:
    """Requests for a calibration, and waiting for what comes of them"""

    def __init__(self, contract, client):
        self.contract, self.client = contract, client

    def __call__(self, action, **more):
        """-> 200, or why it is refused"""
        status, answer = self.client.json("POST", CAL, {"action": action, **more})
        return status if status == 200 else answer["error"]["code"] if status == 409 else answer["error"]["message"]

    def until(self, state, steady=0):
        end = time.monotonic() + 5
        while time.monotonic() < end:
            cal = self.client.json("GET", CAL)[1]
            assert self.contract.unknown_fields(cal) == []
            if cal["state"] == state and (cal.get("steady") or 0) >= steady:
                return cal
            time.sleep(0.02)
        raise AssertionError(cal)

    def probe(self):
        """Its state as soon as it is back in the water and has a value again"""
        end = time.monotonic() + 5
        while time.monotonic() < end:
            probe = self.client.json("GET", STATE)[1]["probe"]
            if probe["state"] not in ("calibrating", "starting"):
                return probe
            time.sleep(0.05)
        raise AssertionError(probe)


@pytest.fixture
def calibrating(contract, request):
    with contract.running(MOCK_STEADY="0.3", MOCK_KIND=request.param) as client:
        yield Calibrating(contract, client)


@pytest.mark.parametrize("calibrating", ["ph"], indirect=True)
def test_calibrating_ph(calibrating):
    cal, client = calibrating, calibrating.client
    assert [cal(a) for a in ("set", "store", "cancel", "finish")] == ["no_calibration"] * 4
    assert [cal("start", points=p) for p in (["dry"], ["mid", "single"])] == ["points"] * 2
    assert cal("start", k=1) == "k"
    assert cal("start", water="fresh") == 200
    assert (cal("start"), cal("store")) == ("calibration_running", "busy")
    state = client.json("GET", STATE)[1]
    assert (state["probe"]["state"], state["probe"]["ph"]) == ("calibrating", None)
    assert (state["temperature"]["state"], state["temperature"]["celsius"]) == ("calibrating", None)
    assert client.code("POST", "/api/v1/ota/release/install") == "calibration_running"
    first = cal.until("waiting")
    assert [(s["point"], s["value"], s["stored"]) for s in first["steps"]] == [("mid", 7, False), ("low", 4, False)]
    assert (first["step"], first["expected"], first["solution"]) == (0, 7.01, {"celsius": 22, "source": "sensor"})
    assert (cal("store"), cal("finish"), cal("set", value=9), cal("set", bottle_celsius=21)) == ("not_steady", "points_missing", "value", "bottle_celsius")
    assert (cal("set", bottle_celsius=20), cal.until("waiting")["expected"]) == (200, 6.99)
    assert (cal("set", value=7.02, celsius=20), cal.until("waiting", 100)["solution"]) == (200, {"celsius": 22, "source": "sensor"})
    client.json("POST", "/mock/meter", {"temperature": "no_sensor"})
    assert cal.until("waiting", 100)["solution"] == {"celsius": 20, "source": "typed"}
    assert (cal("set", celsius=None), cal("store"), cal("set", celsius=20)) == (200, "no_temperature", 200)
    assert cal("store") == 200
    # still in the first solution
    client.json("POST", "/mock/meter", {"solution": 7.02})
    second = cal.until("waiting", 100)
    assert (second["step"], second["fits"], cal("store")) == (1, False, "wrong_solution")
    client.json("POST", "/mock/meter", {"solution": None, "refuse": True})
    cal.until("waiting", 100)
    assert cal("store") == 200
    assert cal.until("waiting")["failure"] == "not_stored"
    client.json("POST", "/mock/meter", {"refuse": False})
    cal.until("waiting", 100)
    assert cal("store") == 200
    assert (cal.until("done")["step"], cal("store"), cal("finish")) == (None, "all_stored", 200)
    assert cal.until("idle") == {"state": "idle", "failure": None}
    done = client.json("GET", "/api/v1/meter/probe")[1]
    assert done["slope"]["acid"] and done["slope"]["base"] is None
    assert done["calibrations"][0]["steps"] == [{"point": "mid", "value": 7.02, "bottle_celsius": 20}, {"point": "low", "value": 4, "bottle_celsius": 20}]
    # the next bottles are mostly from the same maker, unless it is said again
    cal.probe()
    assert (cal("start"), {s["bottle_celsius"] for s in cal.until("waiting")["steps"]}, cal("cancel")) == (200, {20}, 200)
    cal.probe()
    assert (cal("start", bottle_celsius=25), {s["bottle_celsius"] for s in cal.until("waiting")["steps"]}) == (200, {25})


@pytest.mark.parametrize("calibrating", ["ec"], indirect=True)
def test_calibrating_conductivity(calibrating):
    cal, client = calibrating, calibrating.client
    assert [cal("start", points=p) for p in (["dry"], ["dry", "low"], ["mid"])] == ["points"] * 3
    assert cal("start", points=["dry", "low", "high"], k=1.2) == 200
    dry = cal.until("waiting", 100)
    assert (dry["expected"], dry["reading"], dry["fits"], cal("store")) == (None, 0, True, 200)
    low = cal.until("waiting", 100)
    assert [(s["value"], s["bottle_celsius"]) for s in low["steps"]] == [(None, None), (12880, 25), (80000, 25)]
    assert low["expected"] == pytest.approx(12120, abs=30)  # at 22 °C
    assert cal("store") == 200
    cal.until("waiting", 100)
    assert (cal("set", value=20000), cal("cancel")) == ("value", 200)  # less than twice the first one
    cal.until("idle")
    before = client.json("GET", "/api/v1/meter/probe")[1]
    assert (before["k"], before["slope"], len(before["calibrations"])) == (1, None, 2)


@pytest.mark.parametrize("calibrating", ["ph"], indirect=True)
def test_deleting_the_calibration(calibrating):
    cal = calibrating
    assert cal("clear") == 200
    cal.until("idle")
    probe = cal.probe()
    assert (probe["state"], probe["condition"], probe["calibration"]["points"]) == ("uncalibrated", None, 0)
    # the other points need the first one
    assert (cal("start", points=["low"]), cal("start")) == ("points", 200)


@pytest.mark.parametrize("kind", ["temp", "ph"])
def test_no_calibrating_without_an_ezo(contract, kind):
    with contract.running(MOCK_KIND=kind, MOCK_PROBE="no_ezo") as client:
        assert client.code("POST", CAL, {"action": "start"}) == "no_ezo"
        assert client.code("POST", CAL, {"action": "clear"}) == "no_ezo"
