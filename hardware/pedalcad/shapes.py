"""Small solids and export helpers shared by the printed parts."""

import math

import FreeCAD as App
import MeshPart
import Part

V = App.Vector


def hex_prism(across_flats, height):
    """Hexagonal prism on the Z axis, z = 0 .. height, corners on the X axis."""
    r = across_flats / math.sqrt(3)  # circumradius
    pts = [V(r * math.cos(math.radians(60 * i)), r * math.sin(math.radians(60 * i)), 0)
           for i in range(6)]
    return Part.Face(Part.makePolygon(pts + [pts[0]])).extrude(V(0, 0, height))


def box(x0, x1, y0, y1, z0, z1):
    """Axis-aligned box from its corner coordinates."""
    return Part.makeBox(x1 - x0, y1 - y0, z1 - z0, V(x0, y0, z0))


def stadium(width, height, length):
    """A rounded slot along +Z, z = 0 .. length, centred on the Z axis.

    `width` along X, `height` along Y; the ends are half-circles.
    """
    r = height / 2
    straight = width - height
    core = Part.makeBox(straight, height, length, V(-straight / 2, -r, 0))
    ends = [Part.makeCylinder(r, length, V(sx * straight / 2, 0, 0)) for sx in (1, -1)]
    return core.fuse(ends).removeSplitter()


def prism(points, direction):
    """Extrude the closed polygon through `points` along the vector `direction`."""
    face = Part.Face(Part.makePolygon(list(points) + [points[0]]))
    return face.extrude(direction)


def export_part_files(shape, stem):
    """Write `stem`.step, `stem`.stl and `stem`.3mf (millimetres; the same mesh
    as the STL, for slicers that prefer 3MF). Returns the three paths."""
    step, stl, three_mf = stem + ".step", stem + ".stl", stem + ".3mf"
    shape.exportStep(step)
    mesh = MeshPart.meshFromShape(
        Shape=shape, LinearDeflection=0.03, AngularDeflection=math.radians(15)
    )
    mesh.write(stl)
    mesh.write(three_mf)
    return [step, stl, three_mf]
