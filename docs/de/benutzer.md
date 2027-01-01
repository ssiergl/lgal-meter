<!-- SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# LGAL Meter – Bedienungsanleitung

*[English](../user-guide.md) · Deutsch*

Diese Anleitung erklärt, wie man das Meter einrichtet, seine Sonde kalibriert und es im Alltag am
Aquarium benutzt. Wie das Gerät gebaut wird, steht in der [Nachbau-Anleitung](nachbau.md), technische
Details (API, MQTT-Topics, Interna) in der [technischen Dokumentation](technik.md).

Sie gilt für alle drei Geräte: **LGAL Meter pH**, **LGAL Meter EC** (Salinität und Leitfähigkeit) und
**LGAL Meter Temp** (nur Temperatur). Betrifft etwas nur eines davon, steht es dabei.

> **Stand (12/2026):** Die Firmware lief noch auf keinem fertigen Gerät. Die Bilder stammen aus einer
> Simulation am Computer.

> **Falsche Messwerte können Tieren schaden**, wenn man danach handelt. Bitte vor dem ersten Einsatz den
> Abschnitt [Sicherheit](#1-sicherheit) lesen.

## Inhalt

1. [Sicherheit](#1-sicherheit)
2. [Aufstellen und anschließen](#2-aufstellen-und-anschließen)
3. [Ersteinrichtung](#3-ersteinrichtung)
4. [Anmelden](#4-anmelden)
5. [Die Weboberfläche](#5-die-weboberfläche)
6. [Das Display](#6-das-display)
7. [Kalibrieren](#7-kalibrieren)
8. [Die Sonde pflegen](#8-die-sonde-pflegen)
9. [Grenzwerte und Verlauf](#9-grenzwerte-und-verlauf)
10. [Einstellungen](#10-einstellungen)
11. [Updates und Wartung](#11-updates-und-wartung)
12. [Setup-Taster und Status-LED](#12-setup-taster-und-status-led)
13. [Wenn etwas nicht geht](#13-wenn-etwas-nicht-geht)

---

## 1. Sicherheit

- **Erst kalibrieren:** Eine neue Sonde zeigt sofort einen Wert, aber er stimmt erst nach dem
  [Kalibrieren](#7-kalibrieren).
- **Vergleichen:** Die Werte ab und zu mit einer unabhängigen Messung prüfen. Nie einen einzelnen
  Messwert allein über das Dosieren entscheiden lassen.
- **Strom und Wasser:** Gerät und Netzteil spritzwassergeschützt und oberhalb des Beckens anbringen,
  Kabel mit Tropfschlaufe verlegen, Netzteil an einer Steckdose mit Fehlerstrom-Schutzschalter (FI)
  betreiben. Nur ein geprüftes Netzteil mit 12–24 V Gleichspannung und Schutzkleinspannung (SELV)
  verwenden.
- **Kalibrierlösungen** gehören weder ins Becken noch in Kinderhände. Benutzte Lösung weggießen, nie
  zurück in die Flasche.

## 2. Aufstellen und anschließen

1. Vor der Montage aufschreiben, was auf dem **Typenschild** an der Rückseite steht: der Name des
   Setup-WLANs und das **Geräte-Passwort**. Beides wird für die Einrichtung und für den Notfall
   gebraucht – Typenschild nicht entfernen.
2. Gerät oberhalb des Wasserspiegels auf eine Hutschiene setzen. Alle Buchsen sind an der Unterseite,
   Stecker und Kabel brauchen darunter etwa 60 mm Platz.
3. Die Sonde an **PROBE** anschrauben und den Temperaturfühler (PT-1000) an **TEMP**. Beide Buchsen
   sind gleich, deshalb auf die Beschriftung achten. Eine Sonde mit BNC-Stecker braucht einen Adapter
   von BNC auf SMA.
4. Sonde und Temperaturfühler in dasselbe Wasser hängen, dorthin, wo es strömt, zum Beispiel ins
   Technikbecken. **Eine pH-Sonde darf nie trockenfallen**, auch nicht, wenn die Rückförderpumpe aus
   ist. An einer Leitfähigkeitssonde dürfen keine Luftblasen sitzen.
5. LAN-Kabel einstecken (empfohlen). WLAN geht auch, wird aber erst bei der Einrichtung festgelegt.
6. Zuletzt das Netzteil anschließen. Die LED blendet weiß auf und zeigt dann, was das Gerät tut
   (siehe [Status-LED](#12-setup-taster-und-status-led)). Nach etwa 3 Sekunden ist das Display an.

Ein LGAL Meter Temp hat nur den Temperaturfühler.

## 3. Ersteinrichtung

Ein neues Gerät öffnet dafür ein eigenes WLAN, das Setup-WLAN (LED weiß, langsam pulsierend). Das Display zeigt
seinen Namen und die Adresse der Einrichtung, bis alles eingerichtet ist.

1. Mit Handy oder Laptop das WLAN **`LG-Aquatic-Life-Setup-XXXX`** wählen und das Geräte-Passwort vom
   Typenschild eingeben.
2. Meist öffnet sich die Einrichtung von selbst. Sonst im Browser `http://192.168.4.1/` aufrufen.
3. Der Assistent führt durch fünf Schritte:
   - **Sprache** (Deutsch, Englisch, Französisch, Spanisch, Italienisch, Niederländisch, Polnisch,
     Türkisch oder Chinesisch),
   - **eigenes Admin-Passwort** (8–64 Zeichen): einmal das Geräte-Passwort vom Typenschild eingeben,
     dann ein eigenes Passwort wählen – ab jetzt meldet nur noch dieses an,
   - einmal mit dem neuen Passwort **anmelden** (Benutzer „admin“); dein Browser kann es sich dabei
     merken. Danach geht es weiter mit
   - **Netzwerk:** LAN-Status prüfen oder ein WLAN suchen, testen und speichern,
   - **Zeitzone** und Zeitserver, bei Bedarf die Uhrzeit vom Browser übernehmen,
   - **Abschluss.**

   Brichst du zwischendurch ab, kommst du nach dem Anmelden wieder in die Einrichtung.
4. Nach dem Abschluss zeigt die Seite die neue Adresse des Geräts, z. B.
   `http://lgal-meter-ph-xxxx.local/` (bei den anderen beiden mit `ec` oder `temp`), und die
   IP-Adresse. 20 Sekunden später schaltet sich das Setup-WLAN ab. Handy oder Laptop wieder mit dem
   Heimnetz verbinden und die neue Adresse öffnen.

Die Einrichtung Schritt für Schritt:

<table>
<tr>
<td align="center" width="33%"><img src="../images/de/setup-1-language.png" width="260" alt="Einrichtung Schritt 1: Sprache wählen"><br>1. Sprache</td>
<td align="center" width="33%"><img src="../images/de/setup-2-password.png" width="260" alt="Einrichtung Schritt 2: Geräte-Passwort vom Typenschild und eigenes Admin-Passwort"><br>2. Eigenes Passwort</td>
<td align="center" width="33%"><img src="../images/de/setup-3-network.png" width="260" alt="Einrichtung Schritt 3: das LAN ist verbunden"><br>3. Netzwerk (LAN)</td>
</tr>
<tr>
<td align="center" width="33%"><img src="../images/de/setup-3-wifi.png" width="260" alt="Einrichtung Schritt 3: gefundene WLANs nach der Suche"><br>3. Netzwerk (WLAN)</td>
<td align="center" width="33%"><img src="../images/de/setup-4-time.png" width="260" alt="Einrichtung Schritt 4: Zeitzone und Zeitserver"><br>4. Zeitzone</td>
<td align="center" width="33%"><img src="../images/de/setup-5-finish.png" width="260" alt="Einrichtung Schritt 5: Zusammenfassung vor dem Abschluss"><br>5. Abschluss</td>
</tr>
</table>

Danach bleiben zwei Dinge zu tun:

- **Die Sonde [kalibrieren](#7-kalibrieren).** Bis dahin blinkt die LED gelb.
- **Ohne Temperaturfühler** die Temperatur des Wassers eintragen: Seite **Sonde** → Karte
  [Einstellungen](#einstellungen-der-sonde).

Tipp: Die Adresse als Lesezeichen speichern oder auf den Home-Bildschirm des Handys legen (dort
erscheint sie mit dem Tropfen-Icon). Funktioniert `….local` nicht (manche Android-Geräte), die
IP-Adresse verwenden; sie steht auch in der Geräteliste des Routers.

## 4. Anmelden

<p align="center"><img src="../images/de/sign-in.png" width="260" alt="Anmeldeseite am Handy"></p>

- Angemeldet wird als Benutzer **admin** mit dem eigenen **Admin-Passwort**. Der Browser bleibt
  angemeldet, solange er mindestens einmal pro Woche benutzt und nicht geschlossen wird (höchstens
  30 Tage). Nach einem Neustart oder Update des Geräts muss man sich neu anmelden.
- Mit **Angemeldet bleiben** bleibt der Browser 90 Tage nach dem letzten Besuch angemeldet, auch
  wenn er geschlossen wird und nach einem Neustart oder Update. Nur auf eigenen Geräten anhaken.
- **Überall abmelden** (Einstellungen → Anmeldung) meldet jeden Browser ab, zum Beispiel nach dem
  Verlust eines Handys. Apps und Home Assistant mit API-Schlüssel bleiben verbunden.
- Nach fünf falschen Versuchen wartet das Gerät vor jedem weiteren Versuch, erst kurz, dann
  immer länger (bis 5 Minuten).
- **Passwort vergessen:** siehe [Wenn etwas nicht geht](#13-wenn-etwas-nicht-geht).
- Passwort ändern, Abmelden und Überall abmelden: Einstellungen → Anmeldung.

<p align="center"><img src="../images/de/account.png" width="380" alt="Karte Anmeldung in den Einstellungen: Passwort ändern, abmelden, überall abmelden"></p>

## 5. Die Weboberfläche

Oben rechts wählt man die Ansicht:

- **Einfach** zeigt alles, was man im Alltag braucht.
- **Profi** zeigt zusätzlich die Einzelheiten zu Messwerten und Sonde, mehr Auswahl beim Kalibrieren, die Ereignisse
  und den Export des Verlaufs, Netzwerk- und MQTT-Einstellungen, API-Schlüssel und das Log.

Was in Profi eingestellt ist, bleibt in Einfach aktiv. Die Ansicht wird pro Browser gemerkt.

Die Seiten:

| Seite | Inhalt |
|---|---|
| **Sonde** | die Messwerte, wie es der Sonde geht und wann sie wieder fällig ist, ihre Grenzwerte und ihre Einstellungen; hier beginnt das Kalibrieren |
| **Verlauf** | die Messwerte der letzten 90 Tage als Diagramme; in Profi auch die Ereignisse |
| **Einstellungen** | alles, was zum Gerät gehört: Name, Uhrzeit, Status-LED, Display, Netzwerk, MQTT, Anmeldung, Darstellung; von hier geht es zur **Wartung** |

![Seite der Sonde mit pH, Temperatur und dem Zustand der Sonde](../images/de/probe-dark.png)

- **pH** oder **Salinität** mit der Leitfähigkeit darunter. Im Süßwasser steht dort nur die Leitfähigkeit.
- **Temperatur** des Wassers. Die Karte fehlt, wenn eine feste Temperatur eingestellt ist.
- **Die Kurven** zeigen die letzten 24 Stunden. Ein Klick darauf führt zum [Verlauf](#9-grenzwerte-und-verlauf).
- **Zustand:** die Bewertung der Sonde, der Tag der letzten Kalibrierung und wann die nächste fällig ist.
- **[Grenzwerte](#grenzwerte)** und **[Einstellungen](#einstellungen-der-sonde):** was du für die Sonde einstellst.
- Bei jedem Messwert steht, wie es um ihn steht. Stimmt etwas nicht, ist das gelb, und darunter steht, was zu tun ist,
  siehe auch [Wenn etwas nicht geht](#13-wenn-etwas-nicht-geht). Rot ist es, wenn er jenseits eines
  [Grenzwerts](#9-grenzwerte-und-verlauf) liegt.

Die Messwerte sind Mittelwerte, damit einzelne Ausreißer nicht zu sehen sind. Eine Änderung ist nach etwa
15 Sekunden ganz angekommen.

## 6. Das Display

<p align="center"><img src="../images/de/display-front.png" width="420" alt="Front des Geräts: das Display mit pH, Temperatur und der Kurve der letzten 24 Stunden, darunter zwei Taster, ganz unten die Status-LED"></p>

Jeder der beiden Taster macht das, was das Display über ihm zeigt.

- **Messwerte:** der Wert in groß, die Temperatur, die Kurve der letzten 24 Stunden. Oben steht, ob alles in Ordnung
  ist. **Ansicht** schaltet weiter zur Temperatur, zur Leitfähigkeit und zum Zustand der Sonde.
- **Menü:** Kalibrieren, Meldungen, Setup-WLAN und Information (Name, Adresse, Firmware). **Weiter** geht zum nächsten
  Eintrag, **OK** öffnet ihn. **OK halten** heißt: den Taster 3 Sekunden lang halten, damit es nicht aus Versehen
  passiert.
- **Alarm:** Das Display wird rot und zeigt den Wert und seinen Grenzwert. Mit **OK** kommen die Messwerte zurück, die
  Meldung bleibt oben stehen, bis der Wert wieder stimmt.
- **Helligkeit:** Es ist gedimmt, so hält es länger. Ein Druck auf einen Taster macht es für eine Minute hell, ein
  Alarm, bis jemand OK drückt. Helligkeit und Nachtmodus stehen in den [Einstellungen](#display). Ist das Display nachts
  aus, schaltet der erste Druck es nur ein.
- Nach 2 Minuten ohne Tastendruck kommen die Messwerte zurück.
- **Hängt das Display,** beide Taster 5 Sekunden halten: Es startet neu, gemessen wird dabei weiter.

<table>
<tr>
<td align="center" width="50%"><img src="../images/de/display-probe.png" width="360" alt="Display: Zustand der Sonde"><br>Zustand der Sonde</td>
<td align="center" width="50%"><img src="../images/de/display-menu.png" width="360" alt="Display: Menü"><br>Menü</td>
</tr>
<tr>
<td align="center" width="50%"><img src="../images/de/display-calibrate.png" width="360" alt="Display: ein Schritt einer Kalibrierung"><br>Kalibrieren</td>
<td align="center" width="50%"><img src="../images/de/display-alarm.png" width="360" alt="Display: Alarm, das Wasser ist zu warm"><br>Alarm</td>
</tr>
</table>

## 7. Kalibrieren

In diesem Abschnitt geht es um die Sonde. Ein LGAL Meter Temp braucht nur [7.5](#75-temperatur-abgleichen).

**Wie oft:** eine pH-Sonde vor dem ersten Einsatz und danach mindestens einmal im Jahr. Das Gerät erinnert nach
12 Monaten daran (einstellbar, siehe [Einstellungen der Sonde](#einstellungen-der-sonde)). Eine Leitfähigkeitssonde
nutzt sich nicht ab: Einmal reicht, bis die Sonde, ihr Kabel oder der EZO im Gerät gewechselt wird.

**Was man braucht:**

| | Meerwasser | Süßwasser |
|---|---|---|
| LGAL Meter pH | Lösungen mit pH 7 und pH 10 | mit pH 7 und pH 4 |
| LGAL Meter EC | Lösung mit 53 mS/cm | mit 1413 µS/cm |

- **Frische Lösung** in einem sauberen Becher. Die Sonde nie in die Flasche stecken. Eine offene Flasche mit pH 10
  hält nur 1 bis 3 Monate, denn sie nimmt Kohlendioxid aus der Luft auf. Etwas andere Lösungen wie pH 9 gehen auch,
  es zählt der Wert, den man eingibt. Nur ein TRIS-Puffer muss so warm sein, wie es auf seiner Flasche steht.
- **Destilliertes Wasser**, um die Sonde vor jeder Lösung abzuspülen, und ein weiches Papiertuch zum Abtupfen.
- **Der Temperaturfühler** kommt zusammen mit der Sonde in die Lösung. Ohne ihn braucht man ein Thermometer, und der
  Dialog fragt nach der Temperatur der Lösung. Passt der Fühler nicht mit hinein, ihn für die Kalibrierung abstecken.

### 7.1 Schritt für Schritt

Seite **Sonde** → **Kalibrieren**:

1. Das **Wasser** des Beckens wählen. Der Dialog sagt, welche Lösungen gebraucht werden. **Starten**. Bis zum Ende gibt
   es keine Werte aus dem Becken, und die LED pulsiert magenta.
2. Tun, was der Dialog sagt: Sonde abspülen und in die Lösung stellen.
3. Den **Wert auf der Flasche** vergleichen und bei pH die **Temperatur** daneben, 25 oder 20 °C. Ändern, was abweicht.
   Gemeint ist der große Wert, keiner aus der Tabelle: Was die Lösung bei ihrer Temperatur hat, rechnet das Gerät selbst
   aus.
4. Warten, bis dort **„Der Wert steht ruhig.“** steht. Das dauert mindestens 30 Sekunden, mit einer alten Sonde länger.
   Dann **Speichern**.
5. Dasselbe mit der nächsten Lösung.
6. Das Gerät sagt, wie gut die Sonde ist. Sonde abspülen, zurück ins Becken stellen und erst dann **Fertig** drücken.

<p align="center"><img src="../images/de/calibrate-start.png" width="480" alt="Beginn einer Kalibrierung: das Wasser wählen, darunter die Lösungen, die gebraucht werden"></p>

<p align="center"><img src="../images/de/calibrate-point.png" width="480" alt="Ein Schritt: der Messwert in der Lösung, der Balken zeigt, wie ruhig er steht, darunter der Wert auf der Flasche"></p>

<p align="center"><img src="../images/de/calibrate-done.png" width="480" alt="Ende einer Kalibrierung: Die Sonde ist gut"></p>

Gut zu wissen:

- **Weggehen ist kein Problem:** Das Gerät merkt sich, wie weit es ist. Die Seite später oder an einem anderen Gerät
  wieder öffnen und **Fortsetzen** drücken. Macht 30 Minuten lang niemand weiter, bricht das Gerät von selbst ab, und es
  gilt wieder die alte Kalibrierung. Waren schon alle Lösungen gespeichert, gilt die neue.
- **Abbrechen** geht immer, die Sonde bekommt dann ihre alte Kalibrierung zurück. Dasselbe passiert nach einem
  Stromausfall oder Neustart.
- **Eine falsche Lösung wird abgelehnt:** Ein Wert, der nicht passt, wird nicht gespeichert.

### 7.2 Am Gerät

Eine Kalibrierung lässt sich auch am Display starten, ohne Handy oder Computer am Becken: **Menü**, mit **Weiter** die
Lösungen wählen und **OK** 3 Sekunden halten. Das Display führt dann durch dieselben Schritte. Es nimmt die üblichen
Werte der Lösungen, zum Beispiel pH 7,00 und pH 10,00 bei 25 °C, oder bei 20 °C, wenn das beim letzten Mal auf den
Flaschen stand. Steht dort etwas anderes oder gibt es keinen Temperaturfühler, das in der Weboberfläche eingeben: Beide
zeigen dieselbe Kalibrierung, und man kann jederzeit vom einen zum anderen wechseln.

### 7.3 Leitfähigkeit

- Der erste Schritt ist die **trockene Sonde an der Luft**. Sonde trocken tupfen, auch innen, es dürfen keine Tropfen
  zurückbleiben.
- In der Lösung die Sonde etwas schütteln, damit **keine Luftblasen** darin bleiben.
- Den Wert für **25 °C** eingeben, nach dem eine Leitfähigkeitslösung benannt ist.

### 7.4 In der Ansicht Profi

- **Punkte:** eine bis drei Lösungen. Drei bei pH, wenn das Wasser mal über und mal unter pH 7 liegt. Zwei bei
  Leitfähigkeit, wenn der Bereich groß ist; die zweite braucht mindestens die doppelte Leitfähigkeit der ersten.
- **Zellkonstante K** einer Leitfähigkeitssonde: Sie steht auf der Sonde oder in ihrem Datenblatt, meist 1.
- **Steilheit und Versatz** der pH-Sonde am Ende.
- **Kalibrierung löschen**, auf der Seite der Sonde. Danach ist ihr Wert nur ungefähr, bis sie neu kalibriert ist.

### 7.5 Temperatur abgleichen

Ein PT-1000 ist ab Werk genau genug. Soll das Meter genau das zeigen, was dein Referenzthermometer zeigt, Fühler und
Thermometer dicht nebeneinander ins selbe Wasser halten, warten, bis beide ruhig stehen, und den Wert des Thermometers
eingeben: Seite **Sonde** → Karte Temperatur → **Abgleichen**.

<p align="center"><img src="../images/de/adjust.png" width="480" alt="Dialog zum Abgleichen der Temperatur: was das Gerät zeigt und ein Feld für den Wert des Referenzthermometers"></p>

Am besten Wasser nehmen, das so warm ist wie das im Becken. Mehr als 5 °C Unterschied lehnt das Gerät ab, dann stimmt
etwas mit dem Fühler oder dem Thermometer nicht. An derselben Stelle lässt sich der Abgleich löschen.

## 8. Die Sonde pflegen

Nach einer Kalibrierung bewertet das Gerät eine pH-Sonde:

| Bewertung | Bedeutung | Was zu tun ist |
|---|---|---|
| **gut** | misst wie eine neue Sonde | nichts |
| **altert** | misst noch | bald eine neue besorgen |
| **verbraucht** | reagiert kaum noch | reinigen und mit frischen Lösungen neu kalibrieren. Hilft das nicht, ersetzen |
| **zweifelhaft** | das Ergebnis ist besser, als eine Sonde sein kann | eine Lösung war zu alt oder die falsche: mit frischen neu kalibrieren |

Eine Leitfähigkeitssonde wird nicht bewertet.

![Seite der Sonde in der Ansicht Profi: Zustand, Steilheit und die letzten Kalibrierungen](../images/de/probe-pro.png)

- **Ansicht Profi:** Die **Steilheit** sagt, wie stark die Sonde auf pH reagiert, der **Versatz**, wie weit sie bei
  pH 7 danebenliegt. Sinkt die Steilheit von einer Kalibrierung zur nächsten, altert die Sonde. Die letzten
  8 Kalibrierungen stehen in der Liste.
- **Reinigen:** Beläge mit Wasser abspülen, die Glasspitze nicht zerkratzen. Bei Kalk und Algen nach der Anleitung des
  Sondenherstellers vorgehen. Danach kalibrieren.
- **pH-Sonde aufbewahren:** Die Spitze mit Aufbewahrungslösung für pH-Sonden nass halten, nie in destilliertem Wasser
  und nie trocken lagern.
- **Neue Sonde:** anschließen, kalibrieren, fertig.

## 9. Grenzwerte und Verlauf

### Grenzwerte

Seite **Sonde** → Karte **Grenzwerte**: Das Gerät kann seine Werte überwachen, jeden mit einem unteren und einem
oberen Grenzwert. Anfangs gibt es keinen. Ein leeres Feld heißt: kein Grenzwert.

<p align="center"><img src="../images/de/limits.png" width="380" alt="Karte Grenzwerte mit einem unteren und einem oberen Wert für pH und Temperatur"></p>

- Liegt ein Wert eine Minute lang jenseits seines Grenzwerts, ist das ein **Alarm**: Die LED blinkt rot, das Display
  wird rot, die Weboberfläche zeigt es auf der Karte des Werts, und Home Assistant bekommt ihn. Die Minute gibt es,
  damit eine Hand im Becken kein Alarm ist.
- Er endet von selbst, sobald der Wert wieder ein Stück innerhalb des Grenzwerts liegt.
- Während einer Kalibrierung und solange die Sonde nicht kalibriert ist oder keinen brauchbaren Wert liefert, wird
  nichts überwacht. Das zeigt dann die LED selbst (magenta oder gelb).
- Beim LGAL Meter EC wird die Salinität überwacht, im Süßwasser die Leitfähigkeit.

### Verlauf

Die Seite **Verlauf** zeigt die Messwerte der letzten 24 Stunden, 7 oder 30 Tage oder eines beliebigen Zeitraums
innerhalb der letzten 90 Tage.

![Verlauf der letzten 7 Tage: pH und Temperatur, mit den Grenzwerten und einer Kalibrierung](../images/de/history.png)

- Die Linie ist das Mittel, die Fläche darum reicht vom kleinsten bis zum größten Wert. Auf ein Diagramm zeigen oder
  tippen, um die Werte eines Zeitpunkts zu sehen. **Als Tabelle zeigen** listet sie nach Tagen auf, bei einem einzelnen
  Tag nach Stunden.
- Gestrichelte Linie: ein Grenzwert. Violetter Punkt unter der Achse: Die Sonde wurde kalibriert.
- **Ansicht Profi:** die **Ereignisse** – Alarme und Warnungen, Kalibrierungen, geänderte Einstellungen, Starts,
  Updates – und der Export der Messwerte als **CSV-Datei** für eine Tabellenkalkulation.
- Eine Lücke ist dort, wo es keinen verlässlichen Wert gab, zum Beispiel während einer Kalibrierung. Ohne gültige
  Uhrzeit wird gar nichts gespeichert.
- Ein Update behält den Verlauf, die Werkseinstellungen löschen ihn.

## 10. Einstellungen

Was du für die Sonde einstellst, steht auf ihrer Seite: die [Grenzwerte](#grenzwerte) und die
[Einstellungen der Sonde](#einstellungen-der-sonde). Auf der Seite **Einstellungen** steht alles, was zum Gerät gehört:

| Bereich | Inhalt |
|---|---|
| Darstellung | dunkel, hell oder wie das System; Sprache, auch die des Displays; 24- oder 12-Stunden-Format; Ansicht |
| Uhrzeit | Gerätezeit und Quelle, Zeitzone, Uhrzeit vom Browser übernehmen; in Profi Zeitserver und Uhrzeit von Hand |
| Status-LED | Bedeutung der Farben, **Nachtmodus**: Bereit-Licht in einem Zeitfenster dimmen oder aus (Alarme bleiben sichtbar) |
| Display | Helligkeit und Nachtmodus, siehe unten |
| Anmeldung | Passwort ändern, abmelden, überall abmelden; in Profi API-Schlüssel für Apps und Skripte: nur lesen, steuern (reicht für Home Assistant) oder alles |
| Netzwerk | Status; in Profi LAN/WLAN, feste Adressen, WLAN suchen und testen |
| MQTT / Home Assistant | Status; in Profi die Anbindung an Home Assistant oder einen anderen MQTT-Broker |
| Gerät | Gerätename (z. B. „Riffbecken“); daraus folgt die Adresse, z. B. `riffbecken.local` |

### Einstellungen der Sonde

Seite **Sonde** → Karte **Einstellungen**:

<p align="center"><img src="../images/de/probe-settings.png" width="380" alt="Karte Einstellungen der Sonde: Wasser, Temperatur des Wassers, Erinnerung ans Kalibrieren"></p>

- **Wasser:** Meerwasser oder Süßwasser. Danach richtet sich, welche Lösungen beim Kalibrieren gebraucht werden, und
  beim LGAL Meter EC, ob es Salinität oder Leitfähigkeit zeigt.
- **Temperatur des Wassers:** pH und Leitfähigkeit hängen davon ab, deshalb rechnet das Gerät mit ihr. Ohne Fühler
  **fester Wert** wählen und die übliche Temperatur des Beckens eintragen. Fällt ein Fühler aus, nimmt das Gerät
  15 Minuten lang seinen letzten Wert und danach den festen (25 °C, wenn du ihn nicht geändert hast).
- **Ans Kalibrieren erinnern** (nur pH): nach 6, 12 oder 24 Monaten oder nie.

Beim LGAL Meter Temp gibt es diese Karte nicht.

### Display

<p align="center"><img src="../images/de/display-settings.png" width="380" alt="Karte Display: Helligkeit und Nachtmodus"></p>

- **Helligkeit**, solange es niemand benutzt. Je dunkler es ist, desto länger hält das Display, 25 % sind ein guter
  Anfang. Ein Druck auf einen Taster, eine Kalibrierung und ein Alarm machen es ganz hell.
- **Nachtmodus:** in einem Zeitfenster noch dunkler oder aus.

### Home Assistant

Es gibt zwei Wege. Nur einen davon benutzen, sonst ist alles doppelt da:

- **Über MQTT:** in der Ansicht Profi die Adresse des Brokers eintragen und „Home-Assistant-Erkennung“ einschalten. Das
  Gerät erscheint dann von selbst mit seinen Messwerten, dem Zustand der Sonde, der letzten und der nächsten
  Kalibrierung, Alarm und Warnung, der Versorgungsspannung und dem Update seiner Firmware. „Steuerung über MQTT
  erlauben“ lässt Home Assistant Updates installieren – nur einschalten, wenn der Broker geschützt ist.
- **Ohne Broker:** mit der Integration
  [LG Aquatic Life für Home Assistant](https://github.com/ssiergl/lgal-ha/blob/main/README.de.md). Sie findet das Gerät im
  Netzwerk von selbst, braucht nur einen API-Schlüssel von ihm (Ansicht Profi: Einstellungen → Anmeldung) und kann auch
  seine Grenzwerte setzen.

Während einer Kalibrierung sind die Messwerte dort „unbekannt“.

<p align="center"><img src="../images/de/mqtt.png" width="380" alt="Karte MQTT in der Ansicht Profi mit der Home-Assistant-Erkennung"></p>

## 11. Updates und Wartung

Einstellungen → **Wartung**:

<p align="center"><img src="../images/de/updates.png" width="380" alt="Karte Updates auf der Seite Wartung"></p>

- **Updates:** Die Karte zeigt die installierte und die neueste Version, prüft auf Wunsch täglich und installiert per
  Knopfdruck. Installiert wird nie ohne Auftrag.
- **Update-Kanal** (nur Ansicht Profi): **Stabil** bekommt nur fertige Versionen. **Beta** bietet auch Vorabversionen
  an – Versionen vor einem Release, die noch nicht vollständig getestet sind und Fehler enthalten können. Nur auf Beta
  wechseln, wer testen will. Zurück auf Stabil behält das Gerät die Vorabversion, bis eine neuere fertige Version
  erscheint; wer sofort zurück will, lädt die Datei der fertigen Version hoch.
- **Firmware-Datei hochladen:** eine `.bin`-Datei passend zum Modul des Geräts.
- Während einer Kalibrierung startet kein Update und während eines Updates keine Kalibrierung. Startet die neue
  Firmware nicht sauber, kehrt das Gerät **von selbst zur alten Version zurück**; die Wartungsseite zeigt dann einen
  Hinweis.
- **Neustart** und **Werkseinstellungen** (mit erneuter Eingabe des Admin-Passworts). Beide brechen eine laufende
  Kalibrierung ab, die Sonde bekommt dann ihre alte zurück. Die Werkseinstellungen löschen auch den Verlauf. Die Sonde
  ist danach weiter kalibriert, nur die Tage der Kalibrierungen sind weg.
- Lizenzen der Firmware und der enthaltenen Fremdsoftware.

## 12. Setup-Taster und Status-LED

Neben den beiden Tastern an der Front gibt es einen dritten, den Setup-Taster. Er sitzt **im Gehäuse**, auf der Platine
hinter dem Display, damit ihn niemand im Vorbeigehen drückt. Um ihn zu erreichen, den Deckel abnehmen, während das Gerät
eingeschaltet bleibt, und innen sonst nichts berühren. Gezählt wird beim Loslassen:

| Halten | Wirkung | LED beim Halten |
|---|---|---|
| 3 Sekunden | Setup-WLAN für 30 Minuten (Netzwerk reparieren, Passwort zurücksetzen); im Notbetrieb: Neustart mit Netzwerk | weiß |
| 10 Sekunden | **Werkseinstellungen:** löscht alle Einstellungen, den Verlauf, die Tage der Kalibrierungen, Passwörter und API-Schlüssel. Die Sonde bleibt kalibriert | rot |

Das Setup-WLAN lässt sich auch vorn einschalten: **Menü** → Setup-WLAN, **OK** 3 Sekunden halten.

Beim Einstecken des Netzteils den Setup-Taster **nicht** gedrückt halten – sonst startet der Chip im
Programmiermodus statt mit der Firmware.

Die LED zeigt immer den wichtigsten Zustand:

| LED | Bedeutung |
|---|---|
| rot, schnell blinkend | Alarm: ein Wert jenseits seines [Grenzwerts](#grenzwerte), keine 12–24-V-Versorgung oder Notbetrieb |
| weiß, schnell blinkend | Firmware-Update läuft |
| magenta pulsierend | eine Kalibrierung läuft |
| weiß, langsam pulsierend | Setup-WLAN an |
| gelb, langsam blinkend | Warnung: kein brauchbarer Wert der Sonde oder der Temperatur, Sonde nicht kalibriert, kein Netz, keine Uhrzeit, Uhrenmodul gestört, Versorgung zu niedrig |
| grün | bereit, per LAN oder WLAN verbunden |
| weiß aufblendend | Start |

<p align="center"><img src="../images/de/led.png" width="380" alt="Karte Status-LED mit dem Nachtmodus"></p>

## 13. Wenn etwas nicht geht

**Admin-Passwort vergessen:** am Display (**Menü**) das [Setup-WLAN](#12-setup-taster-und-status-led) einschalten →
mit dem Geräte-Passwort vom Typenschild mit `LG-Aquatic-Life-Setup-XXXX` verbinden →
`http://192.168.4.1/login` öffnen → „Passwort vergessen“, mit dem Geräte-Passwort ein neues
Admin-Passwort setzen. Einstellungen und Kalibrierung bleiben erhalten.

**Gerät nach Netzwerkänderung nicht mehr erreichbar:** am Display das
[Setup-WLAN](#12-setup-taster-und-status-led) einschalten, damit verbinden, `http://192.168.4.1/` öffnen und
anmelden. Dann die Einstellung unter Einstellungen → Netzwerk korrigieren (in der Ansicht Profi).

**Weboberfläche lädt nicht:** Die Notfallseite `http://<Adresse>/recovery` (von Hand eingeben)
bietet Firmware-Upload, Neustart und Log.

**Die Messwerte:**

| Auf der Karte steht | Mögliche Ursache und Abhilfe |
|---|---|
| Zu niedrig, zu hoch | Der Wert liegt jenseits eines [Grenzwerts](#grenzwerte). Mit einer unabhängigen Messung prüfen, bevor du etwas unternimmst. |
| Nicht kalibriert | Der Wert ist nur ungefähr. Sonde [kalibrieren](#7-kalibrieren). |
| Kein brauchbarer Wert (pH, Leitfähigkeit) | Ist die Sonde fest angeschraubt, im Wasser und ohne Luftblasen? Eine nicht angeschlossene pH-Sonde kann auch einen ganz normalen Wert zeigen, deshalb den Stecker prüfen, wenn sich der Wert nie ändert. |
| Kein Fühler (Temperatur) | Es ist kein Fühler angeschlossen, oder sein Kabel ist gebrochen. Ohne Fühler eine [feste Temperatur](#einstellungen-der-sonde) einstellen. |
| Kein brauchbarer Wert (Temperatur) | Kein PT-1000, ein Kurzschluss oder zwei Fühler gleichzeitig: Nur die Buchse TEMP oder die Klemme daneben darf benutzt werden. |
| Kein EZO, kein Wandler | Das Modul im Gerät antwortet nicht. Netzteil ziehen und prüfen, ob es fest in seinen Buchsen sitzt. |
| Falscher EZO | Der EZO ist für etwas anderes gemacht, zum Beispiel ein EZO EC in einem LGAL Meter pH. |
| Aus | Die 12–24-V-Versorgung fehlt. |

**Das Kalibrieren:**

| Problem | Mögliche Ursache und Abhilfe |
|---|---|
| Der Wert passt nicht zur Lösung | Steckt die Sonde in der richtigen Lösung, und stimmt der Wert von der Flasche? Sonde abspülen, vielleicht ist noch ein Rest der letzten Lösung daran. Eine frische Lösung versuchen. Eine verbrauchte pH-Sonde kommt nicht mehr nah genug an den Wert heran. |
| Der Wert steht nicht ruhig | Etwas länger warten, eine alte Sonde braucht ihre Zeit. Die Lösung darf nicht wärmer oder kälter werden: eine Stunde im Raum stehen lassen. Den Becher nicht in der Hand halten. Hilft das nicht, die Sonde reinigen oder ersetzen. |
| Der EZO übernimmt den Wert nicht | Noch einmal versuchen. Passiert es jedes Mal, mit drei Lösungen kalibrieren (Ansicht Profi). |
| Die alte Kalibrierung ist verloren | Neu kalibrieren. Ein alter EZO (Firmware vor 2.10) kann seine Kalibrierung nicht herausgeben; der erste Schritt sagt das. |

**Das Gerät:**

| Problem | Mögliche Ursache und Abhilfe |
|---|---|
| Das Display bleibt dunkel | Ist es nachts aus? Einen Taster drücken. Blinkt die LED rot? Dann fehlt die 12–24-V-Versorgung, ohne sie ist das Display aus. Sonst beide Front-Taster 5 Sekunden halten, das startet es neu. Hilft das nicht, das Netzteil ziehen und das Kabel des Displays prüfen. |
| Gerät nicht erreichbar | LED gelb blinkend = kein Netz: Kabel, Router, WLAN prüfen. Statt `….local` die IP-Adresse aus dem Router verwenden. Hilft das nicht, das Netzteil kurz ausstecken. |
| „Keine 12–24-V-Versorgung“ (LED rot) | Das Netzteil ist nicht angeschlossen oder ausgefallen; es wird nichts gemessen, LAN und Uhrenmodul sind aus, das Gerät öffnet sein Setup-WLAN. Netzteil anschließen, das Gerät startet von selbst neu. „Zu niedrig“ = Netzteil prüfen. |
| Gerät nicht erreichbar, LED blinkt rot | Wahrscheinlich der **Notbetrieb**: Nach drei Abstürzen in Folge läuft das Gerät ohne Netzwerk und misst weiter. Nach einer Stunde versucht es das Netzwerk wieder, sofort, wenn du den Setup-Taster 3 Sekunden hältst. Bitte melden, mit dem Absturzbericht von der Wartungsseite (Profi). |
| Uhrzeit nach Stromausfall falsch | Pufferbatterie des Uhrenmoduls leer (Hinweis in Einstellungen → Uhrzeit) oder kein Zeitserver erreichbar. |
| „Das Uhrenmodul antwortet nicht“ in Einstellungen → Uhrzeit | Das Gerät läuft mit der Uhrzeit weiter, die es hat, würde sie beim nächsten Stromausfall aber verlieren, bis ein Zeitserver antwortet. Netzteil ziehen und prüfen, ob das Uhrenmodul fest sitzt; kommt die Meldung wieder, ist das Modul defekt. |
| Update lässt sich nicht starten | Läuft eine Kalibrierung? Passt die Datei zum Modul (Meldung „Firmware ist für ein Modul mit anderer Flash-Größe“)? |
| Nach dem Update wieder alte Version | Die neue Firmware ist nicht sauber gestartet, das Gerät ist zurückgekehrt. Hinweis in der Wartung; Log ansehen. |

Ein Fehler, der sich so nicht lösen lässt? Bitte als Fehlermeldung im Repository melden und
dabei Firmware-Version (Fuß der Seite) und, wenn möglich, das Log aus der Wartung (Profi)
angeben – **ohne Passwörter oder Schlüssel**.

---

Die Nutzung erfolgt auf eigene Verantwortung, siehe [Sicherheit und Haftung](../../README.de.md#sicherheit-und-haftung).
