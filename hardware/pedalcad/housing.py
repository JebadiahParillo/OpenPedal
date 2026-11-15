"""The Pedal Housing's knockout, as modelled in pedal+model.FCStd.

Coordinates are those of the model: the knockout's wall is the y = 0 plane,
the housing's inside is +y, and z = 0 is the surface the Pedal stands on.

The knockout is a threaded hub, 19.5 mm across, through the side wall
(Sketch003 / Pad002). The hub runs from 9 mm outside the wall's outer face
(y = -9) to the wall's inner face (y = 1.5), so its thread is 10.5 mm long.
Inside, the floor is level with the bottom of the knockout, 9.75 mm below its
centre: too close for a nut, which is why the Holder's locking nut goes
outside.
"""

import FreeCAD as App

KNOCKOUT_CENTRE = App.Vector(40.0, 0.0, 17.75)
HUB_OUTER_FACE_Y = -9.0
HUB_DEPTH = 10.5
HOLE_DIAMETER = 19.5  # as modelled: a plain hole, not a thread

# Anything that turns with the Holder must stay within this radius of the
# knockout's centre, or it hits the surface the Pedal stands on.
KNOCKOUT_HEIGHT = KNOCKOUT_CENTRE.z
