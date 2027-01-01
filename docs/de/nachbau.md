<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# LGAL Meter – Nachbau-Anleitung

*[English](../build-guide.md) · Deutsch*

Diese Anleitung beschreibt, wie man das Messgerät selbst aufbaut: Teile, elektrische Sicherheit,
Löten, Zusammenbau und Test. Sie richtet sich an Bastler, die löten und mit einem Multimeter messen
können. Alle Teile, die gelötet werden, sind bedrahtet.

> **Stand:** Platine v1.0 (12/2026) und Gehäuse sind entworfen, aber noch niemand hat sie gebaut, und
> die Firmware ist nicht fertig. Bis dahin ist diese Anleitung ein Plan, der sich ändern kann.
> KiCad-Projekt, Stückliste, Gerber-Daten und Gehäuse (OpenSCAD-Quelle und STL-Dateien) liegen in
> [`hardware/`](../../hardware/).

> **Falsche Messwerte können Tieren schaden.** Ein selbst gebautes Gerät erst gegen eine unabhängige
> Messung testen (Abschnitt [Probelauf](#8-probelauf-gegen-eine-referenz)). Nachbau und Betrieb auf
> eigene Verantwortung, siehe [Sicherheit und Haftung](../../README.de.md#sicherheit-und-haftung).

## Inhalt

1. [Teileliste](#1-teileliste)
2. [Werkzeug](#2-werkzeug)
3. [Elektrische Sicherheit](#3-elektrische-sicherheit)
4. [Platine aufbauen und prüfen](#4-platine-aufbauen-und-prüfen)
5. [Firmware aufspielen und provisionieren](#5-firmware-aufspielen-und-provisionieren)
6. [Zusammenbau](#6-zusammenbau)
7. [Inbetriebnahme und Test](#7-inbetriebnahme-und-test)
8. [Probelauf gegen eine Referenz](#8-probelauf-gegen-eine-referenz)

## 1. Teileliste

Mengen für ein Gerät. Die Beispiel-Teilenummern zeigen den Typ; gleichwertige Teile anderer Hersteller
passen ebenso.

### Platine

Die Platine ist für alle drei Geräte gleich. Die Stückliste (englisch) nennt alle Teile mit Referenzen,
Werten, Footprints und Beispiel-Teilenummern:

| Version | Bauteile | Stückliste | Gerber- und Bohrdaten | Gehäuse |
|---|---|---|---|---|
| v1.0 (12/2026) | 100, nur Temperatur 77 | [`bom.csv`](../../hardware/m1v1/pcb/v1.0/bom.csv) | [`gerber/`](../../hardware/m1v1/pcb/v1.0/gerber/) | [`enclosure/v1.0/`](../../hardware/m1v1/enclosure/v1.0/) |

**Nachmessen, bevor die Platine gefertigt wird:** Pinabstand, Pinfolge und Maße des ADS1115-Moduls. Das
Modul also zuerst kaufen.

Teile, bei denen man leicht danebengreift:

- **SMA-Buchsen (J101, J201):** die lange Ausführung, z. B. Ziisor SMA-KWE-20. Die kurze SMA-KWE passt auf
  die Platine, ragt aber nur ca. 3 mm aus dem Gehäuse, der Stecker lässt sich dann nicht aufschrauben.
  Keine RP-SMA: Deren Mittelkontakt ist vertauscht. Einen Isolationswert garantiert der Hersteller nicht,
  deshalb den pH-Kanal bei der Inbetriebnahme mit Puffern prüfen.
- **5-V-Regler (U2):** R-78E5.0-1.0. Der R-7850-10 ist kein Ersatz, er verträgt nur 18 V.
- **Referenzwiderstand (R203):** 1,00 kΩ, 0,1 %. Nicht mit den 1-%-Widerständen verwechseln.
- **DC/DC-Modul (PS101):** Pinfolge im Datenblatt prüfen: 1 −Ein, 2 +Ein, 3 −Aus, 4 +Aus.
- **Buchsenleisten:** normale für vierkantige Stifte, alle **7 mm** hoch. Viele sind 8,5 mm hoch: Damit
  sitzt die Netzwerkbuchse zu weit vorn für ihre Öffnung im Gehäuse. In Präzisionsleisten mit runden
  Kontakten passen die vierkantigen Stifte der Module nicht.

### Module und Geräteteile

| Pos. | Anzahl | Teil | Typ / Beispiel | Hinweis |
|---|---|---|---|---|
| 1 | 1 | Platine LGAL Meter v1.0 | mit den Teilen aus ihrer Stückliste | siehe [oben](#platine) |
| 2 | 1 | ESP32-S3-Board (U1) | Waveshare ESP32-S3-DEV-KIT-N16R8 | 16 MB Flash, 8 MB PSRAM |
| 3 | 1 | EZO-Modul (U103) | Atlas Scientific EZO pH oder EZO EC | entfällt bei „nur Temperatur“; muss im UART-Modus sein, wie geliefert |
| 4 | 1 | ADS1115-Modul (U201) | 10 Pins: VDD, GND, SCL, SDA, ADDR, ALRT, A0–A3, ca. 28,3 × 18 mm, z. B. BerryBase ADS1115 | Module mit anderer Pinfolge passen nicht |
| 5 | 1 | Ethernet-Modul W5500 | USR-ES1 (z. B. Joy-IT SBC-USR-ES1) | Reihenabstand 20,32 mm, wie beim LGAL Doser |
| 6 | 1 | Uhrmodul DS3231 mit AT24C32-EEPROM | Typ ZS-042 (etwa 38 × 22 mm) | mit Kabel an J5: JST-XH-Stecker 4-polig auf 2,54-mm-Buchsen, **nach der Beschriftung verdrahten**: J5 hat 3,3 V, SDA, SCL, GND |
| 7 | 1 | Pufferbatterie für das Uhrmodul | LIR2032 (3,6 V, Akku) | eine CR2032 **nur nach Auslöten der Ladediode** am Modul, siehe [Sicherheit](#3-elektrische-sicherheit) |
| 8 | 1 | Display | Waveshare 3.5inch Capacitive Touch LCD (ST7796S), Nr. 29318 | mit Kabel, siehe [Kabel zum Deckel](#kabel-zum-deckel) |
| 9 | 2 | Front-Taster | Drucktaster 12 mm, tastend, Schließer, Kunststoff, Gewinde M12, Kopf etwa 17,5 mm, z. B. Typ PBS-33B | Kunststoff wegen Salzwasser; darf nicht rasten |
| 10 | 1 | RGB-Leuchte, gemeinsame Anode, mit Stecker | Mentor 2660.8302 | braucht eine 2 × 2-Verlängerung (2,54 mm, Buchse auf Stifte, etwa 10 cm) |
| 11 | 1 | Temperaturfühler | PT-1000 mit SMA-Stecker | oder mit offenen Litzen an der Klemme J202, nie beides |
| 12 | 1 | Sonde | pH- oder Leitfähigkeitssonde | SMA; eine Sonde mit BNC braucht einen Adapter |
| 13 | 1 | Netzteil 12–24 V DC, Schutzkleinspannung (SELV) | das des LGAL Doser passt | Hohlstecker 5,5 × 2,1 mm, Plus innen |
| 14 | 1 | Gehäuse | STL-Dateien in [`hardware/m1v1/enclosure/`](../../hardware/m1v1/enclosure/) | Schrauben, Gewindeeinsätze, Dichtband und Hutschienenhalter: siehe die [Gehäuse-README](../../hardware/m1v1/enclosure/README.md#print-and-parts) (englisch) |
| 15 | 1 | Aufkleber für das Typenschild | bis 30 × 60 mm | Gerätepasswort und Name des Setup-WLANs |

### Nur Temperatur

Ein LGAL Meter Temp hat keinen EZO, und diese Teile entfallen: R101–R105, C101–C107, L101, Q101, U101,
U102, U104, PS101, J101, die Buchsenleisten von U103 und die IC-Sockel von U101 und U104. **R106 bleibt
bestückt**, er hält den Eingang GPIO 5 auf einem festen Pegel. Das Gehäuse ist das gleiche; eine zweite
kleine Abdeckung (`cover_probe`) verschließt die Öffnung PROBE. Ein Temperaturgerät lässt sich später
erweitern: die fehlenden Teile nachlöten, diese Abdeckung herausnehmen und
[die neue Variante hinterlegen](#5-firmware-aufspielen-und-provisionieren).

### Beispiel: Artikelnummern bei Reichelt

Preise im Shop am 26. und 27.12.2026, inkl. MwSt., ohne Versand. Von den Kleinteilen ein paar mehr nehmen.

| Bezeichnung | Menge | Artikel-Nr. | Summe € |
|---|---|---|---|
| R201 | 1 | `METALL 100` | 0,09 |
| R9, R10, R101, R105 | 4 | `METALL 470` | 0,28 |
| R8, R14, R204–R207 | 6 | `METALL 1,00K` | 0,48 |
| R5–R7, R11, R12, R102, R106 | 7 | `METALL 4,70K` | 0,70 |
| R202 | 1 | `METALL 6,80K` | 0,07 |
| R3, R4, R13, R15–R17, R103, R104 | 8 | `METALL 10,0K` | 0,56 |
| R1, R2 | 2 | `METALL 100K` | 0,18 |
| R203 | 1 | `MPR 1,00K` | 0,28 |
| C1 | 1 | `RAD FR 100/63` | 0,29 |
| C2, C3, C101–C104, C201 | 7 | `FR-A 10U 50` | 1,05 |
| C4–C8, C10, C12, C13, C105–C107, C202, C205 | 13 | `X7R-5 100N` | 0,65 |
| L101 | 1 | `L-07HCP 10µ` | 0,60 |
| D1 | 1 | `ZD 12` | 0,05 |
| D2 | 1 | `P6KE 30A` | 0,21 |
| D3 | 1 | `1N 5819` | 0,05 |
| D201–D204 | 4 | `1N 4148` | 0,08 |
| Q1 | 1 | `IRF 4905` | 1,12 |
| Q2–Q4 | 3 | `BC 547B` | 0,18 |
| Q5, Q101 | 2 | `BC 327-40` | 0,16 |
| U3 | 1 | `R-78E33-05` | 3,55 |
| U101, U104 | 2 | `H11L1M` | 1,08 |
| U101, U104 (IC-Sockel) | 2 | `GS 6P` | 0,32 |
| U102 | 1 | `LP 2950 ACZ3,3` | 0,39 |
| PS101 | 1 | `CRE1S0505SC` | 3,15 |
| F1 (Halter) | 1 | `LITT 56000001009` | 0,86 |
| SW1 | 1 | `TASTER 3FTH9` | 2,20 |
| J4 | 1 | `MPE 087-2-004` | 0,11 |
| J5, J6 | 2 | `JST XH4P ST` | 0,40 |
| J9, J10 | 2 | `JST XH2P ST` | 0,34 |
| J202 | 1 | `MSTBA 2-G 5,08` | 0,60 |
| J202 (Stecker) | 1 | `MSTB 2-ST 5,08` | 1,40 |
| U1, J2, J3 (1 × 6) | 4 | `BL 1X06G7 2,54` | 1,72 |
| U1 (1 × 8) | 4 | `BL 1X08G7 2,54` | 2,28 |
| U201 (1 × 10) | 1 | `BL 1X10G7 2,54` | 0,71 |
| Stecker für J5 | 1 | `JST XH4P BU` | 0,07 |
| Stecker für J9, J10 | 2 | `JST XH2P BU` | 0,10 |
| Kontakte für alle Stecker, auch J7, AWG 30–26 | 23 | `JST XH2 CKS` | 0,92 |
| RGB-Leuchte | 1 | `MEN 2660.8302` | 5,90 |
| USR-ES1 | 1 | `DEBO SPI RJ45` | 12,30 |
| | | **Summe** | **45,48** |

Nur Temperatur: 38,73 €.

Nicht in dieser Liste, aus anderen Shops:

| Bezeichnung | Menge | Teil | Beispiel-Quelle |
|---|---|---|---|
| U2 | 1 | Recom R-78E5.0-1.0 | Mouser, DigiKey |
| J101, J201 | 2 | Ziisor SMA-KWE-20 | LCSC C2987685 |
| F1 | 1 | Littelfuse 37211000411 (TR5, 1 A träge), dazu eine Reserve | DigiKey, TME |
| C203, C204 | 2 | WIMA MKS2C031001A00KSSD | Bürklin, DigiKey |
| J1 | 1 | Hohlbuchse 5,5 × 2,1 mm, Bauform DC-005 | LCSC |
| J7 | 1 | JST-XH-Stiftleiste 15-polig, B15B-XH-A(LF)(SN) | LCSC C158020 |
| Stecker für J7 | 1 | JST-XH-Gehäuse 15-polig, XHP-15 | LCSC C157885 |
| U103 | 2 | Buchsenleiste 1 × 3, 2,54 mm, 7 mm hoch | beliebig, oder eine 1 × 7 am mittleren Kontakt durchtrennt |
| Front-Taster | 2 | Drucktaster 12 mm, Typ PBS-33B, tastend | beliebig |
| U201 | 1 | [ADS1115-Modul](https://www.berrybase.de/ads1115-4-kanal-16-bit-ad-wandler-breakout-board) | BerryBase |
| Display | 1 | [Waveshare 29318](https://www.waveshare.com/3.5inch-capacitive-touch-lcd.htm) | Waveshare, [Eckstein](https://eckstein-shop.de/waveshare-3-5inch-capacitive-touch-lcd-lcd-display-unit-320x480-29318), BerryBase |

Pinbelegung und Schaltung (englisch): [CLAUDE.md](../../CLAUDE.md).

## 2. Werkzeug

- Lötstation, Lötzinn, Entlötlitze
- Flussmittelentferner oder Isopropanol und eine Bürste, für den EZO-Kanal
- Multimeter (Spannung, Durchgang, Widerstand)
- Steckschlüssel für die Muttern der Front-Taster (14 oder 15 mm, Mutter messen; außen höchstens 21 mm),
  Lötspitze für Gewindeeinsätze
- Crimpzange für JST-XH, oder fertige JST-XH-Kabel mit offenen Enden zum Anlöten
- Puffer pH 7 und pH 4 (pH-Gerät) oder ein Leitfähigkeitsstandard (EC-Gerät), ein Referenzthermometer
- 3D-Drucker für das Gehäuse

## 3. Elektrische Sicherheit

Das Messgerät selbst arbeitet nur mit **12–24 V Gleichspannung**. Die Gefahr liegt in der Kombination
aus Netzteil, Wasser und Salz:

- **Netzteil:** nur ein fertiges, geprüftes Netzteil mit CE-Zeichen und Schutzkleinspannung (SELV)
  verwenden, kurzschluss- und überlastfest. Die Netzseite (230 V) nie selbst bauen oder öffnen.
- **Die Trennung des EZO-Kanals schützt die Messung, nicht den Menschen.** Sie ist keine Schutztrennung
  gegen Netzspannung.
- **Absicherung:** Die Platine hat eine Sicherung im Eingang (F1, 1 A träge, TR5). Nur durch den
  gleichen Wert ersetzen, nie überbrücken.
- **Fehlerstrom-Schutzschalter:** das Netzteil an einer Steckdose mit FI (30 mA) betreiben – am Aquarium
  ohnehin Pflicht für alle Geräte.
- **Wasser:** Das Gehäuse ist nicht gegen Spritzwasser dicht. Gerät und Netzteil über dem Wasserspiegel und
  außerhalb von Spritzwasser anbringen, Kabel mit Tropfschlaufe verlegen, auf Salzkriechen achten.
- **Pufferbatterie:** Viele DS3231-Module laden die Batterie über eine Diode und sind für einen Akku
  LIR2032 gedacht. Eine nicht aufladbare **CR2032 darf nur ohne diese Ladediode** benutzt werden, sonst
  kann sie auslaufen oder platzen.
- **Erst messen, dann bestücken:** siehe nächster Abschnitt.

## 4. Platine aufbauen und prüfen

1. Die Platine nach der [Stückliste](../../hardware/m1v1/pcb/v1.0/bom.csv) bestücken; die Referenzen sind
   aufgedruckt. Mit den flachen Teilen anfangen. Auf die Polung der Elkos und die Kathode der Dioden
   achten. Von den Optokopplern U101 und U104 nur die IC-Sockel einlöten, die Kerbe wie im Aufdruck: Die
   beiden Kerben zeigen zueinander. Q1 bis zum Anschlag eindrücken (höchstens 18,8 mm hoch) und seine Beine
   auf höchstens 2 mm kürzen. Noch **kein** Modul und keinen Optokoppler einstecken.
2. **EZO-Kanal reinigen:** alle Flussmittelreste von der isolierten Seite und vom Trennstreifen entfernen.
   Reste bilden Leckpfade und verfälschen die pH-Messung.
3. **Sichtprüfung:** Lötbrücken, kalte Lötstellen, Polung der Teile.
4. **Ohne Strom messen:** kein Kurzschluss zwischen dem Eingang 12–24 V und GND, 5 V und GND, 3,3 V und
   GND, VCC_ISO und GND_ISO. **Kein Durchgang zwischen GND und GND_ISO.**
5. **Erster Strom ohne Module:** 12 V anlegen (am besten aus einem Labornetzteil mit Strombegrenzung) und
   an den leeren Buchsenleisten messen: 5 V zwischen 5V und GND des ESP-Boards (wegen D3 etwas weniger),
   3,3 V zwischen VDD und GND des ADS1115-Moduls. Danach 3,3 V zwischen den Testpunkten VCC_ISO und
   GND_ISO.
6. Strom wieder trennen.

### Kabel zum Deckel

Display und Front-Taster haben auf der Platine je einen eigenen JST-XH-Stecker. Links und rechts sind von vorn
gesehen gemeint. Pin 1 liegt an der Ecke, die im Aufdruck markiert ist, bei J7 ist das das rechte Ende.

**Display und Touch (J7, 15-polig):** Dem Display liegt ein Kabel für seine 15-polige GH1.25-Buchse bei. Das
andere Ende abschneiden und an alle 15 Adern JST-XH-Kontakte crimpen. Jede Ader kommt auf dieselbe Pin-Nummer
wie am Display:

| Pin an J7 und Display | Signal |
|---|---|
| 1 | VCC, 3,3 V |
| 2 | 3V3, nicht genutzt |
| 3 | GND |
| 4 | MISO |
| 5 | MOSI |
| 6 | SCLK |
| 7 | SD_CS, nicht genutzt |
| 8 | LCD_CS |
| 9 | LCD_DC |
| 10 | LCD_RST |
| 11 | LCD_BL |
| 12 | TP_SDA |
| 13 | TP_SCL |
| 14 | TP_INT |
| 15 | TP_RST |

Die Platine nutzt die Pins 2 und 7 nicht. Ihre Adern kommen trotzdem in den Stecker, damit kein Ende lose bleibt:
Pin 2 führt Spannung.

**Front-Taster (J9 links, J10 rechts, 2-polig):** An die Lötösen jedes Tasters zwei dünne Litzen (0,14 mm²,
AWG 26) von etwa 15 cm löten (zügig, höchstens 3 s je Öse, das Gehäuse ist aus Kunststoff) und an das andere
Ende einen 2-poligen Stecker crimpen. Die Taster haben keine Polung.

Vor dem Einstecken mit dem Multimeter prüfen, dass 3,3 V und GND des Displays nicht vertauscht sind.

## 5. Firmware aufspielen und provisionieren

Die erste Firmware wird per USB aufgespielt, **bevor das ESP-Board in die Platine gesteckt wird**. Danach laufen
alle Updates über das Netz. Nötig ist die ESP-IDF-Umgebung, siehe
[technische Dokumentation](technik.md#12-projektstruktur-und-bauen).

Jedes Gerät braucht ein eigenes Geheimnis, aus dem es Gerätepasswort und Engineering-Schlüssel ableitet. Dafür gibt
es zwei Wege:

**A – mit eigenem Hersteller-Master (empfohlen, wenn man mehrere Geräte baut):**

1. Einmalig eine Datei `factory.secret` mit einer langen Zufallszeile im Projektordner anlegen und sicher
   aufbewahren. Ein Master, den es für andere LGAL-Geräte schon gibt, passt auch hier: die Datei kopieren.

   ```bash
   (umask 077; python3 -c "import secrets; print(secrets.token_hex(32))" > factory.secret)
   ```

   Durch `umask 077` kann nur das eigene Benutzerkonto sie lesen.

2. Firmware aufspielen – aus einem [Release](https://github.com/ssiergl/lgal-meter/releases) die Gesamtdatei passend
   zum ESP-Board (N16R8):

   ```bash
   python -m esptool --chip esp32s3 write-flash 0x0 lgal_meter-0.1.0-m1v1-N16R8-full.bin
   ```

   oder selbst gebaut mit `idf.py -p /dev/cu.usbmodem* flash`.

3. Provisionieren. Das schreibt das Geräte-Geheimnis, hinterlegt, welches der drei Geräte es ist, und zeigt die Werte
   fürs Typenschild. `--kind` ist `ph`, `ec` oder `temp`:

   ```bash
   python3 tools/provision.py -p /dev/cu.usbmodem* --kind ph
   ```

   Die Werte lassen sich später jederzeit aus der MAC-Adresse neu berechnen (`tools/ap_password.py <MAC> --engineering`).

**Soll später ein anderes Gerät daraus werden**, etwa ein LGAL Meter EC statt pH, Schritt 3 mit dem anderen `--kind`
noch einmal ausführen. Geflasht werden muss nichts. Die Einstellungen bleiben, mit derselben `factory.secret` auch die
Passwörter. Nur der Hostname ändert sich.

**B – ohne Master (Einzelstück):** Beim ersten Start erzeugt das Gerät selbst ein zufälliges Geheimnis und zeigt
**Gerätepasswort und Engineering-Schlüssel ein einziges Mal** auf der seriellen Konsole. Damit diese Ausgabe nicht
verloren geht, darf das Board nach dem Flashen nicht sofort starten, sondern erst, wenn der Monitor offen ist. Ohne
Neustart flashen, aus einem Release:

```bash
python -m esptool --chip esp32s3 --after no-reset write-flash 0x0 lgal_meter-0.1.0-m1v1-N16R8-full.bin
```

oder selbst gebaut:

```bash
idf.py build && (cd build && python -m esptool --chip esp32s3 --after no-reset write-flash "@flash_args")
```

Dann den Monitor öffnen:

```bash
idf.py -p /dev/cu.usbmodem* monitor
```

Der Monitor startet das Board neu, die Werte erscheinen beim ersten Start. Beide sofort notieren: Niemand kann sie neu
berechnen. Provisionieren nach Weg A ersetzt sie später.

Auf diesem Weg weiß das Gerät nicht, welches der drei es ist. Es arbeitet mit dem EZO, den es findet, sein Hostname ist
`lgal-meter-xxxx`, und einen fehlenden EZO meldet es immer. Ein LGAL Meter Temp braucht deshalb Weg A.

Danach Gerätepasswort und Namen des Setup-WLANs (`LG-Aquatic-Life-Setup-XXXX`) auf dem **Typenschild** notieren. Den
Engineering-Schlüssel getrennt aufbewahren, er gehört nicht aufs Typenschild.

## 6. Zusammenbau

1. Strom aus. Optokoppler, ESP-Board, ADS1115-Modul, Ethernet-Modul und EZO einstecken:
   - **Optokoppler (U101, U104) richtig herum:** Der Punkt auf dem Chip ist Pin 1. Liegt die Kerbe des Sockels
     oben, gehört der Punkt nach links oben.
   - **ESP-Board richtig herum:** Antenne beim Aufdruck ANTENNA (rechter Rand), USB-Buchsen beim Aufdruck
     USB. Verdreht liegen 5 V an einem Datenpin, das kann das Board zerstören.
   - ADS1115 und EZO: Die Namen der Pins stimmen mit dem Aufdruck auf der Platine überein. Ethernet-Modul:
     Die RJ45-Buchse zeigt zum unteren Rand.
   - Ein gebrauchter EZO, der auf I²C umgestellt wurde, muss vorher zurück auf UART (Atlas-Datenblatt,
     "Manual switching to UART mode").
2. Gehäuse: der Reihenfolge in seiner [README](../../hardware/m1v1/enclosure/README.md#print-and-parts)
   (englisch) folgen. Der Hutschienenhalter kommt vor der Platine dran.
3. Uhrmodul (J5), Display (J7), Front-Taster (J9 links, J10 rechts) und RGB-Leuchte (J4, schwarze Ader beim
   Aufdruck BK) anschließen.
4. Abdeckungen: die Abdeckung der PT-1000-Klemme von hinten bis zum Anschlag in den Deckel schieben; sie
   bleibt nur weg, wenn der PT-1000 offene Litzen hat. LGAL Meter Temp: genauso die Abdeckung der Öffnung
   PROBE. Aus dem offenen Deckel können sie herausrutschen: vor dem Schließen nachsehen.
5. Deckel schließen. Das Typenschild hinten neben den Hutschienenhalter kleben: Auf der Schiene kann niemand
   das Passwort im Vorbeigehen lesen.
6. Das Gerät so montieren, dass darunter etwa 60 mm für Stecker und Kabel frei bleiben. Sonde (PROBE),
   PT-1000 (TEMP), LAN und zuletzt das Netzteil anschließen. PROBE und TEMP haben die gleiche Buchse: auf
   die Beschriftung achten.

## 7. Inbetriebnahme und Test

1. **Ohne PT-1000:** in der Weboberfläche eine feste Temperatur wählen (Seite „Sonde“, Karte „Einstellungen“). Sonst meldet
   das Meter den fehlenden Fühler als Fehler, und das Licht bleibt gelb.
2. **Temperatur:** erst mit Festwiderständen statt des PT-1000 (1000 Ω = 0 °C, 1100 Ω ≈ 25,7 °C, 0,1 %), dann
   mit dem PT-1000 gegen ein Referenzthermometer. Den Wert zeigt die Weboberfläche, in der Ansicht Profi auch den
   Widerstand.
3. **Trennung:** Auch mit gestecktem PT-1000 kein Durchgang zwischen GND und GND_ISO.
4. **pH oder Leitfähigkeit:** mit frischen Puffern oder Standards kalibrieren, die Seite „Sonde“ der Weboberfläche führt
   hindurch ([Bedienungsanleitung](benutzer.md#7-kalibrieren)). Danach Rauschen und Drift über einige Stunden prüfen.
5. **Display und Taster:** Nach etwa 3 Sekunden mit dem Logo zeigt das Display die Messwerte. Das Bild muss aufrecht
   stehen, die Farben müssen stimmen, und jeder Taster macht das, was das Display über ihm zeigt.
6. **LAN, WLAN, Uhr:** wie beim LGAL Doser.

## 8. Probelauf gegen eine Referenz

1. Sonde im Becken, Pumpen und Heizstäbe laufen. Einzeln aus- und einschalten: Der Messwert darf nicht
   springen.
2. Mindestens eine Woche mit einer unabhängigen Messung vergleichen.
3. Einen Stromausfall nachstellen und prüfen, ob Uhrzeit und Kalibrierung erhalten bleiben.
4. Erst dann die Werte für Alarme oder andere Geräte nutzen.

Probleme beim Nachbau bitte als Issue melden; Sicherheitslücken nicht öffentlich, sondern wie in
[SECURITY.md](../../SECURITY.md) (englisch) beschrieben.
