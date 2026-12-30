<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# LGAL Meter – Technische Dokumentation

*[English](../technical.md) · Deutsch*

Entwurf des Messgeräts von "LG Aquatic Life" für pH, Leitfähigkeit / Salinität oder Temperatur:
Entscheidungen, Schaltung und der Plan für die Firmware. Projektüberblick:
[README](../../README.de.md); Pinbelegung und Schaltung in Kurzform (englisch):
[CLAUDE.md](../../CLAUDE.md).

> **Stand (12/2026):** Platine v1.0 und Gehäuse sind entworfen, nicht gebaut. Die Firmware hat ihre
> Basis (7.7), misst pH oder Leitfähigkeit (7.1) und die Temperatur (7.5), führt durch das Kalibrieren (7.2)
> und bewertet die pH-Sonde (7.3); der Rest der Abschnitte 7, 8 und 9 beschreibt, was geplant ist.

Das Dokument nimmt das pH-Gerät als Beispiel. Es misst pH und Temperatur dauerhaft und meldet die
Werte an Web-UI, Home Assistant und später an den **LGAL Doser**. Es nimmt eine normale Laborsonde
(BNC, über einen Adapter auf SMA) oder eine Industriesonde zum festen Einbau, z. B. die Atlas
Scientific Gen 3 Industrial pH Probe mit PT-1000.

**Entschieden:**

- **Platinen:** immer unbestückte Leiterplatten, **von Hand gelötet**, vom ersten Prototyp bis zum
  fertigen Gerät. **Alles, was gelötet wird, ist bedrahtet.** Module (ESP32, W5500, EZO,
  A/D-Wandler) kommen fertig bestückt und werden gesteckt.
- **Galvanische Trennung auf der eigenen Platine**, kein Electrically Isolated EZO Carrier Board von
  Atlas. Verglichen im Dezember 2026 (Preise grob, ohne Versand und Zoll, EZO pH in allen Varianten
  gleich):

  | Variante | Teile für pH- und Temperatur-Kanal | Mehrpreis pro Gerät | SMD | Größe |
  |---|---|---|---|---|
  | **A – eigene Trennung nur im EZO-Kanal (gewählt)** | ca. 13 $ (davon ca. 6 $ für das ADS1115-Modul) | – | keine | 100 × 100 mm |
  | B – 2 Carrier Boards ISCCB-2 + EZO RTD | 2 × 32,99 + 35,99 ≈ 102 $ | ≈ +89 $ | keine | Platine oder Gehäuse größer, 2 Koaxkabel |
  | C – 1 Carrier Board (pH) + EZO RTD | 32,99 + 35,99 ≈ 69 $ | ≈ +56 $ | keine | etwas größer, 1 Koaxkabel |

- **Höchstens ein EZO:** EZO pH oder EZO EC, beim reinen Temperaturgerät keiner (6.9). Die Temperatur
  misst ein eigener Kanal mit einem **ADS1115-Modul** (kein EZO RTD, kein zweiter EZO-Kanal).
- **EZO über UART**, nicht über I²C. Jede UART-Leitung läuft nur in eine Richtung, deshalb reicht
  je ein Optokoppler im DIP-Gehäuse (6.2).
- **Nur der EZO-Kanal ist galvanisch getrennt.** Der Temperatur-Kanal hängt direkt an der Basis.
  Atlas schreibt beim EZO RTD ausdrücklich "Electrical Isolation not needed" und kombiniert für
  die eigene Industriesonde einen isolierten pH-Kanal mit einem nicht isolierten RTD (5.2).
- **Nachbau auch für Anfänger:** nur bedrahtete Bauteile, der A/D-Wandler ist ein fertiges Modul in
  einer Buchsenleiste, keine Teilbestückung (6.8).
- **Drei Geräte aus einer Platine:** pH, Leitfähigkeit / Salinität oder nur Temperatur. Nur das
  EZO-Modul und die Bestückung unterscheiden sich (6.9). Die Netze im EZO-Kanal sind neutral benannt.
- **Name: LGAL Meter**, je nach Variante „LGAL Meter pH“, „LGAL Meter EC“ oder „LGAL Meter Temp“. Auch am
  Hostnamen ist die Variante zu erkennen: `lgal-meter-ph-xxxx`. Sie wird über USB hinterlegt und lässt sich später
  ändern (6.9). Board-ID `m1v1`.
- **Betriebsspannung 12–24 V** über die Recom-Regler wie beim Doser (6.1).
- **Anzeige am Gerät:** IPS-TFT 3,5" (ST7796S, SPI) mit Messwert, Temperatur, Zustand,
  24-h-Kurve und Anleitung beim Kalibrieren (6.5, 7.6).

---

## 1. Leitlinien

1. **pH galvanisch getrennt messen.** Der EZO-Kanal hat eine eigene isolierte Versorgung und
   zwei Optokoppler für die Daten. Pumpen, Heizstäbe und andere Sonden im Wasser verfälschen die
   pH-Messung nicht. Die Temperaturmessung braucht keine Trennung: Der isolierte pH-Kanal
   schwebt mit dem Wasser, ein nicht isolierter PT-1000 im selben Schaft stört ihn nicht.
2. **Zwei Sondentypen, eine Buchse.** Eine normale Laborsonde wird eingesteckt, die
   Industriesonde wird über einen Adapter an dieselbe Buchse angeschlossen.
3. **Mit Temperatur.** Temperaturausgleich beim Messen und vor allem beim Kalibrieren. Ohne
   Fühler gibt es einen festen Wert oder einen Wert von außen.
4. **Ehrliche Werte.** Ein Messwert hat immer einen Zustand: gültig, instabil, Sonde fehlt,
   Kalibrierung abgelaufen. Ein alter oder unplausibler Wert wird nie als aktuell gemeldet.
5. **Gleiche Plattform wie Doser und Stirrer.** Gleiches ESP32-S3-Basismodul, `lgal_core` (Netz,
   OTA, Anmeldung, MQTT, LED, Taster, Setup-WLAN), gleiche Web-UI-Sprache und gleiches Design.
6. **Von Hand lötbar, bedrahtet wie beim Doser.** Alle Bauteile sind Durchsteckteile, auch die
   ICs (DIP, TO-92, SIP). SMD kommt nur in Frage, wenn es für eine Aufgabe weder ein bedrahtetes
   Bauteil noch eine andere bedrahtete Schaltung gibt. Module (ESP32, W5500, EZO, ADS1115)
   sitzen in Buchsenleisten, die Optokoppler in IC-Sockeln, die Uhr DS3231 hängt am Kabel. Jedes Kabel
   im Gerät hat auf der Platine einen eigenen JST-XH-Stecker. Die einzige Ausnahme ist die RGB-Leuchte:
   Sie bringt einen Stecker für eine 2 × 2-Stiftleiste mit.

## 2. Begriffe

| Begriff | Bedeutung |
|---|---|
| **EZO pH** | pH-Messschaltung von Atlas Scientific. Wird über UART angesprochen und speichert ihre Kalibrierung selbst. |
| **EZO-Kanal** | Bereich auf der Platine mit eigener isolierter Versorgung und zwei Optokopplern für den EZO pH (oder EZO EC). Galvanisch getrennt von der übrigen Platine. |
| **Temperatur-Kanal** | ADS1115-Modul mit Vor- und Referenzwiderstand und PT-1000-Buchsen (SMA und Klemme), direkt an Versorgung und I²C der Basis, ohne Trennung. |
| **Carrier Board** | Electrically Isolated EZO Carrier Board von Atlas. Macht dasselbe wie der EZO-Kanal, ist hier aber nur Testhilfe am Devkit. |
| **ADS1115** | 16-Bit-A/D-Wandler von Texas Instruments mit I²C, 2 Differenzkanälen und einstellbarem Messbereich, als fertiges Steckmodul. Misst den PT-1000. |
| **H11L1M** | Optokoppler mit Schmitt-Trigger-Ausgang, DIP-6. Überträgt eine UART-Leitung ohne leitende Verbindung. |
| **Sonde** | pH-Elektrode, bei der Industriesonde mit eingebautem PT-1000. |
| **Temperaturquelle** | Woher der Wert für den Temperaturausgleich kommt: Fühler, fester Wert oder extern (MQTT/HA). |
| **Steilheit** | Antwort der Elektrode in % des Idealwerts, getrennt für sauer und basisch, dazu der Nullpunkt-Versatz in mV. Maß für den Zustand der Sonde. |

## 3. Systemüberblick

```
                       ┌──────────────────────────────────────────────┐
 Home Assistant ◄─MQTT─┤ LGAL Meter                                   │
                       │ ESP32-S3, W5500, DS3231, TFT, LED, Taster    │
 LGAL Doser ◄──REST────┤                                              │
   (später)            │       UART               I²C                 │
                       │        │                  │                  │
                       │ ┄┄┄┄┄┄┄┼┄┄ Trennung ┄┄    │                  │
                       │  ┌─────┴──────────┐ ┌─────┴──────────┐       │
                       │  │ EZO-Kanal      │ │ Temp.-Kanal    │       │
                       │  │ DC/DC + 2 Opto │ │ nicht isoliert │       │
                       │  │ EZO pH         │ │ ADS1115-Modul  │       │
                       │  └─────┬──────────┘ └─────┬──────────┘       │
                       └────────┼──────────────────┼──────────────────┘
                          SMA-Buchse        SMA (Klemme)
                                │                  │
                                └──── Sonde ───────┘
                               pH-Elektrode + PT-1000
```

## 4. Sonden und Anschluss

### 4.1 Normale Laborsonde

Stecker BNC. Das Gerät hat nur **SMA-Buchsen**, die Laborsonde braucht
also einen Adapter von BNC auf SMA. Die Buchse ist eine gewinkelte Platinenbuchse (Durchsteck) am Rand des EZO-Kanals und schaut durch die Unterseite des Gehäuses. So gibt es kein
Koaxkabel im Gerät, und der Weg zum Eingang des EZO bleibt kurz.
Ohne eigenen Temperaturfühler gilt die Temperaturquelle "fest" oder "extern", siehe 5.3.

### 4.2 Industriesonde (Atlas Gen 3 Industrial, mit PT-1000)

Daten laut Datenblatt (V 5.3):

| Wert | |
|---|---|
| Messbereich | pH 0–14 |
| Auflösung / Genauigkeit | 0,001 / ±0,002 |
| Ansprechzeit | 95 % in 1 s |
| Temperaturbereich | −5 bis 99 °C |
| Druck / Tiefe | max. 100 PSI (≈ 6,9 bar) / 70 m |
| Bezugselektrode | Doppelstromschlüssel (Double Junction), Ag/AgCl |
| Temperaturfühler | PT-1000, keine Polung |
| Kabel / Anschluss | 3 m / SMA oder verzinnte Litzen |
| Einbaugewinde | 3/4" NPT |
| Nachkalibrieren | ca. jährlich |
| Lebensdauer | ca. 4 Jahre im Betrieb, ca. 5 Jahre Lagerung |

- **Anschluss:**
  - pH: in der SMA-Ausführung direkt an die Buchse PROBE. Mit offenen Litzen braucht sie einen
    SMA-Stecker.
  - PT-1000: mit SMA an die Buchse TEMP, das ist der Standard. Für offene Litzen gibt es die Klemme
    daneben. Ihre Öffnung im Gehäuse ist mit einer kleinen Abdeckung verschlossen, die man bei offenem
    Deckel herausnimmt (siehe 6.6).
  - Beide Buchsen sind gleich und lassen sich verwechseln. Deshalb sind sie auf der Platine und am
    Gehäuse beschriftet.
- **Gewinde:** 3/4" NPT ist kegelig und passt nicht in metrisches PVC oder BSP-Rohrgewinde.
  Es braucht einen passenden Adapter. Nicht mit Gewalt eindrehen.
- **Einbau:** Spitze nach unten. Die Glasmembran darf **nie trocken fallen**. Steht die
  Förderpumpe und läuft die Leitung leer, liegt die Sonde im Trockenen. Deshalb an einen
  Tiefpunkt der Leitung oder direkt ins Technikbecken.

## 5. Temperatur

### 5.1 Warum mit Fühler

- **Beim Messen:** Die Steilheit der Elektrode ändert sich um ca. 0,34 % pro °C (59,16 mV/pH bei
  25 °C). Bei pH 8,2 sind das ca. 0,004 pH pro °C. In einem stabilen Becken ist das wenig.
- **Beim Kalibrieren:** Hier zählt der Fühler wirklich.
  - Die Puffer haben oft Raumtemperatur, das Becken 25–26 °C.
  - Die Puffer ändern ihren Wert selbst mit der Temperatur, typisch pH 10,00 → 10,06 bei 20 °C.
    Der richtige Wert steht auf der Pufferflasche.
  - Steckt die Sonde im Puffer, misst der PT-1000 dessen echte Temperatur. Die Firmware gibt sie
    vor jedem Kalibrierpunkt an den EZO.
- **Beckentemperatur nebenbei:** ohne zweiten Fühler im Becken.
- **Grenze:** Der Ausgleich korrigiert nur die Elektrode, nicht die Temperaturabhängigkeit des
  Wassers selbst. Das gilt für jedes pH-Meter.

### 5.2 PT-1000 auslesen: eigener Kanal mit ADS1115

**Entschieden:** eigene Messung mit einem ADS1115-Modul im Temperatur-Kanal, **ohne galvanische
Trennung** (Schaltung in 6.4). Verglichen im Dezember 2026:

| Wandler | Gehäuse | Auflösung | Bewertung |
|---|---|---|---|
| **ADS1115 (gewählt)** | fertiges Modul, 10 Pins, 2,54 mm | ca. 0,011 °C | steckbar, ca. 6 €, hängt am vorhandenen I²C-Bus |
| AD7705BNZ | DIP-16 | ca. 0,005 °C | ca. 15–16 €, braucht Quarz und zwei zusätzliche GPIOs, schwer zu bekommen |
| AD7705/TM7705-Modul | fertiges Modul | 16 Bit | 2,5-V-Referenz passt nur zu 5 V Versorgung, Minus-Eingänge liegen auf dem Modul an GND |
| MCP3204 | DIP-14 | ca. 0,28 °C, dazu bis ca. 0,55 °C Wandlerfehler | reicht für pH, für die Leitfähigkeit zu grob |
| MCP3424 | SOIC-14 | ca. 0,004 °C | nur SMD |
| ADS122C04 | TSSOP-16 | feiner | nur SMD, 0,65 mm Pinabstand |

Der feine Wandler lohnt sich wegen der Leitfähigkeit: Sie ändert sich um rund 2 % pro °C.

- **Großes Signal, geringe Anforderungen:** Der PT-1000 ändert sich um ca. 3,85 Ω pro °C. Für
  den pH-Ausgleich reichen ±0,5 °C (≈ 0,002 pH bei pH 8,2). Für die Anzeige der Beckentemperatur
  reichen ±0,1–0,2 °C nach einem Abgleich auf einen Punkt.
- **Zwei Leiter reichen:** Die 3 m Kabel der Industriesonde haben zusammen deutlich unter 1 Ω.
  Das sind unter 0,1 °C Fehler, und der Abgleich nimmt sie mit heraus.
- **Ohne Trennung:** Atlas schreibt beim EZO RTD ausdrücklich "Electrical Isolation not
  needed". Der PT-1000 ist ein Widerstand mit großem Signal, Ausgleichsströme im Wasser
  verfälschen ihn nicht. Der pH-Kanal bleibt isoliert und schwebt mit dem Wasser, ein nicht
  isolierter PT-1000 im selben Schaft stört ihn deshalb nicht. Das spart eine zweite isolierte
  Versorgung und weitere Optokoppler.
- **I²C:** Das Modul hängt am I²C-Bus der Basis, Adresse 0x48 (ADDR an GND).
- **Verhältnismessung:** Ein Messstrom fließt in Reihe durch Vorwiderstand, PT-1000 und
  Referenzwiderstand. Der Wandler misst die Spannung am PT-1000 und am Referenzwiderstand mit
  demselben Messbereich. Versorgung, Vorwiderstand, Referenzspannung und Verstärkungsfehler
  fallen im Verhältnis heraus, es zählt nur der Referenzwiderstand.
- **Genauigkeit ab Werk:** Ein PT-1000 Klasse B darf bei 0 °C ±0,3 °C abweichen, dazu kommt
  die Toleranz des Referenzwiderstands (0,1 % ≈ 0,28 °C). Beides fängt der Abgleich in 7.5 ab.

### 5.3 Temperaturquelle

Der EZO bekommt vor jeder Messung die Temperatur des Wassers:

- **Fühler** (PT-1000 am Temperatur-Kanal), wenn einer angeschlossen ist.
- **Letzter Wert:** Fällt der Fühler aus, gilt sein letzter Wert noch 15 Minuten. Wasser ändert sich langsam.
- **Fester Wert** danach, oder wenn es seit dem Start noch keinen Wert gab: 25 °C, wenn nichts anderes eingestellt
  ist. Diesen Wert nimmt der EZO auch von sich aus an.

Das Meter meldet, was davon es gerade nimmt, und ein ausgefallener Fühler ist eine Warnung (7.5). Bei einem Gerät
ohne PT-1000 lässt sich der feste Wert als einzige Quelle einstellen (`temperature_source`, Abschnitt 8), dann ist ein
fehlender Fühler kein Fehler. Geplant: eine externe Quelle über MQTT/HA, später auch vom Doser.

## 6. Hardware

### 6.1 Basis (wie Doser)

| Baugruppe | Teil |
|---|---|
| MCU | Waveshare ESP32-S3-DEV-KIT (N16R8 wie Doser, N8R8 reicht), in Buchsenleisten |
| Ethernet | USR-ES1 (W5500), SPI, in Buchsenleiste |
| Uhr | DS3231-Modul (mit AT24C32), I²C 0x68 |
| Status | RGB-Licht, gemeinsame Anode, 3× NPN |
| Taster | Setup / Werksreset, GPIO 0 |
| Front-Taster | 2 × Drucktaster 12 mm, Typ PBS-33B (tastend, Schließer, Kunststoff, wegen Salzwasser kein Edelstahl), nebeneinander im Deckel unter der Anzeige, jeder an einem eigenen Stecker auf der Platine (JST-XH 2-polig, J9 links, J10 rechts: 1 Signal, 2 GND). Links GPIO 21, rechts GPIO 38, je 10 kΩ Pull-up und 100 nF zum Entprellen auf der Platine |
| Anzeige | IPS-TFT 3,5", ST7796S, SPI, als Modul an eigenem Stecker (6.5) |
| Versorgung | 12–24 V Gleichspannung, Recom R-78E5.0-1.0 und R-78E3.3-0.5 (Durchsteck) |

**Versorgung 12–24 V:** Die Recom-Regler vertragen bis 28 V am Eingang. Davor sitzen Sicherung,
Verpolschutz und eine TVS-Diode (P6KE30A) wie beim Doser. Das Gerät passt an ein 12-V-Netzteil ebenso
wie an das 24-V-Netzteil des Dosers. Der pH-Kanal ist isoliert, eine gemeinsame Masse mit dem Doser
stört ihn deshalb nicht.

**Einheitliche LGAL-Basis (entschieden):** Ethernet, I²C, LED, Taster und Messung der
Versorgung liegen auf **denselben GPIOs wie beim Doser d5v1 (Platine v1.1)**. So bringt
`lgal_core` die Pins der Basis selbst mit (`lgal/base_pins.h`), und jedes Gerät beschreibt in seinem
Board-Header nur noch seine eigenen Teile.

**Pinbelegung `m1v1`:** siehe die Tabelle in
[CLAUDE.md](../../CLAUDE.md#2-esp32-s3-pin-assignment) (englisch). Gründe für die Pins, die vom Doser
abweichen:

- **4 / 5** UART zum EZO, über die Optokoppler (6.2).
- **7** Hintergrundlicht über einen PNP als High-Side-Schalter (BC327) mit 10 kΩ Basis-Pull-up, damit
  das Licht beim Start aus ist.
- **15–18** SPI3 der Anzeige. Zusammen mit 7 sind das die Pins, die beim Doser frei und keine
  Strapping-Pins sind. So kann die Anzeige in der ganzen Reihe auf denselben Pins bleiben.
- **41** Reset von Anzeige und Touch-Controller mit 10 kΩ Pull-up, damit sie beim Start nicht im Reset
  hängen.
- **39** MISO der Anzeige, damit die Firmware sie zurücklesen kann (7.6).
- **21, 38** Front-Taster.
- **2, 42, 1** Touch SDA, SCL, INT. Der Touch-Controller braucht einen eigenen I²C-Bus (6.5).
- **40** frei.

### 6.2 Trennung des EZO-Kanals

Nur der EZO-Kanal ist galvanisch getrennt. Er hängt über zwei Optokoppler am UART und über ein
DC/DC-Modul an der 5-V-Versorgung der Basis:

```
 Basis-Seite (GND, 5 V, 3,3 V) ┆   isolierte Seite (GND_ISO)
                               ┆
 5 V ──► DC/DC 5 V → 5 V, 1 W ─┼─► LC-Filter ─► LDO 3,3 V ─► VCC EZO
                               ┆
 GPIO 4 (TX) ──► H11L1M ───────┼─► RX  EZO pH bzw. EZO EC
 GPIO 5 (RX) ◄── H11L1M ◄──────┼── BC327 ◄── TX  EZO
                               ┆
```

| Aufgabe | Teil | Gehäuse |
|---|---|---|
| Datentrennung | 2 × H11L1M (Optokoppler mit Schmitt-Trigger, 3–15 V, offener Kollektor) | DIP-6, im IC-Sockel |
| LED-Treiber auf der EZO-Seite | PNP BC327 | TO-92 |
| Isolierte Versorgung | 1-W-Modul 5 V → 5 V, B0505S-1W oder CRE1S0505SC (ungeregelt) | SIP-4 |
| Filter / Regler | LC-Filter, LDO 3,3 V LP2950 (EZO pH und EZO EC sind für 3,3–5 V spezifiziert) | Durchsteck, LDO im TO-92 |

- **Warum der LDO:** Ungeregelte 1-W-Module halten ihre Ausgangsspannung nur ab etwa 10 % Last.
  Der EZO zieht deutlich weniger, die Spannung kann dann spürbar über 5 V steigen. Ein LDO auf
  3,3 V macht den Kanal unabhängig davon. Kein MCP1700: Der verträgt nur 6 V am Eingang.
- **Trennung im Layout:** Zwischen Basis-Seite und EZO-Kanal verläuft ein Streifen ohne Kupfer
  auf allen Lagen. Nur die beiden Optokoppler und das DC/DC-Modul überbrücken ihn.
- **Warum UART statt I²C:** Bei I²C läuft SDA in beide Richtungen, ein Optokoppler nur in eine.
  Bedrahtet ginge das mit 2 × P82B96P und 3 Optokopplern für ca. 14 $, mit knappem Low-Pegel am
  ESP32 (0,67–0,79 V bei einer Schwelle von 0,825 V). UART braucht 2 Optokoppler für ca. 1 $.
- **Logik:** LED an = Ausgang low. Im Ruhezustand (UART high) sind beide LEDs aus, die Leitung
  wird nicht invertiert. Beide Ausgänge haben 4,7 kΩ Pull-up auf der Empfängerseite.
- **LED-Strom:** 470 Ω ergeben 3,4–4,0 mA. Der H11L1M braucht höchstens 1,6 mA, Atlas gibt für
  den TX-Pin des EZO keinen zulässigen Strom an. Deshalb schaltet ein BC327 die LED, TX muss nur
  ca. 0,3 mA aufnehmen.
- **Geschwindigkeit:** Die Schaltzeiten des H11L1M (höchstens 4 µs) verzerren ein Bit bei
  38400 Baud um bis zu 15 %, bei 9600 Baud um 4 %. Betrieben wird der EZO mit 9600 Baud.
- **Sauberkeit:** Nach dem Löten Flussmittelreste auf der isolierten Seite gründlich entfernen.
  Sie bilden Leckpfade, am pH-Eingang ebenso wie über den Trennstreifen.
- **Vergleich mit dem Carrier Board von Atlas:** Es trennt laut Datenblatt (V 1.6) mit einem ADM3260,
  der Versorgung und I²C-/UART-Leitungen über kleine Übertrager überbrückt, und versorgt den EZO mit
  3,9 V. Unsere Schaltung macht dasselbe mit bedrahteten Teilen und 3,3 V. Die Messung selbst macht in
  beiden Fällen der EZO. Vom Prinzip ist sie gleichwertig, aber noch nicht gebaut und gemessen. Bei der
  Inbetriebnahme deshalb gegeneinander testen: gleicher EZO, gleiche Sonde, Puffer pH 7 und pH 4,
  jeweils Rauschen und Drift über einige Stunden, danach im Becken mit laufenden Pumpen.
- Testpunkte im EZO-Kanal, auf der Platine aufgedruckt: VCC_ISO, GND_ISO, TX und RX des EZO.

### 6.3 EZO-Kanal

| Teil | Typ | Montage |
|---|---|---|
| EZO pH oder EZO EC | in Buchsenleiste 2,54 mm, Belegung laut Atlas-Datenblatt (bei beiden gleich) | gesteckt |
| Sondenbuchse | SMA gewinkelt für Platinenmontage, gleiches Teil wie beim PT-1000 | Durchsteck |

- **Neutrale Netznamen:** `EZO_PRB`, `EZO_PGND`, `EZO_TX`, `EZO_RX`, nicht `PH_IN`.
  Silkscreen ebenso ("EZO", "PROBE").
- Die Leitung von der SMA-Buchse zum EZO ist kurz, liegt nicht neben schnellen Signalen und hat
  unter sich die Massefläche des Kanals (GND_ISO). Das ist die strengere Anforderung des
  pH-Eingangs. Für den EZO EC reicht sie erst recht: Die Leitfähigkeit wird mit Wechselspannung
  an einer niederohmigen Messzelle gemessen.
- **Leitfähigkeitssonden** gibt es mit BNC oder SMA. BNC braucht einen Adapter auf SMA.
- **pH und Leitfähigkeit im selben Becken:** Die Leitfähigkeitsmessung schickt einen Messstrom ins
  Wasser und stört eine nicht isolierte pH-Messung deutlich. Weil beide Geräte isolierte Kanäle
  haben, laufen sie problemlos nebeneinander.
- Der EZO kommt im **UART-Modus**. Ein gebrauchter EZO, der auf I²C umgestellt wurde, muss vorher zurück
  auf UART (Atlas-Datenblatt, "Manual switching to UART mode": beim Einschalten PGND mit TX
  verbinden).

### 6.4 Temperatur-Kanal

Zweileiter-Messung nach dem Verhältnisprinzip, Messstrom über einen Vorwiderstand. Ohne
galvanische Trennung, direkt an 3,3 V, GND und I²C der Basis:

```
 3,3 V der Basis (R-78E3.3) ── RC-Filter (100 Ω + 10 µF)
    │
   R_V   6,8 kΩ, 1 % (Wert fällt im Verhältnis heraus)
    │
    ├──── RC ──► A0   ADS1115-Modul
 PT-1000 (Buchse)
    ├──── RC ──► A1
    ├──── RC ──► A2
   R_REF 1,00 kΩ, 0,1 %, ≤ 25 ppm/K
    ├──── RC ──► A3
    │
 GND

 R_PT = R_REF × U(A0−A1) / U(A2−A3)
```

| Teil | Typ | Montage |
|---|---|---|
| A/D-Wandler | ADS1115-Modul (16 Bit, I²C, 2 Differenzkanäle, 2,0–5,5 V). Pinfolge VDD, GND, SCL, SDA, ADDR, ALRT, A0–A3, ca. 28,3 × 18 mm | 1 × 10 Buchsenleiste, 2,54 mm |
| Referenzwiderstand | 1,00 kΩ, 0,1 %, ≤ 25 ppm/K, Metallfilm axial | Durchsteck |
| Vorwiderstand | 6,8 kΩ, 1 %, Metallfilm axial | Durchsteck |
| Eingangsfilter, Schutz | 1 kΩ in Reihe an allen vier Eingängen und 100 nF Folie zwischen den Eingängen, dicht am Modul | Durchsteck |
| Fühlerbuchsen | **SMA-Buchse** (Platinenmontage, gewinkelt) und **steckbare Schraubklemme 2-polig, 5,08 mm**, parallel am selben Eingang. Benutzt wird nur eine: SMA für Fühler mit SMA-Stecker, Klemme für Fühler mit Litzen | Durchsteck |

**Werte** (nachgerechnet mit dem Datenblatt ADS1115 Rev. E, für 3,2–3,4 V Versorgung):

- Messstrom ca. 0,35–0,38 mA, Eigenerwärmung des Fühlers unter 0,2 mW, vernachlässigbar.
- Spannung am PT-1000 bei −5 bis 99 °C ca. 0,35–0,51 V, am Referenzwiderstand ca. 0,35–0,39 V.
  Beide Kanäle im Messbereich **±0,512 V**.
- 16 Bit: ca. 0,011 °C pro Stufe, Empfindlichkeit ca. 1,4 mV pro °C.
- **Belastung durch den Wandler:** Der Eingang hat in diesem Bereich typisch 710 kΩ. Beide Kanäle
  sind fast gleich belastet, im Verhältnis bleiben ca. 0,04 °C bei 25 °C und 0,08 °C bei 50 °C.
  Das rechnet die Firmware heraus oder der Abgleich nimmt es mit.
- **Nullpunktfehler des Wandlers** (bis ca. 0,2 mV, entspricht gut 0,1 °C) nimmt der Abgleich mit.
- Kein Fühler gesteckt: Kanal 1 läuft über, Kanal 2 ist nahe 0. Kurzschluss: Kanal 1 nahe 0.
- `ALRT` ist nicht angeschlossen. Das Modul hat eigene I²C-Pull-ups (10 kΩ), sie liegen parallel
  zu denen der Basis und stören nicht.

**Weil der Kanal nicht getrennt ist:**

- **Schutz an den Fühlerbuchsen:** Sie führen nach außen und hängen an der Masse der Basis.
  Klemmdioden an beiden Leitungen, einmal für beide Buchsen, zwischen Buchsen und Filter.
- **Nie zwei Fühler gleichzeitig:** SMA und Klemme liegen parallel. Steckt an beiden ein Fühler,
  misst das Gerät die Parallelschaltung (ca. 550 Ω, also weit unter 0 °C) und meldet "Fühler
  unplausibel".
- **Ruhige Versorgung:** Der Teiler hängt am Schaltregler R-78E3.3. Langsame Schwankungen fallen
  im Verhältnis heraus, das RC-Filter vor dem Teiler hält die Schaltfrequenz fern. 50 Hz
  dämpft der ADS1115 bei 8 Messungen/s nur teilweise, deshalb mittelt die Firmware mehrere Werte.
- **Layout:** ADS1115-Modul, Teiler und Filter mit eigener ruhiger Massefläche, abseits der
  Recom-Regler, des ESP32-Moduls und der Leitungen zur Anzeige.

### 6.5 Anzeige

| Punkt | Wahl |
|---|---|
| Modul | Waveshare 3.5inch Capacitive Touch LCD: IPS, 320×480, ST7796S, Platine 92,44 × 61 mm, sichtbar 73,44 × 48,96 mm. Quer eingebaut |
| Front | das Deckglas des Moduls, ohne zusätzliche Scheibe. Weiches Dichtband rund um das Fenster, siehe 6.6 |
| Bedienung | zwei Front-Taster, ihre Beschriftung steht im Bild darüber (7.6) |
| Touch | vollständig verdrahtet, ob er genutzt wird, entscheidet die Firmware. Die Bedienung hängt nicht davon ab: Nasse Finger und Spritzer lösen Fehleingaben aus |
| Anschluss | ein JST-XH-Stecker, 15-polig, für Anzeige und Touch (J7), mit den Pin-Nummern der Buchse am Modul: 1 VCC (3,3 V), 3 GND, 4 MISO, 5 MOSI, 6 SCLK, 8 LCD_CS, 9 LCD_DC, 10 LCD_RST, 11 LCD_BL, 12 TP_SDA, 13 TP_SCL, 14 TP_INT, 15 TP_RST. Die Platine nutzt 2 (3V3) und 7 (SD_CS, Kartenhalter) nicht. Diese Buchse (GH1.25, 15-polig) gibt es nur als SMD-Teil, deshalb hat die Platine einen JST-XH-Stecker wie für die anderen Kabel. Verdrahtung in der [Nachbau-Anleitung](nachbau.md#kabel-zum-deckel) |
| Bus | SPI3, getrennt vom W5500 |
| Hintergrundlicht | PNP BC327 (TO-92) schaltet 3,3 V auf den BL-Pin des Moduls. PWM für die Helligkeit, GPIO 7 low = an |
| Versorgung | 3,3 V aus dem R-78E3.3 (laut Hersteller typisch 63 mA) |

**Touch-Controller:** Der FT6336U (0x38) braucht einen **eigenen I²C-Bus** auf GPIO 2 / 42: Das Modul hat einen
Pegelwandler mit eigenen Pull-ups, der sich nicht mit den 4,7 kΩ des Gerätebusses verträgt. Auf der Platine sind
deshalb keine Pull-ups an diesen Leitungen. RST und TP_RST sind auf der Platine verbunden, GPIO 41 setzt beide
zurück: mindestens 5 ms low, etwa 300 ms danach meldet sich der Touch-Controller.

**Dauerbetrieb:** Das Gerät läuft 24/7. Der Reset hängt an einem GPIO, damit die Firmware die Anzeige
nach einer Störung ohne Ziehen des Netzteils neu starten kann.

### 6.6 Gehäuse

**Alle Anschlüsse sitzen an der Unterseite**. Von vorne gesehen von links
nach rechts: pH-Sonde (SMA), PT-1000 (SMA, daneben die Klemme), Netzwerk (RJ45), Versorgung. Alle Buchsen sitzen
auf der Platine. Die Kabel hängen nach unten, so läuft kein Wasser am Kabel entlang ins Gerät.

Erster Entwurf: [hardware/m1v1/enclosure](../../hardware/m1v1/enclosure/README.md) (englisch).

- flaches Gehäuse aus dem 3D-Drucker, 109 × 122,5 × 43 mm, nicht gegen Spritzwasser abgedichtet
- Anzeige, darunter zwei Front-Taster, jeder unter seiner Hälfte des Bildes, und mittig darunter die
  Statusleuchte, alles im abnehmbaren Deckel; vier Schrauben von den Seiten
- Das Glas der Anzeige liegt von innen am Deckel an. Dichtband (EPDM, 5 × 1 mm) in einer Stufe rund um
  das Fenster hält Spritzer vom Spalt ab.
- Beschriftung (PROBE, TEMP, LAN, 12–24 V) auf der Unterseite an den Buchsen, nicht auf der Front
- Die Öffnung der PT-1000-Klemme ist normalerweise durch eine kleine Abdeckung verschlossen. Laschen des
  Deckels halten sie links, rechts und vorn, unabhängig von der Platine; nach hinten versperrt das Unterteil
  den Weg. Sie hat 0,6 mm Spiel, weil Druckdienste für jedes Teil ±0,3 mm angeben. Beim LGAL Meter Temp
  verschließt eine zweite Abdeckung der gleichen Art die Öffnung PROBE, so gibt es nur einen Deckel für alle
  Geräte.
- Hutschiene 35 mm: ein Halter in der Mitte der Rückwand, das gleiche Teil wie beim Doser
- Uhrenmodul über der Platine
- Die Module stecken in Buchsenleisten von 7 mm Höhe, wie beim Doser. Die Öffnung für die RJ45-Buchse
  passt nur für diese Höhe.
- Der Setup-Taster (SW1) sitzt hinter der Anzeige und ist nur bei offenem Deckel erreichbar. Das Setup-WLAN
  lässt sich deshalb auch mit den Front-Tastern starten (7.6), der Werksreset absichtlich nur innen.
- Das Typenschild (Gerätepasswort, Name des Setup-WLANs) klebt hinten neben dem Hutschienenhalter. Lesen
  kann man es nur, wenn das Gerät von der Schiene genommen ist.
- Unter dem Gerät etwa 60 mm Platz für Stecker und Kabel.

### 6.7 Aufbau des Schaltplans

KiCad mit hierarchischen Blättern, damit Blöcke in anderen LGAL-Geräten wiederverwendet werden:

| Blatt | Inhalt | Wiederverwendung |
|---|---|---|
| `base` | ESP32-Modul, W5500, DS3231, RGB-Licht, Taster, Versorgung 12–24 V, Stecker für Anzeige und Front-Taster | alle LGAL-Geräte mit dieser Basis |
| `iso_ezo` | DC/DC, zwei Optokoppler für UART, LDO, Buchsenleiste EZO, SMA-Buchse | Geräte mit EZO |
| `rtd` | ADS1115-Modul, Vor- und Referenzwiderstand, Filter, Schutz, PT-1000-Buchsen (ohne Trennung) | jedes Gerät mit Temperaturmessung |

**Größe: 100 × 100 mm, 4 Lagen** ([Bild](../../hardware/m1v1/pcb/v1.0/m1v1-top.png)). Alle Bauteile und
vier M3-Löcher passen ohne Überlappung, die Bauteile belegen rund 60 % der Fläche.

| Bereich | Inhalt |
|---|---|
| oben links | Stecker für Uhr, Erweiterung und Status-LED, LED-Treiber, Setup-Taster |
| oben rechts | Stecker der Anzeige, darunter das ESP32-Modul mit der Antenne an der rechten Kante |
| unten links | EZO-Kanal, weit weg von der Antenne; SMA-Buchse an der Unterkante, der EZO direkt darüber |
| Mitte | ADS1115-Modul und Temperatur-Kanal, SMA-Buchse und Klemme an der Unterkante |
| unten rechts | USR-ES1 mit RJ45 und Hohlbuchse an der Unterkante, darüber Sicherung, Verpolschutz, Recom-Regler und die Stecker der Front-Taster |

| Lage | Basis | EZO-Kanal |
|---|---|---|
| oben, unten | Leiterbahnen, Rest GND | Leiterbahnen, Rest GND_ISO, um die Sondenleitung PGND |
| innen 1 | durchgehend GND | durchgehend GND_ISO |
| innen 2 | durchgehend 3,3 V | durchgehend GND_ISO |

- Leiterbahnen: Eingang 12–24 V 1,2 mm, 5 V 0,8 mm (stellenweise schmaler), Signale 0,3 mm.
- Die Leitung von der SMA-Buchse zum EZO ist 8,5 mm lang, liegt nur oben und ist oben und unten
  von PGND umgeben, der Bezugsleitung der Sonde.
- Die SPI-Leitungen zum USR-ES1 sind bis zu 10 cm lang, weil Modul und ESP32 an entgegengesetzten Kanten
  sitzen. Mit niedrigem SPI-Takt anfangen.
- Unter der Antenne des ESP32 liegt kein Kupfer außer zwei kurzen Stücken an den Pins.
- Der Trennstreifen ist 6 mm breit und als Sperrfläche angelegt. Eine Regel in `m1v1.kicad_dru` prüft den
  Abstand. Nur am DC/DC-Modul ist er schmaler: Dessen Pins liegen im Raster 2,54 mm, zwischen den
  Lötaugen beider Seiten bleibt ca. 1 mm. Für die Kleinspannungen hier reicht das, es ist keine
  Schutztrennung gegen Netzspannung.

### 6.8 Nachbau und Bestückung

Die Platine kommt unbestückt und wird komplett von Hand gelötet, **nur bedrahtete Teile**. Deshalb
braucht auch ein Anfänger weder Teilbestückung noch feine Lötarbeit.

- Der A/D-Wandler ist ein fertiges ADS1115-Modul in einer Buchsenleiste. Die Pinfolge des Moduls ist
  Vorgabe: Nachbauten mit anderer Folge passen nicht.
- Pinabstand und Maße des Moduls nachmessen, bevor die Platine gefertigt wird, der Shop nennt nur
  Circa-Maße.
- Fehlt später ein bedrahtetes Teil am Markt, zuerst nach einer anderen bedrahteten Schaltung
  suchen, erst dann nach einem SMD-Teil.
- Teile und Bezugsquellen: [Nachbau-Anleitung](nachbau.md#1-teileliste).

### 6.9 Drei Gerätevarianten

Platine, Schaltplan, Fertigungsdaten und Gehäuse sind für alle drei gleich. Nur die Abdeckungen der
unbenutzten Öffnungen unterscheiden sich.

| Variante | EZO | Bestückung | Sonde | Abdeckungen |
|---|---|---|---|---|
| **LGAL Meter pH** | EZO pH | alles | pH-Sonde an PROBE, PT-1000 an TEMP | `cover_terminal` |
| **LGAL Meter EC** (Leitfähigkeit / Salinität) | EZO EC | alles | Leitfähigkeitssonde an PROBE, PT-1000 an TEMP | `cover_terminal` |
| **LGAL Meter Temp** (nur Temperatur) | keins | ohne EZO-Kanal | PT-1000 an TEMP | `cover_terminal`, dazu `cover_probe` in der Öffnung PROBE |

- **Bei „nur Temperatur“ entfallende Teile:** siehe [Nachbau-Anleitung](nachbau.md#nur-temperatur). **R106
  bleibt bestückt.** Er hält GPIO 5 auf 3,3 V, sonst wäre der Eingang offen.
- **Die Firmware ist für alle drei dieselbe.** `tools/provision.py --kind ph` (oder `ec`, `temp`) hinterlegt über
  USB, welches davon ein Gerät ist, zusammen mit seinem Geheimnis. Danach richten sich seine Namen (7.7) und welcher
  EZO zu ihm gehört (7.1). Updates und der Werksreset ändern daran nichts.
- **Später ändern:** derselbe Befehl mit der anderen Variante, geflasht werden muss dafür nichts. Die Einstellungen
  bleiben, mit demselben Hersteller-Master auch die Passwörter. Der Hostname ändert sich, und für Home Assistant ist
  das Meter dann ein neues Gerät: Das alte kann dort gelöscht werden.
- Umbau von pH auf Leitfähigkeit: EZO und Sonde tauschen, die neue Variante hinterlegen, kalibrieren. Ein
  Temperaturgerät lässt sich zum pH- oder Leitfähigkeitsgerät erweitern: Teile nachlöten und die Abdeckung der
  Öffnung PROBE herausnehmen.

## 7. Firmware

Die Basis (7.7) ist da. pH oder Leitfähigkeit wird gemessen (7.1) und kalibriert (7.2), die pH-Sonde bewertet (7.3)
und die Temperatur gemessen (7.5). 7.4 und 7.6 sind geplant.

### 7.1 Messen

- **Variante (6.9):** Die Firmware fragt den EZO mit `i`, wofür er gemacht ist, und benutzt nur den, der zur Variante
  des Geräts gehört. Antwortet keiner, meldet sie einen Fehler und sucht weiter. Ein LGAL Meter Temp sucht gar nicht
  erst. Aus einer fehlenden Antwort wird das nicht geschlossen, sonst sähe ein defekter EZO genauso aus wie ein
  fehlender. Ein Gerät ohne hinterlegte Variante arbeitet mit dem EZO, den es findet.
- **Verbindung:** UART über die Optokoppler. Ab Werk hat ein EZO 9600 Baud, vor seiner Firmware 1.5 (2014) waren es
  38400. Die Firmware probiert beide und stellt auf 9600 (`Baud,9600`, in alten Versionen `Serial,9600`). Dann schaltet
  sie die Messwerte ab, die der EZO von sich aus jede Sekunde schickt (`C,0`), und ein EZO EC gibt nur noch
  Leitfähigkeit und Salinität aus (`O,EC,1`, `O,S,1`). Der EZO merkt sich diese Einstellungen, geschrieben wird deshalb
  nur, was abweicht.
- **Lesen** alle 2 s: erst die Temperatur (5.3) mit `T,<°C>`, dann `R` (600 ms bis 1 s). `RT,<°C>` macht beides in einem
  Befehl, geht aber erst ab Firmware 2.12 (EZO pH) oder 2.13 (EZO EC). Das Meter nutzt es nicht: `T` und `R` gehen mit
  jeder Version.
- **Antworten** sind Textzeilen ohne Prüfsumme. Neue EZO schicken den Wert vor dem `*OK`, alte danach. Eine Zeile mit
  einem Zeichen, das kein Text ist, oder mit einer anderen Zahl von Werten wird verworfen. Eine einzelne falsche
  Ziffer kann durchrutschen. Bei Messwerten fängt die Mittelung sie ab. Was länger gilt, etwa der Typ des EZO und die
  Zahl der kalibrierten Punkte, wird so oft gefragt, bis zwei Antworten gleich sind.
- **Mittelung** wie bei der Temperatur (7.5): Mittelwert der letzten 8 Messungen ohne die zwei niedrigsten und die zwei
  höchsten. Der erste Wert ist nach 4 Messungen da, also nach etwa 8 s. Eine echte Änderung ist nach 16 s ganz im Wert
  angekommen.
- **Zustände:** Ein Fehler zählt erst nach 3 Messungen in Folge. Alle Zustände ab `uncalibrated` machen das Licht gelb,
  und nur `ok` und `uncalibrated` haben einen Wert.

  | Zustand | Bedeutung |
  |---|---|
  | `ok` | |
  | `starting` | noch kein Wert |
  | `calibrating` | Die Sonde ist nicht im Wasser des Beckens (7.2), deshalb gibt es keinen Wert |
  | `uncalibrated` | Es gibt einen Wert, aber der EZO ist nicht kalibriert: nicht darauf verlassen |
  | `implausible` | pH unter 2 oder über 12, oder Leitfähigkeit 0: Sonde nicht angeschlossen, trocken oder defekt. Der Eingang eines EZO pH ohne Sonde ist offen und kann auch einen gewöhnlichen Wert zeigen, so wird also nicht jede fehlende Sonde erkannt |
  | `wrong_ezo` | Der EZO gehört nicht zu dieser Variante: ein EZO EC in einem LGAL Meter pH, oder einer für etwas anderes, z. B. Redox |
  | `no_ezo` | Kein EZO antwortet |
  | `off` | nicht gemessen: keine 12–24-V-Versorgung, oder ein LGAL Meter Temp |

- **Geplant:** ein Hinweis, solange der Wert noch wandert.

### 7.2 Kalibrieren

Das Meter führt Schritt für Schritt durch die Kalibrierung und entscheidet, wann ein Punkt gespeichert werden kann.
Web-UI (geplant) und Anzeige (7.6) zeigen sie nur an, bis dahin geht sie über REST (Abschnitt 8). Die Kalibrierung
selbst liegt im EZO.

**Punkte bei pH:** Der EZO rechnet unter und über pH 7 getrennt, jede Seite hat ihre eigene Steilheit. pH 7 wird also
immer gebraucht, und von den anderen beiden der auf der Seite des Wassers:

| Wasser | Lösungen |
|---|---|
| Meerwasser, etwa pH 8,2 (Vorgabe) | 7 und 10 |
| Süßwasser | 7 und 4 |

Im Meerwasser ändert ein Punkt bei pH 4 nichts. Statt pH 10 geht jede Lösung von pH 8 bis 13, z. B. pH 9. Auch ein
Punkt oder drei sind möglich, und ein einzelner lässt sich wiederholen, sobald der EZO kalibriert ist.

**Punkte bei Leitfähigkeit:** erst die trockene Sonde an der Luft, dann eine Lösung:

| Wasser | Lösung |
|---|---|
| Meerwasser (Vorgabe) | 53 mS/cm, das ist Meerwasser mit 35 PSU |
| Süßwasser | 1413 µS/cm |

- Mit zwei Lösungen stimmt ein größerer Bereich, z. B. mit 12,88 und 80 mS/cm. Die zweite braucht mindestens die
  doppelte Leitfähigkeit der ersten.
- Bei einer Sonde mit einer anderen Zellkonstante K muss ihr Wert beim Start der Kalibrierung angegeben werden.
- In einer Leitfähigkeitssonde nutzt sich nichts ab. Einmal reicht also, bis Sonde, Kabel oder EZO gewechselt wird.

**Ablauf:**

1. Das Meter liest die alte Kalibrierung aus dem EZO aus.
2. Sonde abspülen und in die Lösung stellen, zusammen mit dem PT-1000. Ohne Fühler in der Lösung muss ihre Temperatur
   eingegeben werden. Eine Leitfähigkeitssonde wird für ihren ersten Punkt abgetrocknet und bleibt an der Luft. In
   einer Lösung dürfen keine Luftblasen in ihr sein, Schütteln hilft.
3. Das Meter wartet, bis der Messwert steht: 30 s lang ändert sich das Mittel (7.1) um weniger als 0,01 pH oder 0,5 %
   der Leitfähigkeit, und die Temperatur des Fühlers um weniger als 0,1 °C.
4. Den Wert mit der Flasche vergleichen und den Punkt speichern.
5. Dasselbe mit der nächsten Lösung. Nach der letzten bewertet das Meter die pH-Sonde und merkt sich das Datum (7.3).
6. Die Sonde zurück ins Wasser stecken und abschließen. Bis dahin gibt es keine Werte vom Becken: Der Zustand der Sonde
   und der Temperatur ist `calibrating`.

**Temperatur der Lösung:**

- **pH:** Es gilt der Wert für diese Temperatur, er steht auf der Flasche: pH 10,00 hat bei 20 °C typisch 10,06.
- **Leitfähigkeit:** Es gilt der Wert für 25 °C, das Meter rechnet ihn um: 53 mS/cm sind bei 22 °C nur 49,9 mS/cm.
  Ohne das läge die Salinität rund 2 PSU daneben. Gerechnet wird mit der Formel für Meerwasser (praktische
  Salzgehaltsskala, PSS-78). Lösungen aus Kaliumchlorid weichen davon zwischen 15 und 35 °C um weniger als 1 % ab. Der
  EZO selbst darf beim Kalibrieren nicht kompensieren (Datenblatt), deshalb bekommt er 25 °C.

**Prüfungen:**

- **Falsche Lösung, pH:** Ein Punkt wird abgelehnt, wenn der Messwert nicht passt. Bei pH 7 darf er 1 pH neben dem Wert
  liegen. Bei den anderen muss die Steilheit von pH 7 bis zur Lösung 70 bis 120 % der idealen betragen: Mit weniger ist
  die Sonde verbraucht, und eine Sonde, die noch im Meerwasser steckt, geht nicht als eine in pH 9 oder 10 durch.
- **Falsche Lösung, Leitfähigkeit:** Eine trockene Sonde darf 100 µS/cm zeigen. In einer Lösung darf der Messwert 50 %
  danebenliegen, denn bis zu 40 % sind vor dem Kalibrieren normal. Bei zwei Lösungen muss er in der zweiten genauso
  weit danebenliegen wie in der ersten, auf 25 % genau. So fällt auch eine andere Zellkonstante auf.
- **Gespeichert:** Danach muss der EZO den Wert der Lösung zeigen, auf 0,1 pH oder 5 % genau. Sonst muss der Punkt noch
  einmal gespeichert werden.
- **Abbruch:** Der EZO bekommt seine alte Kalibrierung zurück. Das Meter hält sie im Flash, bis die neue vollständig
  ist, das klappt also auch nach einem Stromausfall. Von selbst bricht es ab, wenn 30 Minuten lang niemand
  weitermacht. Sind bis dahin alle Punkte gespeichert, gilt die neue Kalibrierung. Ein EZO vor Firmware 2.10 (2017)
  gibt seine Kalibrierung nicht heraus: Dort ist die alte mit dem ersten Punkt verloren.

**Befehle des EZO** (Treiber `meter/ezo.h`):

| Befehl | EZO | |
|---|---|---|
| `Cal,mid,<pH>` | pH | erster Punkt, bei pH 7. Er löscht die anderen |
| `Cal,low,<pH>`, `Cal,high,<pH>` | pH | unter und über pH 7. Der EZO rechnet diese beiden Seiten getrennt, ein Punkt ändert nur seine eigene |
| `Cal,dry` | EC | erster Punkt, mit der trockenen Sonde an der Luft |
| `Cal,<µS/cm>` | EC | eine Lösung |
| `Cal,low,<µS/cm>`, `Cal,high,<µS/cm>` | EC | stattdessen zwei Lösungen. Die Messwerte ändern sich erst mit der zweiten |
| `Cal,?`, `Cal,clear` | beide | wie viele Punkte es gibt, und alle löschen |
| `Slope,?` | pH | Steilheit unter und über pH 7 in %, ab Firmware 2.13 auch der Versatz in pH 7 in mV. Eine Seite ohne Punkt hat genau 100 % |
| `K,<n>` | EC | Zellkonstante der Sonde: 1,0 ab Werk, 0,1 für Wasser mit wenig, 10 für Wasser mit sehr viel Salz |
| `Export`, `Import,<Text>` | beide | die Kalibrierung als Text aus dem EZO heraus und wieder hinein, ab Firmware 2.10 (2017). Der EZO prüft den Text und startet neu |

Ein EZO pH berücksichtigt die Temperatur der Pufferlösung erst ab Firmware 2.13 (2019). Vorher kalibriert er, als hätte
jeder Puffer 25 °C. Bei 20 °C macht das 0,02 pH bei pH 8,2 aus.

**An einem echten EZO auszuprobieren:**

- Das Datenblatt beschreibt zwei Punkte nur mit pH 7 und 4. Lehnt der EZO pH 10 ohne pH 4 ab, werden alle drei Punkte
  gebraucht. Das Meter würde dann `not_stored` melden.
- Wie die Antworten auf `Export` genau aussehen, geht aus dem Datenblatt nicht ganz hervor, auch nicht, ob die
  Zellkonstante darin steckt. Das Meter gibt sie getrennt zurück.
- Ob `Cal,dry` eine alte Kalibrierung löscht. Das Meter macht das vorher mit `Cal,clear` und setzt die Zellkonstante
  danach neu.

### 7.3 Zustand der Sonde

Nach dem Kalibrieren sagt ein EZO pH, wie gut die Sonde im Vergleich zu einer idealen ist (`Slope,?`): ihre Steilheit
unter und über pH 7 in % und ihren Versatz in pH 7 in mV. Das Meter macht daraus eine Bewertung:

| `condition` | Steilheit | Versatz | |
|---|---|---|---|
| `good` | ab 90 % | bis 15 mV | wie eine neue Sonde |
| `aging` | ab 85 % | bis 30 mV | sie misst noch, muss aber irgendwann ersetzt werden |
| `worn` | unter 85 % | über 30 mV | Sonde reinigen und mit frischen Lösungen neu kalibrieren. Hilft das nicht, ersetzen |
| `doubtful` | über 105 % | | steiler als eine ideale Sonde: Eine Lösung war zu alt oder die falsche. Mit frischen neu kalibrieren |

- **Grenzen:** für `good` die des Datenblatts für eine neue Sonde, die anderen gibt
  [Hanna](https://pages.hannainst.com/hubfs/006-finished-content/pH_Guides/ph-electrode-troubleshooting-guide--hanna-instruments.pdf)
  für seine Elektroden an.
- Es zählt die schlechtere der beiden Steilheiten. Eine Seite von pH 7, die nicht kalibriert wurde, zählt nicht mit, und
  der Versatz nicht vor Firmware 2.13 (2019), die ihn nicht angibt.
- **Alte Lösung:** pH 10 nimmt Kohlendioxid aus der Luft auf, dann wirkt die Steilheit niedriger, als sie ist. Eine
  offene Flasche sollte in 1 bis 3 Monaten aufgebraucht werden (Hanna).
- **Letzte Kalibrierungen:** Das Meter hält die letzten 8 im Flash, jede mit Datum, Punkten und Steilheit. Eine
  abgebrochene ist nicht dabei. Kannte das Meter die Uhrzeit nicht, fehlt das Datum.
- **Erinnerung:** 12 Monate nach der letzten Kalibrierung, oder nach einer anderen Zeit (`remind_months`, Abschnitt 8),
  am gleichen Tag des Monats. Nur bei pH, eine Leitfähigkeitssonde nutzt sich nicht ab (7.2). Das Meter kennt nur
  Kalibrierungen, die mit ihm gemacht wurden, nicht die eines EZO aus einem anderen Gerät.

### 7.4 Alarme und Verlauf

- Ober- und Untergrenze für pH und Temperatur, mit Hysterese. Melden über LED, MQTT/HA und Web-UI.
- Verlauf im Flash (z. B. 1-Minuten-Werte für 30 Tage), Export als CSV.

### 7.5 Temperatur

- **Treiber ADS1115:** I²C 0x48, Messbereich ±0,512 V, 8 Messungen/s, Einzelmessung. Abwechselnd
  Kanal 1 (A0−A1, PT-1000) und Kanal 2 (A2−A3, Referenzwiderstand), R_PT = R_REF × U1 / U2, ohne die
  Belastung durch den Wandler (6.4). Ein Paar dauert ca. 0,3 s, gemessen wird ständig.
- **Umrechnung** Widerstand → °C nach Callendar-Van Dusen (IEC 60751, R₀ = 1000 Ω).
- **Mittelung:** Mittelwert der letzten 8 Paare ohne die zwei niedrigsten und die zwei höchsten, damit eine einzelne
  gestörte Messung nicht auffällt. Der erste Wert ist nach 4 Paaren da, einer echten Änderung folgt er in etwa 2,5 s.
- **Zustände:** Ein Fehler zählt erst nach 3 Paaren in Folge. Dann gibt es keinen Wert, und das Licht wird gelb.

  | Zustand | Bedeutung |
  |---|---|
  | `ok` | |
  | `starting` | noch kein Wert |
  | `calibrating` | Der Fühler ist in einer Lösung (7.2), was er misst, ist nicht die Temperatur des Beckens |
  | `no_sensor` | nichts angeschlossen oder eine Ader unterbrochen: Kanal 1 über seinem Bereich, kein Strom durch Kanal 2 |
  | `implausible` | unter 800 Ω (−51 °C) oder über 1400 Ω (104 °C): Kurzschluss, zwei Fühler gleichzeitig, anderer Fühlertyp |
  | `no_converter` | Der ADS1115 antwortet nicht |
  | `off` | nicht gemessen: keine 12–24-V-Versorgung, oder eine feste Temperatur ist eingestellt (5.3) |

- **Geplant:** Abgleich in der Web-UI, ein Offset gegen ein Referenzthermometer (1 Punkt), optional 2 Punkte (Offset
  und Steigung). Ohne Fühler fällt die Temperaturquelle zurück (5.3).

### 7.6 Anzeige

- **Treiber:** ST7796S über `esp_lcd` (ESP-IDF), Oberfläche mit LVGL. Ansteuerung der Anzeige, Helligkeit,
  Front-Taster und die Grundbilder werden ein zuschaltbarer Teil von `lgal_core`, die Bilder mit Messwerten
  gehören zum Meter (Abschnitt 10).
- **Hauptbild:** pH-Wert groß, darunter Temperatur. Zustand als Farbe und Text (gültig,
  instabil, Sonde fehlt, Kalibrierung fällig, Grenzwert verletzt). Kleine Kurve der letzten 24 h.
- **Kalibrieren:** Läuft der Assistent (7.2), zeigt die Anzeige den aktuellen Schritt: "Sonde in
  pH 7 – warte – stabil – gespeichert", mit Live-Wert und Temperatur des Puffers.
- **Info:** Hostname, IP-Adresse, Firmware-Version, Setup-WLAN aktiv.
- **Zwei Front-Taster**: Was sie gerade tun, steht unten im Bild über dem jeweiligen Taster.

  | Bild | links | rechts |
  |---|---|---|
  | Messwerte | Ansicht wechseln | Menü |
  | Menü | Weiter | OK |
  | Kalibrieren | Abbrechen | Punkt speichern (erst bei stabilem Wert) |
  | Alarm | Details | Quittieren |

  Kalibrieren (Auswahl 1/2/3 Punkte im Menü) und Setup-WLAN lassen sich so auch am Gerät starten. Damit das
  nicht aus Versehen passiert, muss OK dafür etwa 3 s gehalten werden. Das Setup-WLAN gehört hierher, weil der
  Taster SW1 innen sitzt; sein Passwort steht auf dem Typenschild. Alle weiteren Einstellungen bleiben in der
  Web-UI.
- **Taster an GPIO 0 (SW1):** nur Setup-WLAN (3 s) und Werksreset (10 s) wie beim Doser. Der Werksreset steht
  nicht im Menü, damit ihn niemand von außen auslöst.
- **Dauerbetrieb (24/7):** Normal läuft das Hintergrundlicht gedimmt (Startwert 25 %), hell wird es für kurze Zeit nach
  einem Tastendruck und bei Alarm. Das schont die LEDs, die als Erstes altern.
- **Neustart der Anzeige:** Reset über GPIO 41 beim Start, einmal täglich und wenn beide
  Front-Taster zusammen 5 s gehalten werden. Über MISO (GPIO 39) kann die
  Firmware außerdem den Zustand der Anzeige zurücklesen und sie neu starten, wenn sie hängt; ob das zuverlässig
  klappt, muss sich an der gebauten Platine zeigen. Messung und Netzwerk laufen dabei weiter.
- **Helligkeit:** einstellbar, nachts gedimmt oder aus (Zeiten über RTC/NTP). Bei Alarm wird
  die Anzeige wieder hell.
- Bei einem gesteckten EZO EC zeigt das Hauptbild Leitfähigkeit bzw. Salinität statt pH, in der Variante
  „nur Temperatur“ die Temperatur groß. Das Kalibrieren für pH und Leitfähigkeit fehlt dort im Menü.

### 7.7 Basis

Sie kommt aus `lgal_core` und arbeitet wie im Doser: LAN mit WLAN als Ausweich, Setup-WLAN mit
Einrichtungsassistent, Anmeldung, Wartungsseite, Updates über das Netz mit Rückfall auf die alte Version,
Uhrzeit per NTP mit dem Uhrenmodul als Rückfall. Ihr Verhalten und ihre API (`/api/v1/auth`, `system`, `net`,
`ota` und `mqtt`) beschreibt die
[technische Dokumentation des Dosers](https://github.com/ssiergl/lgal-doser/blob/main/docs/de/technik.md#zugang).
Beim Meter gilt:

- **Namen:** Der Hostname ist `lgal-meter-ph-xxxx`, je nach Variante (6.9) mit `ec` oder `temp`, und `xxxx` kommt aus
  der MAC-Adresse. Das gilt, bis das Gerät in den Einstellungen einen eigenen Namen bekommt. Die Variante steht auch im
  Modellnamen („LGAL Meter pH“) und in `GET /api/v1/system/info` als `kind`. Ohne hinterlegte Variante heißt es
  `lgal-meter-xxxx`.
- **Start:** Die Schritte sind die aller LGAL-Geräte (`lgal/start.h` im Core), `main/main.cpp` setzt die des Meters
  dazwischen. Ein Teil, das nicht startet, fehlt nur, und das Meter misst ohne es weiter: LAN oder WLAN, Uhrenmodul,
  Webserver.
- **Notbetrieb:** Ein Gerät, das immer wieder abstürzt, misst kaum noch. Nach drei Abstürzen in Folge, jeweils weniger
  als 10 Minuten nach dem Start, startet das Meter ohne Netzwerk und alles, was daran hängt (LAN, WLAN, Webserver, MQTT,
  Updates), und misst weiter. Nach einer Stunde startet es mit Netzwerk neu, sofort, wenn der Taster 3 s gehalten wird
  oder der Strom weg war. Stürzt es ohne Netzwerk auch dreimal ab, liegt es nicht daran, und es startet wieder mit
  Netzwerk. Vor der Einrichtung gibt es keinen Notbetrieb, denn die braucht das Netzwerk (`lgal/emergency.h`).
- **Neue Firmware** bleibt nur, wenn das Meter damit erreichbar ist und misst, sonst kommt die vorherige zurück. Ein
  Fühler oder EZO, der nicht antwortet, ist dafür kein Grund. Solange jemand kalibriert, startet kein Update (`409`,
  `calibration_running`), und während eines Updates keine Kalibrierung: Ein Update endet mit einem Neustart.
- **Startseite:** `/` zeigt die Wartungsseite, bis das Meter eine eigene Web-UI hat.
- **Versorgungsspannung:** gemessen an GPIO 6, zu sehen in `GET /api/v1/system/info` (`supply` mit `state` und
  `volts`, daneben die Version der Platine, `board_rev`). Beide Schwellen haben 0,5 V Hysterese.

  | Zustand | Spannung | Bedeutung |
  |---|---|---|
  | `ok` | ab 10 V | |
  | `low` | 7 bis 10 V | Warnung. So tief fällt ein 12-V-Netzteil im normalen Betrieb nie |
  | `missing` | unter 7 V | Nur Strom über USB: Der 5-V-Regler braucht 8 V. Die 3,3-V-Schiene bekommt dann nur noch Strom über die Pins des ESP32, deshalb bleiben LAN, Uhrenmodul und Messung aus. Ist die Einrichtung abgeschlossen, öffnet das Gerät für 30 Minuten das Setup-WLAN, damit es auch ohne LAN erreichbar ist. Kommt die Versorgung zurück, startet es neu |

  Bei einem ESP-Board ohne die Schaltung des Meters gelten 3,3 V an GPIO 6 als vorhandene Versorgung.
- **Statuslicht**, höchste Priorität zuerst:

  | Farbe | Bedeutung |
  |---|---|
  | Rot, schnell blinkend | keine 12–24-V-Versorgung oder der Notbetrieb |
  | Weiß, schnell blinkend | Firmware-Update läuft |
  | Magenta, pulsierend | eine Kalibrierung läuft. Antwortet der EZO nicht, ist das Licht gelb |
  | Weiß, langsam pulsierend | Setup-WLAN an |
  | Gelb, langsam blinkend | Warnung: Versorgung unter 10 V, keine gültige Uhrzeit, Uhrenmodul antwortet nicht, kein Netz oder kein Webserver, ein Fehler der Sonde (7.1) oder der Temperatur (7.5) |
  | Grün | bereit, per LAN oder WLAN verbunden |
  | Weiß aufblendend | Start |

- **Taster SW1**, Aktion beim Loslassen: 3 s gehalten öffnet er das Setup-WLAN für 30 Minuten (Licht weiß), 10 s
  gehalten setzt er das Gerät auf Werkseinstellungen zurück (Licht rot). Beim Einschalten gedrückt =
  ESP-Download-Modus.

## 8. Schnittstellen

### REST (gleiche Anmeldung wie beim Doser)

Lesen (`GET`) darf jeder API-Schlüssel. `PUT` und `POST` brauchen einen mit "Steuern", wie beim Doser; sonst kommt `403`
mit `key_not_allowed`.

`GET /api/v1/meter/state` liefert die aktuellen Messwerte. Ein Wert, der nicht bekannt ist, ist `null`:

```json
{
  "probe": {
    "state": "ok", "kind": "ph", "ph": 8.213, "condition": "good",
    "calibration": {"points": 2, "calibrated_at": 1798470000, "due_at": 1830006000, "due": false},
    "compensation": {"celsius": 25.43, "source": "sensor"}, "firmware": "2.17"
  },
  "temperature": {"state": "ok", "celsius": 25.43, "ohms": 1099.0}
}
```

- `state`: siehe 7.1 und 7.5
- `kind`: wofür der EZO gemacht ist, `ph`, `ec` oder `other`. Bis einer gefunden ist, steht hier `null`, und der Rest
  fehlt. Bei `wrong_ezo` folgt nur noch `firmware`.
- `ph`: Mit einem EZO EC stehen hier stattdessen `us_cm` (Leitfähigkeit in µS/cm) und `psu` (Salinität).
- `condition`: Bewertung der pH-Sonde (7.3), `null` mit einem EZO EC oder ohne Kalibrierung
- `calibration`: wie viele Punkte der EZO hat, wann das war (UTC in Sekunden, `null` wenn nicht bekannt), wann die
  nächste Kalibrierung fällig ist (`due_at`, `null` ohne Erinnerung, 7.3) und ob es schon so weit ist (`due`)
- `compensation`: die Temperatur, mit der der EZO rechnet, und ihre Herkunft `source`: `sensor`, `last` oder `fixed`
  (5.3)
- `firmware`: Version des EZO
- `ohms`: Widerstand des PT-1000. Er steht auch bei `implausible` da, um die Ursache zu finden.

`GET /api/v1/meter/probe` liefert, was hinter der Bewertung steckt, und die letzten Kalibrierungen, die neueste zuerst:

```json
{
  "slope": {"acid": null, "base": 92.1, "offset_mv": -9.4}, "k": null,
  "calibrations": [
    {
      "calibrated_at": 1798470000, "kind": "ph",
      "steps": [{"point": "mid", "value": 7.00}, {"point": "high", "value": 10.00}],
      "slope": {"acid": null, "base": 92.1, "offset_mv": -9.4}, "condition": "good"
    }
  ]
}
```

- `slope`: Steilheit der pH-Sonde in % der idealen, unter (`acid`) und über pH 7 (`base`). `null` bei einer Seite, die
  nicht kalibriert wurde. `offset_mv` ist vor Firmware 2.13 des EZO `null`.
- `k`: Zellkonstante der Leitfähigkeitssonde, nur mit einem EZO EC
- `steps`: wie weiter unten bei `/api/v1/meter/cal`

`GET /api/v1/meter/config` liefert die Einstellungen. `PUT` ändert die, die in der Anfrage stehen, und gibt alle zurück:

```json
{"temperature_source": "sensor", "fixed_celsius": 25.00, "remind_months": 12}
```

- `temperature_source`: woher der EZO die Temperatur des Wassers bekommt, `sensor` (PT-1000) oder `fixed` (5.3). Ein
  LGAL Meter Temp benutzt immer den Fühler.
- `fixed_celsius`: 0 bis 50 °C
- `remind_months`: nach so vielen Monaten ist die Kalibrierung einer pH-Sonde wieder fällig (`due`), 1 bis 24, 0 = nie

`GET /api/v1/meter/cal` zeigt, wie weit eine Kalibrierung (7.2) ist. Läuft keine, sind nur `state` und `failure` da:

```json
{
  "state": "waiting", "failure": null, "kind": "ph", "can_restore": true,
  "steps": [
    {"point": "mid", "value": 7.00, "stored": true},
    {"point": "high", "value": 10.00, "stored": false}
  ],
  "step": 1, "expected": 10.00, "reading": 9.713, "steady": 60, "fits": true,
  "solution": {"celsius": 21.50, "source": "sensor"}
}
```

- `state`:

  | Zustand | Bedeutung |
  |---|---|
  | `idle` | es läuft keine |
  | `preparing` | die alte Kalibrierung wird ausgelesen, einige Sekunden |
  | `waiting` | wartet auf die Sonde in der Lösung von `step`, dann auf `store` |
  | `storing` | der EZO übernimmt den Punkt, einige Sekunden |
  | `done` | alle Punkte sind gespeichert, die Sonde kommt zurück ins Wasser |
  | `restoring` | abgebrochen, der EZO bekommt seine alte Kalibrierung zurück. Antwortet er nicht, wird auf ihn gewartet |
  | `clearing` | die Kalibrierung wird gelöscht |

- `failure`: was beim letzten Punkt schiefging (`not_stored`), oder warum die letzte Kalibrierung nicht fertig wurde:
  `forgotten` (30 Minuten lang hat niemand weitergemacht), `interrupted` (Neustart mittendrin), `not_restored` (die alte
  ist verloren), `not_cleared`. Sonst `null`.
- `can_restore`: `false`, wenn der EZO seine alte Kalibrierung nicht zurückbekommen kann
- `steps`: die Punkte in ihrer Reihenfolge, jeder mit dem Wert seiner Lösung. `step` ist der Index des aktuellen.
  - pH: `mid` (pH 7), `low` (darunter) und `high` (darüber)
  - Leitfähigkeit in µS/cm bei 25 °C: `dry` (sein Wert ist `null`), dann `single` oder `low` und `high`
- `expected`: was die aktuelle Lösung bei ihrer Temperatur hat
- `reading`: was der EZO darin anzeigt
- `steady`: 0 bis 100 %. Bei 100 steht der Messwert, und der Punkt kann gespeichert werden.
- `fits`: `false`, wenn das nicht die Lösung des aktuellen Punkts sein kann
- `solution`: ihre Temperatur und woher die kommt, `sensor` (Fühler) oder `typed` (eingegeben)

`POST /api/v1/meter/cal` macht damit weiter. Die Antwort ist dieselbe wie bei `GET`, der EZO arbeitet erst danach:

| Anfrage | |
|---|---|
| `{"action": "start", "water": "sea"}` | startet mit den Punkten für Meerwasser (`sea`, Vorgabe) oder Süßwasser (`fresh`), oder mit denen in `"points": ["mid", "low", "high"]`. `"k": 10` bei einem EZO EC: Zellkonstante einer anderen Sonde, 0,1 bis 10 |
| `{"action": "set", "value": 10.06, "celsius": 20}` | Wert und Temperatur der aktuellen Lösung, eins davon reicht. `"celsius": null` geht zurück zum Fühler |
| `{"action": "store"}` | speichert den aktuellen Punkt. `value` und `celsius` sind auch hier möglich. `"force": true` wartet nicht, bis der Messwert steht |
| `{"action": "finish"}` | die Sonde ist wieder im Wasser |
| `{"action": "cancel"}` | bricht ab |
| `{"action": "clear"}` | löscht die Kalibrierung des EZO |

Was nicht geht, wird abgelehnt, mit `400` und `invalid_param` (die Meldung ist der Name des Felds) oder mit `409`:

| Code | |
|---|---|
| `no_ezo` | es gibt keinen EZO, der sich kalibrieren lässt |
| `calibration_running`, `no_calibration` | `start` oder `clear`, während eine läuft, und alles andere, während keine läuft |
| `busy` | der EZO arbeitet noch an der letzten Anfrage |
| `ota_in_progress` | `start` oder `clear`, während ein Firmware-Update läuft |
| `points_missing`, `all_stored` | `finish`, bevor der letzte Punkt gespeichert ist, und `store` danach |
| `no_temperature` | es gibt keinen Fühler, `celsius` ist nötig |
| `not_steady` | der Messwert wandert noch |
| `wrong_solution` | der Messwert passt nicht zum Wert der Lösung |

Geplant:

| Methode | Pfad | Inhalt |
|---|---|---|
| GET | `/api/v1/meter/history` | Verlauf |
| GET/PUT | `/api/v1/meter/config` | weitere Einstellungen: Messtakt, Grenzen |
| POST | `/api/v1/meter/temp/cal` | Abgleich der Temperatur (Offset, optional Steigung) |

### WebSocket `/api/v1/ws`

Er kommt aus dem Core und liefert bisher nur die Uhrzeit. Geplant: Live-Werte und Fortschritt des
Kalibrier-Assistenten.

### MQTT / Home Assistant

Steht in den Einstellungen ein Broker (`PUT /api/v1/mqtt`, später in der Web-UI), meldet sich das Meter in Home
Assistant an. Diese Entitäten bringt es selbst mit:

| Entität | Gerät | |
|---|---|---|
| pH | LGAL Meter pH | |
| Leitfähigkeit, Salinität | LGAL Meter EC | in µS/cm und PSU |
| Temperatur | alle | nicht bei einer festen Temperatur (5.3) |
| Zustand der Sonde | LGAL Meter pH | `good`, `aging`, `worn` oder `doubtful` (7.3) |
| Letzte Kalibrierung | pH und EC | |
| Nächste Kalibrierung | LGAL Meter pH | nicht ohne Erinnerung (`remind_months`) |

- Was jedes LGAL-Gerät hat, kommt aus dem Core (`lgal/ha.h`): Alarm, Warnung, Versorgungsspannung und das Update der
  Firmware.
- Ein Messwert wird alle 30 s gesendet, denn er bewegt sich ständig ein wenig, und Home Assistant speichert jede
  Änderung. Ein neuer Zustand wird sofort gesendet.
- Solange es keinen Wert gibt, zum Beispiel beim Kalibrieren, ist die Entität unbekannt.
- Ein Gerät ohne hinterlegte Variante (6.9) hat die Entitäten des EZO, den es findet.

Die Topics liegen unter `lg-aquatic-life/meter/lgal-meter-ph-xxxx`, wenn in den Einstellungen kein anderes Basis-Topic
steht. Was nicht bekannt ist, ist `null`:

| Topic | Inhalt |
|---|---|
| `<base>/probe/state` | `{"state": "ok", "ph": 8.213, "condition": "good", "calibrated_at": "2026-12-28T15:00:00+00:00", "due_at": "2027-12-28T15:00:00+00:00"}`, mit einem EZO EC `us_cm` und `psu` statt `ph` |
| `<base>/temperature/state` | `{"state": "ok", "celsius": 25.43}` |
| `<base>/status` | `online` oder `offline` |
| `<base>/state` | `{"critical": false, "warning": true, "conditions": ["probe_no_ezo"], "supply_v": 23.9}` |
| `<base>/update` | installierte und neueste Version, Fortschritt eines Updates |
| `<base>/update/set` | `install` startet das Update, wenn das Steuern über MQTT in den Einstellungen erlaubt ist |

`critical` und `warning` sind das, was auch das Statuslicht zeigt (7.7). Nur ein fehlendes Netzwerk zeigt das Licht
allein. `conditions` sagt, warum:

| Grund | Bedeutung |
|---|---|
| `supply_missing` | keine 12–24-V-Versorgung. Bisher der einzige Alarm, alle anderen sind Warnungen |
| `supply_low` | Versorgung unter 10 V |
| `rtc_fault`, `time_invalid` | das Uhrenmodul antwortet nicht, es gibt keine gültige Uhrzeit |
| `probe_uncalibrated`, `probe_implausible`, `probe_wrong_ezo`, `probe_no_ezo` | Zustand der Sonde (7.1) |
| `temperature_no_sensor`, `temperature_implausible`, `temperature_no_converter` | Zustand der Temperatur (7.5) |

Geplant: In `lgal_ha` kommt ein eigenes Gerätemodul dazu, neben `doser.py` und `doser_entities.py`.

## 9. Web-UI (geplant)

- **Startseite:** großer pH-Wert, Temperatur, Zustand, Kurve der letzten 24 h.
- **Kalibrieren:** Assistent aus 7.2.
- **Sonde:** Steilheit, Historie, Erinnerung.
- **Einstellungen:** Temperaturquelle, Temperatur-Abgleich, Grenzen, Messtakt, Helligkeit und
  Nachtzeiten der Anzeige.
- Netzwerk, Update und System kommen aus `lgal_core`.

## 10. Gemeinsame Basis: `lgal-core`

[lgal-core](https://github.com/ssiergl/lgal-core) ist ein eigenes Repo und wie beim Doser als Git-Submodul
`components/lgal_core` eingebunden, ebenso `brand/` ([lgal-brand](https://github.com/ssiergl/lgal-brand)).

**Was wohin gehört (entschieden):**

| Ort | Was | Beispiele |
|---|---|---|
| Core | was jedes Gerät braucht, egal was es tut | Start mit Notbetrieb, Netz, Webserver, Updates, MQTT, Uhrenmodul, Zeitzonen, Versorgungsspannung, Licht, Taster, Pins der Basis (6.1), Rahmen der Web-UI mit Gestaltung, Sprachen und Einstellungen, Tools, Einstellungen fürs Bauen, Schritte der CI und des Release |
| Core, zuschaltbar | was nur manche Geräte haben, dann aber gleich. In einem eigenen Ordner im Core; ein Gerät schaltet es mit einer Zeile in seiner `CMakeLists.txt` ein, bei den anderen wird es gar nicht erst gebaut | bisher nur geplant: Anzeige mit Helligkeit, Front-Tastern und Grundbildern |
| Gerät | was das Gerät ausmacht. Nicht im Core, auch nicht zuschaltbar | EZO, PT-1000, Messen, Kalibrieren, Grenzwerte, Verlauf, Bilder mit Messwerten; beim Doser Pumpen, Dosieren und Zeitpläne |

Jedes Gerät nutzt alles, was der Core hat, also auch MQTT mit Home Assistant. Nur bei den zuschaltbaren Teilen hat es
die Wahl. Im Meter fehlt die Web-UI (9) noch.

In den Core kommt ein Teil erst, wenn ein Gerät ihn dort wirklich braucht. Später vielleicht: eine KiCad-Bibliothek der
Basis.

## 11. Zusammenspiel mit dem Doser (später)

- Der Doser kann den pH-Wert als Bedingung nutzen, z. B. Kalkwasser oder Karbonathärte-Dosis
  aussetzen über einer Grenze.
- Die Bedingung prüft der Doser. Fehlt der Wert oder ist er ungültig, gilt eine einstellbare
  Regel (dosieren und warnen oder aussetzen).
- Das Meter bleibt ein reines Messgerät und steuert nichts selbst.

## 12. Projektstruktur und Bauen

```
lgal_meter/
├─ CMakeLists.txt         Standard-Board; den Rest macht der Core (cmake/device.cmake dort)
├─ boards/                Modellname und Pin-Header je Board-ID, z. B. m1v1
├─ variants/              Konfiguration je Modulvariante (Flash-Größe)
├─ partitions*.csv        Partitionstabelle je Flash-Größe (nur per USB änderbar)
├─ components/
│  ├─ lgal_core/          Submodul lgal-core
│  ├─ meter_hal/          Pins je Board, Treiber: ADS1115, PT-1000, EZO
│  ├─ meter_app/          pH, Leitfähigkeit, Temperatur, Kalibrieren, Einstellungen, Alarme, REST, MQTT; geplant: Grenzwerte, Verlauf
│  ├─ meter_display/      geplant: Bilder der Anzeige mit Messwerten
│  └─ webui/              Texte des Meters für die Seiten des Core; geplant: eigene Seiten
├─ brand/                 Submodul lgal-brand: Logo und gemeinsames Web-Design
├─ main/                  Start der Firmware: die Schritte des Core, dazwischen die des Meters
├─ tools/                 Provisionieren, Update-Upload, Release-Build: starten die Tools des Core
├─ hardware/              KiCad, Gehäuse
├─ .github/workflows/     CI und Release: setzen die Schritte des Core zusammen
├─ tests/                 host/ (Tests ohne Gerät, Chips und EZO werden simuliert), fuzz/, lint/ (cppcheck)
└─ docs/
```

Framework: **ESP-IDF v6.1.1**, C++, FreeRTOS. Wie man es installiert, steht in der
[technischen Dokumentation des Dosers](https://github.com/ssiergl/lgal-doser/blob/main/docs/de/technik.md#toolchain).

Dieses Repository mit seinen zwei Submodulen (in einem vorhandenen Checkout: `git submodule update --init`):

```bash
git clone --recursive https://github.com/ssiergl/lgal-meter.git
```

Bauen, in einer Shell mit der ESP-IDF-Umgebung (`source ~/esp/esp-idf-v6.1.1/export.sh`):

```bash
idf.py build
```

Die Einstellungen von ESP-IDF kommen aus drei Dateien, was später kommt, gilt: die aller LGAL-Geräte
(`components/lgal_core/sdkconfig.defaults`), die des Meters (`sdkconfig.defaults`) und die der Modulvariante.
`components/lgal_core/cmake/device.cmake` fügt sie zusammen. Nach Änderungen daran muss `sdkconfig` neu erzeugt werden
(`rm sdkconfig && idf.py build`).

- **Board:** `idf.py -DBOARD=m1v1 build`, `m1v1` ist auch die Vorgabe. Die ID liest sich so: m = Meter, erstes Board,
  v = Platinenversion. Ein Board besteht aus `boards/<id>.cmake` (Modellname, Pin-Header) und
  `components/meter_hal/include/meter/boards/<id>.h` (Pins, Schwellen der Versorgung). `meter/pins.h` nennt die Namen,
  die ein Board-Header braucht, und lehnt einen GPIO ab, der doppelt vergeben ist oder dem Modul gehört. Jedes Image
  trägt seine Board-ID, ein Gerät nimmt nur Updates für sein eigenes Board an.
- **Modulvariante:** Sie unterscheiden sich nur in der Flash-Größe und damit in der Partitionstabelle. Eine andere
  Variante baut in ein eigenes Verzeichnis: `idf.py -B build-N8R8 -DVARIANT=N8R8 build`.

  | Variante | Flash | Partitionstabelle | App-Slots | Speicher (Verlauf) |
  |---|---|---|---|---|
  | `N16R8` (Vorgabe) | 16 MB | `partitions.csv` | 2 × 5 MB | 5,75 MB |
  | `N8R8` | 8 MB | `partitions_8mb.csv` | 2 × 3 MB | 1,75 MB |

- **Erste Inbetriebnahme:** per USB flashen, dann dem Gerät mit `tools/provision.py --kind` sein Geheimnis und seine
  Variante (6.9) geben, siehe [Nachbau-Anleitung](nachbau.md#5-firmware-aufspielen-und-provisionieren).
  `--board-rev 1.1` speichert zusätzlich die Version der Platine (ohne Angabe 1.0). `tools/ap_password.py` berechnet die
  Werte des Typenschilds aus der MAC-Adresse neu.
- **Update über das Netz:** `python3 tools/ota_upload.py lgal-meter-ph-xxxx.local --key` fragt nach einem API-Schlüssel,
  der alles darf (`--password`: nach dem Admin-Passwort), und spielt den letzten Build aus dem Ordner `build/` ein; ein
  anderes Image: `--bin`.
- **Release:** `tools/release.sh` baut jedes Board in jeder Variante nach `dist/`: das Image für Updates
  (`lgal_meter-<version>-<board>-<variante>.bin`), eines mit Bootloader und Partitionstabelle für den ersten USB-Flash
  (`…-full.bin`), die SBOM jedes Builds und das Update-Manifest `manifest.json`. Auf GitHub macht das
  `.github/workflows/release.yml` für einen Tag `v<version>`, der zu `version.txt` passt, und veröffentlicht nur, wenn
  die ganze CI bestanden ist. Scheitert nur das Veröffentlichen, macht "Re-run failed jobs" dort weiter, wo es stehen
  blieb. Tags mit Vorabversion (`v0.1.0-rc.1`) gehen in den Beta-Kanal. Es läuft wie beim
  [Doser](https://github.com/ssiergl/lgal-doser/blob/main/docs/de/technik.md#release).
- **Lizenzen fremder Software:** `tools/third_party_notices.py` schreibt
  [THIRD-PARTY-NOTICES.txt](../../THIRD-PARTY-NOTICES.txt) aus den Lizenzdateien von ESP-IDF und den Komponenten. Nach
  einem Update von ESP-IDF oder einer Komponente ausführen; bei einer Komponente, deren Lizenz es nicht kennt, bricht es ab.
- **Prüfungen**, auch in der CI: `tests/host/run.sh` (Host-Tests, brauchen nur einen C++-Compiler; mit `SAN=1` unter
  AddressSanitizer und UndefinedBehaviorSanitizer), `tests/fuzz/run.sh [Runden] [Startwert]` (Fuzzer der Parser, die
  Eingaben von außerhalb des Geräts sehen), `tests/lint/cppcheck.sh` (statische Analyse, braucht cppcheck) und
  `python3 components/lgal_core/tools/check_image_size.py <Build-Verzeichnis>` (das Image füllt höchstens 85 % seines
  OTA-Slots). Der Core prüft seine eigenen Teile in seinem Repository. Die CI läuft in Debian-Containern; ihre Schritte
  und die des Release sind Bausteine, die der Core für alle LGAL-Geräte hat (`components/lgal_core/.github/actions/`).

## 13. Meilensteine

| Phase | Inhalt | Ergebnis |
|---|---|---|
| **0 – Erste Platine** | Schaltplan und Layout `m1v1` mit Basis, EZO-Kanal und Temperatur-Kanal, von Hand gelötet. Parallel: EZO-Treiber am Devkit mit einem Carrier Board | bestückte Platine, EZO-Treiber läuft |
| **1 – `lgal-core`** | erledigt, siehe 10 | Core als eigenes Repo |
| **2 – Inbetriebnahme** | Basis zuerst, dann der EZO-Kanal: isolierte Spannung messen, Trennung prüfen (kein Durchgang zwischen GND und GND_ISO, auch nicht mit gestecktem PT-1000), dann EZO stecken. Temperatur erst mit Festwiderständen, dann mit dem PT-1000 gegen ein Referenzthermometer. Messung im Becken mit Laborsonde, dann Industriesonde, mit laufenden Pumpen und Heizstab | Rauschen, Stabilität, Kalibrierung und Temperatur-Abgleich geprüft |
| **3 – Firmware** | Messung, Kalibrier-Assistent, REST, MQTT, Web-UI, Anzeige | Messen und Kalibrieren über Web-UI und Anzeige, Werte und Alarme in Home Assistant über MQTT |
| **4 – Home Assistant** | Gerätemodul in `lgal_ha` | das Meter in der Integration |
| **5 – Gehäuse und Platinenrevision** | Korrekturen aus Phase 2 in einer neuen Platinenversion | fertiges Gerät |
| **6 – Dauertest** | Wochen im Betrieb, Vergleich mit einer Referenzmessung, Netzwerk- und Stromausfälle | Freigabe |

## 14. Offene Entscheidungen

1. **Einbauort der Industriesonde:** Technikbecken, Rohrleitung (mit Tiefpunkt) oder Ablauf eines
   Kalkreaktors?

## Lizenz

GPL-3.0-or-later, siehe [LICENSE](../../LICENSE); Hardware CC BY-NC-SA 4.0, siehe
[LICENSE-hardware.md](../../LICENSE-hardware.md).
