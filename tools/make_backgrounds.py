# SPDX-License-Identifier: GPL-3.0-or-later
"""Renders the background picture "River Valley".

The scene is modelled completely by this script (no photos, no downloaded
models or textures) and rendered with Blender's Cycles as a Python module:

    pip install bpy numpy
    python3 tools/make_backgrounds.py [scale] [samples]

Run in the project directory; writes tools/mountain-source.png. tools/background_assets.py makes the game files of it.
"""
import math
import random
import sys
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector, noise

W, H = 760, 560


# ---- helpers ---------------------------------------------------------------
def material(name, color, rough=0.8, emit=0.0, **inputs):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*color, 1)
    b.inputs['Roughness'].default_value = rough
    if emit:
        b.inputs['Emission Color'].default_value = (*color, 1)
        b.inputs['Emission Strength'].default_value = emit
    for k, v in inputs.items():
        b.inputs[k.replace('_', ' ')].default_value = v
    return m


def mottled(name, c1, c2, scale=3.0, rough=0.9, bump=0.3, stretch=(1, 1, 1), detail=8):
    """Two colours mixed by noise, with matching bumps."""
    m = material(name, c1, rough)
    n, l = m.node_tree.nodes, m.node_tree.links
    co = n.new('ShaderNodeTexCoord')
    mp = n.new('ShaderNodeMapping')
    mp.inputs['Scale'].default_value = stretch
    t = n.new('ShaderNodeTexNoise')
    t.inputs['Scale'].default_value = scale
    t.inputs['Detail'].default_value = detail
    r = n.new('ShaderNodeValToRGB')
    r.color_ramp.elements[0].position, r.color_ramp.elements[1].position = 0.35, 0.65
    r.color_ramp.elements[0].color, r.color_ramp.elements[1].color = (*c1, 1), (*c2, 1)
    b = n.new('ShaderNodeBump')
    b.inputs['Strength'].default_value = bump
    p = n['Principled BSDF']
    l.new(co.outputs['Object'], mp.inputs['Vector'])
    l.new(mp.outputs['Vector'], t.inputs['Vector'])
    l.new(t.outputs[0], r.inputs['Fac'])
    l.new(r.outputs['Color'], p.inputs['Base Color'])
    l.new(t.outputs[0], b.inputs['Height'])
    l.new(b.outputs['Normal'], p.inputs['Normal'])
    return m


def mesh(name, verts, faces, mat, smooth=False):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(map(float, v)) for v in verts], [], [tuple(map(int, f)) for f in faces])
    me.materials.append(mat)
    if smooth:
        me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
    me.update()
    o = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(o)
    return o


def tubes(name, segs, mat, sides=7):
    """One mesh of tapered tubes from (start, end, radius, end radius)."""
    v, f = [], []
    for a, b, r0, r1 in segs:
        d = (b - a).normalized()
        u = d.cross(Vector((0.31, 0.2, 0.93))).normalized()
        w = d.cross(u)
        n = len(v)
        for p, r in ((a, r0), (b, r1)):
            v += [p + (u * math.cos(2 * math.pi * i / sides) + w * math.sin(2 * math.pi * i / sides)) * r
                  for i in range(sides)]
        f += [(n + i, n + (i + 1) % sides, n + sides + (i + 1) % sides, n + sides + i) for i in range(sides)]
    return mesh(name, v, f, mat, True)


def scatter(name, points, shape, size, mats, seed, flat=0.0, axis=None):
    """Copies of a flat outline at the points with random orientation, one mesh per material.
    flat 1 keeps them horizontal; axis lets the outline's y direction point roughly there."""
    rng = np.random.default_rng(seed)
    pts = np.asarray([tuple(p) for p in points], float)
    shape = np.asarray(shape, float)
    n, k = len(pts), len(shape)
    normal = rng.normal(size=(n, 3)) * (1 - flat) + np.array([0, 0, 1.0]) * (flat * 4)
    normal /= np.linalg.norm(normal, axis=1)[:, None]
    along = rng.normal(size=(n, 3))
    if axis is not None:
        along = along * 0.45 + np.asarray(axis, float)
    along -= normal * (along * normal).sum(1)[:, None]
    along /= np.linalg.norm(along, axis=1)[:, None]
    side = np.cross(along, normal)
    s = size * rng.uniform(0.65, 1.25, n)
    v = pts[:, None] + s[:, None, None] * (shape[None, :, 0:1] * side[:, None] + shape[None, :, 1:2] * along[:, None])
    pick = rng.integers(0, len(mats), n)
    for i, m in enumerate(mats):
        q = v[pick == i]
        mesh(f'{name}{i}', q.reshape(-1, 3), np.arange(len(q) * k).reshape(-1, k), m)


def branches(p, d, length, radius, depth, rng, segs, tips, droop=0.0, spread=0.6):
    """Recursive tree; tips collects the points that carry leaves or blossom."""
    steps = 4
    for i in range(steps):
        d = (d + Vector([rng.gauss(0, 0.16) for _ in range(3)]) + Vector((0, 0, -droop))).normalized()
        q = p + d * (length / steps)
        r = radius * (1 - 0.35 / steps)
        segs.append((p.copy(), q.copy(), radius, r))
        if depth <= 1:
            tips.append((p + q) / 2)
        p, radius = q, r
        if depth and i:
            e = (d + Vector([rng.gauss(0, spread) for _ in range(3)])).normalized()
            branches(p, e, length * rng.uniform(0.5, 0.72), radius * 0.6, depth - 1, rng, segs, tips, droop, spread)
    if not depth:
        tips.append(p)


def rock(x, y, z, size, seed, mat, squash=(1, 1, 1), detail=0.045):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=6, radius=1)
    o = bpy.context.object
    off = Vector((seed * 7.3, seed * 3.1, seed * 1.7))
    for v in o.data.vertices:
        c = v.co.copy()
        big = noise.noise(c * 1.1 + off)
        edge = noise.voronoi(c * 1.6 + off)[0][0]
        fine = noise.fractal(c * 4 + off, 0.9, 2.1, 5)
        v.co = c * (0.85 + 0.38 * big + 0.28 * edge + detail * fine)
        v.co = Vector((v.co.x * squash[0], v.co.y * squash[1], v.co.z * squash[2])) * size
    o.data.polygons.foreach_set('use_smooth', [True] * len(o.data.polygons))
    o.data.materials.append(mat)
    o.location = (x, y, z)
    return o


def stone(name, base, light, moss, amount, scale=2.4):
    """Rock with moss on the upward faces."""
    m = mottled(name, base, light, scale, 0.92, 0.5)
    n, l = m.node_tree.nodes, m.node_tree.links
    p = n['Principled BSDF']
    old = p.inputs['Base Color'].links[0].from_socket
    geo = n.new('ShaderNodeNewGeometry')
    sep = n.new('ShaderNodeSeparateXYZ')
    t = n.new('ShaderNodeTexNoise')
    t.inputs['Scale'].default_value = 1.7
    add = n.new('ShaderNodeMath')
    r = n.new('ShaderNodeValToRGB')
    half = n.new('ShaderNodeMath')          # the ramp only takes values up to 1
    half.operation, half.inputs[1].default_value = 'MULTIPLY', 0.5
    r.color_ramp.elements[0].position = 0.66 - amount / 2
    r.color_ramp.elements[1].position = 0.75 - amount / 2
    mix = n.new('ShaderNodeMixRGB')
    mix.inputs['Color2'].default_value = (*moss, 1)
    l.new(geo.outputs['Normal'], sep.inputs[0])
    l.new(sep.outputs['Z'], add.inputs[0])
    l.new(t.outputs[0], add.inputs[1])
    l.new(add.outputs[0], half.inputs[0])
    l.new(half.outputs[0], r.inputs['Fac'])
    l.new(r.outputs['Color'], mix.inputs['Fac'])
    l.new(old, mix.inputs['Color1'])
    l.new(mix.outputs['Color'], p.inputs['Base Color'])
    return m


def light(kind, loc, energy, color, size=1.0, target=None):
    d = bpy.data.lights.new(kind, kind)
    d.energy, d.color = energy, color
    if kind == 'SUN':
        d.angle = size
    elif kind == 'AREA':
        d.size = size
    else:
        d.shadow_soft_size = size
    o = bpy.data.objects.new(kind, d)
    o.location = loc
    if target is not None:
        o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    bpy.context.collection.objects.link(o)


def sky(stops, strength, sun=None, glow=()):
    """Sky colour by elevation: list of (sine of elevation, colour); glow: (colour, power) round the sun."""
    w = bpy.data.worlds.new('sky')
    bpy.context.scene.world = w
    w.use_nodes = True
    n, l = w.node_tree.nodes, w.node_tree.links
    co = n.new('ShaderNodeTexCoord')
    sep = n.new('ShaderNodeSeparateXYZ')
    r = n.new('ShaderNodeValToRGB')
    e = r.color_ramp.elements
    e[0].position, e[0].color = stops[0][0], (*stops[0][1], 1)
    e[1].position, e[1].color = stops[-1][0], (*stops[-1][1], 1)
    for p, c in stops[1:-1]:
        e.new(p).color = (*c, 1)
    l.new(co.outputs['Generated'], sep.inputs[0])
    l.new(sep.outputs['Z'], r.inputs['Fac'])
    color = r.outputs['Color']
    for c, power in glow:
        mix = n.new('ShaderNodeMixRGB')
        mix.blend_type = 'ADD'
        mix.inputs['Color2'].default_value = (*c, 1)
        l.new(sun_glow(w.node_tree, co.outputs['Generated'], sun, 1, power), mix.inputs['Fac'])
        l.new(color, mix.inputs['Color1'])
        color = mix.outputs['Color']
    l.new(color, n['Background'].inputs['Color'])
    n['Background'].inputs['Strength'].default_value = strength


def camera(loc, target, lens=32, shift=0.0):
    c = bpy.data.cameras.new('cam')
    c.lens, c.shift_y, c.clip_end = lens, shift, 2000
    o = bpy.data.objects.new('cam', c)
    o.location = loc
    o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    bpy.context.collection.objects.link(o)
    bpy.context.scene.camera = o


def render(path, scale, samples, exposure, border=None):
    s = bpy.context.scene
    s.render.engine = 'CYCLES'
    s.cycles.device = 'CPU'
    s.cycles.samples = samples
    s.cycles.use_denoising = True
    s.cycles.max_bounces = 6
    s.render.resolution_x, s.render.resolution_y = int(W * scale), int(H * scale)
    s.view_settings.look = 'AgX - Medium High Contrast'
    s.view_settings.exposure = exposure
    s.render.image_settings.file_format = 'PNG'
    s.render.image_settings.color_mode = 'RGB'
    s.render.filepath = str(Path(path).resolve())
    if border:                              # only a part of the picture, for trying things out
        s.render.use_border = s.render.use_crop_to_border = True
        s.render.border_min_x, s.render.border_max_x, s.render.border_min_y, s.render.border_max_y = border
    bpy.ops.render.render(write_still=True)


def sun_glow(tree, vector, sun, sign, power):
    """1 towards the sun, falling off with the angle."""
    n, l = tree.nodes, tree.links
    dot, clip, pw = n.new('ShaderNodeVectorMath'), n.new('ShaderNodeMath'), n.new('ShaderNodeMath')
    dot.operation, clip.operation, pw.operation = 'DOT_PRODUCT', 'MAXIMUM', 'POWER'
    dot.inputs[1].default_value = Vector(sun).normalized() * sign
    clip.inputs[1].default_value, pw.inputs[1].default_value = 0, power
    l.new(vector, dot.inputs[0])
    l.new(dot.outputs['Value'], clip.inputs[0])
    l.new(clip.outputs[0], pw.inputs[0])
    return pw.outputs[0]


def haze(color, density, start=0.0, sun=None, sun_color=None, power=6):
    """Distance haze on every material of the scene; free of noise, unlike a real volume.
    With sun (a direction) it takes on sun_color on that side."""
    for m in bpy.data.materials:
        n, l = m.node_tree.nodes, m.node_tree.links
        out = next(k for k in n if k.type == 'OUTPUT_MATERIAL')
        old = out.inputs['Surface'].links[0].from_socket
        cam, sub, mul, ex = n.new('ShaderNodeCameraData'), n.new('ShaderNodeMath'), n.new('ShaderNodeMath'), n.new('ShaderNodeMath')
        em, mix, path, cond = n.new('ShaderNodeEmission'), n.new('ShaderNodeMixShader'), n.new('ShaderNodeLightPath'), n.new('ShaderNodeMath')
        sub.operation, sub.inputs[1].default_value, sub.use_clamp = 'SUBTRACT', start, False
        top = n.new('ShaderNodeMath')
        top.operation, top.inputs[1].default_value = 'MAXIMUM', 0
        mul.operation, mul.inputs[1].default_value = 'MULTIPLY', -density
        ex.operation = 'EXPONENT'
        inv = n.new('ShaderNodeMath')
        inv.operation, inv.inputs[0].default_value = 'SUBTRACT', 1
        cond.operation = 'MULTIPLY'
        em.inputs['Color'].default_value = (*color, 1)
        if sun:
            geo, cmix = n.new('ShaderNodeNewGeometry'), n.new('ShaderNodeMixRGB')
            cmix.inputs['Color1'].default_value, cmix.inputs['Color2'].default_value = (*color, 1), (*sun_color, 1)
            l.new(sun_glow(m.node_tree, geo.outputs['Incoming'], sun, -1, power), cmix.inputs['Fac'])
            l.new(cmix.outputs['Color'], em.inputs['Color'])
        l.new(cam.outputs['View Distance'], sub.inputs[0])
        l.new(sub.outputs[0], top.inputs[0])
        l.new(top.outputs[0], mul.inputs[0])
        l.new(mul.outputs[0], ex.inputs[0])
        l.new(ex.outputs[0], inv.inputs[1])
        l.new(inv.outputs[0], cond.inputs[0])
        l.new(path.outputs['Is Camera Ray'], cond.inputs[1])
        l.new(cond.outputs[0], mix.inputs['Fac'])
        l.new(old, mix.inputs[1])
        l.new(em.outputs[0], mix.inputs[2])
        l.new(mix.outputs[0], out.inputs['Surface'])


def grid(name, X, Y, Z, mat, smooth=True):
    """Height field as a mesh."""
    ny, nx = X.shape
    i = np.arange(nx * ny).reshape(ny, nx)
    quads = np.stack([i[:-1, :-1], i[:-1, 1:], i[1:, 1:], i[1:, :-1]], -1).reshape(-1, 4)
    return raw_mesh(name, np.stack([X, Y, Z], -1).reshape(-1, 3), quads, mat, smooth)


def raw_mesh(name, verts, faces, mat, smooth=False, colors=None):
    """Large meshes straight from arrays; colors is an optional colour per vertex ("Col")."""
    n, k = faces.shape
    me = bpy.data.meshes.new(name)
    me.vertices.add(len(verts))
    me.vertices.foreach_set('co', np.asarray(verts, np.float32).ravel())
    me.loops.add(n * k)
    me.loops.foreach_set('vertex_index', faces.astype(np.int32).ravel())
    me.polygons.add(n)
    me.polygons.foreach_set('loop_start', np.arange(0, n * k, k, dtype=np.int32))
    if smooth:
        me.polygons.foreach_set('use_smooth', np.ones(n, bool))
    if colors is not None:
        a = me.color_attributes.new('Col', 'FLOAT_COLOR', 'POINT')
        a.data.foreach_set('color', np.c_[colors, np.ones(len(verts))].astype(np.float32).ravel())
    me.materials.append(mat)
    me.update(calc_edges=True)
    o = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(o)
    return o


def painted(name, rough=0.8, **inputs):
    """Material that takes its colour from the vertices."""
    m = material(name, (1, 1, 1), rough, **inputs)
    a = m.node_tree.nodes.new('ShaderNodeVertexColor')
    a.layer_name = 'Col'
    m.node_tree.links.new(a.outputs['Color'], m.node_tree.nodes['Principled BSDF'].inputs['Base Color'])
    return m


def fbm(x, y, seed, octaves=6, gain=0.5, ridged=False):
    """Fractal gradient noise for whole arrays."""
    rng = np.random.default_rng(seed)
    total, amp, norm = np.zeros_like(x, dtype=float), 1.0, 0.0
    weight = 1.0
    for _ in range(octaves):
        g = rng.uniform(0, 2 * np.pi, (256, 256))
        x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
        fx, fy = x - x0, y - y0
        u, v = fx ** 3 * (fx * (fx * 6 - 15) + 10), fy ** 3 * (fy * (fy * 6 - 15) + 10)
        c = [[None, None], [None, None]]
        for i in (0, 1):
            for j in (0, 1):
                a = g[(y0 + j) & 255, (x0 + i) & 255]
                c[j][i] = np.cos(a) * (fx - i) + np.sin(a) * (fy - j)
        n = ((c[0][0] * (1 - u) + c[0][1] * u) * (1 - v) + (c[1][0] * (1 - u) + c[1][1] * u) * v) * 1.5
        if ridged:
            n = (1 - np.abs(n)) ** 2 * weight
            weight = np.clip(n * 1.6, 0, 1)
        total += n * amp
        norm += amp
        amp *= gain
        x, y = x * 2.03 + 17.1, y * 2.03 + 9.7
    return total / norm


# ---- Mountain View ---------------------------------------------------------
RAPIDS = ((17.5, 27), (34, 44), (56, 66), (84, 94))    # stretches of white water


def river_course(y):
    """Middle of the winding river and the factor from its width across to its width along x."""
    river = 5.0 * np.sin(y * 0.135 + 2.2) * np.clip(1.15 - y / 260, 0.5, 1) + 1.5 * np.sin(y * 0.29 + 0.5) + 0.8
    slope = 0.675 * np.cos(y * 0.135 + 2.2) + 0.435 * np.cos(y * 0.29 + 0.5)
    return river, 1 / np.sqrt(1 + slope ** 2)


def valley(x, y):
    """Terrain height in metres / 100 for the look down from the summit (camera above the origin)."""
    d = np.hypot(x, y)
    river, bend = river_course(y)
    off = np.abs(x - river) * bend          # distance from the middle of the river
    floor = np.abs(x - 2.4 * np.sin(y * 0.045 + 0.4))
    big = fbm(x * 0.034 + 60, y * 0.034 + 60, 21, 7, 0.5, True)
    side = np.clip((floor - 7) / 25, 0, 1) ** 0.9
    h = -11.5 + 0.45 * np.clip((off - 1.6) / 2.2, 0, 1) + side * (3 + 17 * big)
    h += 0.35 * fbm(x * 0.5 + 90, y * 0.5 + 90, 5, 4) * np.clip(off / 5 - 0.5, 0, 1)
    far = np.clip((y - 75) / 60, 0, 1)
    h += far * (3 + 17 * fbm(x * 0.022 + 30, y * 0.022 + 30, 33, 7, 0.5, True) * np.clip(0.05 + off / 75, 0, 1))
    near = np.clip(1 - (d - 5) / 16, 0, 1)  # keep the space in front of the ledge open
    return h * (1 - near) + np.minimum(h, -9.0 + 0.05 * d) * near, off, river


def mountain():
    rng = random.Random(5)
    sun = (0.045, 1.0, 0.040)               # just above the end of the valley
    sky([(0.0, (0.95, 0.50, 0.26)), (0.07, (0.80, 0.52, 0.40)), (0.22, (0.36, 0.42, 0.58)), (1.0, (0.10, 0.20, 0.42))], 0.62,
        sun, (((0.9, 0.45, 0.12), 14), ((1.0, 0.62, 0.22), 160), ((2.0, 1.4, 0.6), 1500)))
    disc = material('sun', (1.0, 0.80, 0.42), 1.0, 9.0)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=32, radius=33, location=[1500 * k for k in sun])
    bpy.context.object.data.materials.append(disc)
    # terrain, fine near the camera and coarse far away
    t = np.linspace(0, 1, 1100)
    ys = 2 + 238 * t ** 1.9
    us = np.linspace(-1, 1, 1300)
    Y = np.repeat(ys[:, None], len(us), 1)
    X = us[None, :] * (10 + Y * 0.95)
    Z, off, _ = valley(X, Y)
    gy, gx = np.gradient(Z)
    dx = np.gradient(X, axis=1)
    dy = np.gradient(Y, axis=0)
    slope = np.hypot(gx / dx, gy / dy)
    n = fbm(X * 0.9 + 20, Y * 0.9 + 20, 8, 4)
    soft = lambda a, b, v: np.clip((v - a) / (b - a), 0, 1)[..., None]
    c = np.array([0.055, 0.095, 0.025]) * (1 + 0.5 * n[..., None])
    c = c * (1 - soft(0.0, 0.5, n)) + np.array([0.12, 0.14, 0.04]) * soft(0.0, 0.5, n)
    gravel = soft(3.3, 2.5, off + 1.3 * n)
    meadow = soft(4.2, 2.4, off + 2 * n) * soft(-9.8, -10.9, Z)
    c = c * (1 - meadow) + np.array([0.085, 0.105, 0.045]) * meadow
    rocky = np.array([0.17, 0.155, 0.14]) * (1 + 0.55 * fbm(X * 2.2 + 9, Z * 3 + Y + 9, 3, 4)[..., None])
    pebbles = fbm(X * 5 + 3, Y * 5 + 3, 14, 3)[..., None]
    c = c * (1 - gravel) + np.array([0.20, 0.185, 0.165]) * (1 + 0.9 * pebbles) * gravel
    c_rock = np.maximum(soft(1.35, 2.0, slope + 0.5 * n), soft(1.5, 5.0, Z + 2.5 * n))
    c = c * (1 - c_rock) + rocky * c_rock
    snow = soft(5.0, 8.0, Z + 2.5 * n) * soft(1.9, 1.1, slope)
    c = c * (1 - snow) + np.array([0.80, 0.82, 0.86]) * snow
    i = np.arange(X.size).reshape(X.shape)
    quads = np.stack([i[:-1, :-1], i[:-1, 1:], i[1:, 1:], i[1:, :-1]], -1).reshape(-1, 4)
    raw_mesh('terrain', np.stack([X, Y, Z], -1).reshape(-1, 3), quads, painted('terrain', 0.95), True, np.clip(c.reshape(-1, 3), 0.005, 1))
    # river: calm stretches and rapids with foam and boulders
    v = np.linspace(8, 230, 2600) ** 1.0
    w = np.linspace(-2.6, 2.6, 60)
    YR, WR = np.meshgrid(v, w, indexing='ij')
    XR, bend = river_course(YR)
    XR = XR + WR / bend
    rapid = np.zeros_like(YR)
    for start, end in RAPIDS:
        rapid = np.maximum(rapid, np.clip((YR - start) / 3, 0, 1) * np.clip((end - YR) / 3, 0, 1))
    streak = 1.3 * fbm(WR * 3.4 + 50, YR * 0.75 + 50, 15, 5, 0.7)
    rapid *= np.clip(0.75 + 1.6 * fbm(WR * 1.1 + 20, YR * 0.35 + 20, 18, 3), 0, 1)
    foam = np.clip((streak + 0.42 * rapid - 0.30) / 0.30, 0, 1) * (0.10 + 0.85 * rapid)
    foam = np.maximum(foam, 0.35 * np.clip((np.abs(WR) - 1.55) / 0.25, 0, 1) * np.clip(streak * 4 + 0.6, 0, 1))
    ZR = -11.33 + 0.10 * rapid * fbm(WR * 3 + 9, YR * 1.6 + 9, 16, 4)
    i = np.arange(YR.size).reshape(YR.shape)
    quads = np.stack([i[:-1, :-1], i[:-1, 1:], i[1:, 1:], i[1:, :-1]], -1).reshape(-1, 4)
    col = np.array([0.012, 0.050, 0.058]) * (1 - foam[..., None]) + np.array([0.86, 0.90, 0.92]) * foam[..., None]
    water = painted('river', 0.12, IOR=1.33)
    raw_mesh('river', np.stack([XR, YR, ZR], -1).reshape(-1, 3), quads, water, True, col.reshape(-1, 3))
    boulder = stone('boulder', (0.085, 0.082, 0.078), (0.27, 0.255, 0.23), (0.05, 0.08, 0.02), -0.3)
    for start, end in RAPIDS:
        for _ in range(16):
            by = rng.uniform(start, end)
            bw = rng.uniform(-1.7, 1.7)
            rock(float(river_course(by)[0]) + bw, by, -11.33, rng.uniform(0.10, 0.27), rng.randrange(99), boulder, (1.1, 1, 0.8))
    # stony banks: many copies of a few stones, the big ones at the water's edge
    models = [rock(0, -50, 0, 1, 40 + k, boulder, (1.15, 1, 0.75), 0.07) for k in range(7)]
    for _ in range(2600):
        by = 13 + 80 * rng.random() ** 1.5
        middle, across = river_course(by)
        reach = 1.55 + abs(rng.gauss(0, 0.55))
        o = bpy.data.objects.new('stone', rng.choice(models).data)
        size = rng.uniform(0.035, 0.10) if rng.random() < 0.8 else rng.uniform(0.10, 0.26)
        o.location = (float(middle) + rng.choice((-1, 1)) * reach / float(across), by, -11.36 + 0.20 * max(0, reach - 1.6))
        o.scale = (size, size * rng.uniform(0.7, 1.2), size * rng.uniform(0.7, 1.1))
        o.rotation_euler = (rng.gauss(0, 0.2), rng.gauss(0, 0.2), rng.uniform(0, 6.28))
        bpy.context.collection.objects.link(o)
    # forest: small conifers
    g = np.random.default_rng(6)
    y = 6 + 105 * g.random(520000) ** 1.25
    x = g.uniform(-1, 1, len(y)) * (4 + y * 0.72)
    z, o, _ = valley(x, y)
    e = 0.15
    sl = np.hypot(valley(x + e, y)[0] - z, valley(x, y + e)[0] - z) / e
    dens = fbm(x * 0.35 + 70, y * 0.35 + 70, 12, 4)
    ok = (z > -11.32) & (z < 3.0 + 3 * dens) & (sl < 1.7) & (dens > -0.42 + 1.5 * np.clip(3.2 - o, 0, 1))
    x, y, z = x[ok], y[ok], z[ok]
    h = g.uniform(0.16, 0.30, len(x))
    k = 6
    a = np.arange(k) * 2 * np.pi / k
    rings = []
    for base, top, r in ((0.10, 0.62, 0.21), (0.42, 1.0, 0.15)):
        ring = np.stack([x[:, None] + h[:, None] * r * np.cos(a), y[:, None] + h[:, None] * r * np.sin(a), np.repeat((z + h * base)[:, None], k, 1)], -1)
        tip = np.stack([x, y, z + h * top], -1)[:, None]
        rings.append(np.concatenate([ring, tip], 1))
    v = np.concatenate(rings, 1)
    f = np.array([(j + s, (j + 1) % k + s, k + s) for s in (0, k + 1) for j in range(k)])
    f = (f[None] + (np.arange(len(x)) * 2 * (k + 1))[:, None, None]).reshape(-1, 3)
    tone = np.array([0.018, 0.048, 0.018]) + g.random((len(x), 1)) * np.array([0.035, 0.045, 0.012])
    raw_mesh('forest', v.reshape(-1, 3), f, painted('forest', 0.9), False, np.repeat(tone, 2 * (k + 1), 0))
    print('trees', len(x))
    # the summit in the foreground
    crag = stone('crag', (0.055, 0.050, 0.046), (0.20, 0.18, 0.155), (0.06, 0.08, 0.022), -0.08, 9)
    for px, py, pz, s, seed, sq in ((-1.20, 1.55, -1.18, 0.60, 3, (1.3, 0.9, 0.75)), (-0.35, 1.30, -1.36, 0.45, 5, (1.3, 0.9, 0.62)), (0.42, 1.22, -1.36, 0.40, 8, (1.4, 0.9, 0.55)),
                                    (1.25, 1.50, -1.20, 0.55, 9, (1.2, 0.9, 0.80)), (-1.58, 1.75, -0.86, 0.46, 11, (1.0, 0.9, 1.0)), (0.05, 1.05, -1.17, 0.28, 17, (1.6, 0.9, 0.5))):
        rock(px, py, pz, s, seed, crag, sq, 0.12)
    # wind-bent pine at the left
    bark = mottled('pinebark', (0.045, 0.028, 0.02), (0.12, 0.075, 0.05), 14, 0.9, 0.5)
    segs, tips = [], []
    p, d, r = Vector((-1.45, 1.70, -0.45)), Vector((0.12, 0, 1)), 0.055
    for k in range(9):
        q = p + d.normalized() * 0.17
        segs.append((p.copy(), q.copy(), r, r * 0.9))
        if k > 2:
            for _ in range(2):
                b = Vector((rng.uniform(0.2, 1.0) if rng.random() < 0.72 else -0.7, rng.uniform(-0.4, 0.4), rng.uniform(-0.05, 0.22))).normalized()
                branches(q, b, rng.uniform(0.28, 0.55), r * 0.42, 2, rng, segs, tips, -0.02, 0.35)
        p, r = q, r * 0.9
        d += Vector((rng.uniform(0.0, 0.16), 0, rng.uniform(-0.1, 0.05)))
    tubes('pine', segs, bark)
    pts = [t + Vector((rng.gauss(0, 0.030), rng.gauss(0, 0.030), abs(rng.gauss(0, 0.018)))) for t in tips for _ in range(75)]
    needle = [(0, -0.5), (0.05, 0), (0, 0.5), (-0.05, 0)]
    scatter('needles', pts, needle, 0.060, [material('needle', c, 0.6) for c in ((0.018, 0.060, 0.018), (0.035, 0.090, 0.025), (0.055, 0.115, 0.03))], 7, axis=(0, 0, 0.7))
    light('SUN', (28, 100, 27), 5.0, (1.0, 0.62, 0.32), 0.01, (0, 0, 0))
    light('SUN', (-30, -60, 60), 0.9, (0.72, 0.80, 1.0), 0.3, (0, 0, 0))
    haze((0.40, 0.42, 0.52), 0.0068, 14, sun, (1.0, 0.60, 0.32), 9)
    disc.node_tree.nodes['Mix Shader'].inputs['Fac'].links and disc.node_tree.links.remove(disc.node_tree.nodes['Mix Shader'].inputs['Fac'].links[0])
    disc.node_tree.nodes['Mix Shader'].inputs['Fac'].default_value = 0
    # clouds: flat soft banks between the slopes
    m = bpy.data.materials.new('cloud')
    m.use_nodes = True
    nn, l = m.node_tree.nodes, m.node_tree.links
    nn.clear()
    out, em, tr, mix = (nn.new('ShaderNode' + q) for q in ('OutputMaterial', 'Emission', 'BsdfTransparent', 'MixShader'))
    a = nn.new('ShaderNodeVertexColor')
    a.layer_name = 'Col'
    sep = nn.new('ShaderNodeSeparateColor')
    ramp = nn.new('ShaderNodeValToRGB')
    ramp.color_ramp.elements[0].color, ramp.color_ramp.elements[1].color = (0.62, 0.50, 0.52, 1), (1.0, 0.74, 0.50, 1)
    l.new(a.outputs['Color'], sep.inputs[0])
    l.new(sep.outputs['Red'], mix.inputs['Fac'])
    l.new(sep.outputs['Green'], ramp.inputs['Fac'])
    l.new(ramp.outputs['Color'], em.inputs['Color'])
    l.new(tr.outputs[0], mix.inputs[1])
    l.new(em.outputs[0], mix.inputs[2])
    l.new(mix.outputs[0], out.inputs['Surface'])
    for layer in range(14):
        X2, Y2 = np.meshgrid(np.linspace(-150, 150, 520), np.linspace(24, 200, 360))
        zc = -5.6 + layer * 0.16
        q = fbm(X2 * 0.045 + 100, Y2 * 0.075 + 100, 40, 6, 0.55)
        amount = np.clip((q - 0.05 - 0.028 * layer + 0.25 * np.clip((Y2 - 55) / 80, 0, 0.8)) / 0.20, 0, 1)
        amount *= np.clip((Y2 - 26) / 22, 0, 1) * 0.42
        warm = np.clip(0.15 + layer / 13 * 0.9 + 0.5 * q, 0, 1)
        o = grid('cloud', X2, Y2, np.full(X2.shape, zc) + 0.5 * q, m)
        a = o.data.color_attributes.new('Col', 'FLOAT_COLOR', 'POINT')
        a.data.foreach_set('color', np.stack([amount, warm, warm * 0, warm * 0 + 1], -1).astype(np.float32).ravel())
        o.visible_shadow = False
    bpy.context.scene.cycles.transparent_max_bounces = 32
    camera((0, 0, 0.0), (0, 10, -2.45), 27)


if __name__ == '__main__':
    scale = float(sys.argv[1]) if len(sys.argv) > 1 else 2
    samples = int(sys.argv[2]) if len(sys.argv) > 2 else 40
    out = Path(sys.argv[3]) if len(sys.argv) > 3 else Path('tools')
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mountain()
    render(out / 'mountain-source.png', scale, samples, 0.45)
