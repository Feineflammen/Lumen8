# Lumen 8 · Mini-Flightcase-Rack für den Puppen-Controller

Ein kleines 19-Zoll-Rack im Flightcase-Look, das neben der Traverse steht. Darin: der ESP32-S3 Super Mini als Pixel-Controller, die USB-C-Einspeisung für die LEDs und die Kabel zur Bühne.
Außenmaße: etwa 65 × 56 × 72 mm (mit Griffen), ohne Rollen. Eine Höheneinheit (HE) = 6 mm, 11 HE Platz. Die Einschübe füllen den Innenraum genau aus, oben und unten bleibt kein Schlitz.

**Ungetestet:** Alle Maße sind gerechnet, nicht anprobiert. Druck zuerst Korpus und Controller-Einschub und probier die Passung.

## Teile

| Datei | Anzahl | Was | Druck |
|---|---|---|---|
| `rack_body.stl` | 1 | Korpus mit Rack-Schienen, Griffen, Kugelecken. Rückwand: Schlitten mit Fenster für die USB-C-Platine, 2 Kabellöcher Ø 4,6, Ösen für Kabelbinder | Rückwand aufs Druckbett |
| `rack_lid.stl` | 1 | Frontdeckel mit Steckrand | Außenseite aufs Druckbett |
| `rack_controller.stl` | 1 | 4 HE: Schlitten für den ESP32, USB-C vorn, 2 × 3-mm-LED (DATA, ON) | Frontseite aufs Druckbett |
| `rack_power.stl` | 1 | 2 HE: 3-mm-LED (PWR) | Frontseite aufs Druckbett |
| `rack_vent_2u.stl` | 1 | 2 HE: Lüftungsschlitze (Deko) | Frontseite aufs Druckbett |
| `rack_blank_1u.stl` | 3 | 1 HE Blindplatte | Frontseite aufs Druckbett |
| `rack_blank_2u.stl` | 0–1 | 2 HE Blindplatte, Reserve | Frontseite aufs Druckbett |
| `rack_castor.stl` | 4 | Rolle | Platte aufs Druckbett |

Belegung von unten: Power (2 HE) · Vent (2 HE) · Blind (1 HE) · Controller (4 HE) · Blind · Blind.

Befestigung wie bei der Traverse mit Stiften aus 1,75-mm-Filament: je 4 pro Einschub (2 bei 1 HE), je einer pro Rolle.

## Elektrik

- **ESP32** liegt im Schlitten, USB-C zeigt nach vorn (Daten von Lumen und Strom für den ESP32).
- **USB-C-Einspeisung** (Platine 10,3 × 16,7) hinten: in den Schlitten legen, Buchse zeigt durchs Fenster nach hinten. Wie beim ESP32 mit Rand rundum, ein Tropfen Heißkleber hält sie. Die Kabel gehen durch den Schlitz am Ende des Schlittens. Sie versorgt **nur die LEDs**. Nicht mit dem 5-V-Pin des ESP32 verbinden, nur GND gemeinsam.
- **Kabel zur Bühne** (LiYY 4 × 0,14): durch die Löcher hinten, innen mit Kabelbinder an der Öse darüber sichern (Zugentlastung). Adern: Daten, +5 V, GND, GND (die vierte Ader als zweite Masse).
- **1000 µF** zwischen +5 V und GND der LEDs, **330 Ω** in jede Datenleitung: hinten im Korpus, Platz ist genug.
- **LEDs vorne (3 mm):**
  - PWR (rot): an +5 V der LEDs mit Vorwiderstand 1 kΩ. Leuchtet, sobald das Netzteil Strom liefert.
  - ON (blau): an 3,3 V des ESP32 mit Vorwiderstand 1 kΩ. Leuchtet, wenn der ESP32 Strom hat.
  - DATA (grün): an einen freien Pin des ESP32 mit 330 Ω. Dafür kommt eine angepasste Firmware.

## Neu erzeugen

```
python3 lumen8_rack.py stl_rack                 # alle Teile
python3 lumen8_rack.py stl_rack rack_controller # nur eines
```
Maße stehen oben im Skript (`W`, `H`, `DEPTH`, `HE`, `ESP_W`, `PD_W` …). Passungen kommen aus `lumen8_props.py` (`FIT`, `PIN_D`).
