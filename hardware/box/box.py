"""Printable pocket box for the tie electronics, version 1: no battery, power bank on USB-C.

Usage:  python box.py            writes the files below next to this script
Needs:  cadquery (installed in ~/.venvs/cad, see CLAUDE.md)

  base.stl        Box. Print it standing on its floor.
  lid.stl         Lid. Print it with the outside down (the file is already turned).
  test_ring.stl   Only the top of the box, to test lid, switch and screws with little plastic.
  box.step        Base, lid and simple models of the parts, for Fusion.

The board slides under two tabs at the USB end and drops onto two pegs at the other end. The
lid hooks in at the USB end and is held by two screws. No glue and no supports.

All sizes in mm. x = 0 is the inside of the USB end wall and x grows towards the cable end.
y = 0 is the middle. z = 0 is the table under the box.
"""

from pathlib import Path

import cadquery as cq

# --- The real board (from Anton's count, calipers and photos) ---------------------------
# Lay the board with the components up and the USB-C port pointing left.
FREE_ROWS_ABOVE = 3     # empty hole rows above the S3-Zero's upper pin row (0 to 7); 4 below
FREE_COLUMNS = 0        # empty hole columns to the left of the S3-Zero's first pins
USB_TOP = 15.7          # from the top of the board to the top of the USB-C metal shell
UNDER = 3.5             # free space under the board; the wires reach about 3 mm down

# --- Choices ---------------------------------------------------------------------------
SCREW = "M3"            # M2, M2.5 or M3; about 10 mm long, goes straight into the plastic
PLUG_W, PLUG_H = 13.5, 8.6      # opening for the plastic part of the USB-C plug
WIRES_W, WIRES_H = 9.0, 1.5     # opening for both cables, wires side by side
BAY = 12.0              # free length after the board, for switch and cables
WALL = 2.0
FLOOR = LID = 1.6
USB_GAP = 0.6           # from the USB-C shell, the highest part, to the lid

# --- Fit -------------------------------------------------------------------------------
GAP = 0.5               # board to wall
FIT = 0.2               # lid to box, per side

# --- Board: Electrokit 40x60, from its drawing -------------------------------------------
BOARD_L, BOARD_W, BOARD_T = 61.0, 40.6, 1.6
HOLES_L, HOLES_W = 55.9, 35.6
PITCH = 2.54

# --- Waveshare ESP32-S3-Zero, from its drawing -------------------------------------------
ESP_L, ESP_W, ESP_T = 23.5, 18.0, 1.5   # the thickness is from a photo
ESP_FIRST_PIN = 1.17    # USB edge to first pin
USB_OUT = 1.3           # how far the USB-C shell sticks out
USB_W, USB_H = 8.94, 3.2

# --- Slide switch: Electrokit 41035350 (SS12D01), from its drawing -------------------------
SW_L, SW_W, SW_H = 8.7, 3.7, 3.6        # along the wall, up, into the box
KNOB, KNOB_TRAVEL = 1.5, 2.0
KNOB_LEN = 3.0          # not in the drawing; assumed from the type number "G3"
SW_PINS = 4.9

# --- Lid ---------------------------------------------------------------------------------
LIP_T, LIP_H = 1.5, 3.0
LEG_D = 4.0             # legs that hold the board down; thin, to leave room for the cables
BOSS = 2.0              # extra lid thickness around the screws, so the heads sit flush
PILOT, SCREW_HOLE, HEAD = {"M2": (1.6, 2.4, 4.4), "M2.5": (2.1, 2.9, 5.4),
                           "M3": (2.5, 3.4, 6.6)}[SCREW]
HEAD_DEPTH = 0.6        # straight part of the screw head recess, the rest is a 45 degree cone
POST_D = 7.0

# --- Positions that follow from the above --------------------------------------------------
IN_L = GAP + BOARD_L + BAY
IN_W = BOARD_W + 2 * GAP
Z_BOARD = FLOOR + UNDER
Z_TOP = Z_BOARD + BOARD_T
USB_Z = Z_TOP + USB_TOP - USB_H / 2
RIM = Z_TOP + USB_TOP + USB_GAP     # top of the box; the lid lies on this

BOARD_X = GAP + BOARD_L / 2
HOLE_X0 = BOARD_X - HOLES_L / 2     # mounting holes at the USB end
HOLE_X1 = BOARD_X + HOLES_L / 2     # mounting holes at the cable end
HOLE_Y = HOLES_W / 2
ESP_Y = (3.5 - FREE_ROWS_ABOVE) * PITCH
ESP_X = GAP + (BOARD_L - 19 * PITCH) / 2 + FREE_COLUMNS * PITCH - ESP_FIRST_PIN

POST_X, POST_Y = IN_L - POST_D / 2, IN_W / 2 - POST_D / 2
SW_Y, WIRES_Y = -7.5, 6.0
SW_WALL = 1.0                       # wall left in front of the switch
SW_SHELF = RIM - LIP_H - 0.2 - SW_W - 0.1
KNOB_Z = SW_SHELF + SW_W / 2
PIER_TOP = RIM - WIRES_H - 2.5
HOOK_Y, HOOK_W = 14.0, 6.0


def block(x0, x1, y0, y1, z0, z1):
    return cq.Workplane().box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def rod(x, y, z0, z1, d):
    return cq.Workplane().circle(d / 2).extrude(z1 - z0).translate((x, y, z0))


def rounded(grow, z0, z1, r):
    """Block with rounded corners; grow = 0 is the inside of the box."""
    return (block(-grow, IN_L + grow, -IN_W / 2 - grow, IN_W / 2 + grow, z0, z1)
            .edges("|Z").fillet(r))


def usb_notch(extra=0.0, depth=4.0, top=RIM + 0.01):
    return block(-WALL - 1, depth, ESP_Y - PLUG_W / 2 - extra, ESP_Y + PLUG_W / 2 + extra,
                 USB_Z - PLUG_H / 2, top)


def wire_notch(extra=0.0, height=WIRES_H):
    return block(IN_L - 4, IN_L + WALL + 1, WIRES_Y - WIRES_W / 2 - extra,
                 WIRES_Y + WIRES_W / 2 + extra, RIM - height, RIM + 0.01)


def make_base():
    inside = rounded(0, FLOOR, RIM + 1, 3)
    shell = rounded(WALL, 0, RIM, 5).faces("<Z").edges().chamfer(1.2).cut(inside)

    # Supports under the board, pegs at the cable end, tabs over it at the USB end.
    add = cq.Workplane()
    for s in (-1, 1):
        add = add.union(rod(HOLE_X0, s * HOLE_Y, FLOOR - 0.5, Z_BOARD, 5))
        add = add.union(rod(HOLE_X1, s * HOLE_Y, FLOOR - 0.5, Z_BOARD, 5))
        add = add.union(rod(HOLE_X1, s * HOLE_Y, Z_BOARD - 0.5, Z_BOARD + 1.4, 2.2))
        add = add.union(block(-0.5, GAP + 1.2, s * HOLE_Y - 2, s * HOLE_Y + 2,
                              Z_TOP + 0.4, Z_TOP + 2.4))
        # Screw post, filled out into the corner.
        add = add.union(rod(POST_X, s * POST_Y, FLOOR - 0.5, RIM - BOSS, POST_D))
        add = add.union(block(POST_X, IN_L + 0.5, min(s * POST_Y, s * (IN_W / 2 + 0.5)),
                              max(s * POST_Y, s * (IN_W / 2 + 0.5)), FLOOR - 0.5, RIM - BOSS))

    # Switch holder: the switch slides down from above, the lid keeps it there.
    half = SW_L / 2 + 0.15
    back = IN_L + WALL - SW_WALL - SW_H - 0.2       # back of the switch body
    add = add.union(block(back - 1.5, IN_L + 0.5, SW_Y - half - 1.5, SW_Y + half + 1.5,
                          FLOOR - 0.5, SW_SHELF + SW_W))
    # Block that the cables are tied to.
    add = add.union(block(IN_L - 7, IN_L + 0.5, WIRES_Y - 3.5, WIRES_Y + 3.5,
                          FLOOR - 0.5, PIER_TOP))

    base = shell.union(add.intersect(rounded(WALL - 0.5, 0.5, RIM, 4.5)))

    cuts = [
        usb_notch(), wire_notch(),
        block(back, IN_L + WALL - SW_WALL, SW_Y - half, SW_Y + half, SW_SHELF, RIM + 1),
        block(back - 2, back + 0.1, SW_Y - half + 1.0, SW_Y + half - 1.0, SW_SHELF, RIM + 1),
        block(IN_L, IN_L + WALL + 1, SW_Y - KNOB_TRAVEL / 2 - KNOB / 2 - 0.4,
              SW_Y + KNOB_TRAVEL / 2 + KNOB / 2 + 0.4, KNOB_Z - KNOB / 2 - 0.3, RIM + 1),
        block(IN_L - 5.2, IN_L - 2, WIRES_Y - 5, WIRES_Y + 5, PIER_TOP - 3.8, PIER_TOP - 1.8),
    ]
    for s in (-1, 1):
        cuts.append(rod(POST_X, s * POST_Y, RIM - BOSS - 14, RIM + 1, PILOT))
        cuts.append(block(-1.2, 0.1, s * HOOK_Y - HOOK_W / 2 - 0.4, s * HOOK_Y + HOOK_W / 2 + 0.4,
                          RIM - 3.2, RIM - 1.4))
    for c in cuts:
        base = base.cut(c)
    return base


def make_lid():
    plate = rounded(WALL, RIM, RIM + LID, 5).faces(">Z").edges().chamfer(0.8)
    # The plug is thicker than the USB-C port, so it needs an opening in the lid too.
    plate = plate.cut(usb_notch(depth=ESP_X - USB_OUT + 0.3, top=RIM + LID + 1))
    lip = (rounded(-FIT, RIM - LIP_H, RIM + 0.5, 3 - FIT)
           .cut(rounded(-FIT - LIP_T, RIM - LIP_H - 1, RIM + 1, 1.2)))
    lip = lip.cut(usb_notch(0.3, top=RIM + 1)).cut(wire_notch(0.3, LIP_H + 1))
    for s in (-1, 1):
        lip = lip.cut(rod(POST_X, s * POST_Y, RIM - 9, RIM, POST_D + 2 * FIT + 0.2))
        lip = lip.cut(block(POST_X, IN_L, min(s * POST_Y, s * IN_W / 2) - 0.3 * (s > 0),
                            max(s * POST_Y, s * IN_W / 2) + 0.3 * (s < 0), RIM - 9, RIM))
    lid = plate.union(lip)

    # Fills the slot above the switch knob. Only the outer part reaches down past the switch.
    lid = lid.union(block(IN_L - 0.5, IN_L + WALL, SW_Y - 1.95, SW_Y + 1.95,
                          RIM - LIP_H, RIM + 0.5))
    lid = lid.union(block(IN_L + WALL - SW_WALL + 0.1, IN_L + WALL, SW_Y - 1.95, SW_Y + 1.95,
                          KNOB_Z + KNOB / 2 + 0.35, RIM + 0.5))
    for s in (-1, 1):
        # Hook, sloped so it prints without supports.
        hook = (cq.Workplane("XZ")
                .polyline([(0.5, RIM - 1.1), (-0.7, RIM - 2.3), (-0.7, RIM - 2.9),
                           (0.5, RIM - 2.9)]).close()
                .extrude(HOOK_W).translate((0, s * HOOK_Y + HOOK_W / 2, 0)))
        lid = lid.union(hook)
        # Leg that holds the board down, and thicker lid around the screw.
        lid = lid.union(rod(HOLE_X1, s * HOLE_Y, Z_TOP + 0.2, RIM + 0.5, LEG_D))
        lid = lid.union(rod(POST_X, s * POST_Y, RIM - BOSS + 0.1, RIM + 0.5, POST_D - 0.4))
    for s in (-1, 1):
        top = RIM + LID
        cone = (HEAD - SCREW_HOLE) / 2
        lid = lid.cut(rod(POST_X, s * POST_Y, RIM - BOSS - 1, top + 1, SCREW_HOLE))
        lid = lid.cut(rod(POST_X, s * POST_Y, top - HEAD_DEPTH, top + 1, HEAD))
        lid = lid.cut(cq.Workplane(obj=cq.Solid.makeCone(
            SCREW_HOLE / 2, HEAD / 2, cone, cq.Vector(POST_X, s * POST_Y, top - HEAD_DEPTH - cone))))
    return lid


def make_parts():
    """Simple models of the real parts, to check that everything fits."""
    board = (cq.Workplane().box(BOARD_L, BOARD_W, BOARD_T).edges("|Z").fillet(2.5)
             .faces(">Z").workplane().rect(HOLES_L, HOLES_W, forConstruction=True).vertices()
             .hole(2.5).translate((BOARD_X, 0, Z_BOARD + BOARD_T / 2)))
    esp_top = Z_TOP + USB_TOP - USB_H
    esp = block(ESP_X, ESP_X + ESP_L, ESP_Y - ESP_W / 2, ESP_Y + ESP_W / 2, esp_top - ESP_T, esp_top)
    for s in (-1, 1):
        row = ESP_Y + s * 3 * PITCH
        esp = esp.union(block(ESP_X + 0.1, ESP_X + 23, row - 1.27, row + 1.27,
                              Z_TOP, esp_top - ESP_T))
    usb = block(ESP_X - USB_OUT, ESP_X + 6, ESP_Y - USB_W / 2, ESP_Y + USB_W / 2,
                esp_top, esp_top + USB_H)
    amp = block(GAP + 30.7, GAP + 48.6, -3.3, 14.3, Z_TOP + 11, Z_TOP + 14.4)   # from a photo
    plug = block(ESP_X - USB_OUT - 20, ESP_X - USB_OUT, ESP_Y - 6.2, ESP_Y + 6.2,
                 USB_Z - 3.3, USB_Z + 3.3)
    front = IN_L + WALL - SW_WALL - 0.1
    switch = block(front - SW_H, front, SW_Y - SW_L / 2, SW_Y + SW_L / 2, SW_SHELF, SW_SHELF + SW_W)
    switch = switch.union(block(front, front + KNOB_LEN, SW_Y - 1 - KNOB / 2, SW_Y - 1 + KNOB / 2,
                                KNOB_Z - KNOB / 2, KNOB_Z + KNOB / 2))
    for dy in (-2.5, 0, 2.5):
        switch = switch.union(block(front - SW_H - SW_PINS, front - SW_H, SW_Y + dy - 0.25,
                                    SW_Y + dy + 0.25, KNOB_Z - 0.15, KNOB_Z + 0.15))
    return {"board": board, "esp32": esp.union(usb), "amp": amp, "usb_plug": plug, "switch": switch}


def main():
    if not 0 <= FREE_ROWS_ABOVE <= 7:
        raise SystemExit("FREE_ROWS_ABOVE must be 0 to 7.")
    if abs(ESP_Y) + PLUG_W / 2 + 0.3 > HOOK_Y - HOOK_W / 2:
        raise SystemExit("The USB opening runs into the lid hooks; move HOOK_Y.")
    out = Path(__file__).resolve().parent
    base, lid = make_base(), make_lid()
    ring = base.intersect(block(-9, IN_L + 9, -99, 99, RIM - 9.5, RIM))
    exports = {
        "base": base,
        "lid": lid.rotate((0, 0, 0), (1, 0, 0), 180),
        "test_ring": ring,
    }
    for name, part in exports.items():
        box = part.val().BoundingBox()
        part = part.translate((-box.xmin, -box.ymin, -box.zmin))
        cq.exporters.export(part, str(out / f"{name}.stl"), tolerance=0.02, angularTolerance=0.15)
        print(f"{name}.stl: {box.xlen:.1f} x {box.ylen:.1f} x {box.zlen:.1f} mm, "
              f"{sum(s.Volume() for s in part.solids().vals()) / 1000:.1f} cm3")
    model = cq.Assembly(name="box")
    model.add(base, name="base", color=cq.Color(0.15, 0.35, 0.2))
    model.add(lid, name="lid", color=cq.Color(0.7, 0.1, 0.1))
    for name, part in make_parts().items():
        model.add(part, name=name, color=cq.Color(0.6, 0.6, 0.65))
    model.export(str(out / "box.step"))
    print(f"Outside: {IN_L + 2 * WALL:.1f} x {IN_W + 2 * WALL:.1f} x {RIM + LID:.1f} mm")


if __name__ == "__main__":
    main()
