"""The Holder: a printed plug that screws into the Pedal Housing's knockout.

It comes in two styles, both a threaded shank, a hex collar to turn it by,
and a body that stays outside the housing and holds the Controller (top) and
the LiPo battery (below it):

- **box** (the default): a rectangular cradle, closed from underneath by a
  **lid** that snaps on with a clip on each side;
- **round**: a cylindrical body centred on the thread's axis, open at its
  outer end, closed by an **end cap** (with the USB-C opening) that snaps on
  with three clips.

The shank threads straight into the knockout's hub and its taper holds it.
An optional locking nut (`nut=True`) jams against the hub's outer face for
a thread that doesn't hold by itself; it lengthens the shank by its
thickness.

The Holder's frame (used by every function here, and the body's print
orientation): the shank runs along +Z into the housing. z = 0 is the body's
outer end, where the USB-C opening is, and is the print bed. +Y is "up" when
installed. The shank's axis is the Z axis.

Inside the body, from the bottom: the lid's lip (box) or the floor (round),
the battery, a gap for the battery wires, the Controller's bottom pads and a
foam pad, then the Controller, components up, its USB-C receptacle poking
through the outer end wall. The foam pad on the battery holds the Controller
up against the top wall. The LED and reset-button holes are in the top wall.
The Pedal's wires come in through a bore in the shank, into the free space
beyond the Controller's antenna end.
"""

import math
import os
from dataclasses import dataclass

import FreeCAD as App
import Part

from . import xiao
from .housing import HUB_OUTER_FACE_Y, KNOCKOUT_CENTRE, KNOCKOUT_HEIGHT
from .shapes import box, export_part_files, hex_prism, prism, stadium
from .threads import DEFAULT_THREAD_KEY, THREADS, make_external_thread

V = App.Vector

STYLES = ("box", "round")

# --- Fixed design choices ---------------------------------------------------
# Pressed against the end wall, the Controller's USB-C receptacle stands this
# far out of it, so a plug always seats fully. Centred in its fit, it's flush.
USB_PROUD = 0.1
WIRE_BAY = 6.0  # free length beyond the Controller's antenna end, for wiring
COLLAR_FLAT = 3.0  # length of the collar's full hex
MIN_SHANK_WALL = 1.6  # between the wire bore and the thread root
# End stops for the Controller's antenna end. They touch only the straight
# end edge, STOP_INSET in from each side, so the board's corners (rounded on
# real boards) never bear on them. A 45 degree foot, STOP_FOOT long, lets
# them print without supports.
STOP_LEG = 2.5
STOP_FOOT = 0.5
STOP_DEPTH = 1.5  # along Z, behind the contact face
# Snap clips (lid or end cap): flexing arms with a 45 degree hook that drops
# into a groove in the body's outer wall.
CLIP_THICKNESS = 1.4
CLIP_LENGTH = 10.0  # box lid: along Z
CLIP_SPAN = 40.0  # round cap: degrees of arc per clip
CLIP_ANGLES = (0.0, 180.0, 270.0)  # round cap: clear of the LED and reset holes on top
CLIP_REACH = 6.0  # round cap: arm length along Z
HOOK_HEIGHT = 0.6  # half the hook's height; its faces are at 45 degrees
HOOK_ENGAGE = 0.45  # how far the hook reaches inside the wall's outer face
GROOVE_DEPTH = 0.7  # deeper than the hook reaches, so it seats without rubbing
HOOK_FROM_BODY = 3.0  # box lid: hook centre above the cradle's bottom edge
PRY_NOTCH_WIDTH = 6.0
NUT_CHAMFER = 1.0
THREAD_EMBED = 0.5  # the shank's thread starts this far inside the collar
TABLE_MARGIN = 0.5  # keep everything that turns this far off the table


@dataclass(frozen=True)
class HolderParams:
    """Everything a builder might want to change. Lengths in mm."""

    thread_key: str = DEFAULT_THREAD_KEY  # see pedalcad.threads.THREADS
    style: str = "box"  # see STYLES
    nut: bool = False  # add a locking nut (and lengthen the shank for it)
    # Battery, default a protected 402030 measured with its protection
    # board: 4.0 thick, 20 wide, 32 long.
    battery_thickness: float = 4.0
    battery_width: float = 20.0
    battery_length: float = 32.0
    wall: float = 2.0  # body walls, top wall and lid plate
    thread_clearance: float = 0.3  # diametral, subtracted from the shank thread
    nut_clearance: float = 0.3  # diametral, added to the nut's thread
    fit: float = 0.2  # per side, around the Controller and the battery
    lid_fit: float = 0.15  # per side, around the lid's lip and the clips
    usb_clearance: float = 0.3  # per side, around the USB-C receptacle
    thread_length: float = 7.5  # thread that goes into the knockout (plus the nut, if any)
    nut_thickness: float = 5.0
    nut_across_flats: float = 27.0
    collar_across_flats: float = 27.0
    wire_hole_diameter: float = 5.5
    led_hole_diameter: float = 1.8
    reset_hole_diameter: float = 1.6
    # Between battery and Controller: room for the battery wires and the
    # Controller's bottom pads, filled by a foam pad that holds it up.
    under_controller_gap: float = 1.0
    lid_lip: float = 1.5  # box: how far the lid's lip reaches into the cradle

    def __post_init__(self):
        if self.style not in STYLES:
            raise ValueError(f"style must be one of {STYLES}, not {self.style!r}")

    @property
    def thread(self):
        return THREADS[self.thread_key]

    @property
    def round(self):
        return self.style == "round"


@dataclass(frozen=True)
class Layout:
    """Derived coordinates in the Holder's frame (see the module docstring)."""

    cradle_width: float  # X (round: the body's diameter)
    cradle_height: float  # Y, including the lid (round: the body's diameter)
    body_radius: float  # round: the body's radius; box: 0
    y_bottom: float  # bottom of the lid (round: of the body)
    y_body: float  # box: bottom of the cradle's walls; round: top of the floor
    y_battery: float  # battery pocket floor
    y_battery_top: float
    y_controller: float  # Controller pocket floor
    y_roof: float  # underside of the top wall
    y_top: float
    cavity_width: float  # battery and gap layers
    controller_pocket_width: float
    z_cavity: float  # inner face of the outer end wall (round: of the cap)
    z_cavity_end: float
    z_cradle_end: float
    collar_cone_start: float  # radius where the collar's 45 degree cone leaves the body
    z_thread: float  # base of the full thread (top of the collar)
    z_tip: float
    thread_length: float  # the whole shank: thread_length, plus the nut if any
    collar_radius: float  # circumradius of the collar's hex
    wire_hole_y: float
    z_stop: float  # the end stops' contact face
    controller_origin: App.Vector  # where the Controller's frame (pedalcad.xiao) sits
    battery_origin: App.Vector  # lowest corner of the battery, nominally
    usb_centre: App.Vector  # centre of the USB-C receptacle's face
    # Nominal Z of the hub's outer face once installed: half a turn beyond the
    # collar (or the nut), since the Holder can stop anywhere in its last turn
    # so that it stands upright.
    z_hub_face: float
    turning_radius: float  # the widest part that turns, from the axis


def layout(p=HolderParams()):
    """Compute the Holder's dimensions from its parameters."""
    spec = p.thread
    f, w = p.fit, p.wall
    cavity_width = max(p.battery_width, xiao.PCB_WIDTH) + 2 * f
    controller_pocket_width = xiao.PCB_WIDTH + 2 * f
    cavity_length = max(p.battery_length + 2 * f, xiao.PCB_LENGTH + f + STOP_DEPTH + WIRE_BAY)

    # Heights from the bottom, then centred on the axis. The box's bottom is
    # the lid's plate and lip; the round body's is its floor.
    y = [0.0, w]  # lid plate, or floor
    y.append(y[-1] + (0.0 if p.round else p.lid_lip))  # battery floor
    y.append(y[-1] + p.battery_thickness + 2 * f)  # battery top
    y.append(y[-1] + p.under_controller_gap)  # Controller pocket floor
    y.append(y[-1] + xiao.PCB_THICKNESS + xiao.USB_HEIGHT + f)  # roof
    y.append(y[-1] + w)  # top
    height = y[-1]
    y = [v - height / 2 for v in y]
    y_bottom, y_body, y_battery, y_battery_top, y_controller, y_roof, y_top = y

    if p.round:
        corners = [(cavity_width / 2, y_battery), (cavity_width / 2, y_controller),
                   (controller_pocket_width / 2, y_controller),
                   (controller_pocket_width / 2, y_roof)]
        radius = max(math.hypot(x, yy) for x, yy in corners) + w
        width = height = 2 * radius
        y_bottom, y_top = -radius, radius
    else:
        radius = 0.0
        width = cavity_width + 2 * w

    z_cavity = xiao.USB_OVERHANG - USB_PROUD
    z_cavity_end = z_cavity + cavity_length
    z_cradle_end = z_cavity_end + w

    collar_radius = p.collar_across_flats / math.sqrt(3)
    # The collar's cone starts within the body's end face.
    cone_start = radius if p.round else min(width / 2, height / 2 - w)
    z_thread = z_cradle_end + max(0.0, collar_radius - cone_start) + COLLAR_FLAT
    thread_length = p.thread_length + (p.nut_thickness if p.nut else 0.0)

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

    clip_out = p.lid_fit + CLIP_THICKNESS
    if p.round:
        turning = radius + clip_out
    else:
        turning = max(math.hypot(width / 2, height / 2),
                      math.hypot(width / 2 + clip_out, height / 2))
    turning = max(turning, collar_radius)
    if p.nut:
        turning = max(turning, p.nut_across_flats / math.sqrt(3))

    return Layout(
        cradle_width=width, cradle_height=height, body_radius=radius,
        y_bottom=y_bottom, y_body=y_body,
        y_battery=y_battery, y_battery_top=y_battery_top, y_controller=y_controller,
        y_roof=y_roof, y_top=y_top, cavity_width=cavity_width,
        controller_pocket_width=controller_pocket_width, z_cavity=z_cavity,
        z_cavity_end=z_cavity_end, z_cradle_end=z_cradle_end,
        collar_cone_start=cone_start, z_thread=z_thread,
        z_tip=z_thread + thread_length, thread_length=thread_length,
        collar_radius=collar_radius, wire_hole_y=wire_hole_y,
        z_stop=controller_origin.z + xiao.PCB_LENGTH + f / 2,
        controller_origin=controller_origin, battery_origin=battery_origin,
        usb_centre=usb_centre,
        z_hub_face=z_thread + (p.nut_thickness if p.nut else 0.0) + spec.pitch / 2,
        turning_radius=turning,
    )


def clearance_warnings(p=HolderParams()):
    """Reasons this Holder won't fit the reference Pedal Housing; empty if none."""
    lay = layout(p)
    limit = KNOCKOUT_HEIGHT - TABLE_MARGIN
    warnings = []
    if lay.turning_radius > limit:
        warnings.append(
            f"the Holder reaches {lay.turning_radius:.1f} mm from the knockout's centre, "
            f"which is only {KNOCKOUT_HEIGHT} mm above the table: it will "
            "hit the table while you screw it in"
        )
    if p.nut and p.nut_across_flats <= p.thread.major_diameter + 2:
        warnings.append("the nut's walls are thinner than 1 mm")
    return warnings


# --- Building ---------------------------------------------------------------


def part_names(p=HolderParams()):
    """The printed parts' names, in build order."""
    return ["holder", "cap" if p.round else "lid"] + (["nut"] if p.nut else [])


def build_holder(p=HolderParams()):
    """Return {part name: closed solid in its print orientation}."""
    lay = layout(p)
    parts = build_assembled(p)
    if p.round:
        parts["holder"].translate(V(0, 0, -lay.z_cavity))  # stand on its open end
    else:
        parts["lid"] = _to_print_orientation_lid(parts["lid"])
    if p.nut:
        parts["nut"] = _build_nut(p, lay)  # flat on the bed
    return parts


def build_assembled(p=HolderParams()):
    """Every part as installed, in the Holder's frame (any nut against the hub)."""
    lay = layout(p)
    if p.round:
        parts = {"holder": _build_round_body(p, lay), "cap": _build_cap(p, lay)}
    else:
        parts = {"holder": _build_box_body(p, lay), "lid": _build_lid(p, lay)}
    if p.nut:
        nut = _build_nut(p, lay)
        nut.translate(V(0, 0, lay.z_hub_face - p.nut_thickness))  # against the hub
        parts["nut"] = nut
    return parts


def _collar_and_thread(p, lay):
    cone_start = lay.collar_cone_start
    collar_len = lay.z_thread - lay.z_cradle_end
    cone = Part.makeCone(cone_start, cone_start + collar_len, collar_len,
                         V(0, 0, lay.z_cradle_end))
    collar = hex_prism(p.collar_across_flats, collar_len)
    collar.translate(V(0, 0, lay.z_cradle_end))
    thread = make_external_thread(p.thread, lay.thread_length + THREAD_EMBED, p.thread_clearance)
    thread.translate(V(0, 0, lay.z_thread - THREAD_EMBED))
    return [cone.common(collar), thread]


def _build_box_body(p, lay):
    w2, cw2, bw2 = lay.cradle_width / 2, lay.cavity_width / 2, lay.controller_pocket_width / 2

    body = box(-w2, w2, lay.y_body, lay.y_top, 0, lay.z_cradle_end)
    cavity = box(-cw2, cw2, lay.y_body - 1, lay.y_controller, lay.z_cavity, lay.z_cavity_end)
    pocket = box(-bw2, bw2, lay.y_controller - 0.5, lay.y_roof, lay.z_cavity, lay.z_cavity_end)
    body = body.cut(cavity.fuse(pocket))
    body = body.fuse(_collar_and_thread(p, lay) + _end_stops(p, lay))

    cutters = _common_cutters(p, lay)
    # Snap grooves for the lid's clips, along the outside of both side walls.
    yh = lay.y_body + HOOK_FROM_BODY
    for sign in (1, -1):
        cutters.append(_groove(sign * w2, sign, yh, 0, lay.z_cradle_end))
    # Pry notch: a slot in the bottom edge of the inner end wall, to lever the
    # lid off with a screwdriver.
    n = PRY_NOTCH_WIDTH / 2
    cutters.append(box(-n, n, lay.y_body - 1, lay.y_body + 1, lay.z_cavity_end - 0.5,
                       lay.z_cradle_end + 0.01))
    body = body.cut(Part.makeCompound(cutters))
    return _one_solid(body.removeSplitter(), "holder")


def _build_round_body(p, lay):
    """The round body: a tube open at its outer end, closed at the collar end."""
    r, cw2, bw2 = lay.body_radius, lay.cavity_width / 2, lay.controller_pocket_width / 2
    length = lay.z_cradle_end - lay.z_cavity
    body = Part.makeCylinder(r, length, V(0, 0, lay.z_cavity))
    cavity = box(-cw2, cw2, lay.y_battery, lay.y_controller, lay.z_cavity - 1, lay.z_cavity_end)
    pocket = box(-bw2, bw2, lay.y_controller - 0.5, lay.y_roof, lay.z_cavity - 1, lay.z_cavity_end)
    body = body.cut(cavity.fuse(pocket))
    body = body.fuse(_collar_and_thread(p, lay) + _end_stops(p, lay))

    cutters = _common_cutters(p, lay)
    # A ring groove for the cap's clips.
    zh = lay.z_cavity + CLIP_REACH - HOOK_HEIGHT - 0.5
    ring = Part.Face(Part.makePolygon([
        V(r + 0.01, 0, zh - GROOVE_DEPTH - 0.2), V(r - GROOVE_DEPTH, 0, zh),
        V(r + 0.01, 0, zh + GROOVE_DEPTH + 0.2), V(r + 0.01, 0, zh - GROOVE_DEPTH - 0.2),
    ])).revolve(V(0, 0, 0), V(0, 0, 1), 360)
    cutters.append(ring)
    body = body.cut(Part.makeCompound(cutters))
    return _one_solid(body.removeSplitter(), "holder")


def _end_stops(p, lay):
    """Stops behind the Controller's antenna end, one against each side wall.

    They keep the USB-C receptacle in its opening when a cable is pushed in.
    Each touches the straight end edge of the board across STOP_LEG -
    STOP_FOOT mm, clear of the corner, whatever its shape. A 45 degree foot
    joins it to the side wall, so it prints without supports.
    """
    xw = lay.controller_pocket_width / 2
    z, e = lay.z_stop, 0.5  # e: overlap into the walls
    y0, y1 = lay.y_controller, lay.y_roof + e
    stops = []
    for sign in (1, -1):
        pts = [(xw + e, z - STOP_FOOT - e), (xw - STOP_FOOT, z), (xw - STOP_LEG, z),
               (xw - STOP_LEG, z + STOP_DEPTH), (xw + e, z + STOP_DEPTH + STOP_LEG)]
        stops.append(prism([V(sign * x, y0, zz) for x, zz in pts], V(0, y1 - y0, 0)))
    return stops


def _common_cutters(p, lay):
    cutters = []

    # USB-C opening: the receptacle's stadium outline plus clearance (box only:
    # the round body's is in its cap).
    if not p.round:
        cutters.append(_usb_opening(p, lay))

    # LED and reset-button holes through the top wall.
    for (bx, by), d in [(led, p.led_hole_diameter) for led in xiao.LEDS] + [
        (xiao.RESET_BUTTON, p.reset_hole_diameter)
    ]:
        base = lay.controller_origin + V(by, 0, bx)
        cutters.append(Part.makeCylinder(
            d / 2, lay.y_top - lay.y_roof + 2, V(base.x, lay.y_roof - 1, base.z), V(0, 1, 0)
        ))

    # Wire bore: from the shank's tip into the body.
    start = lay.z_cavity_end - 0.5
    cutters.append(Part.makeCylinder(
        p.wire_hole_diameter / 2, lay.z_tip + 1 - start, V(0, lay.wire_hole_y, start)
    ))
    return cutters


def _usb_opening(p, lay):
    uw = xiao.USB_WIDTH + 2 * p.usb_clearance
    uh = xiao.USB_HEIGHT + 2 * p.usb_clearance
    opening = stadium(uw, uh, lay.z_cavity + 1.5)
    opening.translate(V(lay.usb_centre.x, lay.usb_centre.y, -1))
    return opening


def _groove(x_face, sign, y_centre, z0, z1):
    """A 45 degree V-groove into a side wall whose outer face is at x = x_face."""
    d, h = GROOVE_DEPTH, GROOVE_DEPTH + 0.2
    return prism([V(x_face + sign * 0.01, y_centre - h, z0), V(x_face - sign * d, y_centre, z0),
                  V(x_face + sign * 0.01, y_centre + h, z0)], V(0, 0, z1 - z0))


def _build_lid(p, lay):
    """The box lid in the Holder's frame: a plate, a lip inside the cradle, and
    a clip up each side wall whose hook snaps into the wall's groove."""
    w2 = lay.cradle_width / 2
    x_in = w2 + p.lid_fit  # the clips' inner faces
    x_out = x_in + CLIP_THICKNESS
    plate = box(-x_out, x_out, lay.y_bottom, lay.y_body, 0, lay.z_cradle_end)
    xl = lay.cavity_width / 2 - p.lid_fit
    lip = box(-xl, xl, lay.y_body - 0.01, lay.y_battery,
              lay.z_cavity + p.lid_fit, lay.z_cavity_end - p.lid_fit)
    yh = lay.y_body + HOOK_FROM_BODY
    z0 = (lay.z_cavity + lay.z_cavity_end - CLIP_LENGTH) / 2
    clips = []
    for sign in (1, -1):
        arm = box(min(sign * x_in, sign * x_out), max(sign * x_in, sign * x_out),
                  lay.y_body - 0.01, yh + HOOK_HEIGHT + 0.5, z0, z0 + CLIP_LENGTH)
        tip = sign * (w2 - HOOK_ENGAGE)
        hook = prism([V(sign * (x_in + 0.01), yh - HOOK_HEIGHT - 0.2, z0), V(tip, yh - 0.2, z0),
                      V(tip, yh + 0.2, z0), V(sign * (x_in + 0.01), yh + HOOK_HEIGHT + 0.2, z0)],
                     V(0, 0, CLIP_LENGTH))
        clips += [arm, hook]
    lid = plate.fuse([lip] + clips).removeSplitter()
    return _one_solid(lid, "lid")


def _build_cap(p, lay):
    """The round body's end cap in the Holder's frame: a disk with the USB-C
    opening, and three clips along the body whose hooks snap into its groove."""
    r_in = lay.body_radius + p.lid_fit
    r_out = r_in + CLIP_THICKNESS
    disk = Part.makeCylinder(r_out, lay.z_cavity, V(0, 0, 0))
    zh = lay.z_cavity + CLIP_REACH - HOOK_HEIGHT - 0.5
    tip = lay.body_radius - HOOK_ENGAGE
    section = Part.Face(Part.makePolygon([
        V(r_in, 0, lay.z_cavity - 0.01), V(r_out, 0, lay.z_cavity - 0.01),
        V(r_out, 0, lay.z_cavity + CLIP_REACH), V(r_in, 0, lay.z_cavity + CLIP_REACH),
        V(r_in, 0, zh + HOOK_HEIGHT + 0.2), V(tip, 0, zh + 0.2), V(tip, 0, zh - 0.2),
        V(r_in, 0, zh - HOOK_HEIGHT - 0.2), V(r_in, 0, lay.z_cavity - 0.01),
    ]))
    clips = []
    for angle in CLIP_ANGLES:
        clip = section.revolve(V(0, 0, 0), V(0, 0, 1), CLIP_SPAN)
        clip.rotate(V(0, 0, 0), V(0, 0, 1), angle - CLIP_SPAN / 2)
        clips.append(clip)
    cap = disk.fuse(clips).cut(_usb_opening(p, lay)).removeSplitter()
    return _one_solid(cap, "cap")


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
    installed upright, half a turn short of the collar (or nut) meeting the hub."""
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


def part_file_stems(p=HolderParams()):
    """File names (without extension) for each part of this style."""
    if p.round:
        return {"holder": "holder-round", "cap": "holder-round-cap", "nut": "holder-nut"}
    return {"holder": "holder", "lid": "holder-lid", "nut": "holder-nut"}


def export_holder(parts, out_dir, p=HolderParams()):
    """Write each part as STEP, STL and 3MF. Returns the paths."""
    os.makedirs(out_dir, exist_ok=True)
    stems = part_file_stems(p)
    paths = []
    for name, shape in parts.items():
        paths += export_part_files(shape, os.path.join(out_dir, stems[name]))
    return paths


# --- Helpers ----------------------------------------------------------------


def _one_solid(shape, what):
    if len(shape.Solids) != 1:
        raise RuntimeError(f"{what}: expected one solid, got {len(shape.Solids)}")
    solid = shape.Solids[0]
    if not solid.isValid():
        raise RuntimeError(f"{what}: invalid solid")
    return solid
