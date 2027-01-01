<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# LGAL Meter – user guide

*English · [Deutsch](de/benutzer.md)*

This guide explains how to set up the meter, calibrate its probe and use it in daily life at the
aquarium. How to build the device is described in the [build guide](build-guide.md), technical
details (API, MQTT topics, internals) in the [technical documentation](technical.md).

It covers all three devices: **LGAL Meter pH**, **LGAL Meter EC** (salinity and conductivity) and
**LGAL Meter Temp** (temperature only). Where something applies to one of them only, it says so.

> **Status (12/2026):** the firmware has not run on a finished device yet. The pictures come from a
> simulation on the computer.

> **Wrong readings can harm animals** if you act on them. Please read the [safety](#1-safety)
> section before first use.

## Contents

1. [Safety](#1-safety)
2. [Placing and connecting](#2-placing-and-connecting)
3. [Initial setup](#3-initial-setup)
4. [Signing in](#4-signing-in)
5. [The web UI](#5-the-web-ui)
6. [The display](#6-the-display)
7. [Calibrating](#7-calibrating)
8. [Looking after the probe](#8-looking-after-the-probe)
9. [Limits and history](#9-limits-and-history)
10. [Settings](#10-settings)
11. [Updates and maintenance](#11-updates-and-maintenance)
12. [Setup button and status LED](#12-setup-button-and-status-led)
13. [When something does not work](#13-when-something-does-not-work)

---

## 1. Safety

- **Calibrate first:** a new probe shows a value at once, but it is only right after
  [calibrating](#7-calibrating).
- **Compare:** check the values now and then with an independent measurement. Never let a single
  reading alone decide about dosing.
- **Power and water:** place device and power supply protected from splash water and above the
  tank, lay cables with a drip loop, and plug the power supply into a socket protected by a
  residual current device (RCD). Use only a certified power supply with 12–24 V DC safety extra-low
  voltage (SELV).
- **Calibration solutions** do not belong in the tank, nor in the hands of children. Pour used
  solution away, never back into the bottle.

## 2. Placing and connecting

1. Before you mount the device, write down what is on the **rating plate** on its back: the name of
   the setup Wi-Fi and the **device password**. Both are needed for the setup and in an emergency –
   do not remove the rating plate.
2. Mount the device on a DIN rail above the water level. All sockets are on the underside, plugs
   and cables need about 60 mm of free space below it.
3. Screw the probe to **PROBE** and the temperature sensor (PT-1000) to **TEMP**. Both sockets are
   the same, so mind the labels. A probe with a BNC plug needs an adapter from BNC to SMA.
4. Put probe and temperature sensor into the same water, where it flows, for example into the sump.
   **A pH probe must never run dry**, not even when the return pump is off. On a conductivity probe
   there must be no air bubbles.
5. Plug in the LAN cable (recommended). Wi-Fi works too, but is only chosen during the setup.
6. Connect the power supply last. The LED fades in white and then shows what the device is doing
   (see [status LED](#12-setup-button-and-status-led)). After about 3 seconds the display is on.

An LGAL Meter Temp only has the temperature sensor.

## 3. Initial setup

A new device opens its own Wi-Fi for this, the setup Wi-Fi (LED pulsing white, slowly). The display shows its name
and the address of the setup until everything is set up.

1. On a phone or laptop, choose the Wi-Fi **`LG-Aquatic-Life-Setup-XXXX`** and enter the device
   password from the rating plate.
2. Usually the setup opens by itself. Otherwise open `http://192.168.4.1/` in the browser.
3. The wizard guides you through five steps:
   - **language** (English, German, French, Spanish, Italian, Dutch, Polish, Turkish or
     Chinese),
   - **own admin password** (8–64 characters): enter the device password from the rating plate
     once, then choose your own password – from now on only this one signs in,
   - **sign in** once with the new password (user "admin"); your browser can remember it now.
     Then the setup goes on with
   - **network:** check the LAN status or scan, test and save a Wi-Fi,
   - **time zone** and time server, if needed take the time from the browser,
   - **finish.**

   If you stop in between, you get back to the setup after signing in.
4. After finishing, the page shows the new address of the device, e.g.
   `http://lgal-meter-ph-xxxx.local/` (with `ec` or `temp` for the other two), and the IP address.
   20 seconds later the setup Wi-Fi switches off. Connect phone or laptop to the home network again
   and open the new address.

The setup step by step:

<table>
<tr>
<td align="center" width="33%"><img src="images/en/setup-1-language.png" width="260" alt="Setup step 1: choosing the language"><br>1. Language</td>
<td align="center" width="33%"><img src="images/en/setup-2-password.png" width="260" alt="Setup step 2: the device password from the rating plate and the own admin password"><br>2. Own password</td>
<td align="center" width="33%"><img src="images/en/setup-3-network.png" width="260" alt="Setup step 3: the LAN is connected"><br>3. Network (LAN)</td>
</tr>
<tr>
<td align="center" width="33%"><img src="images/en/setup-3-wifi.png" width="260" alt="Setup step 3: Wi-Fi networks found by the scan"><br>3. Network (Wi-Fi)</td>
<td align="center" width="33%"><img src="images/en/setup-4-time.png" width="260" alt="Setup step 4: time zone and time server"><br>4. Time zone</td>
<td align="center" width="33%"><img src="images/en/setup-5-finish.png" width="260" alt="Setup step 5: summary before finishing"><br>5. Finish</td>
</tr>
</table>

Then two things are left:

- **[Calibrate](#7-calibrating) the probe.** Until then the LED blinks yellow.
- **Without a temperature sensor** enter the temperature of the water: page **Probe** → card
  [Settings](#settings-of-the-probe).

Tip: bookmark the address, or add it to the home screen of your phone (it gets the drop icon
there). If `….local` does not work (some Android devices), use the IP address; it is also listed
in the router's device list.

## 4. Signing in

<p align="center"><img src="images/en/sign-in.png" width="260" alt="Sign-in page on a phone"></p>

- You sign in as user **admin** with your own **admin password**. The browser stays signed in as long as it is used
  at least once a week (at most 30 days) and is not closed. After a restart or update of the
  device you have to sign in again.
- With **Stay signed in** the browser stays signed in for 90 days after the last visit, also
  when it is closed and after a restart or update. Only tick it on your own devices.
- **Sign out everywhere** (settings → login) signs out every browser, for example after losing
  a phone. Apps and Home Assistant with an API key stay connected.
- After five wrong attempts the device waits before every further attempt, briefly at first,
  then longer and longer (up to 5 minutes).
- **Forgotten password:** see [When something does not work](#13-when-something-does-not-work).
- Change password, sign out and sign out everywhere: settings → login.

<p align="center"><img src="images/en/account.png" width="380" alt="Login card in the settings: change password, sign out, sign out everywhere"></p>

## 5. The web UI

At the top right you choose the view:

- **Simple** shows everything needed in daily use.
- **Pro** additionally shows the details of readings and probe, more choices when calibrating, the events and the
  export of the history, network and MQTT settings, API keys and the log.

What is set in pro stays active in simple. The view is remembered per browser.

The pages:

| Page | Content |
|---|---|
| **Probe** | the readings, how the probe is and when it is due again, its limits and its settings; calibrating starts here |
| **History** | the readings of the last 90 days as charts; in pro also the events |
| **Settings** | all that belongs to the device: name, time, status LED, display, network, MQTT, login, appearance; from here to **maintenance** |

![Page of the probe with pH, temperature and the condition of the probe](images/en/probe-dark.png)

- **pH** or **salinity** with the conductivity below it. In fresh water the conductivity stands there alone.
- **Temperature** of the water. The card is missing when a fixed temperature is set.
- **The curves** show the last 24 hours. A click on one leads to the [history](#9-limits-and-history).
- **Condition:** the rating of the probe, the day of the last calibration and when the next one is due.
- **[Limits](#limits)** and **[Settings](#settings-of-the-probe):** what you set for the probe.
- Each reading says how it is doing. When something is wrong, it is yellow and says what to do, see also
  [When something does not work](#13-when-something-does-not-work). It is red when it is beyond a
  [limit](#9-limits-and-history).

Readings are averages, so that single outliers do not show. A change has arrived completely after about 15 seconds.

## 6. The display

<p align="center"><img src="images/en/display-front.png" width="420" alt="Front of the device: the display with pH, temperature and the curve of the last 24 hours, two buttons below it, the status LED at the bottom"></p>

Each of the two buttons does what the display shows above it.

- **Readings:** the value in large, the temperature, the curve of the last 24 hours. At the top it says whether
  everything is all right. **View** goes on to the temperature, to the conductivity and to the condition of the probe.
- **Menu:** calibrating, messages, setup Wi-Fi and information (name, address, firmware). **Next** goes to the next
  entry, **OK** opens it. **Hold OK** means: hold the button for 3 seconds, so that it does not happen by accident.
- **Alarm:** the display turns red and shows the value and its limit. **OK** brings the readings back, the message
  stays at the top until the value is right again.
- **Brightness:** it is dimmed, that makes it last longer. A press of a button makes it bright for a minute, an alarm
  until somebody presses OK. Brightness and a night mode are in the [settings](#display). If the display is off at
  night, the first press only switches it on.
- After 2 minutes without a press the readings come back.
- **If the display hangs,** hold both buttons for 5 seconds: it starts again, measuring goes on meanwhile.

<table>
<tr>
<td align="center" width="50%"><img src="images/en/display-probe.png" width="360" alt="Display: condition of the probe"><br>Condition of the probe</td>
<td align="center" width="50%"><img src="images/en/display-menu.png" width="360" alt="Display: menu"><br>Menu</td>
</tr>
<tr>
<td align="center" width="50%"><img src="images/en/display-calibrate.png" width="360" alt="Display: a step of a calibration"><br>Calibrating</td>
<td align="center" width="50%"><img src="images/en/display-alarm.png" width="360" alt="Display: alarm, the water is too warm"><br>Alarm</td>
</tr>
</table>

## 7. Calibrating

This section is about the probe. An LGAL Meter Temp only needs [7.5](#75-adjusting-the-temperature).

**How often:** a pH probe before its first use and then at least once a year. The device reminds you after 12
months (configurable, see [Settings of the probe](#settings-of-the-probe)). A conductivity probe does not wear out:
once is enough, until the probe, its cable or the EZO circuit in the device is changed.

**What you need:**

| | Sea water | Fresh water |
|---|---|---|
| LGAL Meter pH | solutions with pH 7 and pH 10 | with pH 7 and pH 4 |
| LGAL Meter EC | solution with 53 mS/cm | with 1413 µS/cm |

- **Fresh solution**, in a clean cup. Never put the probe into the bottle. An open bottle of pH 10 keeps for 1 to 3
  months only, as it takes up carbon dioxide from the air. Slightly different solutions such as pH 9 work too, what
  counts is the value you enter. Only a TRIS buffer has to be as warm as it says on its bottle.
- **Distilled water** to rinse the probe before every solution, and a soft paper towel to dab it dry.
- **The temperature sensor** goes into the solution together with the probe. Without one you need a thermometer, and
  the dialog asks for the temperature of the solution. If the sensor cannot go into the solution, unplug it for the
  calibration.

### 7.1 Step by step

Page **Probe** → **Calibrate**:

1. Choose the **water** of your tank. The dialog says which solutions are needed. **Start**. While it is running there
   are no values of the tank, and the LED pulses magenta.
2. Do what the dialog says: rinse the probe and put it into the solution.
3. Compare the **value on the bottle** and, for pH, the **temperature** next to it, 25 or 20 °C. Change what differs. Take
   the large value, not one from the table: the device works out itself what the solution has at its temperature.
4. Wait until **"The value stands still."** That takes at least 30 seconds, with an old probe longer. Then **Store**.
5. The same with the next solution.
6. The device says how good the probe is. Rinse it, put it back into the tank and only then press **Finish**.

<p align="center"><img src="images/en/calibrate-start.png" width="480" alt="Start of a calibration: choosing the water, below it the solutions that are needed"></p>

<p align="center"><img src="images/en/calibrate-point.png" width="480" alt="A step: the reading in the solution, the bar shows how still it stands, below it the value on the bottle"></p>

<p align="center"><img src="images/en/calibrate-done.png" width="480" alt="End of a calibration: the probe is good"></p>

Good to know:

- **Going away is fine:** the device remembers how far it is. Open the page again later or on another device and press
  **Continue**. If nobody does for 30 minutes, the device gives up by itself and the old calibration counts again. When
  all solutions were already stored, the new one counts.
- **Cancel** is always possible, the probe then gets its old calibration back. The same happens after a power cut or a
  restart.
- **A wrong solution is refused:** a value that does not fit is not stored.

### 7.2 At the device

A calibration can also be started at the display, without phone or computer at the tank: **Menu**, choose the solutions
with **Next** and hold **OK** for 3 seconds. The display then leads through the same steps. It takes the usual values of
the solutions, such as pH 7.00 and pH 10.00 at 25 °C, or at 20 °C if that was on the bottles the last time. If your bottle
says something else, or if there is no temperature sensor, enter that in the web UI: both show the same calibration, and
you can change from one to the other at any time.

### 7.3 Conductivity

- The first step is the **dry probe in the air**. Dab it dry, also inside, there must be no drops left.
- In the solution, shake the probe a little so that **no air bubbles** stay in it.
- Enter the value for **25 °C**, the one that a conductivity solution is named after.

### 7.4 In the pro view

- **Points:** one to three solutions. Three for pH if your water is sometimes above and sometimes below pH 7. Two for
  conductivity if the range is wide; the second one needs at least twice the conductivity of the first.
- **Cell constant K** of a conductivity probe: it is on the probe or in its data sheet, mostly 1.
- **Slope and offset** of the pH probe at the end.
- **Delete calibration**, on the page of the probe. After that its value is only a rough one until it is calibrated
  again.

### 7.5 Adjusting the temperature

A PT-1000 is accurate enough as it comes. If you want the meter to show exactly what your reference thermometer shows,
put the sensor and the thermometer close together into the same water, wait until both stand still, and enter the value
of the thermometer: page **Probe** → card Temperature → **Adjust**.

<p align="center"><img src="images/en/adjust.png" width="480" alt="Dialog to adjust the temperature: what the meter shows, and a field for the value of the reference thermometer"></p>

One point is enough, best at the temperature of the tank. In the pro view a second one can be added, at least 10 °C
warmer or colder. More than 5 °C of difference is refused, then something is wrong with the sensor or the thermometer.
The adjustment can be deleted in the same place.

## 8. Looking after the probe

After a calibration the device rates a pH probe:

| Rating | Meaning | What to do |
|---|---|---|
| **good** | measures like a new probe | nothing |
| **aging** | still measures | get a new one before long |
| **worn** | hardly reacts any more | clean it and calibrate again with fresh solutions. If that does not help, replace it |
| **doubtful** | the result is better than a probe can be | a solution was too old or the wrong one: calibrate again with fresh ones |

A conductivity probe has no rating.

![Page of the probe in the pro view: condition, slope and the last calibrations](images/en/probe-pro.png)

- **Pro view:** the **slope** is how strongly the probe reacts to pH, the **offset** how far it is off at pH 7. If the
  slope falls from one calibration to the next, the probe is aging. The last 8 calibrations are listed.
- **Cleaning:** rinse deposits off with water, do not scratch the glass tip. For lime and algae follow the maker of the
  probe. Calibrate afterwards.
- **Storing a pH probe:** keep the tip wet with storage solution for pH probes, never in distilled water and never dry.
- **New probe:** connect it, calibrate it, done.

## 9. Limits and history

### Limits

Page **Probe** → card **Limits**: the device can watch its values, a lower and an upper limit for each. At first there
is none. An empty field is no limit.

<p align="center"><img src="images/en/limits.png" width="380" alt="Card Limits with a lower and an upper value for pH and temperature"></p>

- When a value is beyond its limit for a minute, that is an **alarm**: the LED blinks red, the display turns red, the web
  UI shows it on the card of the value, and Home Assistant gets it. The minute is there so that a hand in the tank is
  no alarm.
- It ends by itself as soon as the value is back a little within the limit.
- During a calibration, and as long as the probe is not calibrated or gives no usable value, nothing is watched. The LED
  then says so itself (magenta or yellow).
- With an LGAL Meter EC it is the salinity that is watched, in fresh water the conductivity.

### History

The page **History** shows the readings of the last 24 hours, 7 or 30 days, or of any period within the last 90 days.

![History of the last 7 days: pH and temperature, with the limits and a calibration](images/en/history.png)

- The line is the mean, the area around it goes from the lowest to the highest value. Point at a chart or tap it to see
  the values of a moment. **Show as table** lists them by day, within a single day by hour.
- Dashed line: a limit. Violet dot under the axis: the probe was calibrated.
- **Pro view:** the **events** – alarms and warnings, calibrations, changed settings, starts, updates – and the export
  of the readings as a **CSV file** for a spreadsheet program.
- There is a gap where there was no value to rely on, for example during a calibration. Without a valid time nothing is
  kept at all.
- An update keeps the history, a factory reset deletes it.

## 10. Settings

What you set for the probe is on its page: the [limits](#limits) and the [settings of the probe](#settings-of-the-probe).
The page **Settings** has all that belongs to the device:

| Area | Content |
|---|---|
| Appearance | dark, light or as the system; language, also that of the display; 24- or 12-hour format; view |
| Time | device time and source, time zone, take the time from the browser; in pro time server and time by hand |
| Status LED | meaning of the colours, **night mode**: dim the ready light in a time window or switch it off (alarms stay visible) |
| Display | brightness and night mode, see below |
| Login | change password, sign out, sign out everywhere; in pro API keys for apps and scripts: read only, control (enough for Home Assistant) or everything |
| Network | status; in pro LAN/Wi-Fi, static addresses, scan and test Wi-Fi |
| MQTT / Home Assistant | status; in pro the connection to Home Assistant or another MQTT broker |
| Device | device name (e.g. "Reef tank"); the address follows from it, e.g. `reef-tank.local` |

### Settings of the probe

Page **Probe** → card **Settings**:

<p align="center"><img src="images/en/probe-settings.png" width="380" alt="Card Settings of the probe: water, temperature of the water, reminder to calibrate"></p>

- **Water:** sea or fresh water. It decides which solutions are needed for calibrating, and with an LGAL Meter EC
  whether it shows salinity or conductivity.
- **Temperature of the water:** pH and conductivity depend on it, so the device calculates with it. Choose **fixed
  value** if there is no sensor, and enter the usual temperature of your tank. If a sensor fails, the device uses its
  last value for 15 minutes and then the fixed one (25 °C unless you have changed it).
- **Reminder to calibrate** (pH only): after 6, 12 or 24 months, or never.

An LGAL Meter Temp does not have this card.

### Display

<p align="center"><img src="images/en/display-settings.png" width="380" alt="Card Display: brightness and night mode"></p>

- **Brightness** while nobody uses it. The darker it is, the longer the display lasts, 25 % is a good start. A press of a
  button, a calibration and an alarm make it fully bright.
- **Night mode:** in a time window darker still, or off.

### Home Assistant

There are two ways. Use only one of them, otherwise everything shows up twice:

- **Over MQTT:** in the pro view, enter the address of the broker and switch on "Home Assistant discovery". The device
  then appears by itself with its readings, the condition of the probe, the last and the next calibration, alarm and
  warning, the supply voltage and the update of its firmware. "Allow control via MQTT" lets Home Assistant install
  updates – only switch it on if the broker is protected.
- **Without a broker:** with the integration
  [LG Aquatic Life for Home Assistant](https://github.com/ssiergl/lgal-ha). It finds the device in the network by itself,
  needs only an API key of it (pro view: settings → login) and can also set its limits.

During a calibration the readings are "unknown" there.

<p align="center"><img src="images/en/mqtt.png" width="380" alt="MQTT card in the pro view with the Home Assistant discovery"></p>

## 11. Updates and maintenance

Settings → **Maintenance**:

<p align="center"><img src="images/en/updates.png" width="380" alt="Updates card on the maintenance page"></p>

- **Updates:** the card shows the installed and the newest version, checks daily if you like and installs at the press
  of a button. Nothing is ever installed without an order.
- **Update channel** (pro view only): **Stable** gets releases only. **Beta** also offers release candidates –
  versions before a release that are not fully tested yet and may contain bugs. Only switch to beta if you want to test.
  Back on stable the device keeps the release candidate until a newer release is out; to go back at once, upload the
  release file.
- **Upload a firmware file:** a `.bin` file matching the module of the device.
- No update starts during a calibration, and no calibration during an update. If the new firmware does not start
  cleanly, the device **returns to the old version by itself**; the maintenance page then shows a hint.
- **Restart** and **factory reset** (with the admin password entered again). Both give up a calibration that is
  running, the probe then gets its old one back. A factory reset also deletes the history. It leaves the probe
  calibrated, only the dates of the calibrations are gone.
- Licenses of the firmware and the included third-party software.

## 12. Setup button and status LED

Besides the two buttons at the front there is a third one, the setup button. It is **inside the enclosure**, on the
circuit board behind the display, so nobody presses it in passing. To reach it take off the lid while the device stays
switched on, and touch nothing else inside. It counts on release:

| Hold | Effect | LED while holding |
|---|---|---|
| 3 seconds | setup Wi-Fi for 30 minutes (repair the network, reset the password); in the emergency mode: restart with the network | white |
| 10 seconds | **factory reset:** erases all settings, the history, the dates of the calibrations, passwords and API keys. The probe stays calibrated | red |

The setup Wi-Fi can also be switched on at the front: **Menu** → Setup Wi-Fi, hold **OK** for 3 seconds.

Do **not** hold the setup button while plugging in the power supply – otherwise the chip starts in
programming mode instead of the firmware.

The LED always shows the most important state:

| LED | Meaning |
|---|---|
| red, fast blinking | alarm: a value beyond its [limit](#limits), no 12–24 V supply, or emergency mode |
| white, fast blinking | firmware update running |
| magenta pulsing | a calibration is running |
| white, slowly pulsing | setup Wi-Fi on |
| yellow, slow blinking | warning: no usable value of the probe or the temperature, probe not calibrated, no network, no time, clock module faulty, supply too low |
| green | ready, connected via LAN or Wi-Fi |
| white fading in | start |

<p align="center"><img src="images/en/led.png" width="380" alt="Status LED card with the night mode"></p>

## 13. When something does not work

**Admin password forgotten:** switch on the [setup Wi-Fi](#12-setup-button-and-status-led) at the display (**Menu**)
→ connect to `LG-Aquatic-Life-Setup-XXXX` with the device password from the rating plate → open
`http://192.168.4.1/login` → "Forgot password", set a new admin password with the device
password. Settings and calibration are kept.

**Device unreachable after a network change:** switch on the [setup Wi-Fi](#12-setup-button-and-status-led) at the
display, connect to it, open `http://192.168.4.1/` and sign in. Then correct it under settings → network (in
the pro view).

**Web UI does not load:** the emergency page `http://<address>/recovery` (type it by hand)
offers firmware upload, restart and log.

**The readings:**

| The card says | Possible cause and remedy |
|---|---|
| Too low, too high | The value is beyond a [limit](#limits). Check it with an independent measurement before you do anything about it. |
| Not calibrated | The value is only a rough one. [Calibrate](#7-calibrating) the probe. |
| No usable value (pH, conductivity) | Is the probe screwed on tightly, in the water and without air bubbles? An unplugged pH probe can also show an ordinary value, so look at the plug when the value never changes. |
| No sensor (temperature) | No sensor is connected, or its cable is broken. Without a sensor set a [fixed temperature](#settings-of-the-probe). |
| No usable value (temperature) | Not a PT-1000, a short circuit, or two sensors at once: only one of the socket TEMP and the terminal next to it may be used. |
| No EZO, no converter | The circuit in the device does not answer. Unplug the power supply and check that it sits firmly in its sockets. |
| Wrong EZO | The circuit is made for something else, for example an EZO EC in an LGAL Meter pH. |
| Off | The 12–24 V supply is missing. |

**Calibrating:**

| Problem | Possible cause and remedy |
|---|---|
| The value does not fit the solution | Is the probe in the right solution, and is the value from the bottle right? Rinse it, there may be some of the last solution left. Try a fresh solution. A worn-out pH probe does not get near enough to the value any more. |
| The value does not stand still | Wait a little longer, an old probe needs its time. The solution must not warm up or cool down: let it stand in the room for an hour. Do not hold the cup in your hand. If that does not help, clean the probe or replace it. |
| The EZO does not take over the value | Try again. If it happens every time, calibrate with three solutions (pro view). |
| The old calibration is lost | Calibrate again. An old EZO (firmware before 2.10) cannot give its calibration back; the first step says so. |

**The device:**

| Problem | Possible cause and remedy |
|---|---|
| The display stays dark | Is it off at night? Press a button. Does the LED blink red? Then the 12–24 V supply is missing, without it the display is off. Otherwise hold both front buttons for 5 seconds, that starts it again. If that does not help, unplug the power supply and check the cable of the display. |
| Device unreachable | LED blinking yellow = no network: check cable, router, Wi-Fi. Use the IP address from the router instead of `….local`. If that does not help, unplug the power supply for a moment. |
| "No 12–24 V supply" (LED red) | The power supply is not connected or has failed; nothing is measured, LAN and clock module are off, the device opens its setup Wi-Fi. Connect the power supply, the device restarts by itself. "Too low" = check the power supply. |
| Device unreachable, LED blinking red | Probably the **emergency mode**: after three crashes in a row the device runs without the network and goes on measuring. After an hour it tries the network again, at once if you hold the button for 3 seconds. Please report it, with the crash report from the maintenance page (pro). |
| Time wrong after a power cut | Backup battery of the clock module flat (hint in settings → time) or no time server reachable. |
| "The clock module does not answer" in settings → time | The device goes on with the time it has, but would lose it with the next power cut until a time server answers. Unplug the power supply and check that the clock module is plugged in firmly; if the message comes back, the module is faulty. |
| Update cannot be started | Is a calibration running? Does the file match the module (message "Firmware is for a module with a different flash size")? |
| Old version again after the update | The new firmware did not start cleanly, the device went back. Hint on the maintenance page; look at the log. |

A problem you cannot solve like this? Please report it as an issue in the repository, with the
firmware version (footer of the page) and, if possible, the log from the maintenance page (pro) –
**without passwords or keys**.

---

Use at your own risk, see [Safety and liability](../README.md#safety-and-liability).
