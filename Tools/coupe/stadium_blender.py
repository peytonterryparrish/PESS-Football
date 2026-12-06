"""COUPE 98 Team screen stadium: build a 1998 French-style two-tier bowl in Blender and render it.

Run headless (never touches the game project):
    blender -b --factory-startup -P Tools/coupe/stadium_blender.py -- <out_dir>

Writes into <out_dir>:
    clay.png   1920x1080 lit render, every surface a neutral clay (the painter colours it)
    id.png     960x540 16-bit raw ID pass: R = kind/32, G = u (around the bowl / along the boards), B = v (across)
    flood.png  960x540 16-bit raw: the clay lit by the floodlights alone (v0.16: the light pools of the grade)
    beams_0.png, beams_1.png, beams_2.png  960x540 16-bit raw: the floodlights' beams in a thin haze, every surface black
               (v0.16 volumetric light, one per bank: the far roof, the right roof, the left roof)

Everything here is modelled from scratch (our own asset). The camera comes from GameData/UI/Squad3D/camera.json.
Blender is right-handed; our world has +y = screen right, so Blender Y = -y.
"""
import bpy, bmesh, json, math, os, sys
import numpy as np

argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
OUT = os.path.abspath(argv[0] if argv else '.')
os.makedirs(OUT, exist_ok=True)
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
SUB = os.environ.get('PF_SQUAD3D_SUB', '')   # v0.18: v18 = the closer camera (stadium_camera.py)
CAM = json.load(open(os.path.join(ROOT, 'GameData', 'UI', 'Squad3D', *([SUB] if SUB else []), 'camera.json')))

# kinds (shared with stadium_paint.py)
K_GRASS, K_LOWER, K_UPPER, K_FRONT, K_BOXES, K_FLAT, K_BACK, K_ROOF, K_FASCIA, K_UNDER, K_BOARD, K_BOARDB, K_MAST, K_LAMP, K_SCREEN, K_SFRAME, K_TUNNEL, K_GROUND = range(1, 19)

# bowl plan: superellipse rings around the pitch, offset d metres outward from the lower tier's front
A0, B0, NEXP = 63.0, 45.0, 4.5
NSEG = 960
# cross-section (d, z, kind of the segment that STARTS at this point)
PROFILE = [
    (0.0, 0.0, K_FRONT), (0.0, 1.8, K_FLAT), (0.7, 1.8, K_LOWER),
    (21.0, 12.6, K_FLAT), (22.4, 12.6, K_BOXES), (22.4, 17.4, K_FLAT), (23.6, 17.4, K_UPPER),
    (45.5, 33.6, K_BACK), (45.5, 37.0, K_BACK), (47.5, 37.0, None),
]
ROOF_IN, ROOF_OUT, ROOF_Z_IN, ROOF_Z_OUT, ROOF_T, FASCIA_H = 13.0, 50.0, 41.5, 44.0, 1.2, 3.0


def ring(t, d):
    c, s = np.cos(t), np.sin(t)
    a, b = A0 + d, B0 + d
    return a * np.sign(c) * np.abs(c) ** (2 / NEXP), b * np.sign(s) * np.abs(s) ** (2 / NEXP)


class MB:
    """mesh builder: quads with per-corner attribute kuv = (kind/32, u, v) and a material slot per kind"""
    def __init__(s): s.v = []; s.f = []; s.kuv = []; s.mat = []
    def quad(s, P, kind, uv):
        i = len(s.v); s.v += [tuple(p) for p in P]; s.f.append((i, i + 1, i + 2, i + 3))
        s.kuv += [(kind / 32.0, u, v) for (u, v) in uv]; s.mat.append(kind)
    def build(s, name):
        me = bpy.data.meshes.new(name); me.from_pydata(s.v, [], s.f); me.update()
        at = me.attributes.new('kuv', 'FLOAT_VECTOR', 'CORNER')
        flat = [c for k in s.kuv for c in k]
        at.data.foreach_set('vector', flat)
        ob = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(ob)
        for mi in sorted(set(s.mat)):
            ob.data.materials.append(MATS[mi])
        idx = {k: i for i, k in enumerate(sorted(set(s.mat)))}
        me.polygons.foreach_set('material_index', [idx[k] for k in s.mat])
        return ob


def bl(p):  # our (x, y, z) -> Blender (x, -y, z)
    return (p[0], -p[1], p[2])


# ---------------------------------------------------------------- materials
MATS = {}
CLAY = {K_GRASS: 0.42, K_LOWER: 0.6, K_UPPER: 0.6, K_FRONT: 0.7, K_BOXES: 0.55, K_FLAT: 0.7, K_BACK: 0.65, K_ROOF: 0.85,
        K_FASCIA: 0.75, K_UNDER: 0.5, K_BOARD: 0.8, K_BOARDB: 0.5, K_MAST: 0.6, K_LAMP: 1.0, K_SCREEN: 0.3, K_SFRAME: 0.4,
        K_TUNNEL: 0.3, K_GROUND: 0.45}


def make_mats():
    for k, alb in CLAY.items():
        m = bpy.data.materials.new(f'k{k}'); m.use_nodes = True
        nt = m.node_tree; nt.nodes.clear()
        out = nt.nodes.new('ShaderNodeOutputMaterial')
        # clay
        bsdf = nt.nodes.new('ShaderNodeBsdfPrincipled')
        bsdf.inputs['Base Color'].default_value = (alb, alb, alb, 1)
        bsdf.inputs['Roughness'].default_value = 0.9
        if k == K_LAMP:
            bsdf.inputs['Emission Color'].default_value = (1, 0.95, 0.8, 1)
            bsdf.inputs['Emission Strength'].default_value = 30.0
        # id
        at = nt.nodes.new('ShaderNodeAttribute'); at.attribute_name = 'kuv'
        em = nt.nodes.new('ShaderNodeEmission'); em.inputs['Strength'].default_value = 1.0
        nt.links.new(at.outputs['Vector'], em.inputs['Color'])
        mix = nt.nodes.new('ShaderNodeMixShader'); mix.name = 'idmix'
        mix.inputs['Fac'].default_value = 0.0
        nt.links.new(bsdf.outputs[0], mix.inputs[1]); nt.links.new(em.outputs[0], mix.inputs[2])
        nt.links.new(mix.outputs[0], out.inputs['Surface'])
        MATS[k] = m


def set_id_mode(on, strength=1.0):
    for m in MATS.values():
        m.node_tree.nodes['idmix'].inputs['Fac'].default_value = 1.0 if on else 0.0
        for n in m.node_tree.nodes:
            if n.type == 'EMISSION':
                n.inputs['Strength'].default_value = strength


# ---------------------------------------------------------------- geometry
def build_bowl():
    mb = MB()
    T = np.linspace(-math.pi, math.pi, NSEG + 1)
    U = (T + math.pi) / (2 * math.pi)     # 0..1, seam at the near end (behind the camera), 0.5 = far end centre, 0.75 = screen right
    for j in range(len(PROFILE) - 1):
        d0, z0, kind = PROFILE[j]; d1, z1, _ = PROFILE[j + 1]
        if kind is None: continue
        x0, y0 = ring(T, d0); x1, y1 = ring(T, d1)
        for i in range(NSEG):
            P = [(x0[i], y0[i], z0), (x0[i + 1], y0[i + 1], z0), (x1[i + 1], y1[i + 1], z1), (x1[i], y1[i], z1)]
            mb.quad([bl(p) for p in P], kind, [(U[i], 0), (U[i + 1], 0), (U[i + 1], 1), (U[i], 1)])
    # outer back face (down to the ground) so the bowl is closed from far views
    d0 = PROFILE[-1][0]
    x0, y0 = ring(T, d0)
    for i in range(NSEG):
        P = [(x0[i], y0[i], 37.0), (x0[i + 1], y0[i + 1], 37.0), (x0[i + 1], y0[i + 1], 0), (x0[i], y0[i], 0)]
        mb.quad([bl(p) for p in P], K_BACK, [(U[i], 0), (U[i + 1], 0), (U[i + 1], 1), (U[i], 1)])
    # roof: top, underside, fascia (inner edge), outer edge
    xi, yi = ring(T, ROOF_IN); xo, yo = ring(T, ROOF_OUT)
    for i in range(NSEG):
        a, b = i, i + 1
        top = [(xi[a], yi[a], ROOF_Z_IN), (xo[a], yo[a], ROOF_Z_OUT), (xo[b], yo[b], ROOF_Z_OUT), (xi[b], yi[b], ROOF_Z_IN)]
        mb.quad([bl(p) for p in top], K_ROOF, [(U[a], 0), (U[a], 1), (U[b], 1), (U[b], 0)])
        bot = [(x, y, z - ROOF_T) for (x, y, z) in top][::-1]
        mb.quad([bl(p) for p in bot], K_UNDER, [(U[b], 0), (U[b], 1), (U[a], 1), (U[a], 0)])
        fas = [(xi[a], yi[a], ROOF_Z_IN - FASCIA_H), (xi[a], yi[a], ROOF_Z_IN), (xi[b], yi[b], ROOF_Z_IN), (xi[b], yi[b], ROOF_Z_IN - FASCIA_H)]
        mb.quad([bl(p) for p in fas][::-1], K_FASCIA, [(U[b], 0), (U[b], 1), (U[a], 1), (U[a], 0)])
    # ground around the pitch out to the bowl (z = 0), one big quad under the bowl
    G = 200
    mb.quad([bl(p) for p in [(-G, -G, -0.02), (G, -G, -0.02), (G, G, -0.02), (-G, G, -0.02)]][::-1], K_GROUND, [(0, 0), (1, 0), (1, 1), (0, 1)])
    mb.build('Bowl')


def box(mb, c, size, kind, rot=0.0, kfront=None):
    """axis-aligned (around z by rot) box; front face (-x local) gets kfront"""
    cx, cy, cz = c; sx, sy, sz = size
    cr, sr = math.cos(rot), math.sin(rot)
    def P(lx, ly, lz):
        return bl((cx + lx * cr - ly * sr, cy + lx * sr + ly * cr, cz + lz))
    hx, hy = sx / 2, sy / 2
    faces = {
        'front': [P(-hx, hy, 0), P(-hx, hy, sz), P(-hx, -hy, sz), P(-hx, -hy, 0)],
        'back': [P(hx, -hy, 0), P(hx, -hy, sz), P(hx, hy, sz), P(hx, hy, 0)],
        'l': [P(-hx, -hy, 0), P(-hx, -hy, sz), P(hx, -hy, sz), P(hx, -hy, 0)],
        'r': [P(hx, hy, 0), P(hx, hy, sz), P(-hx, hy, sz), P(-hx, hy, 0)],
        'top': [P(-hx, -hy, sz), P(-hx, hy, sz), P(hx, hy, sz), P(hx, -hy, sz)],
    }
    for n, q in faces.items():
        k = kfront if (n == 'front' and kfront) else kind
        mb.quad(q, k, [(0, 0), (0, 1), (1, 1), (1, 0)] if n != 'front' else [(1, 0), (1, 1), (0, 1), (0, 0)])


def build_boards():
    """advertising boards: 0.9 m high, 0.15 thick, a rectangle around the pitch; u = distance along the run / total"""
    mb = MB()
    XB, YB, HB = 57.0, 38.0, 0.9
    runs = [  # (start, end) in our coords, travelling so the face points at the pitch
        ((XB, -YB + 4), (XB, YB - 4)),        # far end
        ((XB - 4, YB), (-XB + 4, YB)),        # right touchline
        ((-XB + 4, -YB), (XB - 4, -YB)),      # left touchline
        ((-XB, YB - 4), (-XB, -YB + 4)),      # near end (mostly out of view)
    ]
    total = sum(math.dist(a, b) for a, b in runs); acc = 0.0
    for a, b in runs:
        L = math.dist(a, b); n = max(1, int(L / 2))
        for i in range(n):
            t0, t1 = i / n, (i + 1) / n
            p0 = (a[0] + (b[0] - a[0]) * t0, a[1] + (b[1] - a[1]) * t0)
            p1 = (a[0] + (b[0] - a[0]) * t1, a[1] + (b[1] - a[1]) * t1)
            u0, u1 = (acc + L * t0) / total, (acc + L * t1) / total
            # face toward the pitch centre: order so the normal points inward
            q = [(p0[0], p0[1], 0), (p0[0], p0[1], HB), (p1[0], p1[1], HB), (p1[0], p1[1], 0)]
            mb.quad([bl(p) for p in q], K_BOARD, [(u0, 0), (u0, 1), (u1, 1), (u1, 0)])
            # top
            nx, ny = -(p1[1] - p0[1]), (p1[0] - p0[0]); nl = math.hypot(nx, ny); nx, ny = nx / nl * 0.6, ny / nl * 0.6
            q2 = [(p0[0], p0[1], HB), (p0[0] - nx, p0[1] - ny, HB + 0.25), (p1[0] - nx, p1[1] - ny, HB + 0.25), (p1[0], p1[1], HB)]
            mb.quad([bl(p) for p in q2], K_BOARDB, [(u0, 0), (u0, 1), (u1, 1), (u1, 0)])
        acc += L
    mb.build('Boards')
    return total, (total - math.dist(*runs[-1])) / total


def build_masts_screen():
    mb = MB()
    # four corner pylons outside the roof, 1998 style, lamp heads facing the centre
    for sx in (-1, 1):
        for sy in (-1, 1):
            t = math.atan2(sy * 0.75, sx * 1.0)
            x, y = ring(np.array([t]), 54.0); x, y = float(x[0]), float(y[0])
            rot = math.atan2(-y, -x)
            box(mb, (x, y, 0), (2.2, 2.2, 66.0), K_MAST, rot)
            # head: a lamp panel tilted toward the pitch
            hx, hy = x + math.cos(rot) * 1.5, y + math.sin(rot) * 1.5
            box(mb, (hx, hy, 64.0), (1.2, 12.0, 8.0), K_MAST, rot + math.pi, kfront=K_LAMP)
    # big screen: far-right corner, standing on the front of the upper tier (above the boxes), facing the pitch
    t = math.atan2(0.72, 1.0)
    x, y = ring(np.array([t]), 24.2); x, y = float(x[0]), float(y[0])
    rot = math.atan2(-y, -x)                      # toward the pitch centre
    Z0, SW, SH = 17.4, 15.0, 7.5
    box(mb, (x, y, Z0), (1.0, SW + 1.2, SH + 1.0), K_SFRAME, rot + math.pi)
    cr, sr = math.cos(rot), math.sin(rot)
    fx, fy = x + cr * 0.52, y + sr * 0.52
    def P(ly, lz): return bl((fx - ly * sr, fy + ly * cr, Z0 + lz))
    # u runs left to right as seen from the pitch, v bottom to top
    mb.quad([P(SW / 2, 0.5), P(SW / 2, SH + 0.5), P(-SW / 2, SH + 0.5), P(-SW / 2, 0.5)], K_SCREEN, [(0, 0), (0, 1), (1, 1), (1, 0)])
    mb.build('MastsScreen')


def build_tunnel():
    """players' tunnel mouth in the right touchline stand front, at halfway, plus two dugouts"""
    mb = MB()
    # dugouts (low boxes in front of the right stand)
    for x0 in (-10.0, 10.0):
        box(mb, (x0, 40.6, 0), (8.0, 2.0, 2.0), K_SFRAME, math.pi / 2, kfront=K_TUNNEL)
    mb.build('Dugouts')


# ---------------------------------------------------------------- scene
def setup_scene():
    sc = bpy.context.scene
    for ob in list(bpy.data.objects): bpy.data.objects.remove(ob)
    make_mats()
    build_bowl(); total, near_from = build_boards(); build_masts_screen(); build_tunnel()
    # camera
    cd = bpy.data.cameras.new('Cam'); co = bpy.data.objects.new('Cam', cd); sc.collection.objects.link(co); sc.camera = co
    e = np.array(CAM['eye']); t = np.array(CAM['target'])
    f = t - e; f /= np.linalg.norm(f); r = np.array([0, 1.0, 0]); u = np.cross(f, r)
    import mathutils
    # Blender camera: local X = screen right, Y = up, -Z = forward
    R = mathutils.Matrix([list(bl(r)), list(bl(u)), list(bl(-f))]).transposed()
    co.matrix_world = mathutils.Matrix.Translation(bl(e)) @ R.to_4x4()
    W, H = CAM['image_size']
    cd.sensor_fit = 'HORIZONTAL'; cd.angle = math.radians(CAM['hfov_deg'])
    cd.shift_x = (W / 2 - CAM['cx']) / W; cd.shift_y = (CAM['cy'] - H / 2) / W
    cd.clip_start = 75.0; cd.clip_end = 2000.0   # cut the near stand that sits between the eye and our goal
    # light: late-afternoon sun from behind-left of the camera, sky fill
    sd = bpy.data.lights.new('Sun', 'SUN'); sd.energy = 4.0; sd.angle = math.radians(1.5)
    so = bpy.data.objects.new('Sun', sd); sc.collection.objects.link(so)
    so.rotation_euler = (math.radians(30), 0, math.radians(-110))   # light travels up the pitch from behind-left of the camera, 60 deg up
    w = bpy.data.worlds.new('W'); sc.world = w; w.use_nodes = True
    bg = w.node_tree.nodes['Background']; bg.inputs[0].default_value = (0.55, 0.62, 0.75, 1); bg.inputs[1].default_value = 0.9
    return total, near_from


# ---------------------------------------------------------------- v0.16 floodlights: spots under the roof fascia, three banks
# (the far roof, the right roof, the left roof), each lamp a narrow spot aimed across at the pitch; a thin haze makes their
# beams. Angles t on the bowl (0 = far end centre, + = screen right); our end (|t| > 125) is behind the camera.
BANKS = [
    [-27, -20, -13, -6, 1, 8, 15, 22, 29],               # 0: the far roof
    [36, 46, 56, 66, 76, 86, 96, 106, 116],              # 1: the right roof
    [-36, -46, -56, -66, -76, -86, -96, -106, -116],     # 2: the left roof
]
LAMP_W = 150000.0


def build_floods():
    import mathutils
    lamps = []
    rnd = np.random.default_rng(98)
    for bank, ts in enumerate(BANKS):
        for k, deg in enumerate(ts):
            t = math.radians(deg)
            x, y = ring(np.array([t]), 13.6); x, y = float(x[0]), float(y[0])
            z = 39.0
            # each lamp a narrow shaft to its own spot on the pitch, so the beams fan out across the frame
            if bank == 0:
                tx, ty = float(rnd.uniform(-48, 5)), y * 0.2 + float(rnd.uniform(-14, 14))
            else:
                tx, ty = float(rnd.uniform(-46, 22)), -y * 0.35 + float(rnd.uniform(-10, 10))
            ld = bpy.data.lights.new(f'Flood{bank}_{k}', 'SPOT')
            ld.energy = LAMP_W; ld.spot_size = math.radians(9.5); ld.spot_blend = 0.22; ld.shadow_soft_size = 0.4
            ld.color = (1.0, 0.95, 0.84)
            lo = bpy.data.objects.new(f'Flood{bank}_{k}', ld); bpy.context.scene.collection.objects.link(lo)
            lo.location = bl((x, y, z))
            d = mathutils.Vector(bl((tx, ty, 0.0))) - mathutils.Vector(bl((x, y, z)))
            lo.rotation_euler = d.to_track_quat('-Z', 'Y').to_euler()
            lo['bank'] = bank
            lamps.append(lo)
    return lamps


def build_haze():
    """a thin haze under the roof, for the beams pass only: three homogeneous slabs, thicker going up and none on the
    grass, so the shafts fade before they reach the pitch (seen down their length, a beam's foot would otherwise pile up
    into a bright blob). Slabs, not a density gradient: this Cycles renders a node-driven density as empty."""
    obs = []
    X0, X1, Y0, Y1 = -95.0, 110.0, -80.0, 80.0
    slabs = [(5.0 + i * 6.0, 11.0 + i * 6.0 if i < 5 else 46.0, 0.0012 * (i + 1)) for i in range(6)]
    for i, (Z0, Z1, dens) in enumerate(slabs):
        me = bpy.data.meshes.new(f'Haze{i}')
        v = [(X0, Y0, Z0), (X1, Y0, Z0), (X1, Y1, Z0), (X0, Y1, Z0), (X0, Y0, Z1), (X1, Y0, Z1), (X1, Y1, Z1), (X0, Y1, Z1)]
        f = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
        me.from_pydata([bl(p) for p in v], [], f); me.update()
        ob = bpy.data.objects.new(f'Haze{i}', me); bpy.context.scene.collection.objects.link(ob)
        m = bpy.data.materials.new(f'haze{i}'); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
        out = nt.nodes.new('ShaderNodeOutputMaterial')
        vol = nt.nodes.new('ShaderNodeVolumePrincipled')
        vol.inputs['Density'].default_value = dens
        vol.inputs['Anisotropy'].default_value = 0.2
        nt.links.new(vol.outputs[0], out.inputs['Volume'])
        ob.data.materials.append(m)
        ob.hide_render = True
        obs.append(ob)
    return obs


def render(path, w, h, samples, idpass, floods=None, haze=None, mode='clay', bank=-1):
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'
    try:
        prefs = bpy.context.preferences.addons['cycles'].preferences
        prefs.compute_device_type = 'OPTIX'; prefs.get_devices()
        for d in prefs.devices: d.use = True
        sc.cycles.device = 'GPU'
    except Exception as ex:
        print('GPU setup failed', ex)
    sc.render.resolution_x, sc.render.resolution_y, sc.render.resolution_percentage = w, h, 100
    sc.cycles.samples = samples
    sc.cycles.use_denoising = not idpass
    sc.cycles.pixel_filter_type = 'BOX'
    sc.cycles.filter_width = 0.01 if idpass else 1.5
    sc.cycles.max_bounces = 0 if idpass else 4
    sc.view_settings.view_transform = 'Raw' if idpass else 'Standard'
    sc.view_settings.look = 'None'
    sc.render.image_settings.file_format = 'PNG'
    sc.render.image_settings.color_depth = '16' if idpass else '8'
    sc.render.image_settings.color_mode = 'RGB'
    set_id_mode(idpass)
    for lo in (floods or []):
        lo.hide_render = mode == 'clay' or mode == 'id' or (mode == 'beams' and lo['bank'] != bank)
    for hz in (haze or []):
        hz.hide_render = mode != 'beams'
    if idpass:
        sc.world.node_tree.nodes['Background'].inputs[1].default_value = 0.0
        bpy.data.lights['Sun'].energy = 0.0
    if mode in ('flood', 'beams'):
        # v0.16: the floodlights alone, linear: 16-bit raw like the id pass
        sc.world.node_tree.nodes['Background'].inputs[1].default_value = 0.0
        bpy.data.lights['Sun'].energy = 0.0
        sc.view_settings.view_transform = 'Raw'
        sc.render.image_settings.color_depth = '16'
        sc.cycles.use_denoising = True
        sc.cycles.filter_width = 1.5
        sc.cycles.max_bounces = 0 if mode == 'beams' else 1
        try:
            sc.cycles.volume_bounces = 0
        except Exception:
            pass
        if mode == 'beams':
            set_id_mode(True, 0.0)      # every surface black: it only hides the haze behind it
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    total, near_from = setup_scene()
    floods = build_floods(); haze = build_haze()
    W, H = CAM['image_size']
    render(os.path.join(OUT, 'clay.png'), W, H, 128, False, floods, haze, 'clay')
    render(os.path.join(OUT, 'id.png'), W // 2, H // 2, 1, True, floods, haze, 'id')
    render(os.path.join(OUT, 'flood.png'), W // 2, H // 2, 64, False, floods, haze, 'flood')
    for b in range(len(BANKS)):
        render(os.path.join(OUT, f'beams_{b}.png'), W // 2, H // 2, 160, False, floods, haze, 'beams', b)
    json.dump({'boards_total_m': total, 'boards_near_from': near_from, 'nseg': NSEG, 'banks': BANKS}, open(os.path.join(OUT, 'scene.json'), 'w'))
    print('STADIUM DONE', OUT)
