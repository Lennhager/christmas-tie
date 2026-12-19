"""Printable nose button for the reindeer tie. Writes two STL files.

Everything sits behind the satin, which stays uncut. The switch is sunk into the holder. The button
is one flat piece on the front of the holder: a ring, three thin curved arms, and the round middle
that presses the switch. The arms bend, so the middle can move but never fall off, and nothing is
glued to the switch.

Usage:  python nose_button.py [width of the moving part in mm]     (default 16, minimum 14)
Needs:  numpy, scipy (both are in ~/.venvs/cad)

  holder.stl  Holds the switch. Sewing holes in the rim, wire groove in the back.
  button.stl  Lies on the front of the holder and is sewn on through the same holes. The file is
              already turned for printing: front down, no supports.

Switch: Electrokit 41024347 (TACT-64N-F, 6x6x4.3 mm). Sizes below are from its datasheet.
All sizes in mm. z = 0 is the back of the holder, z increases towards the viewer.
"""

import struct
import sys
from pathlib import Path

import numpy as np
from scipy.spatial import Delaunay

# --- Settings you may want to change -------------------------------------------------
MOVING_D = float(sys.argv[1]) if __name__ == "__main__" and len(sys.argv) > 1 else 16.0
CLEARANCE = 0.4       # gap around the moving part
RIM = 6.0             # how far the holder reaches outside the moving part
GAP = -0.1            # middle of the button to the switch; below 0 = rests lightly on it. Raise
                      # by 0.2 if the switch stays pressed, lower by 0.2 if it needs a hard push
PLATE_H = 0.8         # thickness of ring and arms

# --- Switch (datasheet) --------------------------------------------------------------
SW_BODY = 6.0
SW_BODY_H = 3.5
SW_TOTAL_H = 4.3
LEG_Y = 2.25          # the legs are 4.5 mm apart in y, 6.5 mm in x

# --- Heights -------------------------------------------------------------------------
Z_CAVITY = 1.4        # depth of the space for wires and solder joints in the back
Z_SEAT = 2.2          # the switch stands here
Z_RECESS = 5.6        # bottom of the recess that the button moves in; stops a hard push
Z_FRONT = 7.0         # front of the holder, and back of the ring and the arms
Z_TOP = Z_FRONT + PLATE_H
Z_MIDDLE = Z_SEAT + SW_TOTAL_H + GAP       # back of the middle
EDGE = 0.6            # sloped front edges, so they do not show through the satin

# --- Radii ---------------------------------------------------------------------------
R_MOVING = MOVING_D / 2
R_RECESS = R_MOVING + CLEARANCE
R_RIM = R_MOVING + RIM
R_SEW = R_RIM - 2.0
R_BACK = R_RIM - (Z_FRONT - 1.2)   # the side slopes 45 degrees, so it prints without supports

# --- Arms ----------------------------------------------------------------------------
ARM_W = 1.3           # three lines from a 0.4 mm nozzle
SLOT = 0.5            # gap on both sides of an arm
ROOT_OUT, ROOT_IN = 12, 14         # degrees where an arm is joined to the ring and to the middle
R_MIDDLE = R_MOVING - ARM_W - SLOT

N_CIRCLE = 180


# --- 2D shapes: each is (outline polygon, inside test) --------------------------------
def circle(r, cx=0.0, cy=0.0, n=N_CIRCLE):
    t = np.arange(n) * 2 * np.pi / n
    outline = np.c_[cx + r * np.cos(t), cy + r * np.sin(t)]
    return outline, lambda x, y: np.hypot(x - cx, y - cy) < r


def rect(x0, x1, y0, y1):
    outline = np.array([[x0, y0], [x1, y0], [x1, y1], [x0, y1]], float)
    return outline, lambda x, y: (x > x0) & (x < x1) & (y > y0) & (y < y1)


def polygon(outline):
    x0, y0 = outline.T
    x1, y1 = np.roll(outline, -1, axis=0).T

    def inside(x, y):       # a line from the point crosses the outline an odd number of times
        x, y = x[:, None], y[:, None]
        with np.errstate(divide="ignore", invalid="ignore"):
            crossed = ((y0 > y) != (y1 > y)) & (x < x0 + (y - y0) * (x1 - x0) / (y1 - y0))
        return crossed.sum(axis=1) % 2 == 1
    return outline, inside


def arc(r, a0, a1, cx=0.0, cy=0.0):
    """Points from angle a0 to a1 (degrees)."""
    n = max(8, round(abs(a1 - a0) / 2))
    t = np.radians(np.linspace(a0, a1, n + 1))
    return np.c_[cx + r * np.cos(t), cy + r * np.sin(t)]


def arm_slot(a):
    """S-shaped slot: outside of one arm, across at angle a, then inside of the next arm."""
    h = SLOT / 2
    r_out, r_in = R_MOVING + h, R_MIDDLE + h
    start, end = a - 120 + ROOT_OUT, a + 120 - ROOT_IN

    def rounded(r, at, a0, a1):
        t = np.radians(at)
        return arc(h, a0, a1, r * np.cos(t), r * np.sin(t))

    return polygon(np.concatenate([
        arc(r_out + h, start, a),
        rounded(r_out, a, a, a + 90),
        arc(r_in + h, a + np.degrees(np.arcsin(h / (r_in + h))), end),
        rounded(r_in, end, end, end + 180),
        arc(r_in - h, end, a),
        rounded(r_in, a, a + 180, a + 270),
        arc(r_out - h, a - np.degrees(np.arcsin(h / (r_out - h))), start),
        rounded(r_out, start, start + 180, start + 360)]))


def sew_holes():
    return [circle(0.9, R_SEW * np.cos(a), R_SEW * np.sin(a), 24)
            for a in np.radians(np.arange(22.5, 360, 45))]


def any_of(shapes):
    return lambda x, y: np.any([s[1](x, y) for s in shapes], axis=0)


# --- Part definitions ------------------------------------------------------------------
# A part is a stack of layers. surfaces[k] and surfaces[k + 1] are the bottom and top of
# layer k as functions of the radius, and layers[k] tells where that layer is solid.
def flat(z):
    return lambda r: np.full_like(r, z)


def make_holder():
    rim, recess = circle(R_RIM), circle(R_RECESS)
    half = SW_BODY / 2 + 0.15
    pocket = rect(-half, half, -half, half)
    legs = [rect(min(s * 2.5, s * 4.0), max(s * 2.5, s * 4.0),
                 t * LEG_Y - 0.65, t * LEG_Y + 0.65) for s in (-1, 1) for t in (-1, 1)]
    cavity = rect(-4.4, 4.4, -3.5, 3.5)
    groove = rect(-1.6, 1.6, -R_BACK - Z_CAVITY, -3.0)
    sew = sew_holes()
    o, r_in, p, c, g = rim[1], recess[1], pocket[1], cavity[1], groove[1]
    leg, hole = any_of(legs), any_of(sew)

    def side(r):   # sloped back of the holder
        return np.clip(r - R_BACK, 0, None)

    surfaces = [side,
                lambda r: np.maximum(Z_CAVITY, side(r) + 0.02),
                lambda r: np.maximum(Z_SEAT, side(r) + 0.04),
                lambda r: np.maximum(Z_RECESS, side(r) + 0.06),
                lambda r: Z_FRONT - np.clip(r - (R_RIM - EDGE), 0, EDGE)]
    layers = [
        lambda x, y: o(x, y) & ~c(x, y) & ~g(x, y) & ~hole(x, y),
        lambda x, y: o(x, y) & ~leg(x, y) & ~hole(x, y),
        lambda x, y: o(x, y) & ~leg(x, y) & ~p(x, y) & ~hole(x, y),
        lambda x, y: o(x, y) & ~r_in(x, y) & ~hole(x, y),
    ]
    bends = [circle(R_BACK), circle(R_BACK + Z_CAVITY), circle(R_RIM - EDGE)]
    return surfaces, layers, [s[0] for s in [rim, recess, pocket, cavity, groove]
                              + legs + sew + bends]


def make_button():
    rim, middle, sew = circle(R_RIM), circle(R_MIDDLE - 0.2), sew_holes()
    slots = [arm_slot(a) for a in (0, 120, 240)]
    # Blocks that keep the button centred: under the fixed end of each arm, just inside the recess.
    r0, r1 = R_RECESS - 1.2, R_RECESS - 0.25
    w0, w1 = 2.5, ROOT_OUT - 2.5
    blocks = [polygon(np.concatenate([arc(r0, a + w0, a + w1), arc(r1, a + w1, a + w0)]))
              for a in (0, 120, 240)]
    o, m, slot, hole, block = rim[1], middle[1], any_of(slots), any_of(sew), any_of(blocks)

    surfaces = [flat(Z_MIDDLE), flat(Z_FRONT),
                lambda r: Z_TOP - np.clip(r - (R_RIM - EDGE), 0, EDGE)]
    layers = [
        lambda x, y: block(x, y) | m(x, y),
        lambda x, y: o(x, y) & ~slot(x, y) & ~hole(x, y),
    ]
    return surfaces, layers, [s[0] for s in [rim, middle, circle(R_RIM - EDGE)]
                              + sew + slots + blocks]


# --- Mesh: triangulate the outlines once, then use the same triangles in every layer ----
def split_crossings(outlines):
    a = np.concatenate(outlines)
    b = np.concatenate([np.roll(o, -1, axis=0) for o in outlines])
    d = b - a
    cross = d[:, None, 0] * d[None, :, 1] - d[:, None, 1] * d[None, :, 0]
    diff = a[None] - a[:, None]
    with np.errstate(divide="ignore", invalid="ignore"):
        t = (diff[..., 0] * d[None, :, 1] - diff[..., 1] * d[None, :, 0]) / cross
        u = (diff[..., 0] * d[:, None, 1] - diff[..., 1] * d[:, None, 0]) / cross
    eps = 1e-9
    hit = (np.abs(cross) > 1e-12) & (t > -eps) & (t < 1 + eps) & (u > -eps) & (u < 1 + eps)
    pieces = []
    for i in range(len(a)):
        ts = np.unique(np.clip(np.r_[0, t[i, hit[i]], 1], 0, 1))
        pts = a[i] + ts[:, None] * d[i]
        pieces += list(zip(pts[:-1], pts[1:]))
    return pieces


def triangulate(outlines):
    points, index, edges = [], {}, set()

    def add(p):
        key = (round(p[0] * 1e5), round(p[1] * 1e5))
        if key not in index:
            index[key] = len(points)
            points.append(np.asarray(p, float))
        return index[key]

    for p, q in split_crossings(outlines):
        i, j = add(p), add(q)
        if i != j:
            edges.add((min(i, j), max(i, j)))
    add((0.0, 0.0))
    for _ in range(40):   # split outline edges until the triangulation contains them all
        tri = Delaunay(np.array(points)).simplices
        have = {(min(t[i], t[j]), max(t[i], t[j])) for t in tri.tolist()
                for i, j in ((0, 1), (1, 2), (2, 0))}
        missing = edges - have
        if not missing:
            return np.array(points), tri
        for i, j in missing:
            edges.remove((i, j))
            m = add((points[i] + points[j]) / 2)
            edges |= {(min(i, m), max(i, m)), (min(j, m), max(j, m))}
    raise RuntimeError("triangulation did not converge")


def build(part):
    surfaces, layers, outlines = part
    pts, tri = triangulate(outlines)
    p = pts[tri]
    u, v = p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]
    area = u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]
    tri = np.where((area < 0)[:, None], tri[:, ::-1], tri)
    keep = np.abs(area) > 1e-9
    tri = tri[keep]
    cx, cy = pts[tri].mean(axis=1).T
    n, r = len(pts), np.hypot(pts[:, 0], pts[:, 1])
    z = np.array([s(r) for s in surfaces])
    assert (np.diff(z, axis=0) > 0).all(), "layers overlap; check the heights"
    verts = np.c_[np.tile(pts, (len(z), 1)), z.ravel()]
    solid = np.array([np.zeros(len(tri), bool)] + [f(cx, cy) for f in layers]
                     + [np.zeros(len(tri), bool)])

    faces = []
    for k in range(len(z)):
        below, above = solid[k], solid[k + 1]
        faces += [tri[below & ~above] + k * n, tri[above & ~below][:, ::-1] + k * n]
    for k in range(len(layers)):
        t = tri[solid[k + 1]]
        e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
        seen = set(map(tuple, e.tolist()))
        walls = np.array([q for q in e.tolist() if (q[1], q[0]) not in seen])
        i, j, lo, hi = walls[:, 0], walls[:, 1], k * n, (k + 1) * n
        faces += [np.c_[i + lo, j + lo, j + hi], np.c_[i + lo, j + hi, i + hi]]
    used, faces = np.unique(np.concatenate(faces), return_inverse=True)
    return verts[used], faces.reshape(-1, 3)


def check(name, verts, faces):
    """Every edge must be shared by exactly two faces, in opposite directions."""
    e = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    unique, counts = np.unique(e, axis=0, return_counts=True)
    edges = set(map(tuple, unique.tolist()))
    ok = (counts == 1).all() and all((j, i) in edges for i, j in edges)
    a, b, c = verts[faces].transpose(1, 0, 2)
    volume = np.einsum("ij,ij->i", a, np.cross(b, c)).sum() / 6
    if not ok or volume <= 0:
        raise RuntimeError(f"{name}: mesh is not closed")
    return volume


def write_stl(path, verts, faces):
    p = verts[faces].astype("<f4")
    normal = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    length = np.linalg.norm(normal, axis=1, keepdims=True)
    normal = normal / np.where(length == 0, 1, length)
    data = np.zeros(len(p), dtype=[("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")])
    data["n"], data["v"] = normal, p
    path.write_bytes(b"nose button".ljust(80) + struct.pack("<I", len(p)) + data.tobytes())


def main():
    if MOVING_D < 14:
        sys.exit("The switch needs a moving part of at least 14 mm.")
    out = Path(__file__).resolve().parent
    for name, part in (("holder", make_holder()), ("button", make_button())):
        verts, faces = build(part)
        if name == "button":
            verts = verts * [1, -1, -1]     # front down on the print bed
        verts = verts - [0, 0, verts[:, 2].min()]
        volume = check(name, verts, faces)
        write_stl(out / f"{name}.stl", verts, faces)
        size = " x ".join(f"{s:.1f}" for s in np.ptp(verts, axis=0))
        print(f"{name}.stl: {size} mm, {volume / 1000:.2f} cm3, {len(faces)} triangles")
    print(f"Holder {2 * R_RIM:g} mm wide, {Z_TOP:g} mm thick with the button on")
    print(f"Moving part {MOVING_D:g} mm, of which the stiff middle is {2 * R_MIDDLE:g} mm")


if __name__ == "__main__":
    main()
