# Materials and shapes shared by render.py (the PC) and attachments.py (PUBG attachments). Run by them with exec, after `S`, bpy, math, np, random and mathutils exist.
# ---------- materials
def mat(name, col, metal=0.0, rough=.5, coat=0.0, emit=None, power=0.0, bump=0.0, bump_scale=200, aniso=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True; n = m.node_tree.nodes; l = m.node_tree.links
    b = next(x for x in n if x.type == 'BSDF_PRINCIPLED')
    b.inputs['Base Color'].default_value = (*col, 1); b.inputs['Metallic'].default_value = metal; b.inputs['Roughness'].default_value = rough
    b.inputs['Coat Weight'].default_value = coat; b.inputs['Coat Roughness'].default_value = .12; b.inputs['Anisotropic'].default_value = aniso
    if emit: b.inputs['Emission Color'].default_value = (*emit, 1); b.inputs['Emission Strength'].default_value = power
    if bump:
        t = n.new('ShaderNodeTexNoise'); t.inputs['Scale'].default_value = bump_scale; t.inputs['Detail'].default_value = 3
        c = n.new('ShaderNodeTexCoord'); l.new(c.outputs['Object'], t.inputs['Vector'])
        u = n.new('ShaderNodeBump'); u.inputs['Strength'].default_value = bump; u.inputs['Distance'].default_value = .02
        l.new(t.outputs['Fac'], u.inputs['Height']); l.new(u.outputs['Normal'], b.inputs['Normal'])
    return m
STEEL = mat('powder steel', (.060, .067, .084), .45, .42, bump=.35, bump_scale=9)
INNER = mat('inner steel', (.085, .094, .116), .3, .55, bump=.3, bump_scale=9)
PLASTIC = mat('plastic', (.026, .029, .037), 0, .40, bump=.12, bump_scale=14)
GLOSS = mat('gloss plastic', (.030, .034, .044), 0, .22, coat=.6)
ALU = mat('aluminium', (.56, .58, .62), 1, .30, aniso=.5)
DARKALU = mat('dark aluminium', (.25, .27, .32), 1, .36, aniso=.4)
FIN = mat('fins', (.62, .64, .68), 1, .26)
NICKEL = mat('nickel', (.72, .73, .76), 1, .16)
COPPER = mat('copper', (.78, .42, .26), 1, .22)
GOLD = mat('gold', (.86, .62, .26), 1, .24)
CHIP = mat('chip', (.014, .015, .018), 0, .33)
LABEL = mat('label', (.62, .64, .68), 0, .55)
BLUE = mat('accent', (.02, .05, .35), 0, .3, emit=(.06, .17, 1.0), power=1.35)
BAR = mat('light bar', (.30, .36, .6), 0, .4, emit=(.16, .30, 1.0), power=.75)
CAP = mat('capacitor', (.30, .32, .36), 1, .3)

TRACES = None
def pcb_material(px=1536):
    global TRACES
    a = np.zeros((px, px), np.float32)
    def seg(x, y, dx, dy, n, w):
        for i in range(n):
            xi, yi = int(x + dx * i), int(y + dy * i)
            if 0 <= xi < px - w and 0 <= yi < px - w: a[yi:yi + w, xi:xi + w] = 1
    for _ in range(170):                                    # bundles of parallel traces that turn at 45 degrees
        x, y = np.random.randint(0, px, 2); k = np.random.randint(2, 9); d = np.random.randint(0, 4); n1, n2 = np.random.randint(60, 380), np.random.randint(30, 190)
        dx, dy = [(1, 0), (0, 1), (-1, 0), (0, -1)][d]; t = 1 if np.random.rand() < .5 else -1
        ex, ey = (dx if dx else t), (dy if dy else t)
        for i in range(k):
            ox, oy = (0, i * 7) if dx else (i * 7, 0)
            seg(x + ox, y + oy, dx, dy, n1, 2); seg(x + ox + dx * n1, y + oy + dy * n1, ex, ey, n2, 2)
    for _ in range(900):
        x, y = np.random.randint(4, px - 8, 2); a[y:y + 5, x:x + 5] = .8
    img = bpy.data.images.new('traces', px, px, float_buffer=False); buf = np.ones((px, px, 4), np.float32); buf[..., 0] = buf[..., 1] = buf[..., 2] = a; img.pixels.foreach_set(buf.ravel()); img.colorspace_settings.name = 'Non-Color'
    TRACES = img
    m = mat('pcb', (.016, .022, .034), 0, .42, coat=.25); n = m.node_tree.nodes; l = m.node_tree.links; b = next(x for x in n if x.type == 'BSDF_PRINCIPLED')
    t = n.new('ShaderNodeTexImage'); t.image = img; c = n.new('ShaderNodeTexCoord'); mp = n.new('ShaderNodeMapping'); mp.inputs['Rotation'].default_value = (math.radians(90), 0, 0); mp.inputs['Scale'].default_value = (.032, .032, .032)
    l.new(c.outputs['Object'], mp.inputs['Vector']); l.new(mp.outputs['Vector'], t.inputs['Vector'])
    mix = n.new('ShaderNodeMix'); mix.data_type = 'RGBA'; ci = [i for i in mix.inputs if i.type == 'RGBA']; ci[0].default_value = (.016, .022, .034, 1); ci[1].default_value = (.060, .080, .125, 1)
    l.new(t.outputs['Color'], mix.inputs[0]); l.new([o for o in mix.outputs if o.type == 'RGBA'][0], b.inputs['Base Color'])
    return m
PCB = pcb_material()

GLASS = bpy.data.materials.new('glass'); GLASS.use_nodes = True
def glass_nodes():
    t = GLASS.node_tree; t.nodes.clear(); o = t.nodes.new('ShaderNodeOutputMaterial'); tr = t.nodes.new('ShaderNodeBsdfTransparent'); tr.inputs[0].default_value = (.80, .85, .95, 1)
    gl = t.nodes.new('ShaderNodeBsdfGlossy'); gl.inputs['Roughness'].default_value = .02; fr = t.nodes.new('ShaderNodeFresnel'); fr.inputs[0].default_value = 1.22
    m = t.nodes.new('ShaderNodeMixShader'); t.links.new(fr.outputs[0], m.inputs[0]); t.links.new(tr.outputs[0], m.inputs[1]); t.links.new(gl.outputs[0], m.inputs[2])
    cl = t.nodes.new('ShaderNodeBsdfTransparent'); f = t.nodes.new('ShaderNodeMixShader'); f.name = 'fade'; f.inputs[0].default_value = 0; t.links.new(m.outputs[0], f.inputs[1]); t.links.new(cl.outputs[0], f.inputs[2]); t.links.new(f.outputs[0], o.inputs[0])
glass_nodes()

# ---------- shapes
def empty(name, at=(0, 0, 0)):
    e = bpy.data.objects.new(name, None); e.location = at; S.collection.objects.link(e); return e
def add(name, verts, faces, m, root, bevel=0.0, smooth=False, seg=2):
    me = bpy.data.meshes.new(name); me.from_pydata(verts, [], faces); me.update(); o = bpy.data.objects.new(name, me); S.collection.objects.link(o)
    me.materials.append(m)
    if smooth:
        for p in me.polygons: p.use_smooth = True
    if bevel: b = o.modifiers.new('b', 'BEVEL'); b.width = bevel; b.segments = seg; b.limit_method = 'ANGLE'; b.harden_normals = False
    if root: o.parent = root; o.matrix_parent_inverse = Matrix.Translation(-root.location)
    return o
def box(a, b, m, root, bevel=.08, name='box', seg=2):
    x0, y0, z0 = a; x1, y1, z1 = b
    v = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    return add(name, v, [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], m, root, bevel, seg=seg)
AX = {'x': (Vector((0, 1, 0)), Vector((0, 0, 1)), Vector((1, 0, 0))), 'y': (Vector((0, 0, 1)), Vector((1, 0, 0)), Vector((0, 1, 0))), 'z': (Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1)))}
def cyl(c, r, d, axis, m, root, bevel=.05, n=48, r2=None):
    u, w, a = AX[axis]; c = Vector(c); v = []; r2 = r if r2 is None else r2
    for k, rr in ((-d / 2, r), (d / 2, r2)):
        for i in range(n): t = 2 * math.pi * i / n; v.append(c + u * rr * math.cos(t) + w * rr * math.sin(t) + a * k)
    f = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [tuple(range(n - 1, -1, -1)), tuple(range(n, 2 * n))]
    o = add('cyl', v, f, m, root, bevel); 
    for p in o.data.polygons: p.use_smooth = len(p.vertices) == 4
    return o
def ring(c, r0, r1, d, axis, m, root, square=0.0, n=72, bevel=.06):   # square>0: outer edge is a rounded square of that half width (a fan frame)
    u, w, a = AX[axis]; c = Vector(c); v = []
    for k in (-d / 2, d / 2):
        for i in range(n):
            t = 2 * math.pi * i / n; cs, sn = math.cos(t), math.sin(t); v.append(c + (u * cs + w * sn) * r0 + a * k)
            if square: q = square / max(abs(cs), abs(sn)); q = min(q, square * 1.30); v.append(c + (u * cs + w * sn) * q + a * k)
            else: v.append(c + (u * cs + w * sn) * r1 + a * k)
    f = []; N = 2 * n
    for i in range(n):
        j = (i + 1) % n; a0, b0, a1, b1 = 2 * i, 2 * i + 1, 2 * j, 2 * j + 1
        f += [(a0, a1, b1, b0), (N + a0, N + b0, N + b1, N + a1), (b0, b1, N + b1, N + b0), (a0, N + a0, N + a1, a1)]
    return add('ring', v, f, m, root, bevel)
FANS = []
def fan(c, r, d, axis, root, blades=9, flip=1, hub=.36, bladem=PLASTIC, square=True, ringm=PLASTIC, cap=GLOSS):
    if square: ring(c, r * .97, 0, d, axis, ringm, root, square=r * 1.04)
    u, w, a = AX[axis]; c = Vector(c); rot = empty('rotor', c); rot.parent = root; rot.matrix_parent_inverse = Matrix.Translation(-root.location); FANS.append((rot, axis, flip))
    cyl(c + a * (.06 * d), r * hub, d * .78, axis, bladem, rot, .12, 40); cyl(c + a * flip * (.47 * d), r * hub * .80, d * .06, axis, cap, rot, .04, 40)
    nr, nc = 12, 7
    for b in range(blades):
        v = []; base = 2 * math.pi * b / blades
        for i in range(nr):
            q = i / (nr - 1); rr = r * (hub * .96 + (.945 - hub * .96) * q); sweep = flip * (.55 * q ** 1.25); chord = (2 * math.pi / blades) * (.98 - .20 * q)
            for j in range(nc):
                s = j / (nc - 1) - .5; t = base + sweep + chord * s; h = flip * d * (.30 * s * 2 * (1 - .30 * q) + .10 * (1 - (2 * s) ** 2))
                v.append(c + (u * math.cos(t) + w * math.sin(t)) * rr + a * h)
        f = [(i * nc + j, i * nc + j + 1, (i + 1) * nc + j + 1, (i + 1) * nc + j) for i in range(nr - 1) for j in range(nc - 1)]
        o = add('blade', v, f, bladem, rot, 0, True); s = o.modifiers.new('s', 'SOLIDIFY'); s.thickness = .10; s.offset = 0

