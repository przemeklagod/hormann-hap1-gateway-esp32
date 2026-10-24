"""Gateway enclosure: a cap that slides over the terminal end of an S-60-12 PSU
and houses the ESP32_Relay_X1 board and a MAX485 module.

Coordinates follow the PSU STEP (ref/S-60-12_grabcad.step, 86 x 58 x 33 mm):
x = 0..86 along the PSU, terminal block (L, N, FG, -V, +V) at the +X end,
y = 0..58, z = 0 is the PSU base / mounting surface.

Along +X from the PSU end face:
  Bay A   - PSU wiring, 230 V entry (grommet in the -Y wall), LED UTP (+Y wall)
  ESP32   - rotated 180 deg so the relay terminal faces the PSU
  Bay B   - MAX485 on slide-in rails, raised so DuPont plugs fit underneath;
            gate UTP enters through the end wall next to the A/B terminal
The cap's floor is flush with the PSU base; the PSU's own base plate closes
the bottom of its terminal area. A flat lid screws onto four corner bosses.

Retention on the PSU:
  - a tongue slides over the PSU base plate under its terminal-end mounting
    hole, so the PSU's own wall screw clamps the cap too (print with support
    under the tongue),
  - a flexible arm in the -Y sleeve wall snaps a ball bump into a side vent
    hole of the PSU cover, holding the cap before it is screwed down.

Run inside FreeCAD (macro or MCP): exec(open(path).read())
"""
import os
import FreeCAD as App
import Part
import Import
from FreeCAD import Vector as V

HERE = os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else \
    r"C:\Work\Projects\Cubetech\Hormann\Przemo_Hormann_Gateway\hormann-hap1-gateway-esp32\enclosure"
DOC_NAME = "Gateway_Cap"

# ---- PSU envelope ----
PSU_L, PSU_W, PSU_H = 86.0, 58.0, 33.0

# ---- enclosure parameters (mm) ----
WALL = 2.0
FLOOR = 2.0
LID_T = 2.0
FIT = 0.4             # clearance around the PSU
SLEEVE = 26.0         # how far the cap overlaps the PSU body (covers the snap vent hole)
INNER_H = 40.0        # inner height above the floor top (PSU is 33)
BAY_A = 18.0          # wiring bay between PSU end face and ESP board
BAY_B = 24.0          # bay for the MAX485 module (+ lid boss clearance)
STANDOFF_H = 4.0      # ESP board standoffs
STANDOFF_D, PILOT_D = 6.0, 2.5
RS485_Z = 24.0        # MAX485 PCB bottom above the floor bottom (z)
BOSS_D, LID_HOLE_D = 6.5, 3.4
GROMMET_230 = 13.0    # panel hole for the 230 V cable grommet
GROMMET_UTP = 10.0    # panel hole for a UTP cable grommet
MOUNT_HOLE_D = 4.5    # floor screw holes to the mounting surface

# PSU retention (positions taken from the PSU STEP)
PSU_BASE_T = 1.0                  # PSU base plate thickness
PSU_SCREW = V(82.0, 53.0, 0)      # PSU base mounting hole (dia 3.2) at the terminal end
TONGUE_T, TONGUE_W = 2.0, 7.0
TONGUE_HOLE_D = 3.4
SNAP = V(66.3, 0, 20.1)           # PSU cover side vent hole (dia 4) used for the snap
SNAP_BALL_R = 1.8
SNAP_PROTRUDE = 0.9               # how far the ball sticks out past the sleeve inner face
SNAP_ARM_ROOT_X = 76.0            # arm is fixed here, free end toward the open end
SNAP_ARM_H, SNAP_SLOT = 8.0, 1.0

# derived
Y0, Y1 = -FIT, PSU_W + FIT                     # inner Y span
X0 = PSU_L - SLEEVE                            # open end of the cap
XA = PSU_L + FIT                               # start of the floor / bay A
ESP_X0 = XA + BAY_A
ESP_L, ESP_W = 58.0, 54.0
ESP_C = V(ESP_X0 + ESP_L / 2, PSU_W / 2, FLOOR + STANDOFF_H)
XB = ESP_X0 + ESP_L
X1 = XB + BAY_B                                # inner face of the end wall
ZTOP = FLOOR + INNER_H                         # top of the walls, lid sits here
RS_L, RS_W = 44.0, 14.0
RS_C = V(XB + 10.0, 1.5 + RS_L / 2, RS485_Z)  # MAX485 centre, long axis along Y

CAP_COLOR = (0.85, 0.85, 0.80)
LID_COLOR = (0.70, 0.75, 0.85)


def box(x0, y0, z0, x1, y1, z1):
    return Part.makeBox(x1 - x0, y1 - y0, z1 - z0, V(x0, y0, z0))


def cyl_z(d, h, x, y, z):
    return Part.makeCylinder(d / 2, h, V(x, y, z))


def hole(d, center, axis, length=3 * WALL):
    a = V(axis).normalize()
    return Part.makeCylinder(d / 2, length, center - a * (length / 2), a)


def boss_positions():
    r = BOSS_D / 2
    return [(XA + r, Y0 + r), (XA + r, Y1 - r), (X1 - r + 0.5, Y0 + r), (X1 - r + 0.5, Y1 - r)]


def make_cap():
    outer = box(X0, Y0 - WALL, 0, X1 + WALL, Y1 + WALL, ZTOP)
    cap = outer.cut(box(X0 - 1, Y0, -1, X1, Y1, ZTOP + 1))
    # floor only beyond the PSU end; the PSU base closes the terminal area
    cap = cap.fuse(box(XA, Y0, 0, X1, Y1, FLOOR))
    # wall above the PSU at the open end, so the taller cap is closed there
    cap = cap.fuse(box(X0, Y0, PSU_H + FIT, X0 + WALL, Y1, ZTOP))

    # lid bosses
    for x, y in boss_positions():
        cap = cap.fuse(cyl_z(BOSS_D, ZTOP - FLOOR, x, y, FLOOR))
        cap = cap.cut(cyl_z(PILOT_D, 12.0, x, y, ZTOP - 12.0))

    # ESP board standoffs (board rotated 180 deg -> hole pattern is symmetric)
    for sx in (-1, 1):
        for sy in (-1, 1):
            x, y = ESP_C.x + sx * 53.0 / 2, ESP_C.y + sy * 49.0 / 2
            cap = cap.fuse(cyl_z(STANDOFF_D, STANDOFF_H, x, y, FLOOR))
            cap = cap.cut(cyl_z(PILOT_D, STANDOFF_H + 1.0, x, y, FLOOR))

    # MAX485 slide-in rails gripping the long PCB edges between the header rows
    ry0, ry1 = RS_C.y - 8.0, RS_C.y + 8.0
    for side in (-1, 1):
        edge = RS_C.x + side * RS_W / 2
        rail = box(min(edge, edge + side * 2.5), ry0, FLOOR,
                   max(edge, edge + side * 2.5), ry1, RS485_Z + 1.6 + 1.6)
        rail = rail.fuse(box(min(edge, edge - side * 1.0), ry0, RS485_Z + 1.6 + 0.2,
                             max(edge, edge - side * 1.0), ry1, RS485_Z + 1.6 + 1.6))
        cap = cap.fuse(rail)
        cap = cap.cut(box(min(edge - side * 1.2, edge + side * 1.0), ry0 - 1, RS485_Z - 0.1,
                          max(edge - side * 1.2, edge + side * 1.0), ry1 + 1, RS485_Z + 1.7))

    # cable grommets
    cap = cap.cut(hole(GROMMET_230, V(XA + 12.0, Y0 - WALL / 2, 20.0), (0, 1, 0)))
    cap = cap.cut(hole(GROMMET_UTP, V(XA + 12.0, Y1 + WALL / 2, 20.0), (0, 1, 0)))
    cap = cap.cut(hole(GROMMET_UTP, V(X1 + WALL / 2, RS_C.y + RS_L / 2, 30.0), (1, 0, 0)))

    # floor screws to the mounting surface (countersunk)
    for x, y in ((XA + BAY_A / 2, PSU_W / 2), (RS_C.x, Y1 - 6.0)):
        cap = cap.cut(cyl_z(MOUNT_HOLE_D, FLOOR + 2, x, y, -1))
        cap = cap.cut(Part.makeCone(MOUNT_HOLE_D / 2, 4.5, 2.2, V(x, y, FLOOR - 2.2 + 0.01)))

    # tongue lying on the PSU base plate, clamped by the PSU mounting screw
    tz = PSU_BASE_T + 0.1
    tongue = box(PSU_SCREW.x - 4.0, PSU_SCREW.y - TONGUE_W / 2, tz,
                 XA + 3.0, PSU_SCREW.y + TONGUE_W / 2, tz + TONGUE_T)
    cap = cap.fuse(tongue)
    cap = cap.cut(cyl_z(TONGUE_HOLE_D, 10.0, PSU_SCREW.x, PSU_SCREW.y, -1))

    # snap arm in the -Y sleeve wall: U-slot around the arm, ball bump inward
    wy0, wy1 = Y0 - WALL - 1, Y0 + 0.01
    z0, z1 = SNAP.z - SNAP_ARM_H / 2, SNAP.z + SNAP_ARM_H / 2
    xf = SNAP.x - 4.0                                      # free end of the arm
    for slot in (box(xf - SNAP_SLOT, wy0, z0 - SNAP_SLOT, SNAP_ARM_ROOT_X, wy1, z0),
                 box(xf - SNAP_SLOT, wy0, z1, SNAP_ARM_ROOT_X, wy1, z1 + SNAP_SLOT),
                 box(xf - SNAP_SLOT, wy0, z0 - SNAP_SLOT, xf, wy1, z1 + SNAP_SLOT)):
        cap = cap.cut(slot)
    ball = Part.makeSphere(SNAP_BALL_R, V(SNAP.x, Y0 + SNAP_PROTRUDE - SNAP_BALL_R, SNAP.z))
    cap = cap.fuse(ball.common(box(SNAP.x - 3, Y0 - WALL, SNAP.z - 3, SNAP.x + 3, Y0 + 3, SNAP.z + 3)))
    return cap.removeSplitter()


def make_lid():
    lid = box(X0, Y0 - WALL, ZTOP, X1 + WALL, Y1 + WALL, ZTOP + LID_T)
    # locating lip inside the walls
    lip = box(X0 + WALL + 0.3, Y0 + 0.3, ZTOP - 2.0, X1 - 0.3, Y1 - 0.3, ZTOP)
    lip = lip.cut(box(X0 + WALL + 1.5, Y0 + 1.5, ZTOP - 3.0, X1 - 1.5, Y1 - 1.5, ZTOP))
    for x, y in boss_positions():
        lip = lip.cut(cyl_z(BOSS_D + 1.0, 3.0, x, y, ZTOP - 2.5))
    lid = lid.fuse(lip)
    for x, y in boss_positions():
        lid = lid.cut(cyl_z(LID_HOLE_D, LID_T + 4, x, y, ZTOP - 3))
    return lid.removeSplitter()


def load_module(path):
    g = {"__name__": "lib", "__file__": path}
    exec(open(path, encoding="utf-8").read(), g)
    return g


def place_new(doc, before, placement, prefix):
    for o in doc.Objects:
        if o.Name not in before and hasattr(o, "Shape"):
            o.Placement = placement
            o.Label = prefix + o.Label


def build(doc):
    # PSU reference
    before = {o.Name for o in doc.Objects}
    Import.insert(os.path.join(HERE, "ref", "S-60-12_grabcad.step"), doc.Name)
    for o in doc.Objects:
        if o.Name not in before and App.GuiUp and hasattr(o.ViewObject, "Transparency"):
            o.ViewObject.Transparency = 40

    # ESP32 board, rotated 180 deg about Z
    esp = load_module(os.path.join(HERE, "board", "esp32_relay_x1_v1_2.py"))
    before = {o.Name for o in doc.Objects}
    esp["build"](doc)
    place_new(doc, before, App.Placement(ESP_C, App.Rotation(V(0, 0, 1), 180)), "ESP_")
    ko = doc.getObject("KeepOut_Bottom")
    if ko:
        doc.removeObject(ko.Name)

    # MAX485, long axis along +Y, A/B terminal toward +Y
    rs = load_module(os.path.join(HERE, "board", "max485_module.py"))
    before = {o.Name for o in doc.Objects}
    rs["build"](doc)
    place_new(doc, before, App.Placement(RS_C, App.Rotation(V(0, 0, 1), 90)), "")

    cap = doc.addObject("Part::Feature", "Cap")
    cap.Shape = make_cap()
    lid = doc.addObject("Part::Feature", "Lid")
    lid.Shape = make_lid()
    if App.GuiUp:
        cap.ViewObject.ShapeColor = CAP_COLOR
        lid.ViewObject.ShapeColor = LID_COLOR
        lid.ViewObject.Transparency = 70
    doc.recompute()
    return cap, lid


def check_interference(doc, cap, lid):
    hits = []
    for o in doc.Objects:
        if o in (cap, lid) or not hasattr(o, "Shape") or o.Shape.isNull() or o.Shape.Volume < 0.01:
            continue
        s = o.Shape.copy()
        s.Placement = o.getGlobalPlacement()
        for enc in (cap, lid):
            try:
                v = enc.Shape.common(s).Volume
            except Exception:
                continue
            if v > 0.05:
                hits.append((enc.Name, o.Label, round(v, 2)))
    return hits


if __name__ == "__main__":
    if DOC_NAME in App.listDocuments():
        App.closeDocument(DOC_NAME)
    _doc = App.newDocument(DOC_NAME)
    _cap, _lid = build(_doc)
    print("cap bbox", _cap.Shape.BoundBox)
    print("interference", check_interference(_doc, _cap, _lid))
