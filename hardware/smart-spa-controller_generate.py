#!/usr/bin/env python3
"""Smart-SPA controller board, rev A draft -> KiCad 7 .kicad_pcb

Generates footprints, routes the board on a 1.27 mm grid, checks clearances and
connectivity, and writes the board file plus a preview image.
Coordinates: mm, origin at the top-left board corner. U = 2.54 mm.
"""
import heapq, math, uuid, sys

U, G = 2.54, 1.27
BW, BH = 100.0, 100.0
OX, OY = 50.0, 40.0            # position of the board on the KiCad page
CLR = 0.2                      # copper clearance used by the router and the checks
EDGE = 1.4                     # keep copper this far from the board edge

W = {"thin": 0.3, "mid": 0.5, "wide": 1.0}
WIDE = {"+12V", "GND", "LED_DRAIN", "MASTER_DRAIN", "ESTOP_OUT"}
MID = {"+5V", "+3V3", "ESP_5V"} | {f"K{i}" for i in range(1, 8)}

nets = {"": 0}


def net(name):
    if name is None:
        return 0
    if name not in nets:
        nets[name] = len(nets)
    return nets[name]


def width(name):
    return W["wide"] if name in WIDE else W["mid"] if name in MID else W["thin"]


class FP:
    def __init__(self, ref, val, lib):
        self.ref, self.val, self.lib = ref, val, lib
        self.pads = []     # (num, x, y, size, drill, netname, npth)
        self.crt = None
        self.silk = []     # line segments (x1, y1, x2, y2)
        self.circ = []     # (x, y, r)
        self.under = False  # sits under the ESP32 module: skip overlap check vs A1

    def pad(self, num, x, y, size, drill, n, npth=False):
        self.pads.append((str(num), round(x, 3), round(y, 3), size, drill, n, npth))

    def box(self, x1, y1, x2, y2):
        self.crt = (min(x1, x2), min(y1, y2), max(x1, x2), max(y1, y2))

    def rect(self, x1, y1, x2, y2):
        self.silk += [(x1, y1, x2, y1), (x2, y1, x2, y2), (x2, y2, x1, y2), (x1, y2, x1, y1)]


fps = []


def bbox(pts, along, across, d):
    xs = [p[0] for p in pts]; ys = [p[1] for p in pts]
    ax, ay = (along, across) if d[0] != 0 else (across, along)
    return min(xs) - ax, min(ys) - ay, max(xs) + ax, max(ys) + ay


def two_pin(ref, val, lib, x, y, d, pitch, n1, n2, size, drill, along, across, body=None):
    f = FP(ref, val, lib)
    p1 = (x * U, y * U); p2 = (x * U + d[0] * pitch, y * U + d[1] * pitch)
    f.pad(1, *p1, size, drill, n1); f.pad(2, *p2, size, drill, n2)
    f.box(*bbox([p1, p2], along, across, d))
    if body:
        bl, bw = body
        cx, cy = (p1[0] + p2[0]) / 2, (p1[1] + p2[1]) / 2
        hx, hy = (bl / 2, bw / 2) if d[0] != 0 else (bw / 2, bl / 2)
        f.rect(cx - hx, cy - hy, cx + hx, cy + hy)
    fps.append(f)
    return f


def res(ref, val, x, y, d, n1, n2):
    return two_pin(ref, val, "SmartSpa:R_Axial_P10.16mm", x, y, d, 4 * U, n1, n2, 1.6, 0.8,
                   1.05, 1.4, (6.3, 2.4))


def cap(ref, val, x, y, d, n1, n2):
    return two_pin(ref, val, "SmartSpa:C_Radial_P5.08mm", x, y, d, 2 * U, n1, n2, 1.6, 0.8,
                   1.3, 1.6, (7.0, 2.6))


def diode(ref, val, x, y, d, nk, na):
    f = two_pin(ref, val, "SmartSpa:D_DO-41_P10.16mm", x, y, d, 4 * U, nk, na, 2.0, 1.1,
                1.3, 1.4, (5.2, 2.7))
    # cathode band next to pad 1
    px, py = x * U + d[0] * 3.0, y * U + d[1] * 3.0
    if d[0] != 0:
        f.silk.append((px, py - 1.35, px, py + 1.35))
    else:
        f.silk.append((px - 1.35, py, px + 1.35, py))
    return f


def elcap(ref, val, x, y, d, nplus, nminus):
    f = FP(ref, val, "SmartSpa:CP_Radial_D10mm_P5.08mm")
    p1 = (x * U, y * U); p2 = (x * U + d[0] * 2 * U, y * U + d[1] * 2 * U)
    f.pad(1, *p1, 2.0, 1.0, nplus); f.pad(2, *p2, 2.0, 1.0, nminus)
    cx, cy = (p1[0] + p2[0]) / 2, (p1[1] + p2[1]) / 2
    f.box(cx - 5.4, cy - 5.4, cx + 5.4, cy + 5.4)
    f.circ.append((cx, cy, 5.1))
    # "+" marker outside pad 1
    mx, my = p1[0] - d[0] * 2.2 + abs(d[1]) * 2.2, p1[1] - d[1] * 2.2 - abs(d[0]) * 2.2
    f.silk += [(mx - 0.6, my, mx + 0.6, my), (mx, my - 0.6, mx, my + 0.6)]
    fps.append(f)
    return f


ROT = {0: ((0, 1), (1, 0)), 90: ((-1, 0), (0, 1)), 180: ((0, -1), (-1, 0)), 270: ((1, 0), (0, -1))}


def dip(ref, val, x, y, n, rot, netlist):
    a, p = ROT[rot]
    f = FP(ref, val, f"SmartSpa:DIP-{n}_W7.62mm")
    h = n // 2
    pts = []
    for i in range(n):
        if i < h:
            px, py = x + a[0] * i + 0 * p[0], y + a[1] * i
        else:
            j = n - 1 - i
            px, py = x + a[0] * j + 3 * p[0], y + a[1] * j + 3 * p[1]
        pts.append((px * U, py * U))
        f.pad(i + 1, px * U, py * U, 1.6, 0.8, netlist[i])
    xs = [q[0] for q in pts]; ys = [q[1] for q in pts]
    f.box(min(xs) - 1.5, min(ys) - 1.5, max(xs) + 1.5, max(ys) + 1.5)
    # body outline between the rows, and a pin-1 dot
    if a[0] == 0:
        f.rect(min(xs) + 1.3, min(ys) - 1.2, max(xs) - 1.3, max(ys) + 1.2)
    else:
        f.rect(min(xs) - 1.2, min(ys) + 1.3, max(xs) + 1.2, max(ys) - 1.3)
    f.circ.append((x * U + p[0] * 1.9, y * U + p[1] * 1.9, 0.35))
    fps.append(f)
    return f


def header(ref, val, x, y, d, netlist, lib="SmartSpa:PinHeader_P2.54mm"):
    f = FP(ref, val, f"{lib}_1x{len(netlist):02d}")
    pts = []
    for i, n in enumerate(netlist):
        px, py = (x + d[0] * i) * U, (y + d[1] * i) * U
        pts.append((px, py)); f.pad(i + 1, px, py, 1.7, 1.0, n)
    b = bbox(pts, 1.75, 1.75, d); f.box(*b)
    f.rect(b[0] + 0.4, b[1] + 0.4, b[2] - 0.4, b[3] - 0.4)
    # pin-1 dot
    f.circ.append((pts[0][0] - d[0] * 2.3 - abs(d[1]) * 2.3, pts[0][1] - d[1] * 2.3 - abs(d[0]) * 2.3, 0.3))
    fps.append(f)
    return f


def term(ref, val, x, y, d, n1, n2):
    f = FP(ref, val, "SmartSpa:TerminalBlock_1x02_P5.08mm")
    p1 = (x * U, y * U); p2 = ((x + 2 * d[0]) * U, (y + 2 * d[1]) * U)
    f.pad(1, *p1, 2.6, 1.3, n1); f.pad(2, *p2, 2.6, 1.3, n2)
    b = bbox([p1, p2], 2.54, 5.2, d); f.box(*b); f.rect(*b)
    fps.append(f)
    return f


def inline3(ref, val, lib, x, y, d, netlist, size, drill, along, side_a, side_b):
    """Three in-line pins. side_a / side_b: body extent on the two sides of the pin row."""
    f = FP(ref, val, lib)
    pts = []
    for i, n in enumerate(netlist):
        px, py = (x + d[0] * i) * U, (y + d[1] * i) * U
        pts.append((px, py)); f.pad(i + 1, px, py, size, drill, n)
    xs = [q[0] for q in pts]; ys = [q[1] for q in pts]
    if d[0] != 0:
        f.box(min(xs) - along, ys[0] - side_a, max(xs) + along, ys[0] + side_b)
    else:
        f.box(xs[0] - side_a, min(ys) - along, xs[0] + side_b, max(ys) + along)
    f.rect(*f.crt)
    f.circ.append((pts[0][0] - d[0] * 2.0, pts[0][1] - d[1] * 2.0, 0.3))
    fps.append(f)
    return f


def hole(ref, x, y):
    f = FP(ref, "M3", "SmartSpa:MountingHole_3.2mm")
    f.pad("", x, y, 3.2, 3.2, None, npth=True)
    f.box(x - 3.2, y - 3.2, x + 3.2, y + 3.2)
    f.circ.append((x, y, 3.0))
    fps.append(f)


# ------------------------------------------------------------------ placement
for i, (hx, hy) in enumerate([(4, 4), (96, 4), (4, 96), (96, 96)]):
    hole(f"H{i + 1}", hx, hy)

# ESP32 38-pin dev board, USB end at the top edge. Left column = J3 (CLK..GND),
# right column = J2 (5V..3V3), doubled for 22.86 mm and 25.4 mm row spacing.
EL = ["CLK", "SD0", "SD1", "IO15", "IO2", "IO0", "IO4", "IO16", "IO17", "IO5", "IO18", "IO19",
      "GND", "IO21", "RXD0", "TXD0", "IO22", "IO23", "GND"]
ER = ["5V", "CMD", "SD3", "SD2", "IO13", "GND", "IO12", "IO14", "IO27", "IO26", "IO25", "IO33",
      "IO32", "IO35", "IO34", "VN", "VP", "EN", "3V3"]
ESPNET = {"IO4": "BTN_3V3", "IO16": "CLK_3V3", "IO17": "DISP_3V3", "GND": "GND", "IO21": "SDA",
          "IO22": "SCL", "5V": "ESP_5V", "IO27": "IO27", "IO26": "IO26", "IO25": "LED_CTRL",
          "IO33": "IO33", "IO32": "MASTER_CTRL", "IO35": "SENS_B", "IO34": "SENS_A", "3V3": "+3V3"}
EXL, EXR, EY = 16, 25, 3
a1 = FP("A1", "ESP32 DevKitC 38-pin", "SmartSpa:ESP32_DevKitC_38pin_dual_row")
for i in range(19):
    a1.pad(38 - i, EXL * U, (EY + i) * U, 1.7, 1.0, ESPNET.get(EL[i]))
    for xr in (EXR, EXR + 1):
        a1.pad(19 - i, xr * U, (EY + i) * U, 1.7, 1.0, ESPNET.get(ER[i]))
a1.rect(EXL * U - 1.6, EY * U - 1.6, EXL * U + 1.6, (EY + 18) * U + 1.6)
a1.rect(EXR * U - 1.6, EY * U - 1.6, (EXR + 1) * U + 1.6, (EY + 18) * U + 1.6)
a1.strips = [(EXL * U - 1.75, EY * U - 1.75, EXL * U + 1.75, (EY + 18) * U + 1.75),
             (EXR * U - 1.75, EY * U - 1.75, (EXR + 1) * U + 1.75, (EY + 18) * U + 1.75)]
a1.box(EXL * U - 1.75, EY * U - 1.75, (EXR + 1) * U + 1.75, (EY + 18) * U + 1.75)
fps.append(a1)

# Panel connector and level-shifter module socket (top left)
header("J1", "PANEL", 4, 2, (1, 0), ["+5V", "GND", "CLK_5V", "DISP_5V", "BTN_5V"])
a2 = FP("A2", "Level shifter 4-ch BSS138", "SmartSpa:LevelShifter_4ch_module_W10.16mm")
HV = ["CLK_5V", "DISP_5V", "+5V", "GND", "BTN_5V", None]
LV = ["CLK_3V3", "DISP_3V3", "+3V3", "GND", "BTN_3V3", None]
for i in range(6):
    a2.pad(f"H{i + 1}", (4 + i) * U, 5 * U, 1.7, 1.0, HV[i])
    a2.pad(f"L{i + 1}", (4 + i) * U, 9 * U, 1.7, 1.0, LV[i])
a2.box(4 * U - 1.75, 5 * U - 1.75, 9 * U + 1.75, 9 * U + 1.75)
a2.rect(*a2.crt)
fps.append(a2)

# MOSFET outputs (left edge)
term("J10", "LIGHT", 2, 11, (0, 1), "+12V", "LED_DRAIN")
term("J11", "E-STOP", 2, 15, (0, 1), "+12V", "ESTOP_OUT")
term("J12", "MASTER", 2, 19, (0, 1), "ESTOP_OUT", "MASTER_DRAIN")
inline3("Q1", "IRLZ44N", "SmartSpa:TO-220-3_Vertical", 6, 11, (0, 1), ["G_LED", "LED_DRAIN", "GND"],
        1.8, 1.1, 2.8, 2.0, 3.6)
inline3("Q2", "IRLZ44N", "SmartSpa:TO-220-3_Vertical", 6, 17, (0, 1), ["G_MASTER", "MASTER_DRAIN", "GND"],
        1.8, 1.1, 2.8, 2.0, 3.6)
res("R8", "220", 9, 11, (1, 0), "G_LED", "LED_CTRL")
res("R9", "10k", 9, 13, (1, 0), "G_LED", "GND")
header("J13", "EXPANSION", 9, 15, (1, 0), ["+3V3", "GND", "IO26", "IO27", "IO33", "MCP_RST"])
res("R10", "220", 9, 17, (1, 0), "G_MASTER", "MASTER_CTRL")
res("R11", "10k", 9, 19, (1, 0), "G_MASTER", "GND")
diode("D1", "1N4007", 9, 21, (1, 0), "ESTOP_OUT", "MASTER_DRAIN")

# Parts under the ESP32 module (low profile only)
for f in (res("R1", "4.7k", 18, 16, (1, 0), "SDA", "+3V3"),
          res("R2", "4.7k", 18, 20, (1, 0), "SCL", "+3V3"),
          res("R6", "15k", 19, 14, (1, 0), "GND", "SENS_B"),
          res("R5", "15k", 19, 18, (1, 0), "GND", "SENS_A")):
    f.under = True

# Power input and 5 V regulator (top right)
header("JP1", "5V to ESP32", 28, 3, (0, 1), ["ESP_5V", "+5V"])
elcap("C1", "470u 25V", 33, 3, (-1, 0), "+12V", "GND")
term("J2", "12V IN", 37, 5, (0, 1), "+12V", "GND")
inline3("U4", "R-78E5.0-1.0", "SmartSpa:SIP-3_DCDC", 29, 9, (1, 0), ["+12V", "GND", "+5V"],
        1.7, 1.0, 3.6, 6.6, 6.6)
header("J3", "BUCK MODULE", 34, 8, (0, 1), ["+12V", "GND", "GND", "+5V"])

# Sensors and heater cutoff (right)
term("J4", "NTC A", 37, 10, (0, 1), "+3V3", "SENS_A")
term("J5", "NTC B", 37, 14, (0, 1), "+3V3", "SENS_B")
inline3("RV1", "3296W-103 10k", "SmartSpa:Trimmer_3296W", 28, 13, (0, 1), ["+3V3", "VREF", "GND"],
        1.5, 0.8, 2.3, 2.6, 2.6)
dip("U3", "LM393", 30, 13, 8, 0, ["NODE_X", "SENS_B", "VREF", "GND", "GND", "GND", None, "+5V"])
cap("C4", "100n", 28, 17, (0, 1), "SENS_A", "GND")
cap("C3", "100n", 30, 18, (1, 0), "GND", "+5V")
cap("C5", "100n", 34, 18, (1, 0), "SENS_B", "GND")
res("R7", "470k", 30, 20, (1, 0), "NODE_X", "VREF")
header("J6", "TEST", 29, 22, (1, 0), ["NODE_X", "VREF", "GND"])

# I/O expander, relay driver and coil terminals (bottom)
MCP = [None] * 8 + ["+3V3", "GND", None, "SCL", "SDA", None, "GND", "GND", "GND", "MCP_RST", None, None,
                    "PA0", "PA1", "PA2", "PA3", "PA4", "PA5", "PA6", None]
dip("U1", "MCP23017", 3, 29, 28, 270, MCP)
ULN = [None, "PA6", "PA5", "PA4", "NODE_X", "PA2", "PA1", "PA0", "GND",
       "+12V", "K1", "K2", "K3", "K4", "K5", "K6", "K7", None]
dip("U2", "ULN2803A", 26, 26, 18, 90, ULN)
res("R4", "1k", 13, 24, (1, 0), "PA3", "NODE_X")
cap("C2", "100n", 10, 31, (1, 0), "+3V3", "GND")
res("R3", "10k", 14, 31, (1, 0), "MCP_RST", "+3V3")
KNAME = ["P1 LOW", "P1 HIGH", "PUMP 2", "HEATER", "OZONE", "CIRC", "SPARE"]
for k in range(7):
    term(f"J{20 + k + 1}", f"K{k + 1} {KNAME[k]}", 4 + 4 * k, 37, (1, 0), "+12V", f"K{k + 1}")

# silkscreen labels: (text, x, y, size, justify, angle)
labels = [
    ("Smart-SPA controller", 82.0, 70.0, 1.3, "c", 0),
    ("rev A DRAFT 2026-12-22", 82.0, 73.0, 1.0, "c", 0),
    ("USB", 53.3, 3.0, 1.0, "c", 0),
    ("ESP32 DevKitC 38-pin", 53.3, 27.0, 1.0, "c", 0),
    ("rows 22.86 or 25.4 mm", 53.3, 29.0, 0.8, "c", 0),
    ("CLK", 43.0, 7.6, 0.7, "l", 0), ("GND", 43.0, 53.3, 0.7, "l", 0),
    ("5V", 61.2, 7.6, 0.7, "r", 0), ("3V3", 61.2, 53.3, 0.7, "r", 0),
    ("PANEL: 5V GND CLK DSP BTN", 8.6, 8.2, 0.7, "l", 0),
    ("HV", 26.0, 12.7, 0.8, "l", 0), ("LV", 26.0, 22.9, 0.8, "l", 0),
    ("+12V", 88.4, 13.9, 0.8, "r", 0), ("GND", 88.4, 16.9, 0.8, "r", 0),
    ("NTC A", 88.5, 30.6, 0.7, "r", 0), ("NTC B", 88.5, 38.1, 0.7, "r", 0),
    ("- LIGHT +", 11.8, 30.5, 0.8, "c", 90), ("E-STOP", 11.8, 40.6, 0.8, "c", 90),
    ("- MASTER +", 11.8, 50.8, 0.8, "c", 90),
    ("TEST: X VREF GND", 73.0, 59.0, 0.7, "l", 0),
    ("EXP: 3V3 GND 26 27 33 RST", 21.6, 35.5, 0.6, "l", 0),
    ("5V>ESP", 71.1, 14.0, 0.6, "c", 0),
]
for k in range(7):
    labels.append((f"K{k + 1} {KNAME[k]}", (5 + 4 * k) * U, 86.3, 0.75, "c", 0))
    labels.append(("+", (4 + 4 * k) * U, 87.9, 0.8, "c", 0))
    labels.append(("-", (6 + 4 * k) * U, 87.9, 0.8, "c", 0))


# ------------------------------------------------------------ placement check
def overlap(a, b, tol=0.05):
    return a[0] < b[2] - tol and b[0] < a[2] - tol and a[1] < b[3] - tol and b[1] < a[3] - tol


problems = []
for i, f in enumerate(fps):
    c = f.crt
    if c[0] < -0.2 or c[1] < -0.2 or c[2] > BW + 0.2 or c[3] > BH + 0.2:
        problems.append(f"{f.ref} outside board {c}")
    for g in fps[i + 1:]:
        boxes_f = getattr(f, "strips", [f.crt]) if (g.under) else [f.crt]
        boxes_g = getattr(g, "strips", [g.crt]) if (f.under) else [g.crt]
        if any(overlap(x, y) for x in boxes_f for y in boxes_g):
            problems.append(f"{f.ref} overlaps {g.ref}")
print("placement problems:", problems or "none")

# ------------------------------------------------------------------- routing
NXc, NYc = int(BW / G) + 1, int(BH / G) + 1
allpads = []   # (x, y, r, netid, npth)
uid = -1
for f in fps:
    for (num, x, y, size, drill, n, npth) in f.pads:
        nid = net(n)
        if nid == 0:
            nid = uid; uid -= 1
        allpads.append((x, y, size / 2 + (1.9 if npth else 0), nid, npth))

near = {}
padcell = {}
for (x, y, r, nid, npth) in allpads:
    ci, cj = round(x / G), round(y / G)
    if not npth and abs(ci * G - x) < 1e-6 and abs(cj * G - y) < 1e-6:
        padcell[(ci, cj)] = nid
    elif not npth:
        sys.exit(f"pad off grid at {x},{y}")
    for i in range(ci - 4, ci + 5):
        for j in range(cj - 4, cj + 5):
            d = math.hypot(i * G - x, j * G - y) - r
            if d < 1.6:
                near.setdefault((i, j), []).append((nid, d))

occ = [dict(), dict()]
for c, nid in padcell.items():
    occ[0][c] = nid; occ[1][c] = nid


def ok(c, nid, hw):
    i, j = c
    if i * G < EDGE or j * G < EDGE or i * G > BW - EDGE or j * G > BH - EDGE:
        return False
    for (n2, d) in near.get(c, ()):
        if n2 != nid and d < hw + CLR - 1e-9:
            return False
    return True


segments = []   # (x1, y1, x2, y2, layer, width, netid)
vias = []       # (x, y, size, drill, netid)
DIRS = [(1, 0), (-1, 0), (0, 1), (0, -1)]


def route_net(name, w=None):
    nid = nets[name]
    w = w or width(name)
    hw = w / 2
    vr = max(0.4, hw)
    cells = [c for c, n in padcell.items() if n == nid]
    if len(cells) < 2:
        return True
    cells.sort()
    tree = set()
    for l in (0, 1):
        tree.add((cells[0][0], cells[0][1], l))
    # include anything already routed on this net
    for l in (0, 1):
        for c, n in occ[l].items():
            if n == nid and c not in padcell:
                tree.add((c[0], c[1], l))
    todo = set(cells[1:])
    okc = {}

    def allowed(c):
        if c not in okc:
            okc[c] = ok(c, nid, hw)
        return okc[c]

    while todo:
        dist, prev, pq = {}, {}, []
        for (i, j, l) in tree:
            s = (i, j, l, 4)
            dist[s] = 0.0
            heapq.heappush(pq, (0.0, s))
        goal = None
        while pq:
            d, s = heapq.heappop(pq)
            if d > dist.get(s, 1e18):
                continue
            i, j, l, dr = s
            if (i, j) in todo:
                goal = s
                break
            for k, (dx, dy) in enumerate(DIRS):
                c = (i + dx, j + dy)
                o = occ[l].get(c)
                if o is not None and o != nid:
                    continue
                if o != nid and not allowed(c):
                    continue
                if c in padcell and padcell[c] != nid:
                    continue
                cost = 1.0 + (0.6 if (dr != 4 and dr != k) else 0.0)
                if (l == 0 and dx == 0) or (l == 1 and dy == 0):
                    cost += 0.25
                ns = (c[0], c[1], l, k)
                nd = d + cost
                if nd < dist.get(ns, 1e18):
                    dist[ns] = nd; prev[ns] = s
                    heapq.heappush(pq, (nd, ns))
            # layer change
            c = (i, j)
            l2 = 1 - l
            o2 = occ[l2].get(c)
            own_pad = padcell.get(c) == nid
            if own_pad or (o2 is None and ok(c, nid, vr) and occ[l].get(c) in (None, nid)):
                ns = (i, j, l2, 4)
                nd = d + (0.0 if own_pad else 8.0)
                if nd < dist.get(ns, 1e18):
                    dist[ns] = nd; prev[ns] = s
                    heapq.heappush(pq, (nd, ns))
        if goal is None:
            return False
        # walk back
        path = [goal]
        while path[-1] in prev:
            path.append(prev[path[-1]])
        path.reverse()
        for a, b in zip(path, path[1:]):
            if a[2] != b[2]:
                if padcell.get((a[0], a[1])) != nid:
                    vias.append((a[0] * G, a[1] * G, 2 * vr, 0.4 if vr <= 0.4 else 0.5, nid))
                    occ[0][(a[0], a[1])] = nid; occ[1][(a[0], a[1])] = nid
            else:
                segments.append((a[0] * G, a[1] * G, b[0] * G, b[1] * G, a[2], w, nid))
        for (i, j, l, _) in path:
            occ[l][(i, j)] = nid
            tree.add((i, j, l))
        gi, gj = goal[0], goal[1]
        todo.discard((gi, gj))
        tree.add((gi, gj, 0)); tree.add((gi, gj, 1))
    return True


def span(name):
    nid = nets[name]
    cs = [c for c, n in padcell.items() if n == nid]
    return (max(c[0] for c in cs) - min(c[0] for c in cs)) + (max(c[1] for c in cs) - min(c[1] for c in cs))


names = [n for n in nets if n]
thin = sorted([n for n in names if n not in WIDE and n not in MID], key=span)
order = ["+12V", "LED_DRAIN", "MASTER_DRAIN", "ESTOP_OUT"] + [f"K{i}" for i in range(1, 8)] \
    + thin + ["ESP_5V", "+5V", "+3V3", "GND"]
if len(sys.argv) > 1 and sys.argv[1] == "order":
    print(order)
failed = []
for n in order:
    if not route_net(n):
        # retry narrower before giving up
        if width(n) > W["mid"] and route_net(n, W["mid"]):
            print(f"note: {n} finished with 0.5 mm tracks in places")
        else:
            failed.append(n)
print("unrouted nets:", failed or "none")


# merge collinear unit segments
def merge(segs):
    out = []
    by = {}
    for s in segs:
        x1, y1, x2, y2, l, w, n = s
        if (x1, y1) > (x2, y2):
            x1, y1, x2, y2 = x2, y2, x1, y1
        horiz = abs(y1 - y2) < 1e-9
        key = (l, w, n, horiz, round(y1 if horiz else x1, 3))
        by.setdefault(key, set()).add((round(x1 if horiz else y1, 3), round(x2 if horiz else y2, 3)))
    for (l, w, n, horiz, c), ivs in by.items():
        ivs = sorted(ivs)
        cur = list(ivs[0])
        for a, b in ivs[1:]:
            if a <= cur[1] + 1e-6:
                cur[1] = max(cur[1], b)
            else:
                out.append((cur[0], cur[1])); cur = [a, b]
        out.append((cur[0], cur[1]))
        for a, b in [out.pop() for _ in range(len(out))]:
            merged.append((a, c, b, c, l, w, n) if horiz else (c, a, c, b, l, w, n))
    return merged


merged = []
merge(segments)
segments = merged


# ---------------------------------------------------------------- self-checks
def pt_seg(px, py, s):
    x1, y1, x2, y2 = s[:4]
    dx, dy = x2 - x1, y2 - y1
    L2 = dx * dx + dy * dy
    t = 0 if L2 == 0 else max(0, min(1, ((px - x1) * dx + (py - y1) * dy) / L2))
    return math.hypot(px - x1 - t * dx, py - y1 - t * dy)


def seg_seg(a, b):
    # axis-aligned segments: distance between two rectangles' centre lines
    ax1, ay1, ax2, ay2 = a[:4]; bx1, by1, bx2, by2 = b[:4]
    dx = max(0, max(min(ax1, ax2), min(bx1, bx2)) - min(max(ax1, ax2), max(bx1, bx2)))
    dy = max(0, max(min(ay1, ay2), min(by1, by2)) - min(max(ay1, ay2), max(by1, by2)))
    return math.hypot(dx, dy)


viol = []
worst = 9.9
for s in segments:
    for (x, y, r, nid, npth) in allpads:
        if nid != s[6]:
            g = pt_seg(x, y, s) - r - s[5] / 2
            worst = min(worst, g)
            if g < CLR - 1e-6:
                viol.append(("seg-pad", s, (x, y), round(g, 3)))
    for (x, y, size, drill, nid) in vias:
        if nid != s[6]:
            g = pt_seg(x, y, s) - size / 2 - s[5] / 2
            worst = min(worst, g)
            if g < CLR - 1e-6:
                viol.append(("seg-via", s, (x, y), round(g, 3)))
    if min(s[0], s[2]) < EDGE - 1e-6 or min(s[1], s[3]) < EDGE - 1e-6 or max(s[0], s[2]) > BW - EDGE + 1e-6 \
            or max(s[1], s[3]) > BH - EDGE + 1e-6:
        viol.append(("edge", s))
for i, a in enumerate(segments):
    for b in segments[i + 1:]:
        if a[4] == b[4] and a[6] != b[6]:
            g = seg_seg(a, b) - (a[5] + b[5]) / 2
            worst = min(worst, g)
            if g < CLR - 1e-6:
                viol.append(("seg-seg", a, b, round(g, 3)))
for i, v in enumerate(vias):
    for (x, y, r, nid, npth) in allpads:
        if nid != v[4]:
            g = math.hypot(x - v[0], y - v[1]) - r - v[2] / 2
            worst = min(worst, g)
            if g < CLR - 1e-6:
                viol.append(("via-pad", v, (x, y), round(g, 3)))
    for u in vias[i + 1:]:
        if u[4] != v[4] and math.hypot(u[0] - v[0], u[1] - v[1]) - (u[2] + v[2]) / 2 < CLR:
            viol.append(("via-via", v, u))
print(f"clearance violations: {len(viol)}; smallest gap {worst:.3f} mm")
for v in viol[:8]:
    print("  ", v)

# connectivity: union-find over pads, segment ends and vias
parent = {}


def find(a):
    parent.setdefault(a, a)
    while parent[a] != a:
        parent[a] = parent[parent[a]]
        a = parent[a]
    return a


def union(a, b):
    parent[find(a)] = find(b)


def key(x, y, l):
    return (round(x / G), round(y / G), l)


for (x, y, r, nid, npth) in allpads:
    if nid > 0:
        union(key(x, y, 0), key(x, y, 1))
for v in vias:
    union(key(v[0], v[1], 0), key(v[0], v[1], 1))
for s in segments:
    x1, y1, x2, y2, l = s[:5]
    n = int(round((abs(x2 - x1) + abs(y2 - y1)) / G))
    for k in range(n):
        t1, t2 = k / n, (k + 1) / n
        union(key(x1 + (x2 - x1) * t1, y1 + (y2 - y1) * t1, l), key(x1 + (x2 - x1) * t2, y1 + (y2 - y1) * t2, l))
open_nets, shorts = [], []
groups = {}
for (x, y, r, nid, npth) in allpads:
    if nid > 0:
        groups.setdefault(nid, set()).add(find(key(x, y, 0)))
rev = {v: k for k, v in nets.items()}
roots = {}
for nid, g in groups.items():
    if len(g) > 1:
        open_nets.append(rev[nid])
    for r_ in g:
        if r_ in roots and roots[r_] != nid:
            shorts.append((rev[nid], rev[roots[r_]]))
        roots[r_] = nid
print("open nets:", open_nets or "none", "| shorts:", shorts or "none")
npads = sum(1 for p in allpads if p[3] > 0)
tl = sum(abs(s[2] - s[0]) + abs(s[3] - s[1]) for s in segments)
print(f"{len(fps)} footprints, {len(allpads)} pads ({npads} on nets), {len(nets) - 1} nets, "
      f"{len(segments)} track segments ({tl:.0f} mm), {len(vias)} vias")

STATE = dict(fps=fps, nets=nets, segments=segments, vias=vias, labels=labels, allpads=allpads,
             ok=not (problems or failed or viol or open_nets or shorts))

# ------------------------------------------------------------------- output
S = STATE
if not S["ok"]:
    sys.exit("checks failed; no file written")

def ts(): return f'(tstamp {uuid.uuid4()})'
def n(v): 
    s = f"{v:.4f}".rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s
def q(t): return '"' + t.replace('\\', '\\\\').replace('"', '\\"') + '"'

L = []
L.append('(kicad_pcb (version 20221018) (generator pcbnew)')
L.append('  (general (thickness 1.6))')
L.append('  (paper "A4")')
L.append('  (title_block (title "Smart-SPA controller board") (date "2026-12-22") (rev "A draft") (comment 1 "Not for ordering until the breadboard tests are done"))')
L.append('''  (layers
    (0 "F.Cu" signal)
    (31 "B.Cu" signal)
    (32 "B.Adhes" user "B.Adhesive")
    (33 "F.Adhes" user "F.Adhesive")
    (34 "B.Paste" user)
    (35 "F.Paste" user)
    (36 "B.SilkS" user "B.Silkscreen")
    (37 "F.SilkS" user "F.Silkscreen")
    (38 "B.Mask" user)
    (39 "F.Mask" user)
    (40 "Dwgs.User" user "User.Drawings")
    (41 "Cmts.User" user "User.Comments")
    (42 "Eco1.User" user "User.Eco1")
    (43 "Eco2.User" user "User.Eco2")
    (44 "Edge.Cuts" user)
    (45 "Margin" user)
    (46 "B.CrtYd" user "B.Courtyard")
    (47 "F.CrtYd" user "F.Courtyard")
    (48 "B.Fab" user)
    (49 "F.Fab" user)
  )''')
L.append('  (setup (pad_to_mask_clearance 0))')
for name, nid in sorted(nets.items(), key=lambda kv: kv[1]):
    L.append(f'  (net {nid} {q(name)})')

def line(x1, y1, x2, y2, layer, w, kind="fp_line"):
    return (f'    ({kind} (start {n(x1)} {n(y1)}) (end {n(x2)} {n(y2)}) '
            f'(stroke (width {w}) (type solid)) (layer "{layer}") {ts()})')

FAB_REF = ("J", "H")
for f in fps:
    ax, ay = f.pads[0][1], f.pads[0][2]
    c = f.crt
    L.append(f'  (footprint {q(f.lib)} (layer "F.Cu") {ts()} (at {n(ax + OX)} {n(ay + OY)})')
    if f.pads[0][6]:
        L.append('    (attr exclude_from_pos_files exclude_from_bom)')
    else:
        L.append('    (attr through_hole)')
    rl = "F.Fab" if (f.ref[0] in FAB_REF and not f.ref.startswith("JP")) else "F.SilkS"
    rx, ry = (c[0] + c[2]) / 2 - ax, c[1] - 0.75 - ay
    L.append(f'    (fp_text reference {q(f.ref)} (at {n(rx)} {n(ry)}) (layer "{rl}") {ts()}\n'
             f'      (effects (font (size 0.8 0.8) (thickness 0.12))))')
    L.append(f'    (fp_text value {q(f.val)} (at {n((c[0]+c[2])/2-ax)} {n((c[1]+c[3])/2-ay)}) (layer "F.Fab") {ts()}\n'
             f'      (effects (font (size 0.7 0.7) (thickness 0.1))))')
    for (x1, y1, x2, y2) in f.silk:
        L.append(line(x1 - ax, y1 - ay, x2 - ax, y2 - ay, "F.SilkS", 0.12))
    for (x, y, r) in f.circ:
        L.append(f'    (fp_circle (center {n(x-ax)} {n(y-ay)}) (end {n(x-ax+r)} {n(y-ay)}) '
                 f'(stroke (width 0.12) (type solid)) (fill none) (layer "F.SilkS") {ts()})')
    for b in getattr(f, "strips", [c]):
        for (x1, y1, x2, y2) in ((b[0], b[1], b[2], b[1]), (b[2], b[1], b[2], b[3]),
                                 (b[2], b[3], b[0], b[3]), (b[0], b[3], b[0], b[1])):
            L.append(line(x1 - ax, y1 - ay, x2 - ax, y2 - ay, "F.CrtYd", 0.05))
    for (num, x, y, size, drill, netname, npth) in f.pads:
        if npth:
            L.append(f'    (pad "" np_thru_hole circle (at {n(x-ax)} {n(y-ay)}) (size {size} {size}) '
                     f'(drill {drill}) (layers "*.Cu" "*.Mask") {ts()})')
        else:
            nn = f' (net {nets[netname]} {q(netname)})' if netname else ''
            L.append(f'    (pad {q(num)} thru_hole circle (at {n(x-ax)} {n(y-ay)}) (size {size} {size}) '
                     f'(drill {drill}) (layers "*.Cu" "*.Mask"){nn} {ts()})')
    L.append('  )')

for (x1, y1, x2, y2) in ((0, 0, BW, 0), (BW, 0, BW, BH), (BW, BH, 0, BH), (0, BH, 0, 0)):
    L.append(f'  (gr_line (start {n(x1+OX)} {n(y1+OY)}) (end {n(x2+OX)} {n(y2+OY)}) '
             f'(stroke (width 0.1) (type default)) (layer "Edge.Cuts") {ts()})')
for (t, x, y, sz, j, ang) in labels:
    just = {"l": " (justify left)", "r": " (justify right)", "c": ""}[j]
    L.append(f'  (gr_text {q(t)} (at {n(x+OX)} {n(y+OY)}{" " + str(ang) if ang else ""}) (layer "F.SilkS") {ts()}\n'
             f'    (effects (font (size {sz} {sz}) (thickness {n(max(0.1, sz*0.15))})){just}))')
LN = {0: "F.Cu", 1: "B.Cu"}
for (x1, y1, x2, y2, l, w, nid) in segments:
    L.append(f'  (segment (start {n(x1+OX)} {n(y1+OY)}) (end {n(x2+OX)} {n(y2+OY)}) (width {w}) '
             f'(layer "{LN[l]}") (net {nid}) {ts()})')
for (x, y, size, drill, nid) in vias:
    L.append(f'  (via (at {n(x+OX)} {n(y+OY)}) (size {n(size)}) (drill {drill}) (layers "F.Cu" "B.Cu") (net {nid}) {ts()})')
L.append(')')
txt = "\n".join(L) + "\n"
open("smart-spa-controller.kicad_pcb", "w", encoding="utf-8").write(txt)

# structural check: balanced parentheses outside strings, and a tiny parser
def parse(s):
    i, stack, cur = 0, [], []
    while i < len(s):
        ch = s[i]
        if ch == '(':
            stack.append(cur); cur = []
        elif ch == ')':
            done = cur; cur = stack.pop(); cur.append(done)
        elif ch == '"':
            j = i + 1
            while s[j] != '"' or s[j-1] == '\\': j += 1
            cur.append(s[i:j+1]); i = j
        elif not ch.isspace():
            j = i
            while not s[j].isspace() and s[j] not in '()': j += 1
            cur.append(s[i:j]); i = j - 1
        i += 1
    assert not stack, "unbalanced"
    return cur
tree = parse(txt)[0]
kinds = {}
for e in tree[1:]:
    if isinstance(e, list): kinds[e[0]] = kinds.get(e[0], 0) + 1
print("file ok:", len(txt), "bytes;", kinds)

# preview
import matplotlib; matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Circle, Rectangle
fig, ax = plt.subplots(figsize=(13, 13), dpi=110)
ax.add_patch(Rectangle((0, 0), BW, BH, fc="#0b3d2e", ec="black", lw=1.5))
for f in fps:
    for b in getattr(f, "strips", [f.crt]):
        ax.add_patch(Rectangle((b[0], b[1]), b[2]-b[0], b[3]-b[1], fc="none", ec="#8fb8a8", lw=0.5, ls=":"))
col = {0: "#ff5a4d", 1: "#4da3ff"}
for l in (1, 0):
    for (x1, y1, x2, y2, ll, w, nid) in segments:
        if ll == l:
            ax.plot([x1, x2], [y1, y2], color=col[l], lw=w * 4.2, solid_capstyle="round", alpha=0.9)
for f in fps:
    for (x1, y1, x2, y2) in f.silk:
        ax.plot([x1, x2], [y1, y2], color="white", lw=0.6)
    for (x, y, r) in f.circ:
        ax.add_patch(Circle((x, y), r, fc="none", ec="white", lw=0.6))
    for (num, x, y, size, drill, netname, npth) in f.pads:
        if npth:
            ax.add_patch(Circle((x, y), drill/2, fc="white", ec="grey"))
        else:
            ax.add_patch(Circle((x, y), size/2, fc="#e0c060", ec="none"))
            ax.add_patch(Circle((x, y), drill/2, fc="#0b3d2e", ec="none"))
    c = f.crt
    if not (f.ref[0] in FAB_REF and not f.ref.startswith("JP")):
        ax.text((c[0]+c[2])/2, c[1]-0.3, f.ref, color="#ffe9a8", fontsize=6.5, ha="center", va="bottom")
for (x, y, size, drill, nid) in vias:
    ax.add_patch(Circle((x, y), size/2, fc="#c0c0c0", ec="none")); ax.add_patch(Circle((x, y), drill/2, fc="#0b3d2e"))
for (t, x, y, sz, j, ang) in labels:
    ax.text(x, y, t, color="white", fontsize=sz*7.5, ha={"l": "left", "r": "right", "c": "center"}[j], va="center", rotation=ang)
ax.set_xlim(-2, BW+2); ax.set_ylim(BH+2, -2); ax.set_aspect("equal"); ax.axis("off")
ax.set_title("Smart-SPA controller board, rev A draft — top view (red: top copper, blue: bottom copper)", fontsize=12)
fig.savefig("smart-spa-controller_preview.png", bbox_inches="tight", facecolor="white")
print("preview written")
