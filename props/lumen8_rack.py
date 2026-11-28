"""
Lumen 8 · Mini-Flightcase-Rack für den Puppen-Pixel-Controller
==============================================================
Teile (alle PETG, ohne Stützen druckbar):
  rack_body        Korpus mit Rack-Schienen, Rückwand mit USB-C-Einspeisung und 2 Kabeldurchführungen
  rack_lid         Frontdeckel (abnehmbar, Steckrand)
  rack_controller  4-HE-Einschub mit Schlitten für den ESP32-S3 Super Mini, USB-C-Öffnung, 2 × 3-mm-LED (DATA, ON)
  rack_power       2-HE-Einschub mit 3-mm-LED (PWR)
  rack_vent_2u     2-HE-Blende mit Lüftungsschlitzen
  rack_blank_1u    1-HE-Blindplatte (3 Stück)
  rack_blank_2u    2-HE-Blindplatte (Reserve, falls du umbauen willst)
  rack_castor      Rolle (4 Stück)
Befestigung: Stifte aus 1,75-mm-Filament (wie bei der Traverse).

Aufruf:  python3 lumen8_rack.py stl            (alle Teile)
         python3 lumen8_rack.py stl rack_body  (nur eines)
"""
import os, sys, numpy as np
import importlib.util
_spec = importlib.util.spec_from_file_location('P', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lumen8_props.py'))
P = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(P)
sd_box_mm, sd_cyl, U, D = P.sd_box_mm, P.sd_cyl, P.U, P.D
FIT, PIN_D = P.FIT, P.PIN_D

# ------------------------------------------------------------------ Maße (mm)
W, DEPTH = 56.0, 54.0              # Korpus außen (Breite x, Tiefe y; y = 0 ist die Rückwand)
T = 2.0                            # Wandstärke
HE = 6.0                           # eine Höheneinheit
N_HE = 11                          # 11 HE = 66 mm
H = 2 * T + N_HE * HE              # Höhe außen: Innenraum ist genau 11 HE hoch, keine Schlitze oben und unten
Z0 = T                             # Unterkante der untersten Höheneinheit = Boden innen
RAIL_X0 = W / 2 - T - 3.8          # Innenkante der Schienen
HOLE_X = W / 2 - T - 1.9           # Lochreihe in den Schienen
PANEL_T = 2.0
PANEL_Y1 = DEPTH - 4.0             # Vorderseite der Einschübe (4 mm hinter der Korpuskante: Platz für den Deckel)
PANEL_Y0 = PANEL_Y1 - PANEL_T
RAIL_Y0, RAIL_Y1 = PANEL_Y0 - 3.0, PANEL_Y0

# ESP32-S3 Super Mini und USB-C-Einspeiseplatine
ESP_W, ESP_L = 18.0, 22.6          # Breite, Länge (USB-C an der kurzen Seite)
PD_W, PD_L = 10.3, 16.7            # USB-C-Platine
CABLE_D = 4.6                      # Loch für LiYY 4 × 0,14 (Außen-Ø etwa 4 mm)

# Belegung von unten (Höheneinheit, Anzahl HE, Teil)
LAYOUT = [(0, 2, 'rack_power'), (2, 2, 'rack_vent_2u'), (4, 1, 'rack_blank_1u'),
          (5, 4, 'rack_controller'), (9, 1, 'rack_blank_1u'), (10, 1, 'rack_blank_1u')]

def he_z(k):
    return Z0 + k * HE

# ------------------------------------------------------------------ Korpus
def body_use(x, y, z):
    """In Einbaulage: x Breite, y Tiefe (0 = Rückwand), z Höhe."""
    d = sd_box_mm(x, y, z, -W / 2, W / 2, 0, DEPTH, 0, H, r=1.0)
    # Alu-Kantenprofil vorne und hinten (umlaufendes Band)
    for y0, y1 in ((0, 4.0), (DEPTH - 4.0, DEPTH)):
        band = D(sd_box_mm(x, y, z, -W / 2 - 0.8, W / 2 + 0.8, y0, y1, -0.8, H + 0.8, r=0.6),
                 sd_box_mm(x, y, z, -W / 2 + 0.5, W / 2 - 0.5, y0 - 1, y1 + 1, 0.5, H - 0.5))
        d = U(d, band)
    # Kugelecken
    for sx in (-1, 1):
        for yc in (3.5, DEPTH - 3.5):
            for zc in (3.5, H - 3.5):
                xc = sx * (W / 2 - 2.3)
                d = U(d, sd_box_mm(x, y, z, xc - 4.5, xc + 4.5, yc - 4.5, yc + 4.5, zc - 4.5, zc + 4.5, r=2.5))
    # Griffe an den Seiten (Bügel längs zur Tiefe)
    for sx in (-1, 1):
        xo = sx * (W / 2)
        zc = H - 18
        for yc in (DEPTH / 2 - 10, DEPTH / 2 + 10):
            d = U(d, sd_box_mm(x, y, z, min(xo, xo + sx * 3.5), max(xo, xo + sx * 3.5), yc - 1.5, yc + 1.5, zc - 2, zc + 2, r=0.5))
        d = U(d, sd_box_mm(x, y, z, min(xo + sx * 2.5, xo + sx * 4.5), max(xo + sx * 2.5, xo + sx * 4.5),
                           DEPTH / 2 - 11.5, DEPTH / 2 + 11.5, zc - 2, zc + 2, r=0.8))
        # Butterfly-Verschluss-Attrappen an der Deckelkante
        for zc2 in (H * 0.3, H * 0.7):
            d = U(d, sd_box_mm(x, y, z, min(xo, xo + sx * 1.2), max(xo, xo + sx * 1.2), DEPTH - 9, DEPTH - 4.5, zc2 - 3, zc2 + 3, r=0.4))
    # Rückseite und Vorderkante plan abschneiden: Ecken und Profil stehen nicht über,
    # die Rückwand liegt beim Drucken vollflächig auf dem Druckbett
    d = np.maximum(d, np.maximum(-y, y - DEPTH))
    # Innenraum erst NACH Ecken und Profil ausschneiden: so ragt nichts in den Innenraum,
    # die Frontplatten schließen oben und unten bündig, und der Deckelrand passt rundum.
    d = D(d, sd_box_mm(x, y, z, -W / 2 + T, W / 2 - T, T, DEPTH + 1, T, H - T))
    # Rack-Schienen mit Lochreihe
    for sx in (-1, 1):
        x0, x1 = sorted((sx * RAIL_X0, sx * (W / 2 - T + 0.5)))
        d = U(d, sd_box_mm(x, y, z, x0, x1, RAIL_Y0, RAIL_Y1, T - 0.5, H - T + 0.5))
        for k in range(N_HE):
            d = D(d, sd_cyl(x, y, z, 'y', (sx * HOLE_X, he_z(k) + HE / 2), PIN_D / 2, RAIL_Y0 - 1, RAIL_Y1 + 1))
    # Rückwand: Schlitten für die USB-C-Platine (wie beim ESP32), Buchse zeigt durch das Fenster nach hinten
    pd_x, pd_z = -12.0, 10.0                     # Mitte der USB-C-Buchse
    tray_top = pd_z - 1.0 - 1.6                  # Platine 1 mm + halbe Buchsenhöhe
    tray = sd_box_mm(x, y, z, pd_x - PD_W / 2 - 1.4, pd_x + PD_W / 2 + 1.4, T - 0.5, T + PD_L + 1.4, tray_top - 1.6, tray_top)
    walls = D(sd_box_mm(x, y, z, pd_x - PD_W / 2 - 1.4, pd_x + PD_W / 2 + 1.4, T - 0.5, T + PD_L + 1.4, tray_top - 0.5, tray_top + 1.2),
              sd_box_mm(x, y, z, pd_x - PD_W / 2 - 0.15, pd_x + PD_W / 2 + 0.15, T - 1, T + PD_L + 0.15, tray_top, tray_top + 2))
    d = U(d, U(tray, walls))
    for sx in (-1, 1):                           # Stützen zum Boden
        xs = pd_x + sx * (PD_W / 2 + 0.6)
        d = U(d, sd_box_mm(x, y, z, xs - 0.8, xs + 0.8, T - 0.5, T + 8, T - 0.5, tray_top - 1))
    d = D(d, sd_box_mm(x, y, z, pd_x - 4.8, pd_x + 4.8, -1, T + 1, pd_z - 1.9, pd_z + 1.9, r=0.4))
    d = D(d, sd_box_mm(x, y, z, pd_x - 3, pd_x + 3, T + PD_L - 2, T + PD_L + 3, tray_top - 3, tray_top + 0.5))   # Kabelschlitz hinten im Schlitten
    # Rückwand: 2 Kabeldurchführungen mit Kabelbinder-Ösen darüber
    for cx in (8.0, 17.0):
        d = D(d, sd_cyl(x, y, z, 'y', (cx, 10.0), CABLE_D / 2, -1, T + 1))
        eye = sd_box_mm(x, y, z, cx - 3, cx + 3, T - 0.5, T + 5, 15, 19)
        eye = D(eye, sd_box_mm(x, y, z, cx - 4, cx + 4, T + 1.0, T + 4.0, 15.8, 17.6))   # Tunnel für Kabelbinder
        d = U(d, eye)
    # Dome für die Rollen im Boden
    for sx in (-1, 1):
        for yc in (9.0, DEPTH - 14.0):
            d = U(d, sd_cyl(x, y, z, 'z', (sx * (W / 2 - 8), yc), 3.0, T - 0.5, 7))
            d = D(d, sd_cyl(x, y, z, 'z', (sx * (W / 2 - 8), yc), PIN_D / 2, -2, 6))
    return d

def rack_body(x, y, z):
    # Druck: Rückwand auf dem Druckbett → Druck-z = Tiefe, Druck-y = Höhe
    return body_use(x, z, -y)     # Drehung, keine Spiegelung

# ------------------------------------------------------------------ Frontdeckel
LID_DEPTH = 7.0
def lid_use(x, y, z):
    """y = 0 ist die Außenseite des Deckels, y wächst Richtung Korpus."""
    d = sd_box_mm(x, y, z, -W / 2 - 0.8, W / 2 + 0.8, 0, LID_DEPTH, -0.8, H + 0.8, r=1.0)
    d = D(d, sd_box_mm(x, y, z, -W / 2 + 1.2, W / 2 - 1.2, 2.0, LID_DEPTH + 1, 1.2, H - 1.2))
    # Steckrand, greift 3 mm in den Korpus
    ri = (W / 2 - T - FIT, H - T - FIT)
    rim = D(sd_box_mm(x, y, z, -ri[0], ri[0], LID_DEPTH - 0.5, LID_DEPTH + 3, T + FIT, H - T - FIT),
            sd_box_mm(x, y, z, -ri[0] + 1.4, ri[0] - 1.4, LID_DEPTH - 1, LID_DEPTH + 4, T + FIT + 1.4, H - T - FIT - 1.4))
    d = U(d, rim)
    for sx in (-1, 1):
        for zc in (3.5, H - 3.5):
            xc = sx * (W / 2 - 2.3)
            d = U(d, sd_box_mm(x, y, z, xc - 4.5, xc + 4.5, 0, LID_DEPTH, zc - 4.5, zc + 4.5, r=2.5))
    # Griffmulde-Attrappe in der Mitte
    d = D(d, sd_box_mm(x, y, z, -12, 12, -1, 0.8, H / 2 - 4, H / 2 + 4, r=1.0))
    return d

def rack_lid(x, y, z):
    return lid_use(x, z, -y)

# ------------------------------------------------------------------ Einschübe
PANEL_W = 2 * (W / 2 - T - FIT)

def panel_use(x, y, z, n):
    """Frontplatte: y = 0 Vorderseite, z = 0 Unterkante. Stiftlöcher in der oberen und unteren HE."""
    h = n * HE - 0.3
    d = sd_box_mm(x, y, z, -PANEL_W / 2, PANEL_W / 2, 0, PANEL_T, 0.15, h + 0.15, r=0.3)
    for sx in (-1, 1):
        for k in sorted({0, n - 1}):
            zc = k * HE + HE / 2
            d = D(d, sd_cyl(x, y, z, 'y', (sx * HOLE_X, zc), PIN_D / 2, -1, PANEL_T + 1))
            d = D(d, sd_cyl(x, y, z, 'y', (sx * HOLE_X, zc), 1.6, -1, 0.5))        # Senkung = „Rack-Schraube“
    return d

def led_hole(x, y, z, xc, zc):
    return sd_cyl(x, y, z, 'y', (xc, zc), 1.55, -1, PANEL_T + 1)                   # 3-mm-LED, stramm

ESP_TRAY_Z = 8.0      # Oberkante Schlitten über der Unterkante des Einschubs
USB_Z = ESP_TRAY_Z + 1.0 + 1.6

def controller_use(x, y, z):
    d = panel_use(x, y, z, 4)
    # Schlitten für den ESP32, hängt hinten an der Frontplatte
    tray = sd_box_mm(x, y, z, -ESP_W / 2 - 3, ESP_W / 2 + 3, PANEL_T - 0.5, PANEL_T + ESP_L + 6, ESP_TRAY_Z - 1.6, ESP_TRAY_Z)
    walls = D(sd_box_mm(x, y, z, -ESP_W / 2 - 1.4, ESP_W / 2 + 1.4, PANEL_T - 0.5, PANEL_T + ESP_L + 1.4, ESP_TRAY_Z - 0.5, ESP_TRAY_Z + 1.2),
              sd_box_mm(x, y, z, -ESP_W / 2 - 0.15, ESP_W / 2 + 0.15, PANEL_T - 1, PANEL_T + ESP_L + 0.15, ESP_TRAY_Z, ESP_TRAY_Z + 2))
    d = U(d, U(tray, walls))
    for sx in (-1, 1):                                                              # Versteifungen
        d = U(d, sd_box_mm(x, y, z, sx * (ESP_W / 2 + 2.2) - 0.8, sx * (ESP_W / 2 + 2.2) + 0.8, PANEL_T - 0.5, PANEL_T + 10, 0.5, ESP_TRAY_Z))
    # USB-C: vorne Senkung für den Stecker, hinten Durchbruch für die Buchse
    d = D(d, sd_box_mm(x, y, z, -6.6, 6.6, -1, PANEL_T - 0.5, USB_Z - 3.7, USB_Z + 3.7, r=1.2))
    d = D(d, sd_box_mm(x, y, z, -4.8, 4.8, -1, PANEL_T + 1, USB_Z - 1.9, USB_Z + 1.9, r=0.8))
    d = D(d, led_hole(x, y, z, 14.0, USB_Z))       # DATA
    d = D(d, led_hole(x, y, z, 19.0, USB_Z))       # ON
    # Kabelschlitz im Schlitten-Ende
    d = D(d, sd_box_mm(x, y, z, -4, 4, PANEL_T + ESP_L + 2, PANEL_T + ESP_L + 7, ESP_TRAY_Z - 3, ESP_TRAY_Z + 1))
    return d

def power_use(x, y, z):
    d = panel_use(x, y, z, 2)
    d = D(d, led_hole(x, y, z, 19.0, HE))          # PWR
    for k in range(4):                              # Zierschlitze
        xc = -16 + k * 3.2
        d = D(d, sd_box_mm(x, y, z, xc - 0.8, xc + 0.8, -1, 0.8, 3, 2 * HE - 3, r=0.4))
    return d

def vent_use(x, y, z):
    d = panel_use(x, y, z, 2)
    for k in range(9):
        xc = -16 + k * 4
        d = D(d, sd_box_mm(x, y, z, xc - 1, xc + 1, -1, PANEL_T + 1, 2.5, 2 * HE - 2.8, r=0.5))
    return d

def blank_use(n):
    return lambda x, y, z: panel_use(x, y, z, n)

def as_print(f):
    # Druck: Frontseite auf dem Druckbett → Druck-z = Einbau-y
    return lambda x, y, z: f(x, z, y)

# ------------------------------------------------------------------ Rolle
def rack_castor(x, y, z):
    """Platte auf dem Druckbett, Rolle oben. Stiftloch geht in den Dom im Boden des Korpus."""
    d = sd_box_mm(x, y, z, -4, 4, -4, 4, 0, 1.5, r=0.6)
    d = U(d, sd_box_mm(x, y, z, -2.2, 2.2, -2, 2, 1, 4.2, r=0.4))
    d = U(d, sd_cyl(x, y, z, 'x', (0, 6.3), 2.8, -1.6, 1.6))
    d = D(d, sd_cyl(x, y, z, 'z', (0, 0), PIN_D / 2, -1, 3.2))
    return d

PARTS = {
    'rack_body':       (rack_body, (-W / 2 - 6, W / 2 + 6, -H - 2, 2, -2, DEPTH + 2), 0.32),
    'rack_lid':        (rack_lid, (-W / 2 - 2, W / 2 + 2, -H - 2, 2, -1, LID_DEPTH + 4), 0.27),
    'rack_controller': (as_print(controller_use), (-W / 2, W / 2, -1, 4 * HE + 1, -1, PANEL_T + ESP_L + 8), 0.17),
    'rack_power':      (as_print(power_use), (-W / 2, W / 2, -1, 2 * HE + 1, -1, PANEL_T + 1), 0.17),
    'rack_vent_2u':    (as_print(vent_use), (-W / 2, W / 2, -1, 2 * HE + 1, -1, PANEL_T + 1), 0.17),
    'rack_blank_1u':   (as_print(blank_use(1)), (-W / 2, W / 2, -1, HE + 1, -1, PANEL_T + 1), 0.17),
    'rack_blank_2u':   (as_print(blank_use(2)), (-W / 2, W / 2, -1, 2 * HE + 1, -1, PANEL_T + 1), 0.17),
    'rack_castor':     (rack_castor, (-5, 5, -5, 5, -1, 10), 0.12),
}

if __name__ == '__main__':
    out = sys.argv[1] if len(sys.argv) > 1 else 'stl'
    os.makedirs(out, exist_ok=True)
    only = sys.argv[2:]
    for name, (fn, bounds, h) in PARTS.items():
        if only and name not in only:
            continue
        verts, faces = P.build(fn, bounds, h)
        verts[:, 2] -= verts[:, 2].min()
        P.write_stl(os.path.join(out, f'{name}.stl'), verts, faces)
        mn, mx = verts.min(0), verts.max(0)
        print(f'{name:16s} {len(faces):7d} Dreiecke  {mx[0]-mn[0]:6.1f} x {mx[1]-mn[1]:6.1f} x {mx[2]-mn[2]:6.1f} mm')
