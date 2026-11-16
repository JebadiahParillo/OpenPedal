"""Mechanical data for the Controller: a Seeed Studio XIAO nRF52840.

Numbers come from Seeed's own files, linked from https://wiki.seeedstudio.com/XIAO_BLE/
(the plain and Sense boards share this outline):

- "Seeed XIAO nRF52840 v1.0 Dimensioning.dxf", in
  https://files.seeedstudio.com/wiki/XIAO-BLE/Bottom-pad-positioning.zip:
  PCB outline, corner chamfers, pin pitch and the bottom (battery) pads.
- "XIAO-nRF52840 v15.step", in
  https://files.seeedstudio.com/wiki/XIAO-BLE/seeed-studio-xiao-nrf52840-3d-model.zip:
  thicknesses, the USB-C receptacle, LEDs, reset button and antenna.

Board coordinates used here: the PCB lies in the XY plane with its components
on top (+Z). The USB-C end is the edge at x = 0 and the board runs along +X
from it, so the antenna end is at x = PCB_LENGTH. y = 0 is the board's
centreline, and the LEDs are on the +Y side. The bottom of the PCB (including
the bottom pads) is at z = 0. This frame is a rotation of Seeed's STEP model,
not a mirror image.
"""

import FreeCAD as App
import Part

from .shapes import stadium

V = App.Vector

# PCB (DXF): 20.955 x 17.78 mm (Seeed's product page: 21 x 17.8 mm), every
# corner chamfered 1.905 mm at 45 degrees. Real boards come with rounded
# corners instead, so the Holder never relies on the corner shape: its end
# stops touch only the straight end edge (see holder._end_stops), and the
# smoke test seats boards with corner radii of 0.5 to 1.9 mm.
PCB_LENGTH = 20.955  # along the USB-C axis
PCB_WIDTH = 17.78
PCB_CORNER_CHAMFER = 1.905
# PCB plus the bottom pads (STEP: -0.25 .. 1.0 mm).
PCB_THICKNESS = 1.25

# USB-C receptacle (STEP): sits on the top face, centred across the board,
# its mating face 1.527 mm beyond the PCB edge.
USB_WIDTH = 8.94
USB_HEIGHT = 3.21  # above the PCB's top face
USB_OVERHANG = 1.527
USB_LENGTH = 7.3  # mating face to back of shell

# Tallest top-side part other than the USB-C receptacle (the RF shield can).
COMPONENT_HEIGHT = 2.0

# Top-side LEDs (STEP): the 3-in-one user LED and the charge LED, both on the
# +Y side, near the USB-C end. (x from the USB-C edge, y from the centreline.)
LEDS = ((0.63, 5.70), (2.79, 5.70))
LED_HEIGHT = 0.3

# Reset button (STEP), on the -Y side of the USB-C end. Double-tap it to enter
# the UF2 bootloader.
RESET_BUTTON = (1.88, -5.72)
RESET_HEIGHT = 0.73

# The chip antenna (STEP) is at the far end from the USB-C connector, about
# 3.9 .. 5.5 mm from that edge.
ANTENNA_X = (PCB_LENGTH - 5.5, PCB_LENGTH - 3.9)


def pcb_outline_face():
    """The chamfered PCB outline as a face at z = 0."""
    L, h, c = PCB_LENGTH, PCB_WIDTH / 2, PCB_CORNER_CHAMFER
    pts = [
        V(c, -h, 0), V(L - c, -h, 0), V(L, -h + c, 0), V(L, h - c, 0),
        V(L - c, h, 0), V(c, h, 0), V(0, h - c, 0), V(0, -h + c, 0),
    ]
    return Part.Face(Part.makePolygon(pts + [pts[0]]))


def make_envelope():
    """A solid enclosing the board in board coordinates, for fit checks.

    The PCB, a block COMPONENT_HEIGHT tall over the whole outline (no part
    except the USB-C receptacle is taller), and the USB-C receptacle's shell.
    """
    pcb = pcb_outline_face().extrude(V(0, 0, PCB_THICKNESS + COMPONENT_HEIGHT))
    return pcb.fuse(make_usb_shell()).removeSplitter()


def make_usb_shell():
    """The USB-C receptacle's shell: a rounded slot, mating face at x = -USB_OVERHANG."""
    shell = stadium(USB_WIDTH, USB_HEIGHT, USB_LENGTH)
    # The slot runs along Z with its width along X; turn it to run along x
    # with its width along y, sitting on the PCB's top face.
    m = App.Matrix(0, 0, 1, -USB_OVERHANG,
                   1, 0, 0, 0,
                   0, 1, 0, PCB_THICKNESS + USB_HEIGHT / 2,
                   0, 0, 0, 1)
    shell.transformShape(m)
    return shell
