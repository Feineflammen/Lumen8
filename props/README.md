# Lumen 8 · Puppenbühnen-Set zum Drucken (PETG)

Mini-Traversen, PAR-Scheinwerfer für runde WS2812-Platinen und Leistengehäuse für 8er-Sticks.
Alle Teile liegen in Druckausrichtung, **ohne Stützmaterial** druckbar.

> Mit KI erstellt und nicht probegedruckt. Vor der Serie **ein Teil von jeder Sorte** drucken und die Passungen prüfen.

## Teile

| Datei | Was | Maße (mm) |
|---|---|---|
| `truss_segment_100.stl` | Box-Traverse 20 × 20, 100 lang, Gurtrohre Ø 4 | 24 × 24 × 100 |
| `truss_cube.stl` | Würfel (Box Corner) mit Stiftlöchern auf allen 6 Seiten: Ecke, T-Stück, Kreuzung, Bein, ganzes Zelt | 31 × 31 × 31 |
| `repair_sleeves.stl` | 6 Reparaturhülsen (2× 8, 2× 12, 2× 16 mm) für gebrochene Gurtrohre: seitlich aufclipsen, mit Sekundenkleber fixieren. Liegend drucken, Schlitz oben | 16 × 52 × 5,3 |
| `cable_clips.stl` | 6 einfache und 4 doppelte Kabelclips: auf ein Gurtrohr drücken (lassen sich drehen), Kabel seitlich einclipsen. Für Kabel Ø 3,4–4,0 mm (`CABLE_D` im Generator). Liegend drucken, wie sie sind | 44 × 37 × 5 |
| `truss_base.stl` | Bodenplatte mit 4 Schraublöchern Ø 3,6 | 70 × 70 × 13 |
| `spot_can.stl` | PAR-Gehäuse, Front unten, innen Auflage für eine Streuscheibe Ø 27 | Ø 30 × 30 |
| `spot_ledplate.stl` | LED-Platte, sitzt zwischen Dose und Kappe: vorn Steckring in die Dose, hinten Nut für die Kappe und 3 Mulden für runde WS2812-Platinen Ø 10 | Ø 31 × 5 |
| `spot_lid.stl` | Rückkappe, gleicher Durchmesser wie die Dose, Feder am Rand steckt in der Nut der Platte, 2 Kabellöcher (rein / raus) | Ø 30 × 9,6 |
| `spot_yoke.stl` | Bügel für den PAR, Achse kippbar, Schwenkloch oben | 48 × 36 × 4 |
| `bar_housing.stl` | Gehäuse für 8er-Stick (53 × 10,2), Front offen | 61 × 15 × 12 |
| `bar_yoke.stl` | Bügel für die Leiste | 76 × 24 × 4 |
| `truss_clamp.stl` | Klemme, schnappt seitlich aufs Gurtrohr Ø 4 | 16,5 × 7 × 6 |
| `floor_plate.stl` | Standfuß: Bügel steht umgedreht darauf (Rampe, Bodenlicht) | 30 × 24 × 10 |

## Beispiel: Torbogen mit 6 Scheinwerfern und 2 Leisten

| Teil | Anzahl |
|---|---|
| truss_segment_100 | 7 (je 2 pro Turm, 3 für die Brücke) |
| truss_cube | 4 (für ein Zelt) |
| truss_base | 2 |
| spot_can + spot_ledplate + spot_lid + spot_yoke | je 6 |
| truss_clamp | 6 (+ 2, wenn die Leisten auch an die Traverse sollen) |
| bar_housing + bar_yoke | je 2 |
| floor_plate | 2 |
| Stifte aus 1,75-mm-Filament | ca. 40 × 14 mm (Traverse), 12 × 10 mm (Kippachsen), 8 × 12 mm (Schwenkstifte) |

Torbogen: ca. 37 cm breit, 24 cm hoch. Brücke länger: einfach mehr Segmente.

## Druckeinstellungen (Bambu P1S, PETG)

- Schichthöhe 0,2 mm (Klemmen und Deckel ruhig 0,16 mm)
- 3 Wände, 15–20 % Infill
- **Keine Stützen**
- Traversen-Segmente stehend drucken, **Brim 5 mm**. Sie sind schmal und hoch.
- Scheinwerfer und Leisten in Schwarz sehen am echtesten aus. Die Traverse in Silber oder Grau.

## Verbindungen

Alle Löcher haben Ø 1,9 mm für Stifte aus **1,75-mm-Filament**. Einfach mit dem Seitenschneider abschneiden.

- **Traverse:** In jedes Gurtrohr-Ende passt ein Stift. Segment an Segment oder Bodenplatte: ca. 15 mm lange Stifte. Segment an Würfel: **11–12 mm** (8 mm im Segment, 4 mm im Würfel). Die Würfel-Löcher sind absichtlich nur 4 mm tief, damit sich die Stifte aus drei Richtungen im Würfel nicht in die Quere kommen.
- **Kippachse:** Den Stift durch den Bügelarm in den Zapfen am Gehäuse stecken. Ist er zu locker, im Bügel mit einem Tropfen Sekundenkleber fixieren. Im Gehäuse soll er sich mit etwas Reibung drehen.
- **Schwenken:** Ein Stift verbindet die Zunge der Klemme mit dem Loch oben im Bügel. Der Scheinwerfer lässt sich dann um die Hochachse drehen.
- Sind die Löcher zu stramm oder zu locker, `PIN_D` im Skript anpassen (z. B. 1,8 oder 2,0) und neu erzeugen.
- Steckverbindungen (LED-Platte, Kappe, Klemmen) haben 0,05 mm Spiel pro Seite (`FIT`). Zu stramm: auf 0,1 erhöhen.

## Zusammenbau Scheinwerfer

1. Aus Backpapier eine Scheibe Ø 27 mm schneiden und von hinten bis zur vorderen Auflage einlegen. Für Farbe geht auch Farbfolie.
2. Die 3 runden WS2812-Platinen von hinten in die Mulden der LED-Platte legen, LED nach vorn durchs Loch. Die Lötpads liegen hinten frei.
3. Die Kabel für rein und raus **zuerst durch die zwei Löcher der Rückkappe fädeln**, dann löten: Din der ersten LED ← Kabel rein, Dout → Din → Din, Dout der letzten LED → Kabel raus. +5 V und GND an alle drei.
4. Mit Heißkleber fixieren, den Steckring der LED-Platte hinten in die Dose drücken, dann die Kappe mit ihrer Feder in die Nut der Platte drücken. Beides ist zentriert und kann nicht verrutschen. Soll es dauerhaft halten: je ein Tropfen Kleber.

Druck der LED-Platte: Rückseite (Mulden und Nut) aufs Druckbett, Steckring zeigt nach oben. Die Kappe mit dem Boden aufs Druckbett.
4. Bügel mit den Kippachsen anbringen, Klemme mit dem Schwenkstift oben drauf. Dann seitlich aufs untere Gurtrohr der Traverse schnappen.

**Leiste:** Den Stick mit den LEDs nach vorne auf die Rückwand kleben, die Kabel durch die beiden Löcher führen. Vorne einen Streifen Backpapier aufkleben.

## Anpassen

`lumen8_props.py` erzeugt alle Teile neu. Oben stehen die Parameter: LED-Durchmesser, Stick-Maße, Traversenbreite, Segmentlänge, Lochdurchmesser.
**Miss deine LEDs nach.** Die runden Platinen gibt es in 9, 10 und 12 mm.

```
pip install numpy scikit-image
python3 lumen8_props.py stl                # alle Teile
python3 lumen8_props.py stl spot_lid       # nur ein Teil
```

Fertige STL-Dateien gibt es ohne Python unter **Releases** im Repo („Lumen8 3D-Teile“). GitHub Actions baut sie bei jeder Änderung an `props/` neu.

```
```

## Sicherheit

- Auch kleine Scheinwerfer über Köpfen gegen Herunterfallen sichern, z. B. mit einem dünnen Draht als Safety.
- PETG wird ab etwa 70 °C weich. Bei 3 LEDs auf voller Helligkeit regelmäßig fühlen, ob das Gehäuse warm wird. Die Helligkeitsgrenze im ESP32-Sketch (`MAX_BRIGHTNESS`) hilft.
