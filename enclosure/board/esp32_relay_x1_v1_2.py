"""Approximate 3D model of the ESP32_Relay_X1_V1.2 board (ESP32-WROOM-32E + 1 relay).

No vendor STEP exists, so this is rebuilt from:
  - PCB outline / mounting holes inferred from clydebarrow's case
    (github.com/clydebarrow/3dmodels, "ESP32 Relay x1": inner cavity 63.6 x 60,
    locating pins at 53 x 49 pitch) and seller listings (57.5-58 x 53.7-54 mm),
  - component placement estimated from a photo of the board.
Verify the values marked MEASURE with calipers before finalising the enclosure.

Coordinates: origin = PCB centre, X along the long edge (micro-USB on -X,
relay terminal on +X), Y toward the relay (+Y), z = 0 is the PCB bottom.

Run inside FreeCAD (macro or MCP): exec(open(path).read())
"""
import FreeCAD as App
import Part
from FreeCAD import Vector as V

DOC_NAME = "ESP32_Relay_X1_V1_2"

# ---- parameters (mm) ----
PCB_L, PCB_W, PCB_T = 58.0, 54.0, 1.6        # MEASURE
HOLE_DX, HOLE_DY, HOLE_D = 53.0, 49.0, 3.0   # MEASURE hole pitch / diameter
BOTTOM_KEEPOUT = 2.0                         # THT solder leads under PCB
T = PCB_T

GREEN = (0.05, 0.45, 0.15)
BLUE = (0.10, 0.25, 0.80)
TGREEN = (0.10, 0.60, 0.30)
BLACK = (0.08, 0.08, 0.08)
SILVER = (0.75, 0.75, 0.78)
GOLD = (0.85, 0.70, 0.20)
DGRAY = (0.25, 0.25, 0.25)
RED = (1.00, 0.20, 0.20)


def box(x0, y0, z0, dx, dy, dz):
    return Part.makeBox(dx, dy, dz, V(x0, y0, z0))


def cyl(r, h, x, y, z):
    return Part.makeCylinder(r, h, V(x, y, z))


def build(doc):
    def add(label, shape, color):
        o = doc.addObject("Part::Feature", label)
        o.Shape = shape
        if App.GuiUp:
            o.ViewObject.ShapeColor = color
        return o

    pcb = box(-PCB_L / 2, -PCB_W / 2, 0, PCB_L, PCB_W, T)
    for sx in (-1, 1):
        for sy in (-1, 1):
            pcb = pcb.cut(cyl(HOLE_D / 2, T, sx * HOLE_DX / 2, sy * HOLE_DY / 2, 0))
    add("PCB", pcb, GREEN)

    # Relay SRD-05VDC-SL-C, 19 x 15.5 x 15.3
    add("Relay_SRD05VDC", box(0, 11.0, T, 19.0, 15.5, 15.3), BLUE)

    # Relay output terminal 3P 5.08 (COM/NO/NC), wire entry toward +X
    tb3 = box(21.4, 7.5, T, 7.6, 15.24, 10.0)
    for i in range(3):
        y = 7.5 + 2.54 + i * 5.08
        tb3 = tb3.cut(box(26.0, y - 1.6, T + 1.0, 3.1, 3.2, 3.5))
        tb3 = tb3.cut(cyl(1.4, 1.0, 24.6, y, T + 9.0))
    add("Terminal_3P_Relay", tb3, TGREEN)

    # Power input terminal 2P 5.08 (7-30 V DC), wire entry toward -X
    tb2 = box(-28.6, 13.5, T, 7.6, 10.16, 10.0)
    for i in range(2):
        y = 13.5 + 2.54 + i * 5.08
        tb2 = tb2.cut(box(-28.6, y - 1.6, T + 1.0, 3.1, 3.2, 3.5))
        tb2 = tb2.cut(cyl(1.4, 1.0, -25.4, y, T + 9.0))
    add("Terminal_2P_Power", tb2, TGREEN)

    # Buck converter section
    add("Cap_Bulk", cyl(4.0, 12.0, -21.5, 0.5, T), BLACK)
    add("Buck_IC_SOIC8", box(-17.5, 12.5, T, 5.0, 4.0, 1.6), BLACK)
    add("Inductor_L1", box(-18.5, 1.5, T, 7.0, 7.0, 4.0), DGRAY)
    add("Cap_C7", cyl(2.5, 7.0, -9.5, 5.0, T), BLACK)
    add("LDO_SOT223", box(-14.5, -14.5, T, 6.5, 7.0, 1.8), BLACK)

    # Micro-USB (power only), opening toward -X, slight overhang
    add("MicroUSB", box(-29.6, -16.2, T, 5.5, 7.5, 2.6), SILVER)

    # ESP32-WROOM-32E 18 x 25.5 x 3.1, antenna toward +Y
    esp = box(1.0, -27.0, T, 18.0, 25.5, 0.8)
    esp = esp.fuse(box(1.75, -26.3, T + 0.8, 16.5, 17.5, 2.3))
    add("ESP32_WROOM_32E", esp, SILVER)

    # 2x10 GPIO header footprints (unpopulated on the stock board)
    def pads(x0, y0, label):
        add(label, box(x0, y0, T, 2 * 2.54, 10 * 2.54, 0.1), GOLD)

    pads(-6.6, -27.0, "Header_GPIO_L_2x10_pads")
    pads(23.4, -27.0, "Header_GPIO_R_2x10_pads")

    # Populated male pin headers
    def pinhdr(x0, y0, nx, ny, label):
        s = box(x0, y0, T, nx * 2.54, ny * 2.54, 2.5)
        for i in range(nx):
            for j in range(ny):
                s = s.fuse(box(x0 + i * 2.54 + 0.95, y0 + j * 2.54 + 0.95, T, 0.64, 0.64, 8.5))
        add(label, s, BLACK)

    pinhdr(6.4, 4.5, 4, 1, "PinHeader_1x4_P4")
    pinhdr(23.4, 1.5, 2, 2, "PinHeader_2x2")

    add("Button_BOOT", box(-12.0, -26.5, T, 4.0, 3.0, 1.5), DGRAY)
    add("LED_Status", box(-17.0, -25.5, T, 1.6, 0.8, 0.6), RED)

    ko = add("KeepOut_Bottom",
             box(-PCB_L / 2, -PCB_W / 2, -BOTTOM_KEEPOUT, PCB_L, PCB_W, BOTTOM_KEEPOUT),
             (0.9, 0.9, 0.9))
    if App.GuiUp:
        ko.ViewObject.Transparency = 85
    doc.recompute()


if __name__ == "__main__":
    if DOC_NAME in App.listDocuments():
        App.closeDocument(DOC_NAME)
    build(App.newDocument(DOC_NAME))
