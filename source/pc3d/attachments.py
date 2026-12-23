# 3D pictures of the seven PUBG attachments in 부착물 추천, modelled after the owner's own drawings (assets/attachment-user-20261116).
#   blender -b -P source/pc3d/attachments.py -- <out folder>      -> grip-vertical.png ... muzzle-flash.png, 400 x 220, transparent
# Centimetres: x along the barrel (muzzle to the left), z up, y towards the viewer.
import bpy, math, sys, os, random
import numpy as np
from mathutils import Vector, Matrix
OUT = sys.argv[sys.argv.index('--') + 1]
random.seed(7); np.random.seed(7)
bpy.ops.wm.read_factory_settings(use_empty=True)
S = bpy.context.scene
exec(compile(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'kit.py'), encoding='utf-8').read(), 'kit.py', 'exec'))
BODY = mat('anodised', (.085, .092, .110), .9, .36, bump=.10, bump_scale=30)
POLY = mat('polymer', (.034, .037, .045), 0, .44, coat=.22, bump=.22, bump_scale=26)
METAL = mat('gunmetal', (.27, .285, .32), 1, .28, aniso=.3)
BRIGHT = mat('worn steel', (.60, .62, .66), 1, .20)
DARK = mat('bore', (.010, .011, .013), 0, .6)
ALL = {}
def item(name): e = empty(name); ALL[name] = e; return e
def plate(pts, half, m, root, bevel=.16, y=0.0, seg=3):                        # a side outline, given thickness
    n = len(pts); v = [(x, y - half, z) for x, z in pts] + [(x, y + half, z) for x, z in pts]
    f = [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(i, n + i, n + (i + 1) % n, (i + 1) % n) for i in range(n)]
    o = add('plate', v, f, m, root, bevel, seg=seg); bpy.context.view_layer.objects.active = o
    import bmesh; b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=b.faces); b.to_mesh(o.data); b.free(); return o
def cut(o, cutters):                                                            # holes and slots; the bevel stays last so their edges are soft too
    for c in cutters:
        for q in list(c.modifiers): c.modifiers.remove(q)
        c.hide_render = True; m = o.modifiers.new('cut', 'BOOLEAN'); m.operation = 'DIFFERENCE'; m.object = c; m.solver = 'EXACT'
    i = o.modifiers.find('b')
    if i >= 0: o.modifiers.move(i, len(o.modifiers) - 1)
    return o
def smoothpoly(pts, r=.3, k=5):                                                 # rounds the corners of an outline
    out = []; n = len(pts)
    for i in range(n):
        a, b, c = (Vector(pts[j % n]) for j in (i - 1, i, i + 1)); d1, d2 = a - b, c - b; q = min(r, d1.length / 2.05, d2.length / 2.05); p, s = b + d1.normalized() * q, b + d2.normalized() * q
        out += [tuple((1 - t) ** 2 * p + 2 * (1 - t) * t * b + t * t * s) for t in (j / k for j in range(k + 1))]
    return out
def lathe(profile, m, root, axis='z', at=(0, 0, 0), n=96, knurl=None, flats=0): # profile = (position, radius); knurl = (from, to, count, pitch, depth); flats = hexagon and the like
    u, w, a = AX[axis]; at = Vector(at); rows = []
    for (p0, r0), (p1, r1) in zip(profile, profile[1:]):
        steps = max(1, int(abs(p1 - p0) / .045)) if knurl and min(p0, p1) >= knurl[0] - 1e-6 and max(p0, p1) <= knurl[1] + 1e-6 else 1
        rows += [(p0 + (p1 - p0) * i / steps, r0 + (r1 - r0) * i / steps) for i in range(steps)]
    rows.append(profile[-1]); N = 288 if knurl else n; v = []
    for p, r in rows:
        for i in range(N):
            t = 2 * math.pi * i / N; q = r
            if knurl and knurl[0] <= p <= knurl[1]: q -= knurl[4] * (1 - min(1, 1.6 * abs(math.sin(knurl[2] * t / 2 + knurl[3] * p)) * 1.0) * min(1, 1.6 * abs(math.sin(knurl[2] * t / 2 - knurl[3] * p))))
            if flats: h = math.pi / flats; q = min(r, r * .93 * math.cos(h) / math.cos((t % (2 * h)) - h) * 1.06)
            v.append(at + (u * math.cos(t) + w * math.sin(t)) * q + a * p)
    f = [(k * N + i, k * N + (i + 1) % N, (k + 1) * N + (i + 1) % N, (k + 1) * N + i) for k in range(len(rows) - 1) for i in range(N)] + [tuple(range(N - 1, -1, -1)), tuple(range((len(rows) - 1) * N, len(rows) * N))]
    o = add('lathe', v, f, m, root, .05, seg=2)
    import bmesh; b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=b.faces); b.to_mesh(o.data); b.free()
    if not knurl:
        for p in o.data.polygons: p.use_smooth = len(p.vertices) == 4
        o.modifiers.new('e', 'EDGE_SPLIT').split_angle = math.radians(32)
    return o
def bolt(x, y, z, r, root):
    cyl((x, y, z), r, .22, 'y', BRIGHT, root, .05, 32); o = cyl((x, y + .10, z), r * .5, .06, 'y', DARK, root, 0, 6)
def ribs(p0, p1, r, n, depth):                                                  # grooves in a turned body
    out = []; t = (p1 - p0) / n
    for i in range(n): a = p0 + i * t; out += [(a, r - depth), (a + t * .16, r - depth), (a + t * .30, r), (a + t * .86, r), (a + t, r - depth)]
    return out

# ---------- vertical grip
g = item('grip-vertical')
c = plate(smoothpoly([(-4.6, 1.5), (-4.0, 2.2), (-1.9, 2.2), (-1.7, 1.5), (1.7, 1.5), (1.9, 2.2), (4.0, 2.2), (4.6, 1.5), (4.4, .5), (3.6, .1), (-3.6, .1), (-4.4, .5)], .18), 1.55, BODY, g, .14)
for x in (-3.0, 3.0): bolt(x, 1.62, 1.25, .34, g)
box((-1.6, -1.2, 1.35), (1.6, 1.2, 1.62), METAL, g, .05)
lathe([(-9.9, 1.55), (-9.5, 1.95), (-8.6, 2.0)], METAL, g); lathe([(-8.6, 2.02), (-8.5, 2.08), (-7.2, 2.08), (-7.1, 2.02)], METAL, g, knurl=(-8.5, -7.2, 34, 7.5, .11))
lathe(ribs(-7.1, -2.3, 1.98, 5, .20) + [(-2.3, 1.86), (-1.3, 1.95), (-.5, 2.5), (.15, 3.1)], POLY, g)

# ---------- half grip
g = item('grip-half')
o = plate(smoothpoly([(-3.7, 2.1), (3.0, 2.1), (3.0, .55), (8.4, -.25), (8.7, -1.05), (3.0, -2.4), (1.75, -3.6), (1.15, -7.0), (.4, -7.8), (-1.1, -7.8), (-1.8, -7.0), (-3.0, -3.0), (-3.7, -1.9), (-7.9, -.95), (-8.1, -.05), (-3.7, .5)], .35), 1.05, POLY, g, .20)
cut(o, [plate(smoothpoly([(-.95, -.55), (.25, -.55), (.62, -1.6), (.05, -6.3), (-.75, -6.3), (-1.45, -1.6)], .35), 3, POLY, g, 0), plate(smoothpoly([(1.5, -.35), (5.0, -.72), (4.6, -1.15), (2.0, -1.75)], .25), 3, POLY, g, 0), plate(smoothpoly([(-5.6, -.55), (-2.4, -.35), (-2.7, -1.35), (-5.0, -.98)], .2), 3, POLY, g, 0)])
box((-3.3, -1.25, .75), (2.6, 1.22, 1.95), METAL, g, .14, seg=3); box((-3.0, -.95, 1.75), (2.3, .95, 2.2), BODY, g, .08)
for x in (-2.5, 1.8): bolt(x, 1.27, 1.35, .38, g)
for i in range(5):
    for sx, x0, dx in ((-1, -2.25, .27), (1, 1.62, -.13)): cyl((x0 + i * dx, 0, -3.9 - i * .72), .20, 1.9, 'y', BODY, g, .06, 20)

# ---------- tilted grip
g = item('grip-tilted')
plate(smoothpoly([(-3.4, .4), (-2.6, 1.7), (-1.7, 1.7), (-1.5, 1.05), (2.6, 1.05), (2.8, 1.7), (3.7, 1.7), (3.9, .2), (3.1, -.35), (-2.4, -1.0)], .16), 1.35, BODY, g, .13)
for x in (-1.2, 2.2): bolt(x, 1.42, .35, .32, g)
h = empty('handle', (-1.4, 0, -.4)); h.parent = g
lathe([(-1.0, 1.9), (.3, 1.7), (.9, 1.2)], BODY, h, at=(-1.4, 0, -.4)); lathe([(-1.55, 1.78), (-1.45, 1.95), (-1.05, 1.95)], METAL, h, at=(-1.4, 0, -.4))
lathe([(-8.4, 1.82), (-8.3, 1.88), (-1.7, 1.88), (-1.55, 1.82)], POLY, h, at=(-1.4, 0, -.4), knurl=(-8.3, -1.7, 40, 6.2, .12))
lathe([(-10.2, 1.45), (-9.9, 1.85), (-9.3, 1.95), (-9.2, 1.80), (-9.05, 1.80), (-8.95, 1.95), (-8.4, 1.95)], METAL, h, at=(-1.4, 0, -.4))
h.rotation_euler = (0, math.radians(38), 0)

# ---------- thumb grip (an angled foregrip in the owner's drawing)
g = item('grip-thumb')
o = plate(smoothpoly([(-7.0, .35), (7.0, .35), (6.9, -.9), (6.1, -2.2), (5.9, -3.6), (4.9, -4.4), (1.5, -5.6), (-.5, -7.9), (-1.6, -8.0), (-3.4, -6.7), (-3.8, -5.6), (-4.4, -3.0), (-6.4, -2.7), (-6.9, -1.9)], .35), 1.15, POLY, g, .22)
cut(o, [plate(smoothpoly([(-3.9, -1.0), (.6, -1.0), (.6, -2.0), (-3.9, -2.0)], .5), 3, POLY, g, 0), plate(smoothpoly([(-2.4, -2.9), (.2, -2.9), (-.3, -4.2), (-1.5, -4.8), (-2.2, -4.3)], .35), 3, POLY, g, 0)])
plate(smoothpoly([(-7.2, 1.1), (-6.5, 1.55), (6.6, 1.55), (7.2, 1.1), (7.2, .3), (-7.2, .3)], .15), 1.45, BODY, g, .12)
for i in range(9): box((-5.6 + i * 1.3, -1.5, 1.50), (-4.95 + i * 1.3, 1.5, 1.85), BODY, g, .07)
for i in range(3): box((2.6, 1.10, -2.5 - i * .5), (5.2 - i * .12, 1.24, -2.26 - i * .5), METAL, g, .05)
plate(smoothpoly([(-1.9, -6.9), (-.9, -7.2), (1.2, -5.0), (4.7, -3.85), (4.3, -3.45), (.7, -4.6)], .2), 1.24, BODY, g, .10)
for x, z, r in ((-6.0, -.9, .30), (4.0, -1.1, .42), (2.3, -3.2, .30), (-1.2, -5.9, .34)): bolt(x, 1.22, z, r, g)

# ---------- compensator
g = item('muzzle-comp')
o = lathe([(-7.0, 1.75), (-6.6, 2.15), (3.4, 2.15), (3.6, 2.0)], BODY, g, 'x')
cut(o, [cyl((-3.0, 0, 0), 1.25, 12, 'x', DARK, g, 0, 48), box((-7.6, -3, -.62), (-3.9, 3, .62), DARK, g, 0)] +
    [plate(smoothpoly([(x - .85, s * 3), (x - .30, s * .55), (x + .42, s * .55), (x + 1.25, s * 3)], .22), 3, DARK, g, 0) for x in (-2.4, .5) for s in (1, -1)])
cyl((-1.2, 0, 0), 1.24, 9.4, 'x', DARK, g, 0, 48); ring((-6.75, 0, 0), .55, 1.22, .2, 'x', METAL, g)
lathe([(3.5, 2.2), (3.7, 2.42), (4.6, 2.42), (4.8, 2.2)], METAL, g, 'x'); lathe([(4.8, 2.5), (6.7, 2.5)], BODY, g, 'x', flats=6); lathe([(6.7, 2.2), (6.95, 2.32), (7.2, 2.2)], METAL, g, 'x')

# ---------- muzzle brake
g = item('muzzle-brake')
s = 2.35; q = 1.05; sec = [(-q, s), (q, s), (s, q), (s, -q), (q, -s), (-q, -s), (-s, -q), (-s, q)]
v = [(x, a, b) for x in (-6.4, 4.2) for a, b in sec]; f = [tuple(range(7, -1, -1)), tuple(range(8, 16))] + [(i, (i + 1) % 8, 8 + (i + 1) % 8, 8 + i) for i in range(8)]
o = add('prism', v, f, BODY, g, .20, seg=3)
cut(o, [cyl((-6.0, 0, 0), .85, 3, 'x', DARK, g, 0, 40)] + [box((x, -3, -1.05), (x + 2.35, 3, 1.05), DARK, g, 0) for x in (-5.4, -2.3, .8)] + [box((x, -.42, 1), (x + 1.3, .42, 3), DARK, g, 0) for x in (-4.9, -1.8, 1.3)])
box((-5.6, -1.75, -1.6), (3.6, 1.75, 1.6), DARK, g, 0)
for x in (-4.3, -1.2, 1.9): box((x, .4, -1.3), (x + .35, 1.95, 1.3), METAL, g, .06)                 # baffles
lathe([(4.1, 1.7), (4.3, 1.95), (6.4, 1.95), (6.7, 1.7)], METAL, g, 'x'); lathe([(4.9, 2.02), (5.0, 2.08), (5.9, 2.08), (6.0, 2.02)], BODY, g, 'x', knurl=(5.0, 5.9, 36, 8, .10))

# ---------- flash hider
g = item('muzzle-flash')
o = lathe([(-7.2, 1.75), (-6.6, 2.15), (.5, 2.15)], BODY, g, 'x')
c = [cyl((-3.5, 0, 0), 1.30, 9, 'x', DARK, g, 0, 48)]
for k in range(3):                                                             # three slots between the prongs, one towards the viewer
    t = box((-8, 0, -.66), (-1.7, 4, .66), DARK, g, 0); t.matrix_world = Matrix.Rotation(math.radians(120 * k + 14), 4, 'X'); c.append(t)
    e = cyl((-1.7, 2, 0), .66, 4, 'y', DARK, g, 0, 32); e.matrix_world = Matrix.Rotation(math.radians(120 * k + 14), 4, 'X'); c.append(e)
cut(o, c); cyl((-.8, 0, 0), 1.29, 1.6, 'x', DARK, g, 0, 48)
lathe([(.5, 2.0)] + ribs(.5, 3.4, 2.32, 3, .28) + [(3.4, 2.04)], METAL, g, 'x'); lathe([(3.4, 2.30), (3.5, 2.38), (4.7, 2.38), (4.8, 2.30)], BODY, g, 'x', knurl=(3.5, 4.7, 40, 8, .11)); lathe([(4.8, 2.45), (6.6, 2.45)], METAL, g, 'x', flats=6)

# ---------- light, camera, render
S.world = bpy.data.worlds.new('w'); S.world.use_nodes = True; b = next(n for n in S.world.node_tree.nodes if n.type == 'BACKGROUND'); b.inputs[0].default_value = (.55, .62, .78, 1); b.inputs[1].default_value = .32
def area(at, size, power, col):
    d = bpy.data.lights.new('a', 'AREA'); d.shape = 'RECTANGLE'; d.size, d.size_y = size; d.energy = power; d.color = col; o = bpy.data.objects.new('a', d); o.location = at; o.rotation_euler = (-Vector(at)).to_track_quat('-Z', 'Y').to_euler(); S.collection.objects.link(o)
area((-8, 22, 34), (30, 16), 9000, (1, .97, .93)); area((36, 6, 8), (8, 34), 12000, (.95, .97, 1)); area((-36, 4, 6), (8, 34), 12000, (.80, .88, 1)); area((0, -26, 22), (44, 10), 15000, (.72, .82, 1)); area((4, 26, -24), (34, 10), 3000, (.85, .9, 1))
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); S.collection.objects.link(cam); S.camera = cam; cam.data.type = 'ORTHO'; cam.data.clip_end = 1000
W, H = 400, 220
S.render.engine = 'CYCLES'; C = S.cycles; C.samples = 160; C.use_denoising = True; C.max_bounces = 6; p = bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type = 'OPTIX'; p.get_devices()
for d in p.devices: d.use = d.type == 'OPTIX'
C.device = 'GPU'; S.render.resolution_x, S.render.resolution_y = W, H; S.render.film_transparent = True; S.view_settings.view_transform = 'AgX'; S.view_settings.look = 'AgX - Medium High Contrast'; S.view_settings.exposure = .85
S.render.image_settings.file_format = 'PNG'; S.render.image_settings.color_mode = 'RGBA'
def tree(o):
    yield o
    for c in o.children: yield from tree(c)
holes = {o for o in bpy.data.objects if o.hide_render}
for name, root in ALL.items():
    root.scale = (-1, 1, 1)                                                    # the drawings point the muzzle to the left
    mine = set(tree(root))
    for o in bpy.data.objects:
        if o.type == 'MESH': o.hide_render = o not in mine or o in holes
    az, k = (-26, .34) if name.startswith('muzzle') else (24, .22)
    a = math.radians(az); d = Vector((math.sqrt(1 - k * k) * math.sin(-a), math.sqrt(1 - k * k) * math.cos(a), k)); q = d.to_track_quat('Z', 'Y'); R = q.to_matrix(); right, up = R.col[0], R.col[1]
    bpy.context.view_layer.update(); dg = bpy.context.evaluated_depsgraph_get(); xs, ys = [], []
    for o in mine:
        if o.type == 'MESH' and o not in holes:
            for c in o.evaluated_get(dg).bound_box: w = o.matrix_world @ Vector(c); xs.append(w.dot(right)); ys.append(w.dot(up))
    cx, cy = (max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2; cam.location = right * cx + up * cy + d * 200; cam.rotation_euler = q.to_euler(); cam.data.ortho_scale = max(max(xs) - min(xs), (max(ys) - min(ys)) * W / H) * 1.03
    S.render.filepath = os.path.join(OUT, name + '.png'); bpy.ops.render.render(write_still=True)
