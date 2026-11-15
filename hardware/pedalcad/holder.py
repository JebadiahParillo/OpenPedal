"""The Holder: a printed plug that screws into the Pedal Housing's knockout.

Three printed parts:

- the Holder itself: a threaded shank that screws into the knockout's hub, a
  hex collar to turn it by, and the cradle, which stays outside the housing
  and holds the Controller (top) and the LiPo battery (below it);
- the lid, which closes the cradle from underneath and holds the battery up;
- a locking nut that jams against the hub's outer face, so the Holder stays
  upright.

The Holder's frame (used by every function here, and the Holder's print
orientation): the shank runs along +Z into the housing. z = 0 is the
cradle's outer end, where the USB-C opening is, and is the print bed. +Y is
"up" when installed. The shank's axis is the Z axis.

Inside the cradle, from the bottom: the lid (plate and lip), the battery, a
gap for the battery wires, the Controller's bottom pads and a foam pad, then
the Controller, components up, its USB-C receptacle poking through the outer
end wall. The foam pad on the battery holds the Controller up against the
top wall. The LED and reset-button holes are in the top wall. The Pedal's
wires come in through a bore in the shank, into the free space beyond the
Controller's antenna end.
"""

import math
import os
from dataclasses import dataclass

import FreeCAD as App
import Part

from . import xiao
from .housing import HUB_DEPTH, HUB_OUTER_FACE_Y, KNOCKOUT_CENTRE, KNOCKOUT_HEIGHT
from .shapes import box, export_part_files, hex_prism, prism, stadium
from .threads import DEFAULT_THREAD_KEY, THREADS, make_external_thread

V = App.Vector

# --- Fixed design choices ---------------------------------------------------
# Pressed against the end wall, the Controller's USB-C receptacle stands this
# far out of it, so a plug always seats fully. Centred in its fit, it's flush.
USB_PROUD = 0.1
WIRE_BAY = 6.0  # free length beyond the Controller's antenna end, for wiring
COLLAR_FLAT = 3.0  # length of the collar's full hex
MIN_SHANK_WALL = 1.6  # between the wire bore and the thread root
GUSSET_LEG = 3.0
GROOVE_DEPTH = 0.4  # lid snap groove in the cradle's side walls
RIDGE_HEIGHT = 0.3  # matching ridge on the lid's lip
RIDGE_LENGTH = 10.0
PRY_NOTCH_WIDTH = 6.0
NUT_CHAMFER = 1.0
THREAD_EMBED = 0.5  # the shank's thread starts this far inside the collar
TABLE_MARGIN = 0.5  # keep everything that turns this far off the table


@dataclass(frozen=True)
class HolderParams:
    """Everything a builder might want to change. Lengths in mm."""

    thread_key: str = DEFAULT_THREAD_KEY  # see pedalcad.threads.THREADS
    # Battery, default 402030: 4.0 thick, 20 wide, 30 long.
    battery_thickness: float = 4.0
    battery_width: float = 20.0
    battery_length: float = 30.0
    wall: float = 2.0  # cradle walls, top wall and lid plate
    thread_clearance: float = 0.3  # diametral, subtracted from the shank thread
    nut_clearance: float = 0.3  # diametral, added to the nut's thread
    fit: float = 0.2  # per side, around the Controller and the battery
    lid_fit: float = 0.15  # per side, around the lid's lip
    usb_clearance: float = 0.3  # per side, around the USB-C receptacle
    hub_depth: float = HUB_DEPTH  # length of thread in the knockout
    nut_thickness: float = 5.0
    nut_across_flats: float = 27.0
    collar_across_flats: float = 27.0
    wire_hole_diameter: float = 5.5
    led_hole_diameter: float = 1.8
    reset_hole_diameter: float = 1.6
    # Between battery and Controller: room for the battery wires and the
    # Controller's bottom pads, filled by a foam pad that holds it up.
    under_controller_gap: float = 1.0
    lid_lip: float = 1.5  # how far the lid's lip reaches into the cradle

    @property
    def thread(self):
        return THREADS[self.thread_key]


@dataclass(frozen=True)
class Layout:
    """Derived coordinates in the Holder's frame (see the module docstring)."""

    cradle_width: float  # X
    cradle_height: float  # Y, including the lid
    y_bottom: float  # bottom of the lid
    y_body: float  # bottom of the cradle's walls (top of the lid plate)
    y_battery: float  # battery pocket floor (top of the lid's lip)
    y_battery_top: float
    y_controller: float  # Controller pocket floor
    y_roof: float  # underside of the top wall
    y_top: float
    cavity_width: float  # lid, battery and gap layers
    controller_pocket_width: float
    z_cavity: float  # inner face of the outer end wall
    z_cavity_end: float
    z_cradle_end: float
    collar_cone_start: float  # radius where the collar's 45 degree cone leaves the cradle
    z_thread: float  # base of the full thread (top of the collar)
    z_tip: float
    thread_length: float
    collar_radius: float  # circumradius of the collar's hex
    wire_hole_y: float
    controller_origin: App.Vector  # where the Controller's frame (pedalcad.xiao) sits
    battery_origin: App.Vector  # lowest corner of the battery, nominally
    usb_centre: App.Vector  # centre of the USB-C receptacle's face
    # Nominal Z of the hub's outer face once installed: the nut's thickness
    # plus half a turn beyond the collar, since the Holder can stop anywhere
    # in its last turn so that it stands upright.
    z_hub_face: float


def layout(p=HolderParams()):
    """Compute the Holder's dimensions from its parameters."""
    spec = p.thread
    f, w = p.fit, p.wall
    cavity_width = max(p.battery_width, xiao.PCB_WIDTH) + 2 * f
    controller_pocket_width = xiao.PCB_WIDTH + 2 * f
    cavity_length = max(p.battery_length + 2 * f, xiao.PCB_LENGTH + f + WIRE_BAY)

    # Heights from the bottom of the lid, then centred on the axis.
    y = [0.0, w]  # lid plate
    y.append(y[-1] + p.lid_lip)  # battery floor
    y.append(y[-1] + p.battery_thickness + 2 * f)  # battery top
    y.append(y[-1] + p.under_controller_gap)  # Controller pocket floor
    y.append(y[-1] + xiao.PCB_THICKNESS + xiao.USB_HEIGHT + f)  # roof
    y.append(y[-1] + w)  # top
    height = y[-1]
    y = [v - height / 2 for v in y]
    y_bottom, y_body, y_battery, y_battery_top, y_controller, y_roof, y_top = y

    z_cavity = xiao.USB_OVERHANG - USB_PROUD
    z_cavity_end = z_cavity + cavity_length
    z_cradle_end = z_cavity_end + w

    width = cavity_width + 2 * w
    collar_radius = p.collar_across_flats / math.sqrt(3)
    cone_start = min(width / 2, height / 2 - w)  # within the cradle's end face
    z_thread = z_cradle_end + (collar_radius - cone_start) + COLLAR_FLAT
    # The nut plus the hub. Screwed in until upright, the Holder stands up to
    # a turn further out than that, so the hub's last turn may go unused; but
    # the tip never passes the hub's inner face, where the floor is.
    thread_length = p.nut_thickness + p.hub_depth

    # The wire bore runs beside the axis, level with the space above the
    # battery, but never closer than MIN_SHANK_WALL to the thread root.
    root_radius = (spec.minor_diameter - p.thread_clearance) / 2
    r_wire = p.wire_hole_diameter / 2
    max_offset = root_radius - MIN_SHANK_WALL - r_wire
    if max_offset < 0:
        raise ValueError("wire_hole_diameter is too big for the thread")
    wire_hole_y = max(-max_offset, min((y_battery_top + y_roof) / 2, max_offset))

    controller_origin = V(0, y_controller + f / 2, z_cavity + f / 2)
    battery_origin = V(-p.battery_width / 2, y_battery + f, z_cavity + f)
    usb_centre = V(
        0,
        controller_origin.y + xiao.PCB_THICKNESS + xiao.USB_HEIGHT / 2,
        controller_origin.z - xiao.USB_OVERHANG,
    )
    return Layout(
        cradle_width=width, cradle_height=height, y_bottom=y_bottom, y_body=y_body,
        y_battery=y_battery, y_battery_top=y_battery_top, y_controller=y_controller,
        y_roof=y_roof, y_top=y_top, cavity_width=cavity_width,
        controller_pocket_width=controller_pocket_width, z_cavity=z_cavity,
        z_cavity_end=z_cavity_end, z_cradle_end=z_cradle_end,
        collar_cone_start=cone_start, z_thread=z_thread,
        z_tip=z_thread + thread_length, thread_length=thread_length,
        collar_radius=collar_radius, wire_hole_y=wire_hole_y,
        controller_origin=controller_origin, battery_origin=battery_origin,
        usb_centre=usb_centre,
        z_hub_face=z_thread + p.nut_thickness + spec.pitch / 2,
    )


def clearance_warnings(p=HolderParams()):
    """Reasons this Holder won't fit the reference Pedal Housing; empty if none."""
    lay = layout(p)
    limit = KNOCKOUT_HEIGHT - TABLE_MARGIN
    warnings = []
    turning = {
        "cradle": math.hypot(lay.cradle_width / 2, lay.cradle_height / 2),
        "collar": lay.collar_radius,
        "nut": p.nut_across_flats / math.sqrt(3),
    }
    for part, radius in turning.items():
        if radius > limit:
            warnings.append(
                f"the {part} reaches {radius:.1f} mm from the knockout's centre, "
                f"which is only {KNOCKOUT_HEIGHT} mm above the table: it will "
                "hit the table while you screw the Holder in"
            )
    if p.nut_across_flats <= p.thread.major_diameter + 2:
        warnings.append("the nut's walls are thinner than 1 mm")
    return warnings


# --- Building ---------------------------------------------------------------


def build_holder(p=HolderParams()):
    """Return {"holder", "lid", "nut"}: closed solids in their print orientation."""
    lay = layout(p)
    return {
        "holder": _build_body(p, lay),
        "lid": _to_print_orientation_lid(_build_lid(p, lay)),
        "nut": _build_nut(p, lay),
    }


def build_assembled(p=HolderParams()):
    """Holder, lid and nut as installed, in the Holder's frame (nut against the hub)."""
    lay = layout(p)
    nut = _build_nut(p, lay)
    nut.translate(V(0, 0, lay.z_hub_face - p.nut_thickness))
    return {"holder": _build_body(p, lay), "lid": _build_lid(p, lay), "nut": nut}


def _build_body(p, lay):
    spec = p.thread
    w2, cw2, bw2 = lay.cradle_width / 2, lay.cavity_width / 2, lay.controller_pocket_width / 2

    body = box(-w2, w2, lay.y_body, lay.y_top, 0, lay.z_cradle_end)
    cavity = box(-cw2, cw2, lay.y_body - 1, lay.y_controller, lay.z_cavity, lay.z_cavity_end)
    pocket = box(-bw2, bw2, lay.y_controller - 0.5, lay.y_roof, lay.z_cavity, lay.z_cavity_end)
    body = body.cut(cavity.fuse(pocket))

    # Collar: a hex to turn the Holder by, rising from the cradle at 45
    # degrees so it prints without supports.
    cone_start = lay.collar_cone_start
    collar_len = lay.z_thread - lay.z_cradle_end
    cone = Part.makeCone(cone_start, cone_start + collar_len, collar_len,
                         V(0, 0, lay.z_cradle_end))
    collar = hex_prism(p.collar_across_flats, collar_len)
    collar.translate(V(0, 0, lay.z_cradle_end))
    collar = cone.common(collar)

    thread = make_external_thread(spec, lay.thread_length + THREAD_EMBED, p.thread_clearance)
    thread.translate(V(0, 0, lay.z_thread - THREAD_EMBED))

    body = body.fuse([collar, thread] + _gussets(p, lay))
    body = body.cut(Part.makeCompound(_body_cutters(p, lay)))
    return _one_solid(body.removeSplitter(), "holder")


def _gussets(p, lay):
    """Corner stops behind the Controller's chamfered antenna-end corners.

    They keep the USB-C receptacle in its opening when a cable is pushed in.
    Their 45 degree faces match the PCB's chamfers, and print without
    supports.
    """
    f = p.fit
    xw = lay.controller_pocket_width / 2
    # The PCB chamfer at +X runs along X + (Z - z_cavity) = c; stand off by fit.
    c = xiao.PCB_WIDTH / 2 + xiao.PCB_LENGTH - xiao.PCB_CORNER_CHAMFER + f * math.sqrt(2)
    za = lay.z_cavity + c - xw
    leg, e = GUSSET_LEG, 0.5  # e: overlap into the walls
    y0, y1 = lay.y_controller, lay.y_roof + e
    return [
        prism([V(sign * (xw + e), y0, za - e), V(sign * (xw - leg), y0, za + leg),
               V(sign * (xw + e), y0, za + leg)], V(0, y1 - y0, 0))
        for sign in (1, -1)
    ]


def _body_cutters(p, lay):
    cutters = []

    # USB-C opening: the receptacle's stadium outline plus clearance.
    uw = xiao.USB_WIDTH + 2 * p.usb_clearance
    uh = xiao.USB_HEIGHT + 2 * p.usb_clearance
    opening = stadium(uw, uh, lay.z_cavity + 1.5)
    opening.translate(V(lay.usb_centre.x, lay.usb_centre.y, -1))
    cutters.append(opening)

    # LED and reset-button holes through the top wall.
    for (bx, by), d in [(led, p.led_hole_diameter) for led in xiao.LEDS] + [
        (xiao.RESET_BUTTON, p.reset_hole_diameter)
    ]:
        base = lay.controller_origin + V(by, 0, bx)
        cutters.append(Part.makeCylinder(
            d / 2, lay.y_top - lay.y_roof + 2, V(base.x, lay.y_roof - 1, base.z), V(0, 1, 0)
        ))

    # Wire bore: from the shank's tip into the cradle.
    start = lay.z_cavity_end - 0.5
    cutters.append(Part.makeCylinder(
        p.wire_hole_diameter / 2, lay.z_tip + 1 - start, V(0, lay.wire_hole_y, start)
    ))

    # Snap grooves for the lid, along both side walls.
    ym = lay.y_body + p.lid_lip / 2
    for sign in (1, -1):
        xw = sign * lay.cavity_width / 2
        d = sign * GROOVE_DEPTH
        z0 = lay.z_cavity
        cutters.append(prism(
            [V(xw - sign * 0.01, ym - GROOVE_DEPTH, z0), V(xw + d, ym, z0),
             V(xw - sign * 0.01, ym + GROOVE_DEPTH, z0)],
            V(0, 0, lay.z_cavity_end - z0),
        ))

    # Pry notch: a slot in the bottom edge of the inner end wall, to lever the
    # lid off with a screwdriver.
    n = PRY_NOTCH_WIDTH / 2
    cutters.append(box(-n, n, lay.y_body - 1, lay.y_body + 1, lay.z_cavity_end - 0.5,
                       lay.z_cradle_end + 0.01))
    return cutters


def _build_lid(p, lay):
    """The lid in the Holder's frame: a plate under the cradle and a lip inside it."""
    w2 = lay.cradle_width / 2
    plate = box(-w2, w2, lay.y_bottom, lay.y_body, 0, lay.z_cradle_end)
    xl = lay.cavity_width / 2 - p.lid_fit
    lip = box(-xl, xl, lay.y_body - 0.01, lay.y_battery,
              lay.z_cavity + p.lid_fit, lay.z_cavity_end - p.lid_fit)
    ym = lay.y_body + p.lid_lip / 2
    z0 = (lay.z_cavity + lay.z_cavity_end - RIDGE_LENGTH) / 2
    ridges = [
        prism([V(sign * (xl - 0.01), ym - RIDGE_HEIGHT, z0),
               V(sign * (xl + RIDGE_HEIGHT), ym, z0),
               V(sign * (xl - 0.01), ym + RIDGE_HEIGHT, z0)], V(0, 0, RIDGE_LENGTH))
        for sign in (1, -1)
    ]
    lid = plate.fuse([lip] + ridges).removeSplitter()
    return _one_solid(lid, "lid")


def _to_print_orientation_lid(lid):
    """Lay the lid on its plate: rotate +90 degrees about X (Y becomes Z)."""
    lid = lid.copy()
    lid.rotate(V(0, 0, 0), V(1, 0, 0), 90)
    bb = lid.BoundBox
    lid.translate(V(0, -bb.Center.y, -bb.ZMin))
    return lid


def _build_nut(p, lay):
    """The locking nut, flat on z = 0.

    Its thread is cut with the shank's own thread geometry, enlarged by
    nut_clearance, at the place on the shank where the nut ends up. For a
    tapered thread that makes the nut match the shank where it is used.
    """
    spec, t = p.thread, p.nut_thickness
    nut = hex_prism(p.nut_across_flats, t)
    nut.translate(V(0, 0, lay.z_thread))
    # The same taper as the shank, extended 2 mm below the collar so the tool
    # passes right through the nut. (Its phase differs, which only turns the
    # nut's thread start.)
    tool = make_external_thread(spec, lay.thread_length + THREAD_EMBED + 2, -p.nut_clearance)
    tool.translate(V(0, 0, lay.z_thread - THREAD_EMBED - 2))
    # Countersink both faces, so the thread starts cleanly and the first layer's
    # squish doesn't close it.
    r = (spec.major_diameter + spec.taper * lay.thread_length + p.nut_clearance) / 2
    r += NUT_CHAMFER / 2
    sinks = [
        Part.makeCone(r + 0.5, r - NUT_CHAMFER, NUT_CHAMFER + 0.5,
                      V(0, 0, lay.z_thread - 0.5)),
        Part.makeCone(r + 0.5, r - NUT_CHAMFER, NUT_CHAMFER + 0.5,
                      V(0, 0, lay.z_thread + t + 0.5), V(0, 0, -1)),
    ]
    nut = nut.cut(Part.makeCompound([tool] + sinks))
    nut.translate(V(0, 0, -lay.z_thread))
    return _one_solid(nut.removeSplitter(), "nut")


# --- Reference parts, for fit checks ----------------------------------------


def controller_placement(p=HolderParams()):
    """Placement of the Controller's frame (pedalcad.xiao) in the Holder."""
    lay = layout(p)
    # Controller x -> Holder Z, y -> Holder X, z -> Holder Y.
    m = App.Matrix(0, 1, 0, 0,
                   0, 0, 1, 0,
                   1, 0, 0, 0,
                   0, 0, 0, 1)
    m.move(lay.controller_origin)
    return App.Placement(m)


def controller_envelope(p=HolderParams()):
    """The Controller (xiao.make_envelope) where it sits in the Holder."""
    env = xiao.make_envelope()
    env.Placement = controller_placement(p)
    return env


def battery_envelope(p=HolderParams()):
    """The battery, as a box, where it sits in the Holder."""
    o = layout(p).battery_origin
    return Part.makeBox(p.battery_width, p.battery_thickness, p.battery_length, o)


def controller_point(p, bx, by, bz=0.0):
    """A point in the Controller's frame (pedalcad.xiao), in the Holder's frame."""
    return controller_placement(p).multVec(V(bx, by, bz))


def holder_to_housing(p=HolderParams()):
    """Placement taking the Holder's frame into pedal+model.FCStd's frame,
    installed upright with the nut against the hub."""
    lay = layout(p)
    # Holder X -> -x, Y (up) -> +z, Z (into the housing) -> +y.
    m = App.Matrix(-1, 0, 0, 0,
                   0, 0, 1, 0,
                   0, 1, 0, 0,
                   0, 0, 0, 1)
    c = KNOCKOUT_CENTRE
    m.move(V(c.x, HUB_OUTER_FACE_Y - lay.z_hub_face, c.z))
    return App.Placement(m)


# --- Export -----------------------------------------------------------------

PART_FILE_STEMS = {"holder": "holder", "lid": "holder-lid", "nut": "holder-nut"}


def export_holder(parts, out_dir):
    """Write each part as STEP, STL and 3MF. Returns the paths."""
    os.makedirs(out_dir, exist_ok=True)
    paths = []
    for name, shape in parts.items():
        paths += export_part_files(shape, os.path.join(out_dir, PART_FILE_STEMS[name]))
    return paths


# --- Helpers ----------------------------------------------------------------


def _one_solid(shape, what):
    if len(shape.Solids) != 1:
        raise RuntimeError(f"{what}: expected one solid, got {len(shape.Solids)}")
    solid = shape.Solids[0]
    if not solid.isValid():
        raise RuntimeError(f"{what}: invalid solid")
    return solid
