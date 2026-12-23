# The BlueAsh mark in 3D for the setup window (our own shape, no outside model or texture).
#   blender -b -P installer/mark.py -- <out.png>      -> 1200 x 1200, transparent
import bpy, sys, math
from mathutils import Vector
OUT = sys.argv[sys.argv.index('--') + 1]
bpy.ops.wm.read_factory_settings(use_empty=True); S = bpy.context.scene
A = [(152,158),(157,152),(166,151),(180,158),(330,255),(490,371),(600,452),(681,522),(686,530),(682,540),(610,630),(545,713),(330,820),(118,924),(102,925),(100,920),(180,812),(262,703),(350,639),(441,573),(370,509),(290,442),(222,300)]
B = [(530,256),(533,249),(544,247),(560,254),(690,343),(820,437),(925,519),(950,546),(925,578),(800,680),(666,790),(526,865),(511,867),(508,863),(560,785),(610,715),(680,623),(752,537),(602,414)]
def smooth(p, cut=9):  # rounds every corner by at most `cut` pixels
    for _ in range(4):
        q = []
        for i in range(len(p)):
            a, b = Vector(p[i]), Vector(p[(i + 1) % len(p)]); L = (b - a).length; k = min(.25, cut / max(L, 1e-6)); q += [tuple(a.lerp(b, k)), tuple(a.lerp(b, 1 - k))]
        p = q; cut *= .5
    return p
def mat(name, base, rough, emit=0):
    m = bpy.data.materials.new(name); m.use_nodes = True; b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    b.inputs['Base Color'].default_value = (*base, 1); b.inputs['Metallic'].default_value = .85; b.inputs['Roughness'].default_value = rough
    b.inputs['Coat Weight'].default_value = 1; b.inputs['Coat Roughness'].default_value = .04
    if emit: b.inputs['Emission Color'].default_value = (.05, .16, 1, 1); b.inputs['Emission Strength'].default_value = emit
    return m
def solid(pts, z, depth, m):
    c = bpy.data.curves.new('c', 'CURVE'); c.dimensions = '2D'; c.fill_mode = 'BOTH'; c.extrude = depth; c.bevel_depth = .11; c.bevel_resolution = 6; c.offset = -.09
    s = c.splines.new('POLY'); pts = smooth(pts); s.points.add(len(pts) - 1); s.use_cyclic_u = True
    for p, (x, y) in zip(s.points, pts): p.co = ((x - 522) / 100, (538 - y) / 100, 0, 1)
    o = bpy.data.objects.new('o', c); o.location.z = z; o.data.materials.append(m); S.collection.objects.link(o); return o
root = bpy.data.objects.new('root', None); S.collection.objects.link(root)
for o in (solid(A, 0, .42, mat('a', (.028, .055, .72), .24, .14)), solid(B, .75, .42, mat('b', (.06, .13, 1), .2, .32))): o.parent = root
root.rotation_euler = (math.radians(-14), math.radians(-30), math.radians(3))
w = S.world = bpy.data.worlds.new('w'); w.use_nodes = True; n = next(x for x in w.node_tree.nodes if x.type == 'BACKGROUND'); n.inputs[0].default_value = (.02, .05, .18, 1); n.inputs[1].default_value = .7
def area(at, size, power, col):
    d = bpy.data.lights.new('a', 'AREA'); d.shape = 'RECTANGLE'; d.size, d.size_y = size; d.energy = power; d.color = col; o = bpy.data.objects.new('a', d); o.location = at; o.rotation_euler = (-Vector(at)).to_track_quat('-Z', 'Y').to_euler(); S.collection.objects.link(o)
area((-9, 11, 9), (3, 16), 1500, (.75, .85, 1)); area((12, 5, 6), (2, 14), 1300, (.55, .72, 1)); area((0, 14, 3), (18, 2), 900, (1, 1, 1)); area((-2, -13, 6), (16, 3), 420, (.25, .45, 1)); area((3, 1, 18), (5, 9), 260, (.8, .88, 1))
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); S.collection.objects.link(cam); S.camera = cam; cam.location = (0, 0, 27); cam.data.lens = 85
C = S.cycles; S.render.engine = 'CYCLES'; C.samples = 384; C.use_denoising = True; p = bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type = 'OPTIX'; p.get_devices()
for d in p.devices: d.use = d.type == 'OPTIX'
C.device = 'GPU'; S.render.resolution_x = S.render.resolution_y = 1200; S.render.film_transparent = True; S.view_settings.view_transform = 'AgX'; S.view_settings.look = 'AgX - High Contrast'; S.view_settings.exposure = .35
S.render.image_settings.file_format = 'PNG'; S.render.image_settings.color_mode = 'RGBA'; S.render.filepath = OUT; bpy.ops.render.render(write_still=True)
