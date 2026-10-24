"""Approximate 3D model of the common blue MAX485 TTL<->RS485 module (44 x 14 mm).

Layout of the AliExpress module (MAX485CSA, SOIC-8):
  -X end: 1x4 male header RO / RE / DE / DI (pins pointing down)
  +X end: 2P 5.08 screw terminal A / B (wire entry toward +X),
          with a 1x4 male header VCC / B / A / GND just inside it.
Verify the values marked MEASURE with calipers.

Coordinates: origin = PCB centre, z = 0 is the PCB bottom.
Run inside FreeCAD (macro or MCP): exec(open(path).read())
"""
import FreeCAD as App
import Part
from FreeCAD import Vector as V

DOC_NAME = "MAX485_Module"

PCB_L, PCB_W, PCB_T = 44.0, 14.0, 1.6   # MEASURE
HDR_IN_X = 2.0                           # MEASURE: header pin row distance from the -X edge
HDR_OUT_X = 11.0                         # MEASURE: VCC/B/A/GND row distance from the +X edge
T = PCB_T

BLUE = (0.10, 0.25, 0.75)
TGREEN = (0.10, 0.60, 0.30)
BLACK = (0.08, 0.08, 0.08)
GOLD = (0.85, 0.70, 0.20)


def box(x0, y0, z0, dx, dy, dz):
    return Part.makeBox(dx, dy, dz, V(x0, y0, z0))


def build(doc):
    def add(label, shape, color):
        o = doc.addObject("Part::Feature", label)
        o.Shape = shape
        if App.GuiUp:
            o.ViewObject.ShapeColor = color
        return o

    add("RS485_PCB", box(-PCB_L / 2, -PCB_W / 2, 0, PCB_L, PCB_W, T), BLUE)

    # A/B screw terminal at +X end, wire entry toward +X
    tb = box(PCB_L / 2 - 7.6, -5.08, T, 7.6, 10.16, 10.0)
    for i in range(2):
        y = -2.54 + i * 5.08
        tb = tb.cut(box(PCB_L / 2 - 3.1, y - 1.6, T + 1.0, 3.1, 3.2, 3.5))
        tb = tb.cut(Part.makeCylinder(1.4, 1.0, V(PCB_L / 2 - 4.6, y, T + 9.0)))
    add("RS485_Terminal_AB", tb, TGREEN)

    add("RS485_MAX485_SOIC8", box(-2.5, -2.0, T, 5.0, 4.0, 1.6), BLACK)

    # Male 1x4 headers, pins pointing down (plastic spacer under the PCB)
    def hdr(xc, label):
        s = box(xc - 1.27, -5.08, -2.5, 2.54, 10.16, 2.5)
        for j in range(4):
            y = -3.81 + j * 2.54
            s = s.fuse(box(xc - 0.32, y - 0.32, -8.5, 0.64, 0.64, 8.5 + T + 1.0))
        add(label, s, BLACK)

    hdr(-PCB_L / 2 + HDR_IN_X, "RS485_Hdr_RO_RE_DE_DI")
    hdr(PCB_L / 2 - HDR_OUT_X, "RS485_Hdr_VCC_B_A_GND")
    doc.recompute()


if __name__ == "__main__":
    if DOC_NAME in App.listDocuments():
        App.closeDocument(DOC_NAME)
    build(App.newDocument(DOC_NAME))
