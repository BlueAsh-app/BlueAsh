# Pictures of the parts PC 안정성 points at, one part each: the pieces of the PC of model.py plus a power supply of our own.
#   blender -b -P source/pc3d/parts.py -- <out folder>      -> power.png gpu.png ram.png disk.png board.png, 640 x 480, transparent
import bpy, bmesh, math, sys, os, random
import numpy as np
from mathutils import Vector, Matrix
OUT = sys.argv[sys.argv.index('--') + 1]
random.seed(7); np.random.seed(7)
bpy.ops.wm.read_factory_settings(use_empty=True)
S = bpy.context.scene; here = os.path.dirname(os.path.abspath(__file__))
exec(compile(open(os.path.join(here, 'kit.py'), encoding='utf-8').read(), 'kit.py', 'exec'))
src = open(os.path.join(here, 'model.py'), encoding='utf-8').read(); exec(compile(src[src.index('# ---------- the case'):src.index('# ---------- groups')], 'model.py', 'exec'))

# ---------- power supply: the fan side towards the viewer, socket and switch on its left
unit = empty('unit'); box((-7.5, -8.6, -7.5), (7.5, 0, 7.5), STEEL, unit, .35, seg=3); box((-6.9, -.12, -6.9), (6.9, .10, 6.9), PLASTIC, unit, .2)
fan((0, -.6, 0), 6.1, 1.6, 'y', unit, 11, 1, square=False)
o = ring((0, .10, 0), 6.2, 0, .28, 'y', GLOSS, unit, square=6.8)
for r in (1.5, 2.7, 3.9, 5.1, 6.2): ring((0, .34, 0), r - .07, r + .07, .14, 'y', NICKEL, unit, bevel=.03)
for k in range(4):
    t = math.radians(45 + 90 * k); s = box((1.2, .24, -.07), (8.0, .38, .07), NICKEL, unit, .03); s.matrix_world = Matrix.Rotation(t, 4, 'Y')
for x in (-6.5, 6.5):
    for z in (-6.5, 6.5): cyl((x, .22, z), .42, .3, 'y', NICKEL, unit, .05, 24)
cyl((0, .46, 0), 1.25, .16, 'y', DARKALU, unit, .05, 48)
for i in range(6):
    for j in range(9): cyl((-7.52, -1.3 - i * 1.15, 6.2 - j * .98), .36, .14, 'x', CHIP, unit, 0, 6)
box((-7.62, -4.6, -6.6), (-7.45, -1.2, -3.6), CHIP, unit, .1); box((-7.68, -7.2, -6.2), (-7.45, -5.3, -4.0), GLOSS, unit, .1)
box((-7.56, -8.0, -7.0), (-7.44, -.8, -6.86), BLUE, unit, .02)

# ---------- light, camera, render
S.world = bpy.data.worlds.new('w'); S.world.use_nodes = True; b = next(n for n in S.world.node_tree.nodes if n.type == 'BACKGROUND'); b.inputs[0].default_value = (.55, .62, .78, 1); b.inputs[1].default_value = .32
def area(at, size, power, col):
    at = tuple(v * 1.6 for v in at); size = tuple(v * 1.8 for v in size); power *= 3.6
    d = bpy.data.lights.new('a', 'AREA'); d.shape = 'RECTANGLE'; d.size, d.size_y = size; d.energy = power; d.color = col; o = bpy.data.objects.new('a', d); o.location = at; o.rotation_euler = (-Vector(at)).to_track_quat('-Z', 'Y').to_euler(); S.collection.objects.link(o)
area((-8, 22, 34), (30, 16), 9000, (1, .97, .93)); area((36, 6, 8), (8, 34), 12000, (.95, .97, 1)); area((-36, 4, 6), (8, 34), 12000, (.80, .88, 1)); area((0, -26, 22), (44, 10), 15000, (.72, .82, 1)); area((4, 26, -24), (34, 10), 3000, (.85, .9, 1))
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); S.collection.objects.link(cam); S.camera = cam; cam.data.type = 'ORTHO'; cam.data.clip_end = 1000
W, H = 640, 480
S.render.engine = 'CYCLES'; C = S.cycles; C.samples = 256; C.use_denoising = True; C.max_bounces = 6; p = bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type = 'OPTIX'; p.get_devices()
for d in p.devices: d.use = d.type == 'OPTIX'
C.device = 'GPU'; S.render.resolution_x, S.render.resolution_y = W, H; S.render.film_transparent = True; S.view_settings.view_transform = 'AgX'; S.view_settings.look = 'AgX - Medium High Contrast'; S.view_settings.exposure = -.15
S.render.image_settings.file_format = 'PNG'; S.render.image_settings.color_mode = 'RGBA'
def tree(o):
    yield o
    for c in o.children: yield from tree(c)
for o in list(bpy.data.objects):
    if o.type == 'MESH': o.hide_render = True
gpu.rotation_euler = (math.radians(90), 0, 0);                          # the card with its fans to the viewer
bpy.context.view_layer.update()
SHOTS = {'board': ([board, cpu] + STICKS, 22, .22), 'power': ([unit], 27, .26), 'gpu': ([gpu], 24, .26), 'ram': (STICKS[1:3], 24, .30), 'disk': ([disk], 20, .5)}
only = sys.argv[sys.argv.index('--') + 2:]
for name, (roots, az, k) in SHOTS.items():
    if only and name not in only: continue
    if name == 'ram': ram.matrix_world = Matrix.Rotation(math.radians(90), 4, 'Y') @ Matrix.Rotation(math.radians(90), 4, 'Z'); STICKS[2].location.x += 1.2; bpy.context.view_layer.update()   # laid on their contacts, one behind the other
    mine = {o for r in roots for o in tree(r)}
    for o in bpy.data.objects:
        if o.type == 'MESH': o.hide_render = o not in mine
    a = math.radians(az); d = Vector((math.sqrt(1 - k * k) * math.sin(-a), math.sqrt(1 - k * k) * math.cos(a), k)); q = d.to_track_quat('Z', 'Y'); R = q.to_matrix(); right, up = R.col[0], R.col[1]
    dg = bpy.context.evaluated_depsgraph_get(); pts = [o.matrix_world @ Vector(c) for o in mine if o.type == 'MESH' for c in o.evaluated_get(dg).bound_box]
    mid = sum(((max(p[i] for p in pts) + min(p[i] for p in pts)) / 2 * Vector([1 if j == i else 0 for j in range(3)]) for i in range(3)), Vector((0, 0, 0)))
    xs, ys = [p.dot(right) for p in pts], [p.dot(up) for p in pts]; size = max(max(xs) - min(xs), (max(ys) - min(ys)) * W / H)
    for l in [o for o in bpy.data.objects if o.type == 'LIGHT']:                # the same studio for every size of part
        if 'at' not in l: l['at'] = list(l.location); l['w'] = l.data.size; l['h'] = l.data.size_y; l['p'] = l.data.energy
        f = size / 26; l.location = mid + Vector(l['at']) * f; l.data.size = l['w'] * f; l.data.size_y = l['h'] * f; l.data.energy = l['p'] * f * f
    cam.location = right * ((max(xs) + min(xs)) / 2) + up * ((max(ys) + min(ys)) / 2) + d * 200; cam.rotation_euler = q.to_euler(); cam.data.ortho_scale = size * 1.04
    S.render.filepath = os.path.join(OUT, name + '.png'); bpy.ops.render.render(write_still=True)
