# The 3D PC of 내 PC 성능 체크, modelled by BlueAsh (no outside models or textures) and written for the live view in source/pc_view.h.
#   blender -b -P source/pc3d/model.py -- <out.bin>
# Units are centimetres: x to the front of the case, y out through the side window, z up.
# File: "BPM1", int32 vertices, indices, groups, materials, texture size; groups x {int32 first, count, parent, part, axis (0 = still, 1..3 = turns about x, y, z), float flip, pivot xyz};
# materials x {float rgb, metal, rough, coat, emission rgb, traces}; vertices x {int16 x, y, z in 1/300 cm, uint16 material, int8 normal xyz, 0, uint8 light closed, light open, 0, 0}; uint32 indices; texture bytes.
import bpy, bmesh, math, sys, os, random, struct
import numpy as np
from mathutils import Vector, Matrix
OUT = sys.argv[sys.argv.index('--') + 1]
random.seed(7); np.random.seed(7)
bpy.ops.wm.read_factory_settings(use_empty=True)
S = bpy.context.scene
exec(compile(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'kit.py'), encoding='utf-8').read(), 'kit.py', 'exec'))

# ---------- the case
CX, CY, CZ = 43.0, 21.0, 46.0
case = empty('case')
# The roof and the base are one piece each and stand a little proud; the walls run up into them, each wall in its own plane. Two faces in one plane flicker when the PC turns.
def frame(a, b, h0, h1, axis, m, bevel):                                      # a slab from a to b with a rectangular hole through it along the axis
    i, j = [k for k in range(3) if k != axis]; v = []
    for t in (a[axis], b[axis]):
        for (p, q) in ((a[i], a[j]), (b[i], a[j]), (b[i], b[j]), (a[i], b[j]), (h0[0], h0[1]), (h1[0], h0[1]), (h1[0], h1[1]), (h0[0], h1[1])): c = [0, 0, 0]; c[axis] = t; c[i] = p; c[j] = q; v.append(tuple(c))
    fs = []
    for k in range(4): n = (k + 1) % 4; fs += [(k, n, n + 4, k + 4), (k + 8, k + 12, n + 12, n + 8), (k, k + 8, n + 8, n), (k + 4, n + 4, n + 12, k + 12)]
    o = add('frame', v, fs, m, case, bevel); b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=b.faces); b.to_mesh(o.data); b.free(); return o
frame((-.28, -.48, CZ - 1.3), (CX, CY, CZ), (5, 3), (CX - 5, CY - 3), 2, STEEL, .15); box((-.28, -.48, -.2), (CX, CY, .7), STEEL, case, .15)
box((-.1, -.36, .2), (CX - 1, .3, CZ - .5), INNER, case, .05); box((-.16, -.30, .3), (.5, CY - .24, CZ - .6), INNER, case, .05)
for x0, x1 in ((3, 9), (34, 40)): box((x0, 2, -1.7), (x1, CY - 2, -.2), PLASTIC, case, .3)
box((.5, .3, .7), (40.6, CY - .9, 10), STEEL, case, .35)                       # power supply shroud
for i in range(9): box((5 + i * 1.5, CY - .95, 3.2), (5.7 + i * 1.5, CY - .84, 7.8), PLASTIC, case, .04)
box((26, CY - .95, 4.6), (35, CY - .85, 6.4), DARKALU, case, .05)
# the window's posts and lower rail, and a slot field in the roof
box((.1, CY - .9, .4), (1.3, CY - .14, CZ - .8), STEEL, case, .12); box((.3, CY - .9, .35), (CX - 1, CY - .19, 1.2), STEEL, case, .10)
for i in range(28): box((5.2 + i * 1.16, 3, CZ - .62), (5.2 + i * 1.16 + .46, CY - 3, CZ - .16), STEEL, case, .05)
# front: three fans in a frame
frame((CX - 2.6, -.42, .25), (CX - .12, CY - .08, CZ - .7), (3.7, 4.2), (CY - 3.7, 43.8), 0, STEEL, .10)
for z in (17.4, 30.6): box((CX - 2.4, 3.5, z - .5), (CX - .5, CY - 3.5, z + .5), PLASTIC, case, .05)
for z in (10.8, 24.0, 37.2): fan((CX - 1.35, 10.5, z), 6.25, 2.4, 'x', case, 9, 1)
for z in (10.8, 24.0, 37.2): ring((CX - .07, 10.5, z), 6.05, 6.28, .16, 'x', BLUE, case, bevel=0)

glass = empty('glass'); g = box((.4, CY + .02, .4), (CX - .4, CY + .35, CZ - .4), GLASS, glass, .1); g.visible_shadow = False

# the back: connector plate, exhaust fan, expansion slots, power supply; the far side is a plain panel with a pressed edge
box((-.45, 3.0, 30.4), (-.15, 7.2, 44.0), NICKEL, case, .06)
for i, h in enumerate((1.6, 1.6, 2.2, 1.2, 1.2, 1.8)): box((-.62, 3.6, 31.2 + i * 2.05), (-.40, 6.6, 31.2 + i * 2.05 + h * .8), CHIP, case, .04)
ring((-.35, 12.6, 37.0), 5.9, 0, .5, 'x', PLASTIC, case, square=6.3); fan((-.1, 12.6, 37.0), 5.7, 1.4, 'x', case, 9, -1, square=False)
for i in range(7): box((-.42, 3.0, 13.4 + i * 2.1), (-.15, 14.2, 14.9 + i * 2.1), DARKALU, case, .05)
box((-.45, 3.0, 1.4), (-.15, 17.4, 9.6), PLASTIC, case, .10)
for i in range(9): box((-.56, 3.8, 2.2 + i * .78), (-.42, 11.4, 2.55 + i * .78), DARKALU, case, .03)
box((-.62, 13.0, 3.0), (-.40, 15.8, 5.6), CHIP, case, .06); box((-.62, 13.2, 6.6), (-.38, 15.4, 8.0), DARKALU, case, .06)
box((.35, -.75, .95), (CX - 2.75, -.33, CZ - 1.55), STEEL, case, .16)
for x0, w, m in ((13.2, 3.4, NICKEL), (20.4, 3.4, BLUE)):                         # the BlueAsh mark on the far panel
    q = [(x0, 15.5), (x0 + w, 15.5), (x0 + w + 6.6, 22.5), (x0 + w, 29.5), (x0, 29.5), (x0 + 6.6, 22.5)]; k = len(q)
    add('mark', [(x, y, z) for y in (-.92, -.70) for x, z in q], [tuple(range(k)), tuple(range(2 * k - 1, k - 1, -1))] + [(i, i + k, (i + 1) % k + k, (i + 1) % k) for i in range(k)], m, case, .05)
for z in (4, CZ - 4): cyl((-.35, .8, z), .42, .4, 'x', NICKEL, case, .06, 20)

# ---------- the mainboard
board = empty('board')
box((3, 1.0, 13), (30, 1.18, 44), PCB, board, .02)
def smd(n, x, z, s=(.12, .35), h=(.05, .22), mats=(CHIP, CAP, LABEL, GOLD)):
    for _ in range(n):
        a, b = random.uniform(*x), random.uniform(*z); p, q = random.uniform(*s), random.uniform(*s) * .6
        if random.random() < .5: p, q = q, p
        box((a, 1.18, b), (a + p, 1.18 + random.uniform(*h), b + q), random.choices(mats, (5, 3, 1, 1))[0], board, 0)
smd(200, (4, 29), (13.6, 29)); smd(90, (8.6, 22), (40, 43.5)); smd(50, (20.6, 22.6), (29, 41)); smd(60, (28.7, 29.6), (22, 43)); smd(60, (9, 22), (26, 30.4))
box((3.0, 1.18, 30.6), (7.4, 5.9, 43.8), DARKALU, board, .45, seg=3); box((2.9, 1.4, 31.4), (3.2, 5.0, 43), NICKEL, board, .03)        # rear I/O cover
for i in range(6): box((3.6, 5.86, 32.2 + i * .62), (6.8, 5.98, 32.5 + i * .62), PLASTIC, board, .03)
box((4.6, 5.88, 38.6), (6.0, 5.99, 42.4), BLUE, board, .04)
def finned(a, b, n, along, m, root):
    box(a, (b[0], a[1] + (b[1] - a[1]) * .35, b[2]), m, root, .06)
    for i in range(n):
        if along == 'x': t = (b[0] - a[0]) / n; box((a[0] + i * t, a[1], a[2]), (a[0] + i * t + t * .52, b[1], b[2]), m, root, .05)
        else: t = (b[2] - a[2]) / n; box((a[0], a[1], a[2] + i * t), (b[0], b[1], a[2] + i * t + t * .52), m, root, .05)
finned((8.0, 1.3, 31.2), (10.4, 3.9, 40.4), 9, 'z', DARKALU, board); finned((11.2, 1.3, 40.9), (20.8, 3.7, 43.2), 10, 'x', DARKALU, board)
for i in range(8): box((10.75, 1.18, 31.5 + i * 1.1), (11.65, 1.95, 32.35 + i * 1.1), CHIP, board, .08)
for i in range(7): cyl((12.4 + i * 1.25, 1.62, 40.2), .33, .9, 'y', CAP, board, .05, 20)
box((11.9, 1.18, 30.9), (20.1, 1.62, 39.1), CHIP, board, .1); box((12.3, 1.6, 31.3), (19.7, 1.72, 38.7), NICKEL, board, .05); box((12.9, 1.6, 31.9), (19.1, 1.80, 38.1), CHIP, board, .03)
for x, z in ((11.2, 30.3), (20.7, 30.3), (11.2, 39.6), (20.7, 39.6)): cyl((x, 1.5, z), .32, .7, 'y', NICKEL, board, .04, 20)
SLOT = [23.1 + i * 1.62 for i in range(4)]
for x in SLOT: box((x, 1.18, 28.4), (x + .78, 1.95, 42.6), PLASTIC, board, .05); box((x + .30, 1.9, 28.9), (x + .48, 1.98, 42.1), CHIP, board, 0); box((x + .02, 1.18, 42.3), (x + .76, 2.5, 42.9), LABEL, board, .06)
box((21.2, 1.18, 14.6), (28.8, 2.25, 21.6), DARKALU, board, .3, seg=3); box((22.0, 2.2, 15.4), (23.1, 2.31, 20.8), BLUE, board, .03)          # chipset
for i in range(5): box((23.8 + i * .95, 2.2, 15.4), (24.2 + i * .95, 2.30, 20.8), PLASTIC, board, .02)
for z, m in ((19.6, NICKEL), (15.2, PLASTIC)): box((7.2, 1.18, z), (17.2, 2.25, z + .85), m, board, .07); box((7.5, 2.2, z + .32), (16.9, 2.29, z + .52), CHIP, board, 0)
box((6.6, 1.18, 23.2), (19.6, 1.5, 25.6), CHIP, board, .05); box((28.4, 1.18, 23.4), (29.8, 2.6, 28.4), CHIP, board, .06)
for i in range(4): box((5 + i * 3.2, 1.18, 13.3), (7 + i * 3.2, 2.0, 13.9), CHIP, board, .04)

# ---------- drive, processor, memory
disk = empty('disk')
box((8.2, 2.0, 23.3), (18.6, 2.14, 25.5), PCB, disk, .02); box((18.6, 2.02, 23.4), (19.1, 2.12, 25.4), GOLD, disk, 0)
box((8.5, 2.14, 23.5), (18.2, 2.42, 25.3), DARKALU, disk, .08); box((9.0, 2.42, 23.8), (13.6, 2.44, 25.0), LABEL, disk, 0); box((14.4, 2.42, 23.75), (17.8, 2.48, 25.05), CHIP, disk, .04); box((8.55, 2.42, 23.5), (8.75, 2.46, 25.3), BLUE, disk, 0)
cpu = empty('cpu')
box((12.0, 2.0, 31.0), (20.0, 2.16, 39.0), PCB, cpu, .04)
o = box((12.9, 2.16, 31.9), (19.1, 2.56, 38.1), NICKEL, cpu, .22, seg=4); box((13.7, 2.555, 32.7), (18.3, 2.60, 37.3), ALU, cpu, .12)
for i in range(4): box((14.3, 2.60, 36.2 - i * .62), (17.6 - i * .55, 2.605, 36.42 - i * .62), CHIP, cpu, 0)
for i in range(10):
    for a in ((12.3, 31.6 + i * .7), (19.4, 31.6 + i * .7)): box((a[0], 2.16, a[1]), (a[0] + .28, 2.24, a[1] + .16), CAP, cpu, 0)
ram = empty('ram'); STICKS = []
for i, x in enumerate(SLOT):
    r = empty('stick%d' % i); r.parent = ram; STICKS.append(r)
    box((x + .33, 1.9, 29.0), (x + .45, 5.4, 42.0), PCB, r, 0); box((x + .32, 1.9, 29.3), (x + .46, 2.35, 41.7), GOLD, r, 0)
    box((x + .05, 2.55, 28.8), (x + .73, 6.0, 42.2), DARKALU, r, .14, seg=3); box((x + .13, 5.96, 29.1), (x + .65, 6.42, 41.9), BAR, r, .10)
    for k in range(3): box((x + .70, 3.0, 30.4 + k * .75), (x + .76, 5.3, 30.75 + k * .75), PLASTIC, r, .02)
    box((x + .70, 3.4, 34.2), (x + .755, 4.9, 39.4), CHIP, r, .03)

# ---------- tower cooler: fins stacked outwards on heat pipes, fan towards the front
cooler = empty('cooler')
box((13.2, 2.65, 32.2), (18.8, 3.9, 37.8), NICKEL, cooler, .12)
for i in range(6):
    for x in (12.7, 15.2): cyl((x + .55, 9.6, 30.6 + i * 1.75), .30, 11.6, 'y', COPPER if i % 2 == 0 else NICKEL, cooler, .04, 20)
for i in range(30): box((11.0, 5.3 + i * .335, 29.0), (16.6, 5.3 + i * .335 + .075, 41.0), FIN, cooler, 0)
box((10.8, 15.3, 28.8), (16.8, 15.85, 41.2), DARKALU, cooler, .22, seg=3); box((13.0, 15.84, 34.2), (14.6, 15.90, 35.8), BLUE, cooler, .06)
for i in range(6):
    for x in (12.7, 15.2): cyl((x + .55, 15.95, 30.6 + i * 1.75), .33, .22, 'y', NICKEL, cooler, .08, 20)
fan((18.1, 9.9, 35.0), 5.85, 2.5, 'x', cooler, 9, 1); ring((19.42, 9.9, 35.0), 5.62, 5.80, .10, 'x', BLUE, cooler, bevel=0)

# ---------- graphics card (its fans face down; it turns them to the viewer on the way out)
GP = (19.0, 7.5, 17.0); gpu = empty('gpu', GP)
box((4.6, 2.2, 14.4), (34.6, 13.6, 18.6), PLASTIC, gpu, .55, seg=4); box((4.4, 2.0, 18.7), (34.8, 13.8, 19.3), DARKALU, gpu, .22, seg=3)
for i in range(11): box((24.2 + i * .82, 4.4, 19.22), (24.6 + i * .82, 11.4, 19.36), PLASTIC, gpu, .03)
box((8.0, 7.2, 19.26), (13.5, 8.6, 19.34), ALU, gpu, .04)
for i in range(44): box((6.0 + i * .64, 2.5, 14.95), (6.0 + i * .64 + .10, 13.75, 18.2), FIN, gpu, 0)                  # radiator fins showing at both long edges
box((3.6, 1.2, 13.4), (3.85, 13.2, 20.0), NICKEL, gpu, .04)
for i in range(3): box((3.45, 3.0 + i * 3.1, 14.6), (3.66, 5.2 + i * 3.1, 15.6), CHIP, gpu, .04)
box((8.6, 1.0, 18.55), (17.0, 2.3, 18.70), PCB, gpu, 0); box((8.8, 1.0, 18.53), (16.8, 1.7, 18.72), GOLD, gpu, 0)
box((25.6, 13.5, 15.9), (28.4, 14.1, 17.3), CHIP, gpu, .06)
sh = 14.4
for a, b in (((4.6, 2.2, sh - .5), (34.6, 3.0, sh + .1)), ((4.6, 12.8, sh - .5), (34.6, 13.6, sh + .1)), ((4.6, 2.2, sh - .5), (5.2, 13.6, sh + .1)), ((34.0, 2.2, sh - .5), (34.6, 13.6, sh + .1))): box(a, b, DARKALU, gpu, .16, seg=3)
for x in (9.9, 19.6, 29.3): ring((x, 7.9, sh - .22), 4.62, 4.86, .55, 'z', DARKALU, gpu, bevel=.08); fan((x, 7.9, sh + .1), 4.60, 1.5, 'z', gpu, 11, -1, .30, GLOSS, False, cap=DARKALU)
for x in (14.75, 24.45):
    box((x - .55, 3.0, sh - .46), (x + .55, 5.4, sh + .05), DARKALU, gpu, .14); box((x - .55, 10.4, sh - .46), (x + .55, 12.8, sh + .05), DARKALU, gpu, .14)
box((5.6, 13.58, 14.9), (24.6, 13.68, 15.2), BLUE, gpu, .02)


# ---------- groups: what moves together
MAIN = [case, glass, board, disk, cpu, cooler] + STICKS + [gpu]
PART = [-1, -1, 4, 3, 1, 1, 2, 2, 2, 2, 0]                                       # 0 graphics card, 1 processor, 2 memory, 3 drive, 4 mainboard
def owner(o):
    while o and o not in MAIN: o = o.parent
    return o
groups = [(o, -1, PART[i], 0, 0.0, (0, 0, 0)) for i, o in enumerate(MAIN)]
bpy.context.view_layer.update()
for r, ax, fl in FANS: m = MAIN.index(owner(r)); groups.append((r, m, PART[m], 'xyz'.index(ax) + 1, float(fl), tuple(r.matrix_world.translation)))
rotors = [g[0] for g in groups[len(MAIN):]]
def group_of(o):
    while o:
        if o in rotors: return len(MAIN) + rotors.index(o)
        if o in MAIN: return MAIN.index(o)
        o = o.parent
MATS = []
def material(m):
    if m not in MATS: MATS.append(m)
    return MATS.index(m)

# ---------- no two pieces of a group may share a plane they both fill: the smaller face steps out by a fraction of a millimetre
planes = {}
for o in [x for x in bpy.data.objects if x.type == 'MESH' and group_of(x) < len(MAIN)]:
    W = o.matrix_world
    for p in o.data.polygons:
        n = W.to_3x3() @ p.normal; k = max(range(3), key=lambda i: abs(n[i]))
        if abs(n[k]) < .999 or p.area < .01: continue
        q = [W @ o.data.vertices[i].co for i in p.vertices]; i, j = [t for t in range(3) if t != k]
        planes.setdefault((group_of(o), k, n[k] > 0, round(q[0][k] * 100)), []).append((p.area, o, list(p.vertices), k, 1 if n[k] > 0 else -1, min(c[i] for c in q), max(c[i] for c in q), min(c[j] for c in q), max(c[j] for c in q)))
apart = 0
for faces in planes.values():
    done = []
    for area, o, vs, k, sign, x0, x1, y0, y1 in sorted(faces, key=lambda f: -f[0]):
        level = max([l + 1 for l, b, *r in done if b is not o and min(x1, r[1]) - max(x0, r[0]) > .03 and min(y1, r[3]) - max(y0, r[2]) > .03] or [0]); done.append((level, o, x0, x1, y0, y1))
        if level:
            step = o.matrix_world.to_3x3().inverted() @ Vector([sign * .02 * min(level, 4) if t == k else 0 for t in range(3)]); apart += 1
            for v in vs: o.data.vertices[v].co += step
print('faces moved apart', apart)

# ---------- triangles, long ones cut so that the baked light has somewhere to change
def split(V, N, T, limit=4.2):
    for _ in range(24):                                                       # to the end: an edge cut on one side only leaves a crack
        mid = {}; out = []; key = lambda a, b: (min(a, b), max(a, b))
        def half(a, b):
            k = key(a, b)
            if k not in mid: V.append((V[a] + V[b]) / 2); n = N[a] + N[b]; N.append(n / max(1e-9, np.linalg.norm(n))); mid[k] = len(V) - 1
            return mid[k]
        did = False
        for t in T:
            long = [np.linalg.norm(V[t[i]] - V[t[(i + 1) % 3]]) for i in range(3)]; i = int(np.argmax(long))
            if long[i] > limit: a, b, c = t[i], t[(i + 1) % 3], t[(i + 2) % 3]; m = half(a, b); out += [(a, m, c), (m, b, c)]; did = True
            else: out.append(t)
        T = out
        if not did: break
    return V, N, T
dg = bpy.context.evaluated_depsgraph_get(); PV, PN, PM, PG, PT = [], [], [], [], []
for o in [x for x in bpy.data.objects if x.type == 'MESH']:
    b = o.modifiers.get('b')
    if b:
        b.harden_normals = True
        for p in o.data.polygons: p.use_smooth = True
dg.update()
for o in [x for x in bpy.data.objects if x.type == 'MESH']:
    e = o.evaluated_get(dg); me = e.to_mesh(); me.calc_loop_triangles(); W = o.matrix_world; R = W.to_3x3().inverted().transposed(); g = group_of(o); mi = material(o.data.materials[0]); seen = {}; V, N, T = [], [], []
    cn = me.corner_normals
    for t in me.loop_triangles:
        tri = []
        for l in t.loops:
            n = cn[l].vector; v = me.loops[l].vertex_index; k = (v, round(n.x, 2), round(n.y, 2), round(n.z, 2))
            if k not in seen: seen[k] = len(V); V.append(np.array(W @ me.vertices[v].co)); N.append(np.array((R @ n).normalized()))
            tri.append(seen[k])
        T.append(tuple(tri))
    if W.determinant() < 0: T = [(a, c, b) for a, b, c in T]
    if g < len(MAIN): V, N, T = split(V, N, T)
    base = len(PV); PV += V; PN += N; PM += [mi] * len(V); PG += [g] * len(V); PT += [(g, a + base, b + base, c + base) for a, b, c in T]; e.to_mesh_clear()
PV, PN, PM, PG = np.array(PV), np.array(PN), np.array(PM), np.array(PG); PT = np.array(sorted(PT)); print('vertices', len(PV), 'triangles', len(PT))

# ---------- light that reaches each point (ambient occlusion), once closed and once open; the same distances as pc_view.h
FAR = {'gpu': 46, 'cooler': 41, 'ram': 27, 'cpu': 27, 'disk': 27, 'board': 14}
def posed(opened):
    P, N = PV.copy(), PN.copy()
    if not opened: return P, N
    for i, (o, parent, *_r) in enumerate(groups):
        m = MAIN[parent] if parent >= 0 else o; s = PG == i
        d = FAR['gpu'] if m == gpu else FAR['cooler'] if m == cooler else FAR['ram'] if m in STICKS else FAR['cpu'] if m == cpu else FAR['disk'] if m == disk else FAR['board'] if m == board else 0
        if m == gpu: q = P[s] - np.array(GP); P[s] = np.stack([q[:, 0], -q[:, 2], q[:, 1]], 1) + np.array(GP); q = N[s]; N[s] = np.stack([q[:, 0], -q[:, 2], q[:, 1]], 1)
        P[s, 1] += d
    return P, N
S.render.engine = 'CYCLES'; C = S.cycles; C.samples = 256; pr = bpy.context.preferences.addons['cycles'].preferences; pr.compute_device_type = 'OPTIX'; pr.get_devices()
for d in pr.devices: d.use = d.type == 'OPTIX'
C.device = 'GPU'; S.world = bpy.data.worlds.new('w'); S.world.light_settings.distance = 16
for o in list(bpy.data.objects): o.hide_render = True
def bake(opened):
    P, N = posed(opened); keep = PG[PT[:, 1]] != 1; me = bpy.data.meshes.new('bake'); me.from_pydata(P.tolist(), [], PT[keep][:, 1:].tolist()); me.materials.append(LABEL); me.normals_split_custom_set_from_vertices(N.tolist())
    a = me.color_attributes.new('light', 'FLOAT_COLOR', 'POINT'); me.color_attributes.active_color = a; o = bpy.data.objects.new('bake', me); S.collection.objects.link(o); bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.bake(type='AO', target='VERTEX_COLORS'); c = np.zeros(len(P) * 4, np.float32); me.color_attributes['light'].data.foreach_get('color', c); o.hide_render = True; c = np.clip(c.reshape(-1, 4)[:, 0], 0, 1); c[PG == 1] = 1
    # a point buried inside another piece is black and would smear over the triangle it belongs to: it takes the light of its neighbours
    A = np.concatenate([PT[:, [1, 2]], PT[:, [2, 3]], PT[:, [3, 1]]]); A = np.concatenate([A, A[:, ::-1]]); dark = c < .05
    for _ in range(4):
        s, n = np.zeros(len(c)), np.zeros(len(c)); ok = ~dark[A[:, 1]]; np.add.at(s, A[ok, 0], c[A[ok, 1]]); np.add.at(n, A[ok, 0], 1); f = dark & (n > 0); c[f] = s[f] / n[f] * .8; dark &= ~f
    return c
L0, L1 = bake(False), bake(True); print('light closed %.2f open %.2f' % (L0.mean(), L1.mean()))

# ---------- write
tex = np.zeros(TRACES.size[0] * TRACES.size[1] * 4, np.float32); TRACES.pixels.foreach_get(tex); px = 1024; src = TRACES.size[0]; idx = (np.arange(px) * src / px).astype(int); tex = (tex.reshape(src, src, 4)[..., 0][np.ix_(idx, idx)] * 255).astype(np.uint8)
with open(OUT, 'wb') as f:
    f.write(b'BPM1' + struct.pack('<5i', len(PV), len(PT) * 3, len(groups), len(MATS), px))
    for i, (o, parent, part, axis, flip, pivot) in enumerate(groups): w = np.where(PT[:, 0] == i)[0]; f.write(struct.pack('<5i4f', int(w[0]) * 3, len(w) * 3, parent, part, axis, flip, *pivot))
    for m in MATS:
        if m.name == 'glass': f.write(struct.pack('<10f', .02, .025, .035, 0, .04, 0, 0, 0, 0, 2)); continue
        b = next(x for x in m.node_tree.nodes if x.type == 'BSDF_PRINCIPLED').inputs; e = b['Emission Strength'].default_value
        f.write(struct.pack('<10f', *b['Base Color'].default_value[:3], b['Metallic'].default_value, b['Roughness'].default_value, b['Coat Weight'].default_value, *[v * e for v in b['Emission Color'].default_value[:3]], 1 if m.name == 'pcb' else 0))
    v = np.zeros(len(PV), dtype=[('p', '<i2', 3), ('m', '<u2'), ('n', 'i1', 4), ('l', 'u1', 4)]); v['p'] = np.round(PV * 300); v['m'] = PM; v['n'][:, :3] = np.round(PN * 127); v['l'][:, 0] = np.round(L0 * 255); v['l'][:, 1] = np.round(L1 * 255)
    f.write(v.tobytes()); f.write(PT[:, 1:].astype('<u4').tobytes()); f.write(tex.tobytes())
print('size %.2f MB' % (os.path.getsize(OUT) / 1048576))
