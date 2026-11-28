#!/usr/bin/env python3
"""
Lumen 8 · Puppenbühnen-Set zum 3D-Drucken (PETG)
=================================================
Erzeugt STL-Dateien für:
  - Mini-Traverse (Box-Truss 20 mm, Segment 100 mm), Eckblock, Bodenplatte
  - PAR-Scheinwerfer für 3 runde WS2812-Platinen (Gehäuse, Rückdeckel)
  - Leistengehäuse für 8er-WS2812-Sticks
  - Bügel (Yoke) für Scheinwerfer und Leiste, Truss-Klemme, Standfuß

Alle Maße in mm. Teile liegen bereits in Druckausrichtung (z = 0 ist das Druckbett).
Verbindungen: Stücke aus 1,75-mm-Filament als Stifte (Löcher Ø 2,0 mm).

Benötigt: Python 3, numpy, scikit-image.   Aufruf:  python3 lumen8_props.py [ausgabeordner]
"""
import sys, os, struct
import numpy as np
from skimage import measure

# ------------------------------------------------------------------ Parameter
PIN_D        = 1.9     # Loch für 1,75-mm-Filament-Stifte (PETG-Löcher werden beim Druck etwas kleiner)
TRUSS_W      = 20.0    # Abstand der Gurtrohre (Mitte zu Mitte)
TRUSS_CHORD  = 4.0     # Durchmesser Gurtrohr
TRUSS_DIAG   = 2.2     # Durchmesser Diagonale
TRUSS_LEN    = 100.0   # Segmentlänge
PIN_DEPTH    = 8.0     # Tiefe der Stiftlöcher
LED_PCB_D    = 10.0    # Durchmesser der runden WS2812-Platinen (nachmessen!)
STICK_L      = 53.0    # 8er-Stick Länge (nachmessen!)
STICK_W      = 10.2    # 8er-Stick Breite (nachmessen!)
CAN_D        = 30.0    # Außendurchmesser PAR-Gehäuse
CAN_LEN      = 30.0
FIT          = 0.05    # Spiel für Steckverbindungen (pro Seite). Zu stramm? Auf 0.1 erhöhen.

# ------------------------------------------------------------------ SDF-Grundformen
def sd_box(x, y, z, c, s, r=0.0):
    """Quader: Mittelpunkt c, Größe s, Kantenradius r."""
    hx, hy, hz = s[0] / 2 - r, s[1] / 2 - r, s[2] / 2 - r
    qx, qy, qz = np.abs(x - c[0]) - hx, np.abs(y - c[1]) - hy, np.abs(z - c[2]) - hz
    mx, my, mz = np.maximum(qx, 0), np.maximum(qy, 0), np.maximum(qz, 0)
    return np.sqrt(mx * mx + my * my + mz * mz) + np.minimum(np.maximum(qx, np.maximum(qy, qz)), 0) - r

def sd_box_mm(x, y, z, x0, x1, y0, y1, z0, z1, r=0.0):
    return sd_box(x, y, z, ((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, y1 - y0, z1 - z0), r)

def sd_cyl(x, y, z, axis, c, r, a0, a1):
    """Zylinder entlang axis ('x','y','z'), Mittelpunkt c (2 Koordinaten quer), Radius r, von a0 bis a1."""
    if axis == 'z':   u, v, w = x - c[0], y - c[1], z
    elif axis == 'x': u, v, w = y - c[0], z - c[1], x
    else:             u, v, w = x - c[0], z - c[1], y
    d_r = np.sqrt(u * u + v * v) - r
    mid, half = (a0 + a1) / 2, (a1 - a0) / 2
    d_a = np.abs(w - mid) - half
    return np.minimum(np.maximum(d_r, d_a), 0) + np.sqrt(np.maximum(d_r, 0) ** 2 + np.maximum(d_a, 0) ** 2)

def sd_capsule(x, y, z, a, b, r):
    ax, ay, az = a; bx, by, bz = b
    px, py, pz = x - ax, y - ay, z - az
    dx, dy, dz = bx - ax, by - ay, bz - az
    t = np.clip((px * dx + py * dy + pz * dz) / (dx * dx + dy * dy + dz * dz), 0, 1)
    qx, qy, qz = px - t * dx, py - t * dy, pz - t * dz
    return np.sqrt(qx * qx + qy * qy + qz * qz) - r

U = np.minimum
def D(a, b): return np.maximum(a, -b)       # a ohne b
def I(a, b): return np.maximum(a, b)

# ------------------------------------------------------------------ Teile
def truss_segment(x, y, z, L=TRUSS_LEN):
    w, rc, rd = TRUSS_W / 2, TRUSS_CHORD / 2, TRUSS_DIAG / 2
    chords = [(sx * w, sy * w) for sx in (-1, 1) for sy in (-1, 1)]
    d = None
    for cx, cy in chords:
        c = sd_cyl(x, y, z, 'z', (cx, cy), rc, -1, L + 1)
        d = c if d is None else U(d, c)
    # Diagonalen im Zickzack, 45° (Steigung = TRUSS_W)
    faces = [((-w, -w), (w, -w)), ((w, -w), (w, w)), ((w, w), (-w, w)), ((-w, w), (-w, -w))]
    n = int(round(L / TRUSS_W))
    pitch = L / n
    for fi, (A, B) in enumerate(faces):
        for k in range(n):
            p0, p1 = (A, B) if (k + fi) % 2 == 0 else (B, A)
            d = U(d, sd_capsule(x, y, z, (p0[0], p0[1], k * pitch), (p1[0], p1[1], (k + 1) * pitch), rd))
    # Endrahmen unten/oben
    t = 2.4
    for z0 in (0.0, L - t):
        for (A, B) in faces:
            x0, x1 = sorted((A[0], B[0])); y0, y1 = sorted((A[1], B[1]))
            d = U(d, sd_box_mm(x, y, z, x0 - t / 2, x1 + t / 2, y0 - t / 2, y1 + t / 2, z0, z0 + t))
    d = I(d, sd_box_mm(x, y, z, -50, 50, -50, 50, 0, L))          # flache Enden
    for cx, cy in chords:                                         # Stiftlöcher
        d = D(d, sd_cyl(x, y, z, 'z', (cx, cy), PIN_D / 2, -1, PIN_DEPTH))
        d = D(d, sd_cyl(x, y, z, 'z', (cx, cy), PIN_D / 2, L - PIN_DEPTH, L + 1))
    return d

def truss_corner(x, y, z):
    """Eckblock: Stiftlöcher unten, oben und an beiden Stirnseiten (für Torbogen, T-Stück, Verlängerung)."""
    w = TRUSS_W / 2
    H = TRUSS_W + TRUSS_CHORD            # 24
    d = sd_box_mm(x, y, z, -20, 20, -12, 12, 0, H, r=1.2)
    for sx in (-1, 1):
        for sy in (-1, 1):
            d = D(d, sd_cyl(x, y, z, 'z', (sx * w, sy * w), PIN_D / 2, -1, PIN_DEPTH))
            d = D(d, sd_cyl(x, y, z, 'z', (sx * w, sy * w), PIN_D / 2, H - PIN_DEPTH, H + 1))
    zc = H / 2
    for side in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):
                a0, a1 = (20 - PIN_DEPTH, 21) if side > 0 else (-21, -20 + PIN_DEPTH)
                d = D(d, sd_cyl(x, y, z, 'x', (sy * w, zc + sz * w), PIN_D / 2, a0, a1))
    return d

# ------------------------------------------------------------------ Reparatur
SLEEVE_WALL = 1.0
SLEEVE_SLOT = 3.2      # Schlitzbreite: kleiner als das Rohr (Ø 4), damit die Hülse aufschnappt
SLEEVE_LENGTHS = (8, 8, 12, 12, 16, 16)

def repair_sleeves(x, y, z):
    """Reparaturhülsen für gebrochene Gurtrohre (Ø 4): offenes Rohr, wird seitlich aufgeclipst und mit Sekundenkleber fixiert.
    Druck: liegend, Schlitz nach oben (so laufen die Schichten längs und die Hülse bricht nicht)."""
    ri = TRUSS_CHORD / 2 + 0.08
    ro = ri + SLEEVE_WALL
    d = None
    for k, L in enumerate(SLEEVE_LENGTHS):
        yc = k * (2 * ro + 3)
        tube = D(sd_cyl(x, y, z, 'x', (yc, ro - 0.4), ro, 0, L),
                 sd_cyl(x, y, z, 'x', (yc, ro - 0.4), ri, -1, L + 1))
        tube = D(tube, sd_box_mm(x, y, z, -1, L + 1, yc - SLEEVE_SLOT / 2, yc + SLEEVE_SLOT / 2, ro - 0.4, 2 * ro + 1))
        tube = np.maximum(tube, -z)                       # flache Unterseite (0,4 mm) für gute Haftung
        d = tube if d is None else U(d, tube)
    return d

CUBE_PIN = 4.0                                       # Stifttiefe im Würfel
CUBE_S = TRUSS_W / 2 + PIN_D / 2 + 0.55 + CUBE_PIN   # halbe Kantenlänge, damit sich die Löcher aus 3 Richtungen nicht treffen (≈ 15,5 → Würfel 31 mm)

def truss_cube(x, y, z):
    """Würfel (Box Corner) für Traversen aus allen 6 Richtungen: Ecken, T-Stücke, Kreuzungen, Beine, ganze Zelte.
    Pro Seite 4 Stiftlöcher an den Gurtrohr-Positionen. Die Löcher sind 4 mm tief und enden kurz vor den Löchern
    der Nachbarseiten. Druck: auf eine beliebige Seite legen, ohne Stützen."""
    s = CUBE_S
    d = sd_box_mm(x, y, z, -s, s, -s, s, -s, s, r=1.0)
    # Fasen an allen 12 Kanten (45°, 2,5 mm): wirkt kleiner und druckt sauber
    c = 2.5
    for a, b in ((x, y), (x, z), (y, z)):
        d = np.maximum(d, (np.abs(a) + np.abs(b) - (2 * s - c)) / np.sqrt(2))
    # flache Mulde in jeder Seite (Optik wie ein Knotenblech)
    w = TRUSS_W / 2
    for ax in range(3):
        for sg in (-1, 1):
            q = [x, y, z]
            u, v, n = q[(ax + 1) % 3], q[(ax + 2) % 3], q[ax] * sg
            rec = np.maximum(np.maximum(np.abs(u) - 6.5, np.abs(v) - 6.5), np.abs(n - s) - 0.6)
            d = np.maximum(d, -rec)
            for su in (-1, 1):
                for sv in (-1, 1):
                    hole = sd_cyl(*_axis_xyz(ax, u - su * w, v - sv * w, n - (s - CUBE_PIN / 2)), 'z', (0, 0), PIN_D / 2, -CUBE_PIN / 2, CUBE_PIN / 2 + 1)
                    d = np.maximum(d, -hole)
    return d

def _axis_xyz(ax, u, v, n):
    # liefert (x', y', z') mit z' entlang der Lochachse – sd_cyl wird in diesem lokalen System aufgerufen
    return u, v, n

def truss_base(x, y, z):
    w = TRUSS_W / 2
    d = sd_box_mm(x, y, z, -35, 35, -35, 35, 0, 3, r=1.0)
    d = U(d, sd_box_mm(x, y, z, -12, 12, -12, 12, 0, 13, r=1.0))
    for sx in (-1, 1):
        for sy in (-1, 1):
            d = D(d, sd_cyl(x, y, z, 'z', (sx * w, sy * w), PIN_D / 2, 13 - PIN_DEPTH, 14))
            d = D(d, sd_cyl(x, y, z, 'z', (sx * 28, sy * 28), 1.8, -1, 4))     # Schraubloch Ø 3,6
    return d

CAN_R = CAN_D / 2
CAN_WALL = 1.4
CAN_IN = CAN_R - CAN_WALL            # 13,6
BOSS_R, BOSS_OUT = 3.0, 1.5

def spot_can(x, y, z):
    """PAR-Gehäuse, Front liegt auf dem Druckbett. Innen vorne ein Rand für eine Streuscheibe (Ø 27 mm, z. B. Backpapier)."""
    d = sd_cyl(x, y, z, 'z', (0, 0), CAN_R, 0, CAN_LEN)
    d = U(d, sd_cyl(x, y, z, 'x', (0, CAN_LEN / 2), BOSS_R, -CAN_R - BOSS_OUT, CAN_R + BOSS_OUT))
    d = D(d, sd_cyl(x, y, z, 'z', (0, 0), CAN_IN, 1.2, CAN_LEN + 1))
    d = D(d, sd_cyl(x, y, z, 'z', (0, 0), CAN_IN - 2.2, -1, 2))          # Frontöffnung Ø 22,8
    d = D(d, sd_cyl(x, y, z, 'x', (0, CAN_LEN / 2), PIN_D / 2, -30, 30))  # Achse
    return d

PLATE_R  = CAN_R + 0.5   # LED-Platte steht 0,5 mm über Dose und Kappe über (sichtbarer Ring)
PLATE_T  = 2.0           # Dicke der LED-Platte
TONGUE_RI, TONGUE_RO, TONGUE_H = CAN_IN, CAN_R - 0.5, 1.0   # Feder der Kappe → Nut in der Platte

def spot_ledplate(x, y, z):
    """LED-Platte, sitzt ZWISCHEN Dose und Kappe (Sandwich).
    Vorne: hohler Steckring in die Dose (zentriert die Platte in der Dose).
    Hinten: Ringnut für die Feder der Kappe (zentriert die Kappe) und 3 Mulden für die runden WS2812-Platinen,
    die LEDs leuchten durch Löcher nach vorn, die Lötpads liegen hinten frei.
    Druck: Rückseite (mit Mulden und Nut) liegt auf dem Druckbett, Steckring zeigt nach oben."""
    plug_r = CAN_IN - FIT
    d = sd_cyl(x, y, z, 'z', (0, 0), PLATE_R, 0, PLATE_T)
    ring = D(sd_cyl(x, y, z, 'z', (0, 0), plug_r, PLATE_T - 0.5, PLATE_T + 3),
             sd_cyl(x, y, z, 'z', (0, 0), plug_r - 1.2, PLATE_T - 0.4, PLATE_T + 4))
    d = U(d, ring)
    nut = D(sd_cyl(x, y, z, 'z', (0, 0), TONGUE_RO + FIT, -1, TONGUE_H + 0.2),
            sd_cyl(x, y, z, 'z', (0, 0), TONGUE_RI - FIT, -2, TONGUE_H + 1))
    d = D(d, nut)
    seat_r, rr = LED_PCB_D / 2 + 0.15, 6.6
    for k in range(3):
        a = np.radians(90 + 120 * k)
        cx, cy = rr * np.cos(a), rr * np.sin(a)
        d = D(d, sd_cyl(x, y, z, 'z', (cx, cy), seat_r, -1, 0.8))            # Mulde 0,8 mm für die Platine
        d = D(d, sd_cyl(x, y, z, 'z', (cx, cy), 4.2, -1, PLATE_T + 4))       # Loch für die LED (5×5 mm)
    return d

LID_ROOM = 7.0        # Platz hinter der LED-Platte für Lötstellen, Kabel und Heißkleber
LID_H = 1.6 + LID_ROOM

def spot_lid(x, y, z):
    """Rückkappe, gleicher Durchmesser wie die Dose. Die Feder am Rand steckt in der Nut der LED-Platte.
    Zwei Kabellöcher (rein / raus). Druck: Boden liegt auf dem Druckbett."""
    d = sd_cyl(x, y, z, 'z', (0, 0), CAN_R, 0, LID_H)
    d = D(d, sd_cyl(x, y, z, 'z', (0, 0), CAN_IN, 1.6, LID_H + 2))
    d = U(d, D(sd_cyl(x, y, z, 'z', (0, 0), TONGUE_RO, LID_H - 0.2, LID_H + TONGUE_H),
               sd_cyl(x, y, z, 'z', (0, 0), TONGUE_RI, LID_H - 1, LID_H + TONGUE_H + 1)))   # Feder
    for sx in (-1, 1):
        d = D(d, sd_cyl(x, y, z, 'z', (sx * 9.5, 5.0), 2.3, -1, 3))         # Kabelloch Ø 4,6
    return d

BAR_X = STICK_L / 2 + 0.9 + 1.6      # halbe Außenlänge
BAR_Y = STICK_W / 2 + 0.8 + 1.6
BAR_DEPTH = 12.0

def bar_housing(x, y, z):
    """Leistengehäuse für 8er-Stick, Rückwand liegt auf dem Druckbett, Front offen."""
    d = sd_box_mm(x, y, z, -BAR_X, BAR_X, -BAR_Y, BAR_Y, 0, BAR_DEPTH, r=0.8)
    d = U(d, sd_cyl(x, y, z, 'x', (0, BAR_DEPTH / 2), BOSS_R, -BAR_X - BOSS_OUT, BAR_X + BOSS_OUT))
    d = D(d, sd_box_mm(x, y, z, -BAR_X + 1.6, BAR_X - 1.6, -BAR_Y + 1.6, BAR_Y - 1.6, 1.6, BAR_DEPTH + 1))
    for sx in (-1, 1):
        d = D(d, sd_cyl(x, y, z, 'z', (sx * (STICK_L / 2 - 3), 0), 2.0, -1, 3))     # Kabellöcher
    d = D(d, sd_cyl(x, y, z, 'x', (0, BAR_DEPTH / 2), PIN_D / 2, -60, 60))
    return d

def make_yoke(gap, drop, arm_w=7.0, t=4.0, bar_h=8.0):
    """U-Bügel flach gedruckt. gap = Innenabstand der Arme, drop = Achse bis Querträger.
    Achslöcher in den Armen, Loch für Schwenkstift (Pan) mittig im Querträger."""
    def f(x, y, z):
        xo = gap / 2 + arm_w
        d = sd_box_mm(x, y, z, -xo, xo, drop, drop + bar_h, 0, t, r=0.8)
        for s in (-1, 1):
            xa0, xa1 = (gap / 2, xo) if s > 0 else (-xo, -gap / 2)
            d = U(d, sd_box_mm(x, y, z, xa0, xa1, 0, drop + 1, 0, t, r=0.8))
            d = U(d, sd_cyl(x, y, z, 'z', (s * (gap / 2 + arm_w / 2), 0), arm_w / 2, 0, t))
            d = D(d, sd_cyl(x, y, z, 'x', (0, t / 2), PIN_D / 2, xa0 - 1, xa1 + 1))   # Achsloch im Arm
        d = D(d, sd_cyl(x, y, z, 'y', (0, t / 2), PIN_D / 2, drop - 1, drop + bar_h + 1))   # Pan-Loch
        return d
    return f

def truss_clamp(x, y, z):
    """C-Klemme fürs Gurtrohr (Ø 4 mm) mit Zunge und Loch für den Schwenkstift. Druck: Ringachse senkrecht."""
    ri, ro, h = TRUSS_CHORD / 2 + FIT, TRUSS_CHORD / 2 + 1.75, 6.0
    d = sd_cyl(x, y, z, 'z', (0, 0), ro, 0, h)
    d = U(d, sd_box_mm(x, y, z, -ro - 9, -ro + 1.5, -2, 2, 0, h, r=0.6))      # Zunge
    d = D(d, sd_cyl(x, y, z, 'z', (0, 0), ri, -1, h + 1))
    d = D(d, sd_box_mm(x, y, z, -1.75, 1.75, 0.5, ro + 1, -1, h + 1))         # seitliche Öffnung 3,5 mm: Gurt (4 mm) schnappt ein
    d = D(d, sd_cyl(x, y, z, 'x', (0, h / 2), PIN_D / 2, -ro - 10, -ro - 3))  # Pan-Stiftloch
    return d

def floor_plate(x, y, z):
    d = sd_box_mm(x, y, z, -15, 15, -12, 12, 0, 3, r=1.0)
    d = U(d, sd_cyl(x, y, z, 'z', (0, 0), 4.0, 0, 10))
    d = D(d, sd_cyl(x, y, z, 'z', (0, 0), PIN_D / 2, 3, 11))
    return d

# ------------------------------------------------------------------ Kabelclips
CABLE_D = 3.6        # Kabel-Außendurchmesser (LAPP Unitronic LiYY 4x0,14 ≈ 3,5–4 mm). Der Ring hat innen Ø 4,0 und
                     # eine Öffnung von 3,0 mm: Kabel von 3,4 bis 4,0 mm sitzen darin und fallen nicht heraus.
CLIP_H = 5.0         # Höhe des Clips (entlang Rohr und Kabel)

def _clip(x, y, z, ox, oy, sides):
    """Ein Clip: Ring fürs Gurtrohr (Öffnung nach -y) und Kabelringe links/rechts (Öffnung nach außen)."""
    ri_c, ro_c = TRUSS_CHORD / 2 + FIT, TRUSS_CHORD / 2 + FIT + 1.4
    ri_k = max(CABLE_D / 2 + 0.2, 2.0)
    ro_k = ri_k + 1.2
    cx = ro_c + ro_k - 0.8
    u, v = x - ox, y - oy
    d = sd_cyl(u, v, z, 'z', (0, 0), ro_c, 0, CLIP_H)
    for s in sides:
        d = U(d, sd_cyl(u, v, z, 'z', (s * cx, 0), ro_k, 0, CLIP_H))
        d = U(d, sd_box_mm(u, v, z, min(0, s * cx), max(0, s * cx), -1.6, 1.6, 0, CLIP_H))     # Steg
        d = D(d, sd_cyl(u, v, z, 'z', (s * cx, 0), ri_k, -1, CLIP_H + 1))
        a0, a1 = (cx, cx + ro_k + 1) if s > 0 else (-cx - ro_k - 1, -cx)
        d = D(d, sd_box_mm(u, v, z, a0, a1, -(CABLE_D - 0.6) / 2, (CABLE_D - 0.6) / 2, -1, CLIP_H + 1))
    d = D(d, sd_cyl(u, v, z, 'z', (0, 0), ri_c, -1, CLIP_H + 1))
    d = D(d, sd_box_mm(u, v, z, -1.7, 1.7, -ro_c - 1, -0.5, -1, CLIP_H + 1))   # Öffnung 3,4 mm: Gurt (Ø 4) schnappt ein
    return d

def cable_clips(x, y, z):
    """Kabelclips für die Traverse: 6 einfache (1 Kabel) und 4 doppelte (2 Kabel, je eins links und rechts vom Rohr).
    Werden auf ein Gurtrohr (Ø 4) gedrückt und lassen sich darauf drehen; das Kabel wird seitlich eingedrückt.
    Druck: so wie sie liegen, ohne Stützen. Die Ringe sind dann in jeder Schicht geschlossen und federn gut."""
    d = None
    for k in range(6):
        c = _clip(x, y, z, (k % 3) * 16, (k // 3) * 10, (1,))
        d = c if d is None else U(d, c)
    for k in range(4):
        d = U(d, _clip(x, y, z, 9 + (k % 2) * 22, 20 + (k // 2) * 10, (-1, 1)))
    return d

YOKE_FIT = -1.0      # Abstand der Bügelarme minus Gehäusebreite. Negativ = Arme klemmen das Gehäuse,
                     # damit es in jeder Neigung stehen bleibt. Zu stramm: -0.6, zu locker: -1.4
SPOT_GAP = CAN_D + 2 * BOSS_OUT + YOKE_FIT
SPOT_DROP = float(np.hypot(CAN_R, CAN_LEN / 2 + PLATE_T + LID_H) + 2)   # Platz, damit Gehäuse samt Platte und Kappe ganz durchschwenken kann
BAR_GAP = 2 * (BAR_X + BOSS_OUT) + YOKE_FIT
BAR_DROP = float(np.hypot(BAR_Y, BAR_DEPTH / 2) + 3)

PARTS = {
    # name: (funktion, (xmin,xmax,ymin,ymax,zmin,zmax), voxel)
    'truss_segment_100': (truss_segment, (-13, 13, -13, 13, -1, TRUSS_LEN + 1), 0.3),
    'truss_cube':        (truss_cube, (-17, 17, -17, 17, -17, 17), 0.2),
    'repair_sleeves':    (repair_sleeves, (-1, 17, -4, 6 * 9.2 + 1, -1, 8), 0.12),
    'truss_base':        (truss_base, (-37, 37, -37, 37, -1, 15), 0.3),
    'spot_can':          (spot_can, (-20, 20, -17, 17, -1, CAN_LEN + 1), 0.22),
    'spot_ledplate':     (spot_ledplate, (-17, 17, -17, 17, -1, PLATE_T + 4), 0.137),
    'spot_lid':          (spot_lid, (-17, 17, -17, 17, -1, LID_H + TONGUE_H + 1), 0.141),
    'spot_yoke':         (make_yoke(SPOT_GAP, SPOT_DROP), (-SPOT_GAP / 2 - 9, SPOT_GAP / 2 + 9, -6, SPOT_DROP + 10, -1, 5), 0.22),
    'bar_housing':       (bar_housing, (-BAR_X - 6, BAR_X + 6, -BAR_Y - 2, BAR_Y + 2, -1, BAR_DEPTH + 1), 0.22),
    'bar_yoke':          (make_yoke(BAR_GAP, BAR_DROP), (-BAR_GAP / 2 - 9, BAR_GAP / 2 + 9, -6, BAR_DROP + 10, -1, 5), 0.22),
    'truss_clamp':       (truss_clamp, (-17, 7, -7, 7, -1, 7), 0.15),
    'cable_clips':       (cable_clips, (-5, 42, -5, 34, -1, CLIP_H + 1), 0.1),
    'floor_plate':       (floor_plate, (-17, 17, -14, 14, -1, 12), 0.22),
}

# ------------------------------------------------------------------ Vernetzen + STL
def build(fn, bounds, h):
    x0, x1, y0, y1, z0, z1 = bounds
    # Raster leicht versetzen, damit keine Fläche exakt auf Rasterpunkten liegt (sonst entartete Dreiecke)
    x0, y0, z0 = x0 + 0.3737 * h, y0 + 0.4141 * h, z0 + 0.2929 * h
    xs = np.arange(x0, x1 + h, h, dtype=np.float32)
    ys = np.arange(y0, y1 + h, h, dtype=np.float32)
    zs = np.arange(z0, z1 + h, h, dtype=np.float32)
    vol = np.empty((len(xs), len(ys), len(zs)), dtype=np.float32)
    Y, Z = np.meshgrid(ys, zs, indexing='ij')
    step = max(1, int(4e6 // (len(ys) * len(zs))))
    for i in range(0, len(xs), step):
        X = xs[i:i + step][:, None, None]
        vol[i:i + step] = fn(X, Y[None], Z[None])
    vol[0, :, :] = vol[-1, :, :] = vol[:, 0, :] = vol[:, -1, :] = vol[:, :, 0] = vol[:, :, -1] = 1.0
    verts, faces, _, _ = measure.marching_cubes(vol, level=0.0, spacing=(h, h, h))
    verts += np.array([x0, y0, z0])
    v0, v1, v2 = verts[faces[:, 0]], verts[faces[:, 1]], verts[faces[:, 2]]
    if np.einsum('ij,ij->i', v0, np.cross(v1, v2)).sum() < 0:
        faces = faces[:, ::-1]
    return verts, faces

def write_stl(path, verts, faces):
    v = verts[faces]
    n = np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    data = np.zeros(len(faces), dtype=[('n', '<f4', 3), ('v', '<f4', (3, 3)), ('a', '<u2')])
    data['n'], data['v'] = n, v
    with open(path, 'wb') as f:
        f.write(b'Lumen 8 props'.ljust(80, b' '))
        f.write(struct.pack('<I', len(faces)))
        f.write(data.tobytes())

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'stl'
    os.makedirs(out, exist_ok=True)
    only = sys.argv[2:]
    for name, (fn, bounds, h) in PARTS.items():
        if only and name not in only:
            continue
        verts, faces = build(fn, bounds, h)
        verts[:, 2] -= verts[:, 2].min()                      # auf das Druckbett legen
        write_stl(os.path.join(out, f'{name}.stl'), verts, faces)
        mn, mx = verts.min(0), verts.max(0)
        print(f'{name:18s} {len(faces):7d} Dreiecke  {mx[0]-mn[0]:6.1f} x {mx[1]-mn[1]:6.1f} x {mx[2]-mn[2]:6.1f} mm')
