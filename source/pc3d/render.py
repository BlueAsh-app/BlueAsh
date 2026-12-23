# The 3D PC of 내 PC 성능 체크, modelled and rendered by BlueAsh (no outside models or textures).
#   blender -b -P source/pc3d/render.py -- <out folder> <job> [samples] [percent]
# jobs: test = a few stills; open<n> = the opening, 80 frames, with n memory sticks (1, 2, 4); turn<n> = the opened PC at 41 angles;
#       lit<n> = each part alone in its own light (what is in front of it cut out), and the closed PC with its lights off
# Units are centimetres: x to the front of the case, y out through the side window, z up (the same as source/pc_figure.h).
import bpy, math, sys, os, random
import numpy as np
from mathutils import Vector, Matrix
argv = sys.argv[sys.argv.index('--') + 1:]
OUT, JOB = argv[0], argv[1]
SAMPLES = int(argv[2]) if len(argv) > 2 else 48
PCT = int(argv[3]) if len(argv) > 3 else 100
W, H = 800, 676
random.seed(7); np.random.seed(7)
bpy.ops.wm.read_factory_settings(use_empty=True)
S = bpy.context.scene

exec(compile(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'kit.py'), encoding='utf-8').read(), 'kit.py', 'exec'))

# ---------- the case
CX, CY, CZ = 43.0, 21.0, 46.0
case = empty('case')
box((0, -.4, 0), (CX, .3, CZ), INNER, case, .1); box((0, -.4, -.2), (CX, CY, .7), STEEL, case, .15); box((-.2, -.4, 0), (.5, CY, CZ), INNER, case, .1)
for x0, x1 in ((3, 9), (34, 40)): box((x0, 2, -1.7), (x1, CY - 2, -.2), PLASTIC, case, .3)
box((.5, .3, .7), (40.6, CY - .9, 10), STEEL, case, .35)                       # power supply shroud
for i in range(9): box((5 + i * 1.5, CY - .95, 3.2), (5.7 + i * 1.5, CY - .84, 7.8), PLASTIC, case, .04)
box((26, CY - .95, 4.6), (35, CY - .85, 6.4), DARKALU, case, .05)
# rounded frame round the window and the roof, with a slot field in the roof
for a, b in (((-.2, CY - .9, 0), (1.3, CY, CZ)), ((CX - 1.3, CY - .9, 0), (CX, CY, CZ)), ((0, CY - .9, CZ - 1.3), (CX, CY, CZ)), ((0, CY - .9, -.2), (CX, CY, 1.2))): box(a, b, STEEL, case, .18)
roof = [(-.2, 2.6), (2.6, CY - 2.6), (CY - 2.6, CY)]
box((-.2, -.4, CZ - .7), (CX, 3.0, CZ), STEEL, case, .15); box((-.2, CY - 3, CZ - .7), (CX, CY, CZ), STEEL, case, .15); box((-.2, 3, CZ - .7), (5, CY - 3, CZ), STEEL, case, .08); box((CX - 5, 3, CZ - .7), (CX, CY - 3, CZ), STEEL, case, .08)
for i in range(28): box((5.2 + i * 1.16, 3, CZ - .62), (5.2 + i * 1.16 + .46, CY - 3, CZ - .16), STEEL, case, .05)
# front: three fans in a frame
for a, b in (((CX - 2.6, -.4, 0), (CX, 3.7, CZ)), ((CX - 2.6, CY - 3.7, 0), (CX, CY, CZ))): box(a, b, STEEL, case, .3)
for z0, z1 in ((0, 4.4), (17.2, 17.4), (30.6, 30.8), (43.7, CZ)): box((CX - 2.6, 3.4, z0), (CX, CY - 3.4, z1), STEEL, case, .12)
for z in (10.8, 24.0, 37.2): fan((CX - 1.35, 10.5, z), 6.25, 2.4, 'x', case, 9, 1)
for z in (10.8, 24.0, 37.2): ring((CX - .10, 10.5, z), 6.05, 6.28, .16, 'x', BLUE, case, bevel=0)

glass = empty('glass'); g = box((.4, CY, .4), (CX - .4, CY + .35, CZ - .4), GLASS, glass, .1); g.visible_shadow = False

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

PARTS = {'gpu': [gpu], 'cpu': [cpu, cooler], 'ram': [ram], 'disk': [disk], 'board': [board]}
ORDER = ['gpu', 'cpu', 'ram', 'disk', 'board']
def tree(o):
    yield o
    for c in o.children: yield from tree(c)

# ---------- light
S.world = bpy.data.worlds.new('w'); S.world.use_nodes = True; bg = next(n for n in S.world.node_tree.nodes if n.type == 'BACKGROUND'); bg.inputs[0].default_value = (.30, .38, .62, 1); bg.inputs[1].default_value = .42
def area(name, at, look, size, power, col):
    d = bpy.data.lights.new(name, 'AREA'); d.shape = 'RECTANGLE'; d.size, d.size_y = size; d.energy = power; d.color = col; o = bpy.data.objects.new(name, d); o.location = at
    o.rotation_euler = (Vector(look) - Vector(at)).to_track_quat('-Z', 'Y').to_euler(); S.collection.objects.link(o); return o
MID = (18, 45, 22)
LIGHTS = [area('top', (20, 60, 150), MID, (120, 90), 95000, (1, .97, .93)), area('key', (150, 130, 95), MID, (60, 110), 90000, (1, .96, .90)), area('left', (-120, 120, 50), MID, (40, 130), 66000, (.80, .88, 1)),
          area('back rim', (-60, -90, 110), MID, (120, 40), 95000, (.66, .78, 1)), area('low', (40, 190, -30), MID, (120, 40), 26000, (.75, .82, 1)),
          area('window', (-30, 230, 80), MID, (150, 90), 110000, (.93, .96, 1)), area('inside', (22, 17, 43), (18, 2, 22), (24, 4), 900, (.80, .88, 1))]
LIGHTS[-1].visible_camera = False

# ---------- motion: the same timing as pc_figure.h
def smooth(v): v = min(1, max(0, v)); return v * v * v * (v * (v * 6 - 15) + 10)
FAR = [0, 70, 62, 41, 41, 41, 23]
def lag(o, step): return smooth(o * 1.55 - step * .11)
VIEW_AZ, VIEW_K = 36.0, .40
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); S.collection.objects.link(cam); S.camera = cam; cam.data.lens = 105; cam.data.sensor_width = 36; cam.data.clip_end = 5000
def direction(yaw):
    az = math.radians(VIEW_AZ + yaw * 11); e = math.sqrt(1 - VIEW_K ** 2); return Vector((e * math.sin(az), e * math.cos(az), VIEW_K))
def corners(opened):
    p = [(x, y, z) for x in (0, CX) for y in (0, CY) for z in (-1.7, CZ)]
    if opened: p += [(x, y, z) for x in (3.6, 34.8) for y in (66, 82) for z in (11, 24)]
    return [Vector(q) for q in p]
def frame_for(opened, yaw, fill):
    d = direction(yaw); q = d.to_track_quat('Z', 'Y'); R = q.to_matrix(); right, up = R.col[0], R.col[1]; fx = cam.data.lens / cam.data.sensor_width * 2; fy = fx * W / H
    T = sum(corners(opened), Vector()) / len(corners(opened)); D = 300.0
    for _ in range(40):
        xs, ys = [], []
        for p in corners(opened): v = p - (T + d * D); z = -v.dot(d); xs.append(fx * v.dot(right) / z); ys.append(fy * v.dot(up) / z)
        T += right * (max(xs) + min(xs)) / 2 * D / fx + up * (max(ys) + min(ys)) / 2 * D / fy; D *= max(max(xs) - min(xs), max(ys) - min(ys)) / 2 / fill
    return T, D
def pose(o, yaw=0.0, spin=0.0):
    out = lambda st: FAR[st] * lag(o, st)
    gpu.location = (GP[0], GP[1] + out(1), GP[2]); gpu.rotation_euler = (lag(o, 1) * math.pi / 2, 0, 0)
    cooler.location = (0, out(2), 0); ram.location = (0, out(3), 0); cpu.location = (0, out(4), 0); disk.location = (0, out(5), 0); board.location = (0, out(6), 0)
    glass.location = (0, 30 * smooth(o * 1.6), 0); GLASS.node_tree.nodes['fade'].inputs[0].default_value = smooth(o * 2.4); g.hide_render = o > .45
    for r, ax, fl in FANS: r.rotation_euler = tuple(spin * fl if a == ax else 0 for a in 'xyz')
    T0, D0 = frame_for(False, yaw, .80); T1, D1 = frame_for(True, yaw, .93); t = smooth(o * 1.1); T, D = T0.lerp(T1, t), D0 + (D1 - D0) * t; d = direction(yaw)
    cam.location = T + d * D; cam.rotation_euler = d.to_track_quat('Z', 'Y').to_euler(); bpy.context.view_layer.update()
def sticks(n):
    use = {1: [1], 2: [1, 3], 4: [0, 1, 2, 3]}[n]
    for i, r in enumerate(STICKS):
        for x in tree(r): x.hide_render = i not in use

# ---------- render
S.render.engine = 'CYCLES'; C = S.cycles; C.samples = SAMPLES; C.use_denoising = True; C.denoiser = 'OPTIX'; C.max_bounces = 6; C.transparent_max_bounces = 12; C.use_adaptive_sampling = True; C.adaptive_threshold = .02; C.sample_clamp_indirect = 4
p = bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type = 'OPTIX'; p.get_devices()
for d in p.devices: d.use = d.type == 'OPTIX'
C.device = 'GPU'; S.render.resolution_x, S.render.resolution_y, S.render.resolution_percentage = W, H, PCT; S.render.film_transparent = True; S.render.use_persistent_data = True
S.view_settings.view_transform = 'AgX'; S.view_settings.look = 'AgX - Medium High Contrast'; S.view_settings.exposure = .42
S.render.image_settings.file_format = 'PNG'; S.render.image_settings.color_mode = 'RGBA'
def shot(name): S.render.filepath = os.path.join(OUT, name); bpy.ops.render.render(write_still=True)
if JOB == 'test':
    sticks(2)
    for n, o in (('t0', 0), ('t1', .45), ('t2', 1)): pose(o, 0, .2); shot(n)
OPEN, TURN = 80, 41
n = int(JOB[-1]) if JOB[-1].isdigit() else 2
if JOB.startswith('open'):
    sticks(n)
    for i in range(OPEN): o = i / (OPEN - 1); pose(o, 0, -7 * (1 - smooth(o * .98 + .02))); shot('open%d_%03d' % (n, i))
if JOB.startswith('turn'):
    sticks(n)
    for i in range(TURN): pose(1, (i / (TURN - 1) * 2 - 1) * 3.2); shot('turn%d_%03d' % (n, i))
if JOB.startswith('lit'):
    sticks(n); pose(1); C.samples = SAMPLES * 2
    glow = [area('l1', (120, 200, 120), MID, (60, 60), 260000, (.92, .95, 1)), area('l2', (-90, 170, 60), MID, (30, 100), 230000, (.30, .46, 1)), area('l3', (150, 40, 10), MID, (30, 100), 170000, (.38, .54, 1))]
    for k in ORDER:
        mine = {x for e in PARTS[k] for x in tree(e)}; col = bpy.data.collections.new('lit ' + k)
        for x in mine:
            if x.type == 'MESH': col.objects.link(x)
        for l in glow: l.light_linking.receiver_collection = col
        for x in bpy.data.objects:
            if x.type == 'MESH': x.is_holdout = x not in mine
        shot('lit%d_%s' % (n, k))
    for l in glow: l.hide_render = True
    for x in bpy.data.objects:
        if x.type == 'MESH': x.is_holdout = False
    pose(0, 0, -7)
    for m in (BLUE, BAR): next(q for q in m.node_tree.nodes if q.type == 'BSDF_PRINCIPLED').inputs['Emission Strength'].default_value = 0
    shot('off%d' % n)
