"""Engraved text labels for printed parts."""

import os

import FreeCAD as App
import Part

V = App.Vector

_FONT_CANDIDATES = (
    ("Mod", "TechDraw", "Resources", "fonts", "osifont-lgpl3fe.ttf"),
    ("examples", "osifont-lgpl3fe.ttf"),
)


def default_font():
    """The osifont shipped with FreeCAD, so output doesn't depend on the OS."""
    for parts in _FONT_CANDIDATES:
        path = os.path.join(App.getResourceDir(), *parts)
        if os.path.isfile(path):
            return path
    raise FileNotFoundError("osifont-lgpl3fe.ttf not found in the FreeCAD install")


def make_engraving_tool(lines, max_width, max_height, depth, font=None):
    """Return a solid spelling `lines`, to cut from a face lying at z=0.

    The text is centred on the origin, reads normally when viewed from +Z, is
    scaled down to fit max_width x max_height, and spans z = -depth .. +0.1.
    """
    font_dir, font_file = os.path.split(font or default_font())
    size = 10.0  # build large, then scale to fit
    gap = 0.35 * size
    faces = []
    for i, line in enumerate(lines):
        line_faces = []
        for char_wires in Part.makeWireString(line, font_dir + os.sep, font_file, size, 0):
            if char_wires:
                line_faces.append(Part.makeFace(char_wires, "Part::FaceMakerBullseye"))
        line_shape = Part.makeCompound(line_faces)
        bb = line_shape.BoundBox
        line_shape.translate(V(-bb.Center.x, -i * (size + gap), 0))
        faces.append(line_shape)

    text = Part.makeCompound(faces)
    bb = text.BoundBox
    scale = min(max_width / bb.XLength, max_height / bb.YLength)
    text.translate(V(-bb.Center.x, -bb.Center.y, 0))
    text = text.scaled(scale)

    tool = text.extrude(V(0, 0, depth + 0.1))
    tool.translate(V(0, 0, -depth))
    return tool
