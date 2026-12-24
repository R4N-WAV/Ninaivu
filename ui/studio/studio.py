"""NINAIVU studio: real geometry in Blender 4.2 (Cycles), lit and developed exactly as the 4 UI KIT's
tools/light_panel/blender_panel.py (rig L1: same key, fill, studio reflections, tone curve). 1 unit = 1 px at 100 %.

Everything is built in window coordinates (origin top left, y down) and all objects keep their origin at the window
centre, so one print image per part (all face text is ink in the material, RENDERING_GUIDE section 7) maps onto any
surface by position alone.
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
UI = os.path.dirname(HERE)
ROOT = os.path.dirname(UI)
KIT = os.environ.get("NNV_KIT_ROOT", os.path.join(os.path.dirname(ROOT), "r4n-wav", "4-ui-kit"))
sys.path[:0] = [UI, os.path.join(KIT, "tools", "light_panel")]
import blender_panel as BP  # noqa: E402  the kit's rig: world(), tone_to_srgb8(), lin(), TOK

FONTS = os.path.join(UI, "fonts")
# The three heights compared for v0.4.0 (NNV_FACE_H); 544 ships. Rows on the kit's 4 px grid; opening, keys and type
# never change. main, tone, mark: centre lines; right: shift of ON, AMOUNT and the route pair; time: single TIME.
LAYOUTS = {560: dict(main=226, tone=456, mark=334, right=0, time=196),
           552: dict(main=222, tone=452, mark=332, right=-4, time=212),
           544: dict(main=218, tone=448, mark=328, right=-12, time=212)}
W, H = 1200, int(os.environ.get("NNV_FACE_H", "544"))
LAY = LAYOUTS[H]
P = 24.0                      # plate top; the cavity floor is at 0 (6 mm deep)
lin = BP.lin


# ------------------------------------------------------------------------------------------------ materials
def _noise(nt, scale, detail=3.0):
    tc = nt.nodes.new("ShaderNodeTexCoord")
    n = nt.nodes.new("ShaderNodeTexNoise")
    n.inputs["Scale"].default_value = scale; n.inputs["Detail"].default_value = detail
    nt.links.new(tc.outputs["Object"], n.inputs["Vector"])
    return n.outputs["Fac"]


def material(name, srgb, rough=0.6, metal=0.0, grain=0.03, bump=0.0, bump_scale=0.6, coat=0.0, aniso=0.0, emit=None, spec=None, sheet=None, glow=0.0):
    """sheet: a print image (RGBA, window coordinates) laid over the base colour as ink"""
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; b = nt.nodes["Principled BSDF"]
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["IOR"].default_value = 1.5
    if coat:
        b.inputs["Coat Weight"].default_value = coat; b.inputs["Coat Roughness"].default_value = 0.12
    if aniso:
        b.inputs["Anisotropic"].default_value = aniso
    if emit is not None:
        b.inputs["Emission Color"].default_value = (*emit, 1); b.inputs["Emission Strength"].default_value = 1.0
    base = (*lin(srgb), 1.0)
    col = None
    if grain:                                             # plate grain: albedo variation <= 3 %
        f = _noise(nt, 0.35)
        r = nt.nodes.new("ShaderNodeMapRange")
        r.inputs["From Min"].default_value = 0.3; r.inputs["From Max"].default_value = 0.7
        r.inputs["To Min"].default_value = 1 - grain; r.inputs["To Max"].default_value = 1 + grain
        nt.links.new(f, r.inputs["Value"])
        v = nt.nodes.new("ShaderNodeVectorMath"); v.operation = "SCALE"
        v.inputs[0].default_value = base[:3]
        nt.links.new(r.outputs["Result"], v.inputs["Scale"])
        col = v.outputs["Vector"]
    else:
        b.inputs["Base Color"].default_value = base
    if sheet is not None:
        tc = nt.nodes.new("ShaderNodeTexCoord")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (1 / W, 1 / H, 1); mp.inputs["Location"].default_value = (0.5, 0.5, 0)
        nt.links.new(tc.outputs["Object"], mp.inputs["Vector"])
        im = nt.nodes.new("ShaderNodeTexImage"); im.image = sheet; im.extension = "CLIP"; im.interpolation = "Cubic"
        nt.links.new(mp.outputs["Vector"], im.inputs["Vector"])
        mix = nt.nodes.new("ShaderNodeMix"); mix.data_type = "RGBA"
        mix.inputs["A"].default_value = base
        if col is not None:
            nt.links.new(col, mix.inputs["A"])
        nt.links.new(im.outputs["Color"], mix.inputs["B"]); nt.links.new(im.outputs["Alpha"], mix.inputs["Factor"])
        col = mix.outputs["Result"]
        rm = nt.nodes.new("ShaderNodeMix"); rm.data_type = "FLOAT"
        rm.inputs["A"].default_value = rough; rm.inputs["B"].default_value = 0.42
        nt.links.new(im.outputs["Alpha"], rm.inputs["Factor"]); nt.links.new(rm.outputs["Result"], b.inputs["Roughness"])
        if metal:
            mm = nt.nodes.new("ShaderNodeMix"); mm.data_type = "FLOAT"
            mm.inputs["A"].default_value = metal; mm.inputs["B"].default_value = 0.0
            nt.links.new(im.outputs["Alpha"], mm.inputs["Factor"]); nt.links.new(mm.outputs["Result"], b.inputs["Metallic"])
    if col is not None:
        nt.links.new(col, b.inputs["Base Color"])
        if glow:                                          # lit from behind: the print stays dark, the ground shines
            nt.links.new(col, b.inputs["Emission Color"]); b.inputs["Emission Strength"].default_value = glow
    if bump:
        f = _noise(nt, bump_scale, 4.0)
        bn = nt.nodes.new("ShaderNodeBump"); bn.inputs["Strength"].default_value = bump; bn.inputs["Distance"].default_value = 0.5
        nt.links.new(f, bn.inputs["Height"]); nt.links.new(bn.outputs["Normal"], b.inputs["Normal"])
    if sheet is not None and not glow:                    # print sits in the surface: pressed in, filled with ink
        press = nt.nodes.new("ShaderNodeBump"); press.invert = True
        press.inputs["Strength"].default_value = 0.55; press.inputs["Distance"].default_value = 0.8
        nt.links.new(im.outputs["Alpha"], press.inputs["Height"])
        if bump:
            nt.links.new(bn.outputs["Normal"], press.inputs["Normal"])
        nt.links.new(press.outputs["Normal"], b.inputs["Normal"])
    return m


def glass_alpha(hw, hh, k):
    """how much of the studio the pane reflects, 0..1"""
    yy, xx = np.mgrid[0:2 * hh * k, 0:2 * hw * k].astype(np.float32); u, v = xx / (2 * hw * k), yy / (2 * hh * k)
    st = lambda a, b, t: np.clip((t - a) / (b - a), 0, 1) ** 2 * (3 - 2 * np.clip((t - a) / (b - a), 0, 1))
    bow = v + .055 * np.sin(np.pi * u)                                    # the reflection's lower edge follows the curve
    a = .26 * st(.02, .05, v) * (1 - st(.20, .225, bow)) * (1 - .6 * u)       # window, upper left
    a += .07 * st(.80, .84, v - .03 * np.sin(np.pi * u)) * (1 - st(.93, .97, v))  # floor bounce
    a += .28 * (1 - st(.0, .035, u)) * st(.05, .2, v) * (1 - st(.8, .95, v))      # lit left edge
    return np.clip(a, 0, 1)


def glass(name, cx, cy, hw, hh):
    """a clear pane: see-through, with the studio window reflected in its curve and a little dirt-free sheen"""
    k = 4; im = Image.new("RGBA", (W * k, H * k), (255, 255, 255, 0)); a = glass_alpha(hw, hh, k)
    im.paste((255, 252, 240, 255), (round((cx - hw) * k), round((cy - hh) * k)), Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8), "L"))
    p = os.path.join(WORK, name + ".png"); os.makedirs(WORK, exist_ok=True); im.save(p)
    img = bpy.data.images.load(p); img.alpha_mode = "STRAIGHT"
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial"); tr = nt.nodes.new("ShaderNodeBsdfTransparent"); em = nt.nodes.new("ShaderNodeEmission")
    gl = nt.nodes.new("ShaderNodeBsdfGlossy"); gl.inputs["Roughness"].default_value = .06
    fr = nt.nodes.new("ShaderNodeFresnel"); fr.inputs["IOR"].default_value = 1.5
    tc = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (1 / W, 1 / H, 1); mp.inputs["Location"].default_value = (.5, .5, 0)
    ti = nt.nodes.new("ShaderNodeTexImage"); ti.image = img; ti.extension = "CLIP"
    a1 = nt.nodes.new("ShaderNodeMixShader"); a2 = nt.nodes.new("ShaderNodeMixShader"); lk = nt.links.new
    lk(tc.outputs["Object"], mp.inputs["Vector"]); lk(mp.outputs["Vector"], ti.inputs["Vector"])
    lk(fr.outputs[0], a1.inputs[0]); lk(tr.outputs[0], a1.inputs[1]); lk(gl.outputs[0], a1.inputs[2])
    lk(ti.outputs["Alpha"], a2.inputs[0]); lk(a1.outputs[0], a2.inputs[1]); lk(em.outputs[0], a2.inputs[2])
    lk(a2.outputs[0], out.inputs["Surface"])
    return m


# ------------------------------------------------------------------------------------------------ geometry
def xy(x, y):
    return x - W / 2, H / 2 - y


def rrect(x, y, w, h, r, n=10):
    r = min(r, w / 2, h / 2) if not isinstance(r, (list, tuple)) else r
    rs = r if isinstance(r, (list, tuple)) else [r] * 4           # tl, tr, br, bl
    pts = []
    for (cx, cy, a0), rr in zip([(x, y, 180), (x + w, y, 270), (x + w, y + h, 0), (x, y + h, 90)], rs):
        ox = cx + (rr if a0 in (180, 90) else -rr); oy = cy + (rr if a0 in (180, 270) else -rr)
        for i in range(n + 1 if rr > 0 else 1):
            a = math.radians(a0 + 90 * i / n)
            pts.append((ox + rr * math.cos(a), oy + rr * math.sin(a)))
    return pts


def circle(cx, cy, r, n=96):
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def _link(name, data, mat, parent=None):
    o = bpy.data.objects.new(name, data); bpy.context.scene.collection.objects.link(o)
    if mat is not None:
        o.data.materials.append(mat)
    if parent is not None:
        o.parent = parent
    return o


def slab(name, outline, z0, z1, mat, bevel=1.0, holes=(), parent=None, segs=4):
    """a flat part with rounded edges and any number of openings"""
    cu = bpy.data.curves.new(name, "CURVE"); cu.dimensions = "2D"; cu.fill_mode = "BOTH"
    h = z1 - z0; bevel = min(bevel, h / 2 - 1e-3)
    for poly in [outline, *holes]:
        sp = cu.splines.new("POLY"); sp.points.add(len(poly) - 1); sp.use_cyclic_u = True
        for p, (x, y) in zip(sp.points, poly):
            X, Y = xy(x, y); p.co = (X, Y, 0, 1)
    cu.extrude = h / 2 - bevel; cu.bevel_depth = bevel; cu.bevel_resolution = segs; cu.offset = -bevel
    o = _link(name, cu, mat, parent); o.location = (0, 0, (z0 + z1) / 2)
    return o


def shapes(name, polys, z0, z1, mat, bevel=0.5, parent=None):
    """a flat part from any set of outlines (holes included)"""
    return slab(name, polys[0], z0, z1, mat, bevel=bevel, holes=polys[1:], parent=parent, segs=3)


def lathe(name, cx, cy, profile, mat, flutes=0, depth=0.0, sharp=1.0, seg=None, angle=0.0, parent=None):
    """profile: [(radius, z, flute 0..1)] from the foot up to the centre; angle in degrees clockwise from 12 o'clock"""
    seg = seg or max(160, flutes * 8)
    X, Y = xy(cx, cy); vs, fs = [], []
    for r, z, f in profile:
        for i in range(seg):
            t = 2 * math.pi * i / seg
            c = (0.5 + 0.5 * math.cos(flutes * t)) ** sharp if flutes else 0.0
            rr = r - depth * f * c
            a = t - math.radians(angle)
            vs.append((X + rr * math.sin(a) * 1.0, Y + rr * math.cos(a), z))
    n = len(profile)
    for j in range(n - 1):
        for i in range(seg):
            i2 = (i + 1) % seg
            fs.append((j * seg + i, (j + 1) * seg + i, (j + 1) * seg + i2, j * seg + i2))
    me = bpy.data.meshes.new(name); me.from_pydata(vs, [], fs); me.update()
    for p in me.polygons:
        p.use_smooth = True
    o = _link(name, me, mat, parent)
    # keep hard profile corners
    me.set_sharp_from_angle(angle=math.radians(32))
    # normals outwards
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode="OBJECT"); o.select_set(False)
    return o


def drum(name, x0, x1, cy, R, zfront, mat, half=62.0, ribs=0, depth=0.0, parent=None, flat=1.0):
    """the visible part of a wheel lying in the panel, axis along x; ribs per turn for the thumb edge"""
    n = 240; vs, fs = [], []
    for i in range(n + 1):
        t = math.radians(-half + 2 * half * i / n)
        r = R - (depth * (0.5 + 0.5 * math.cos(ribs * t)) ** .6 if ribs else 0)
        for x in (x0, x1):
            X, Y = xy(x, cy + r * math.sin(t)); vs.append((X, Y, zfront - flat * (R - r * math.cos(t))))
    for i in range(n):
        fs.append((2 * i, 2 * i + 2, 2 * i + 3, 2 * i + 1))
    me = bpy.data.meshes.new(name); me.from_pydata(vs, [], fs); me.update()
    for f in me.polygons:
        f.use_smooth = True
    return _link(name, me, mat, parent)


def bar(name, cx, cy, angle, r0, r1, width, z0, z1, mat, bevel=0.4, parent=None, w2=None):
    """a pointer: a slab from radius r0 to r1 at an angle clockwise from 12 o'clock"""
    a = math.radians(angle); s, c = math.sin(a), -math.cos(a); nx, ny = math.cos(a), math.sin(a)
    w0, w1 = width / 2, (w2 if w2 is not None else width) / 2
    pts = [(cx + s * r0 + nx * w0, cy + c * r0 + ny * w0), (cx + s * r1 + nx * w1, cy + c * r1 + ny * w1),
           (cx + s * r1 - nx * w1, cy + c * r1 - ny * w1), (cx + s * r0 - nx * w0, cy + c * r0 - ny * w0)]
    return slab(name, pts, z0, z1, mat, bevel=bevel, parent=parent, segs=2)


def screw(cx, cy, z, mat, dark, r=6.5, slot=35, parent=None):
    lathe("screw", cx, cy, [(r, z - 0.5, 0), (r, z + 0.8, 0), (r * .8, z + 1.8, 0), (0.01, z + 2.2, 0)], mat, parent=parent)
    bar("slot", cx, cy, slot, -r * .72, r * .72, 1.5, z + 1.7, z + 2.35, dark, bevel=0.05, parent=parent)


def empty(name, dx=0.0, dy=0.0, dz=0.0):
    e = bpy.data.objects.new(name, None); bpy.context.scene.collection.objects.link(e)
    e.location = (dx, -dy, dz)
    return e


# ------------------------------------------------------------------------------------------------ print
_FC = {}


def font(file, px):
    k = (file, px)
    if k not in _FC:
        _FC[k] = ImageFont.truetype(os.path.join(FONTS, file + ".ttf"), px, layout_engine=ImageFont.Layout.RAQM)
    return _FC[k]


def width_of(text, file, size, track):
    f = font(file, 200)
    return (f.getlength(text) + track * 200 * (len(text) - 1)) * size / 200


def ladder(text, size, weight, track, slot):
    for fam in ("ArchivoExpanded", "Archivo", "ArchivoNarrow"):
        if width_of(text, f"{fam}-{weight}", size, track) <= slot + .01:
            return f"{fam}-{weight}"
    raise SystemExit(f"'{text}' does not fit {slot}px")


class Sheet:
    """ink for one part, drawn at 4 px per unit"""
    K = 4

    def __init__(self, ink):
        self.img = Image.new("RGBA", (W * self.K, H * self.K), (*ink, 0)); self.ink = ink
        self.boxes = []                                            # (text, x0, y0, x1, y1) for the layout checks

    def _paste(self, mask, col, at=(0, 0)):
        self.img.paste((*col, 255), (at[0], at[1], at[0] + mask.width, at[1] + mask.height), mask)

    def text(self, s, x, y, size, file=None, track=0.0, col=None, anchor="m", weight=600, slot=None):
        """y is the centre of the capitals"""
        if file is None:
            file = ladder(s, size, weight, track, slot or 1e9)
        k = self.K; f = font(file, max(1, round(size * k)))
        w = width_of(s, file, size, track)
        x0 = x - {"m": w / 2, "l": 0, "r": w}[anchor]
        pad = round(size * k)
        ox, oy = math.floor(x0 * k) - pad, math.floor((y - size) * k) - pad
        m = Image.new("L", (math.ceil(w * k) + 2 * pad, 2 * round(size * k) + 2 * pad), 0); d = ImageDraw.Draw(m)
        by = (y + 0.345 * size) * k - oy
        if track:
            cx = x0 * k - ox
            for ch in s:
                d.text((cx, by), ch, font=f, fill=255, anchor="ls"); cx += f.getlength(ch) + track * size * k
        else:
            d.text((x0 * k - ox, by), s, font=f, fill=255, anchor="ls")
        self._paste(m, col or self.ink, (ox, oy))
        self.boxes.append((s, x0, y - size * .36, x0 + w, y + size * .36))
        return w

    def draw(self, fn, col=None):
        """fn(ImageDraw, k) paints a mask in white"""
        m = Image.new("L", self.img.size, 0); fn(ImageDraw.Draw(m), self.K); self._paste(m, col or self.ink)

    def scale(self, cx, cy, R, marks, minor=None, size=12, file="Archivo-600", col=None, sweep=270.0, tick=(4, 7), gap=7, rtext=None):
        """marks: [(u 0..1, text)], minor: list of u"""
        def ln(d, k):
            for u, major in [(u, False) for u in (minor or [])] + [(u, True) for u, _ in marks]:
                a = math.radians(-sweep / 2 + sweep * u); s, c = math.sin(a), -math.cos(a)
                r0, r1 = R + 3, R + 3 + (tick[1] if major else tick[0])
                d.line([((cx + s * r0) * k, (cy + c * r0) * k), ((cx + s * r1) * k, (cy + c * r1) * k)], fill=255, width=round((1.7 if major else 1.1) * k))
        self.draw(ln, col)
        for u, t in marks:
            if not t:
                continue
            a = math.radians(-sweep / 2 + sweep * u); s, c = math.sin(a), -math.cos(a)
            w = width_of(t, file, size, 0); r = R + 3 + tick[1] + gap * 0.35
            # push the text box out along the radius until it clears the tick
            ext = abs(s) * w / 2 + abs(c) * size * .36
            self.text(t, cx + s * (r + ext), cy + c * (r + ext), size, file=file, col=col)

    def overlaps(self):
        """pairs of printed texts that touch (2 px clearance): must be empty"""
        b = self.boxes; out = []
        for i in range(len(b)):
            for j in range(i):
                p, q = b[i], b[j]
                if min(p[3], q[3]) - max(p[1], q[1]) > -2 and min(p[4], q[4]) - max(p[2], q[2]) > -2:
                    out.append((p[0], q[0], round(p[1]), round(p[2])))
        return out

    def image(self, name):
        for o in self.overlaps():
            print("PRINT OVERLAP", name, o)
        p = os.path.join(WORK, name + ".png"); os.makedirs(WORK, exist_ok=True); self.img.save(p)
        im = bpy.data.images.load(p); im.colorspace_settings.name = "sRGB"; im.alpha_mode = "STRAIGHT"
        return im


WORK = os.path.join(UI, "work", f"studio-{os.getpid()}")   # own folder: renders may run side by side


# ------------------------------------------------------------------------------------------------ studio
def begin(samples=32, scale=2.0, tilt=0.0, persp=0.0, aim=0.0, transparent=False, region=None):
    """rig L1. tilt/persp/aim only for the study that asks for an exception to the frontal camera."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene; rig = BP.TOK["rig"]; k = rig["key"]
    sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"
    sc.view_settings.view_transform = "Standard"; sc.view_settings.look = "None"
    sc.render.resolution_x, sc.render.resolution_y = round(W * scale), round(H * scale)
    sc.cycles.max_bounces = 3; sc.cycles.diffuse_bounces = 2; sc.cycles.glossy_bounces = 2; sc.cycles.transmission_bounces = 0
    sc.cycles.caustics_reflective = False; sc.cycles.caustics_refractive = False
    sc.cycles.samples = samples; sc.cycles.use_denoising = True
    sc.render.film_transparent = transparent
    if region:
        x, y, w, h = region
        sc.render.use_border = True; sc.render.use_crop_to_border = True
        e = .02 / scale                                   # Blender cuts borders down to whole pixels: stay just inside
        sc.render.border_min_x, sc.render.border_max_x = (x + e) / W, (x + w + e) / W
        sc.render.border_min_y, sc.render.border_max_y = 1 - (y + h - e) / H, 1 - (y - e) / H
    cam = bpy.data.cameras.new("cam"); cam.clip_end = 20000
    co = bpy.data.objects.new("cam", cam); sc.collection.objects.link(co); sc.camera = co
    if persp:
        cam.type = "PERSP"; dist = persp
        cam.sensor_width = 36; cam.lens = 36 * dist / W
        t = math.radians(tilt)
        co.location = (0, -math.sin(t) * dist + aim, math.cos(t) * dist + P); co.rotation_euler = (t, 0, 0)
    else:
        cam.type = "ORTHO"; cam.ortho_scale = W; co.location = (0, 0, 5000)
    az, el = math.radians(k["azimuthDeg"]), math.radians(k["elevationDeg"])
    kd = (math.cos(az) * math.cos(el), math.sin(az) * math.cos(el), math.sin(el))
    sun = bpy.data.lights.new("key", "SUN"); sun.energy = k["diffuseGain"] * math.pi
    sun.angle = 2 * k["angularRadiusRad"]; sun.color = tuple(k["diffuseColour"])
    so = bpy.data.objects.new("key", sun); sc.collection.objects.link(so)
    so.rotation_euler = (0.0, math.acos(kd[2]), math.atan2(kd[1], kd[0])); so.visible_glossy = False
    BP.world(sc, rig, kd)
    return sc


def develop(path):
    """render and develop with the kit's one tone curve; returns the linear image"""
    sc = bpy.context.scene
    exr = path[:-4] + ".exr"
    sc.render.image_settings.file_format = "OPEN_EXR"; sc.render.image_settings.color_depth = "32"
    sc.render.image_settings.color_mode = "RGBA"
    sc.render.filepath = exr
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(exr)
    a = np.array(im.pixels[:], np.float32).reshape(im.size[1], im.size[0], 4)[::-1]
    os.remove(exr)
    al = a[..., 3:]; rgb = a[..., :3]
    if sc.render.film_transparent:
        rgb = np.where(al > 1e-4, rgb / np.maximum(al, 1e-4), 0)
        out = np.concatenate([BP.tone_to_srgb8(rgb), (np.clip(al, 0, 1) * 255 + .5).astype(np.uint8)], -1)
        Image.fromarray(out, "RGBA").save(path)
    else:
        Image.fromarray(BP.tone_to_srgb8(rgb)).save(path)
    print("rendered", path, a.shape[1], "x", a.shape[0])
