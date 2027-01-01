<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

<p align="center"><a href="https://github.com/ssiergl/lgal-brand"><img src="https://raw.githubusercontent.com/ssiergl/lgal-brand/main/logo/lgal-plaque.svg" width="200" alt="LG Aquatic Life"></a></p>

# LGAL Meter

*[English](README.md) · Deutsch*

[![CI](https://github.com/ssiergl/lgal-meter/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/ssiergl/lgal-meter/actions/workflows/ci.yml)
[![Beta](https://img.shields.io/github/v/release/ssiergl/lgal-meter?include_prereleases&sort=semver&label=beta)](https://github.com/ssiergl/lgal-meter/releases)
[![Lizenz](https://img.shields.io/badge/Lizenz-GPL--3.0%20%7C%20CC%20BY--NC--SA%204.0-blue)](#lizenz)
[![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v6.1.1-E7352C)](https://github.com/espressif/esp-idf/releases/tag/v6.1.1)

Offenes Messgerät für Meerwasseraquarien von **LG Aquatic Life**. Es misst rund um die Uhr und meldet
die Werte an seine Weboberfläche, an Home Assistant und später an den
[LGAL Doser](https://github.com/ssiergl/lgal-doser). Aus einer Platine entstehen drei Geräte:

- **LGAL Meter pH:** pH und Temperatur, mit einem Atlas Scientific EZO pH
- **LGAL Meter EC:** Leitfähigkeit / Salinität und Temperatur, mit einem EZO EC
- **LGAL Meter Temp:** nur Temperatur, ohne EZO und mit weniger Bauteilen

<p align="center"><img src="hardware/m1v1/enclosure/v1.0/enclosure_v1.0.png" width="70%" alt="Gehäuse des LGAL Meter mit abgenommenem Deckel"></p>

<h3 align="center">Dashboard – Desktop</h3>
<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/de/probe-dark.png">
    <img src="docs/images/de/probe-light.png" width="90%" alt="Weboberfläche mit pH, Temperatur und dem Zustand der Sonde">
  </picture>
</p>

<h3 align="center">Dashboard – Mobil</h3>
<p align="center"><img src="docs/images/de/probe-phone.png" width="300" alt="Dieselbe Seite am Handy"></p>

<h3 align="center">Display – am Gerät</h3>
<p align="center"><img src="docs/images/de/display-front.png" width="420" alt="Front des Geräts: Display mit pH, Temperatur und der Kurve der letzten 24 Stunden, zwei Taster und das Statuslicht"></p>

> **Wichtig:** Das ist ein Entwurf. Platine und Gehäuse sind gezeichnet, aber nicht gebaut, und die
> Firmware lief noch auf keinem Gerät. Vor dem Kauf von Teilen den [Projektstand](#projektstand) lesen.

## Funktionen

- **pH oder Leitfähigkeit:** Atlas Scientific EZO pH oder EZO EC in einem galvanisch getrennten Kanal,
  damit Pumpen und Heizstäbe im Wasser die Messung nicht stören. Für eine Laborsonde (SMA, oder BNC mit
  Adapter) oder eine Industriesonde mit eingebautem PT-1000.
- **Temperatur** von einem PT-1000, für den Temperaturausgleich und zum Ablesen.
- **Kalibrieren Schritt für Schritt,** im Browser oder am Gerät: Es wartet, bis der Wert ruhig steht, lehnt die falsche
  Lösung ab und sagt, wie gut die Sonde ist und wann sie wieder fällig ist.
- **Grenzwerte und Verlauf:** ein Alarm, wenn ein Wert zu niedrig oder zu hoch ist, die Messwerte der letzten 90 Tage
  als Diagramme.
- **Weboberfläche** direkt im Gerät, ohne Cloud und ohne App: Ansicht **Einfach** und **Profi**, dunkles und helles
  Design, auf Deutsch, Englisch, Französisch, Spanisch, Italienisch, Niederländisch, Polnisch, Türkisch und
  Chinesisch (alle außer Deutsch und Englisch maschinell übersetzt).
- **3,5"-Display** mit Messwert, Temperatur, 24-h-Kurve und Anleitung beim Kalibrieren, in denselben Sprachen; zwei
  Taster.
- **Vernetzt:** LAN als Hauptanschluss, WLAN als Ausweich, Uhrzeit per NTP mit Uhrmodul als Rückfall.
- **Home Assistant:** über MQTT, oder ohne Broker mit der Integration
  [lgal-ha](https://github.com/ssiergl/lgal-ha/blob/main/README.de.md).
- **Updates über das Netz** mit automatischem Rückfall, auf der gemeinsamen Firmware-Basis
  [lgal-core](https://github.com/ssiergl/lgal-core).
- **Versorgung 12–24 V**, passt an das Netzteil des LGAL Doser.
- **Zum Selberbauen:** Gelötet werden nur bedrahtete Bauteile, auch für Anfänger geeignet.

## Hardware im Überblick

| Baugruppe | Teil |
|---|---|
| Steuerung | Waveshare ESP32-S3-DEV-KIT-N16R8 |
| Sonde | Atlas Scientific EZO pH oder EZO EC, auf der Platine galvanisch getrennt |
| Temperatur | PT-1000 an einem ADS1115-Modul |
| Netzwerk | USR-ES1 (W5500) für LAN, WLAN im ESP32-S3 |
| Uhr | DS3231 mit Pufferbatterie |
| Bedienung | 3,5"-IPS-Display, zwei Front-Taster, RGB-Statuslicht, Setup-Taster |
| Versorgung | 12–24 V extern |
| Gehäuse | 3D-Druck, für die Hutschiene, alle Buchsen an der Unterseite |

Pinbelegung und Schaltung (englisch): [CLAUDE.md](CLAUDE.md).

## Dokumentation

| Dokument | Für wen |
|---|---|
| [Bedienungsanleitung](docs/de/benutzer.md) | Anwender: Einrichtung, Kalibrieren, Alltag, Fehlersuche |
| [Nachbau-Anleitung](docs/de/nachbau.md) | Bastler: Teileliste, elektrische Sicherheit, Löten, Aufbau und Test |
| [Technische Dokumentation](docs/de/technik.md) | Entwickler: Entwurf von Schaltung und Firmware, API, MQTT, Entscheidungen |
| [Changelog](CHANGELOG.md) (englisch) | was sich von Version zu Version geändert hat |
| [Security](SECURITY.md) (englisch) | Lücken vertraulich melden |

## Projektstand

Platine v1.0 (12/2026) und ihr Gehäuse sind entworfen. Die Schaltplan- und Layoutprüfung von KiCad meldet
keine Fehler, gebaut oder getestet ist aber noch nichts.

Die Basis der Firmware ist da: LAN mit WLAN als Ausweich, Setup-WLAN mit Einrichtungsassistent,
Anmeldung, Wartungsseite, Updates über das Netz, Uhrzeit per NTP mit Uhrenmodul, Messung der
Versorgung, Statuslicht und Taster. Sie misst pH oder Leitfähigkeit und die Temperatur, führt durch das
Kalibrieren, zeigt die Messwerte auf ihrem Display, in ihrer Weboberfläche und über MQTT in Home Assistant, speichert
sie im Verlauf und gibt Alarm, wenn ein Wert jenseits seiner Grenzwerte liegt. Sie lässt sich bauen und besteht ihre
Tests, lief aber noch auf keinem Gerät. Die [Release Candidates](https://github.com/ssiergl/lgal-meter/releases) sind
zum Ausprobieren auf der Platine da, danach kommt 0.1.0.

Ohne Gerät lassen sich Weboberfläche und Display im Browser ausprobieren:

```bash
python3 tools/mock/meter.py
```

Danach `http://localhost:8767/` öffnen, Passwort `test-admin-pw`; die Front des Geräts mit seinem Display ist unter
`http://localhost:8767/mock/display`. Mehr dazu in der
[technischen Dokumentation](docs/de/technik.md#mock-server-ohne-gerät).

## Repository

```
components/   Firmware (ESP-IDF-Komponenten) und Weboberfläche; lgal_core/ ist der gemeinsame Core (Submodul lgal-core)
brand/        Logo und gemeinsames Web-Design (Submodul lgal-brand)
main/         Start der Firmware
tools/        Provisionieren, Update-Upload, Release-Build, Geräte-Mock
tests/        Host-Tests, Prüfungen der Firmware-Quellen, Browser-Tests der Weboberfläche
docs/         Dokumentation (englisch), docs/de/ deutsche Fassungen
hardware/     Gehäuse (STL …) und Platine (Schaltplan, Gerber …), ein Ordner pro Ausführung
```

## Fehler melden

Fehler bitte als Issue mit der Vorlage „Bug report“ eröffnen, gern auch auf Deutsch.
Sicherheitslücken nicht öffentlich, sondern wie in [SECURITY.md](SECURITY.md) beschrieben.

## Sicherheit und Haftung

**Falsche Messwerte können Tieren schaden**, wenn du oder ein anderes Gerät danach handelt. Eine Sonde,
die nicht kalibriert, gealtert oder ausgetrocknet ist, zeigt falsche Werte. Deshalb:

- Regelmäßig kalibrieren und mit einer unabhängigen Messung vergleichen.
- Nie einen einzelnen Messwert allein über das Dosieren entscheiden lassen.

Das Gerät arbeitet mit 12–24 V aus einem externen Netzteil. Nur ein geprüftes Netzteil mit
Schutzkleinspannung verwenden, Elektronik vor Spritz- und Salzwasser schützen und das Netzteil
an einer Steckdose mit Fehlerstrom-Schutzschalter (FI) betreiben.

Dieses Projekt wird ohne jede Gewährleistung bereitgestellt (siehe Lizenzen). Nachbau und
Betrieb erfolgen auf eigene Verantwortung; die Autoren haften nicht für Schäden an Tieren,
Aquarium, Einrichtung oder anderen Gegenständen.

## Lizenz

- Firmware und Software: **GPL-3.0-or-later**, siehe [LICENSE](LICENSE) und
  [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt).
- Hardware (Gehäuse, Schaltplan, Platine, Gerber): **CC BY-NC-SA 4.0**, siehe
  [LICENSE-hardware.md](LICENSE-hardware.md). Kommerzielle Nutzung nur mit schriftlicher
  Erlaubnis.
- Name und Logo von LG Aquatic Life: Sie fallen nicht unter diese Lizenzen, siehe
  [TRADEMARKS.md](TRADEMARKS.md) (englisch).

Jede Quell- und Doku-Datei nennt oben in einem SPDX-Header Rechteinhaber und Lizenz. Dateien,
die keinen Kommentar aufnehmen können (KiCad, Gerber, STL, PDF, JSON), richten sich nach der
Liste oben.

Copyright © 2026 Lars Greiss / LG Aquatic Life
