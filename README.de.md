# DMX Bicolor-Controller

Ein DMX512-Controller mit zwei Potis für Bicolor-LED-Panels, gebaut aus
einem Arduino Uno oder Nano und einem MAX485-Transceiver.

Ein Poti für die Helligkeit, eines für die Farbtemperatur. Mehr Bedienung
gibt es nicht — genau die Regler, die das Panel hätte, wenn es mit einem
Bedienteil ausgeliefert worden wäre.

*[English version: README.md](README.md)*

---

## Warum

Viele günstige LED-Panels werden als reine DMX-Fixtures verkauft, ganz ohne
lokale Bedienelemente. Gedacht sind sie für die Traverse, wo sie von einem
Lichtpult Befehle bekommen. Wenn so ein Panel bei dir auf einem Stativ im
Raum steht und du es einfach etwas wärmer und etwas dunkler haben willst,
steckst du fest: entweder du kaufst ein DMX-Pult, um zwei Werte zu ändern,
oder du lebst mit der Einstellung, mit der das Panel hochfährt.

Das hier sind die zwei Regler. Rund 15 € Material, und das Panel verhält
sich wieder wie eine normale Lampe.

## Funktionen

- **Zwei Potis** — Helligkeit und Farbtemperatur, keine Menüs.
- **Wahrnehmungsgerechte Dimmkurve** — eine Gamma-Tabelle bildet den
  Poti-Weg auf die *empfundene* Helligkeit ab statt auf den rohen
  LED-Strom. Ohne das passiert im unteren Drittel fast nichts und im oberen
  Drittel ändert sich kaum noch etwas.
- **Gefilterte Eingänge** — Oversampling, exponentiell gleitender
  Mittelwert und ein Totband, damit der Ausgang nicht durch ADC-Rauschen
  zittert. Besonders wichtig bei niedriger Helligkeit, wo ein einzelner
  DMX-Schritt eine große relative Änderung ist.
- **Nicht-blockierende Schleife** — die Potis werden mit 100 Hz abgetastet
  und reagieren sofort.
- **Zwei Kanal-Layouts** — Helligkeit + Farbtemperatur, oder direkte
  Ansteuerung der warmen und kalten Emitter. Eine Konstante in `config.h`.
- **Alles in einer Datei einstellbar** — Pins, DMX-Startadresse,
  Filterstärke, Poti-Laufrichtung. `config.h` ist die einzige Datei, die du
  anfassen musst.

## Hardware

Arduino Uno oder Nano, ein MAX485-Breakout, zwei 10 kΩ **lineare** Potis,
eine XLR-3-Einbaubuchse (male) und ein 120-Ω-Abschlusswiderstand.

Vollständige Stückliste, Verdrahtungsplan und XLR-Belegung stehen in
**[docs/wiring.md](docs/wiring.md)** (englisch).

## Schnellstart

1. Verdrahten nach [docs/wiring.md](docs/wiring.md).
2. Die Bibliothek [DmxSimple](https://github.com/PaulStoffregen/DmxSimple)
   installieren — in der Arduino IDE unter *Werkzeuge → Bibliotheken
   verwalten → "DmxSimple"*.
3. `firmware/DmxBicolorController/DmxBicolorController.ino` öffnen.
4. In `config.h` die `DMX_START_ADDRESS` auf die Adresse deines Panels
   setzen.
5. Flashen, Potis drehen.

Mit `arduino-cli`:

```sh
arduino-cli lib install DmxSimple
arduino-cli compile --fqbn arduino:avr:uno firmware/DmxBicolorController
arduino-cli upload  --fqbn arduino:avr:uno -p /dev/ttyUSB0 \
    firmware/DmxBicolorController
```

## Konfiguration

Alles liegt in
[`firmware/DmxBicolorController/config.h`](firmware/DmxBicolorController/config.h).
Die Einstellungen, die du am ehesten ändern willst:

| Einstellung | Standard | Wirkung |
|---|---|---|
| `DMX_START_ADDRESS` | `1` | Die am Panel eingestellte Adresse. Es werden zwei aufeinanderfolgende Kanäle benutzt. |
| `OUTPUT_MODE` | `MODE_INTENSITY_CCT` | Wie das Panel seine zwei Kanäle interpretiert. Siehe unten. |
| `RS485_USE_DIRECTION_PIN` | `true` | Auf `false` setzen, wenn dein Transceiver DE/RE per Jumper auf VCC hat. |
| `INVERT_INTENSITY` / `INVERT_CCT` | `false` | Dreht ein verkehrt herum laufendes Poti um, ohne Löten. |
| `USE_GAMMA_CURVE` | `true` | Nur ausschalten, wenn das Panel selbst schon eine Dimmkurve anwendet. |
| `EMA_SHIFT` | `2` | Filterstärke. Höher bei kratzigen Potis, kostet Reaktionsschnelligkeit. |

### Den richtigen Modus wählen

**`MODE_INTENSITY_CCT`** — Kanal N ist die Gesamthelligkeit, N+1 die
Farbtemperatur. Das Panel mischt selbst. So machen es die meisten modernen
Panels; damit anfangen.

**`MODE_WARM_COOL`** — Kanal N steuert die warmen Emitter, N+1 die kalten,
und die Firmware blendet so zwischen ihnen über, dass ihre Summe immer der
eingestellten Helligkeit entspricht.

Wenn du den falschen Modus erwischst, merkst du es sofort: das Farbpoti
ändert die Helligkeit statt der Farbe, oder umgekehrt. Konstante ändern,
neu flashen.

## Gamma-Tabelle neu erzeugen

`gamma_table.h` ist generiert, nicht von Hand geschrieben. Um die Kurve zu
ändern, `GAMMA` im Generator anpassen und ihn aus dem Repo-Wurzelverzeichnis
laufen lassen:

```sh
python3 tools/generate_gamma_table.py >firmware/DmxBicolorController/gamma_table.h
```

2.2 ist der Standard und entspricht der sRGB/Video-Konvention. Niedriger
(1.8) fühlt sich unten spritziger an, höher (2.6) gibt im unteren Bereich
feinere Kontrolle — praktisch bei Nahaufnahmen.

## Fehlersuche

**Es passiert überhaupt nichts.** XLR-Pins 2 und 3 tauschen. Vertauschte
Datenpolarität ist der häufigste DMX-Verdrahtungsfehler, und er fällt
lautlos aus — kein Schaden, nur eine tote Leitung. Danach prüfen, ob die
DMX-Adresse des Panels zu `DMX_START_ADDRESS` passt.

**Immer noch nichts, und dein MAX485-Board hat eine Lötbrücke bei DE/RE.**
Die Brücke legt DE/RE womöglich schon auf VCC, dann macht D2 gar nichts.
`RS485_USE_DIRECTION_PIN` auf `false` setzen.

**Das Farbpoti ändert die Helligkeit.** Falscher `OUTPUT_MODE`, siehe oben.

**Ein Poti läuft verkehrt herum.** Passende `INVERT_*`-Konstante auf `true`.

**Sichtbares Flackern.** Nach Wahrscheinlichkeit: fehlender
120-Ω-Abschluss bei längerem Kabel; ein kratziges oder ausgeleiertes Poti
(`EMA_SHIFT` auf 3 oder 4 erhöhen); `DEBUG_SERIAL` versehentlich
angelassen, was dem DMX-Timer-Interrupt Rechenzeit wegnimmt.

**`analogWrite()` an Pin 3 oder 11 geht nicht mehr.** Erwartet.
`DmxSimple` erzeugt das DMX-Signal per Bit-Banging aus Timer2, den sich
diese Pins teilen. `tone()` fällt aus demselben Grund aus.

## Was sich gegenüber der ersten Fassung geändert hat

Angefangen hat das als funktionierender, aber roher Sketch. Die
inhaltlichen Änderungen, für alle die etwas Ähnliches bauen:

**Der RS-485-Richtungspin wurde um jeden Schreibvorgang herum
umgeschaltet.** Bei einem Request/Response-Protokoll wie Modbus ist das
genau richtig, bei DMX genau falsch. `DmxSimple` sendet dauerhaft aus einem
Timer-Interrupt, also reißt ein `DE`-LOW Löcher mitten in Frames, die der
Interrupt gerade noch sendet. `DE` geht jetzt einmal in `setup()` auf HIGH
und bleibt dort. Das war der Bug mit echten Zähnen. Ausführlicher in
[docs/wiring.md](docs/wiring.md#why-de-stays-high).

**`delay()` in der Hauptschleife.** Hat die Poti-Updates auf rund 16 pro
Sekunde gedeckelt, ohne jeden Nutzen — die DMX-Ausgabe läuft
interruptgesteuert und braucht keine Hilfe aus `loop()`. Ersetzt durch eine
`millis()`-Prüfung mit 100 Hz.

**Keine Eingangsfilterung.** Rohes `analogRead()` schwankt um ein paar LSB,
was sich bei niedriger Helligkeit als sichtbares Zittern zeigt. Jetzt
überabgetastet, geglättet und mit Totband. Die Filterkonstanten wurden
durch Simulation der Rauschantwort bestimmt, nicht geraten.

**Lineares Dimmen.** Ersetzt durch eine Gamma-Kurve — mit Abstand die
größte Verbesserung im Bediengefühl.

**Ein 16-Bit-Überlauf** in `warm * brightness / 255`: das Produkt erreicht
65025, und `int` ist auf AVR bei 32767 zu Ende. Als undefiniertes Verhalten
korrekturwürdig, aber um es nicht größer zu machen als es ist — auf avr-gcc
heben sich der Überlauf und die anschließende Verkürzung auf `uint8_t`
beinahe auf, der tatsächliche Fehler beträgt höchstens einen DMX-Schritt,
bei 407 von 65536 Eingabekombinationen. An einer Lampe unsichtbar. Aus
Prinzip behoben, nicht weil etwas kaputt war.

## Status

Gebaut für ein bestimmtes Panel und ein bestimmtes Problem. Klein, fertig,
macht eine Sache. Issues und Pull Requests sind willkommen, besonders
Rückmeldungen von anderen Fixtures — die zwei Ausgabemodi decken ab, was
ich testen konnte, und es gibt sicher Panels, die etwas anderes wollen.

## Lizenz

MIT — siehe [LICENSE](LICENSE).
