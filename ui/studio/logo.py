"""The நினைவு logo as a moulded part, all in the family of "echo letters": every idea is the word (or its first letter)
repeating itself. Letterforms start from a shaped, correct outline (Anek Tamil Expanded, OFL); everything after that is
drawn as raster shapes and traced into solid, stepped geometry.  build() -> [(polygons, height, material key)] back to front."""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as ndi
from skimage import measure

WORD, FIRST = "நினைவு", "நி"
K = 10   # px per unit


def letters(fd, size, w, h, dx=0.0, dy=0.0, word=WORD):
    f = ImageFont.truetype(os.path.join(fd, "AnekTamilExpanded-800.ttf"), round(size * K), layout_engine=ImageFont.Layout.RAQM)
    x0, y0, x1, y1 = f.getbbox(word)
    im = Image.new("L", (round(w * K), round(h * K)), 0)
    ImageDraw.Draw(im).text((w * K / 2 - (x0 + x1) / 2 + dx * K, h * K / 2 - (y0 + y1) / 2 + dy * K), word, font=f, fill=255)
    return np.asarray(im, np.float32) / 255


def soft(m, r=0.5):
    return ndi.gaussian_filter(m.astype(np.float32), r * K)


def polys(mask, tol=0.35):
    out = []
    for c in measure.find_contours(np.pad(soft(mask), 1), 0.5):
        c = measure.approximate_polygon(c, tol)[:-1]
        if len(c) > 5:
            out.append([((x - .5) / K, (y - .5) / K) for y, x in c])
    return out


def grow(m, r):
    return ndi.distance_transform_edt(m < .5) <= r * K


def warp(m, fn):
    """fn(x, y) in units from the field's centre -> where to read"""
    h, w = m.shape; yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    u, v = fn((xx - w / 2) / K, (yy - h / 2) / K)
    return ndi.map_coordinates(m, [v * K + h / 2, u * K + w / 2], order=1, mode="constant")


def grid(w, h):
    yy, xx = np.mgrid[0:round(h * K), 0:round(w * K)].astype(np.float32)
    return xx / K - w / 2, yy / K - h / 2


def sdpill(X, Y, hw, hh):
    return np.hypot(np.maximum(np.abs(X) - (hw - hh), 0), Y) - hh


def build(kind, fd, w, h):
    X, Y = grid(w, h)
    if kind == "echo":                       # the direction chosen: letters, three repeats
        L = [letters(fd, 47, w, h, dx=d - 6, dy=d * .42 - 2) for d in (13.5, 9, 4.5, 0)]
        return [(polys(m), z, c) for m, z, c in zip(L, (1.6, 3, 4.6, 7.6), ("pale", "mid", "dark", "top"))]
    if kind == "terrace":                    # the echo runs all the way round: a stepped island in the word's own shape
        m = letters(fd, 40, w, h)
        fill = lambda r: ndi.binary_fill_holes(grow(m, r))
        return [(polys(fill(r)), z, c) for r, z, c in ((13, 1.6, "pale"), (9, 3.2, "mid"), (5, 5, "dark"))] + [(polys(m), 8, "top")]
    if kind == "sunrise":                    # the word bent over its own repeats, like a rainbow of tape
        R, cy = 118.0, 104.0                 # radius of the word's middle line, centre below the field
        m = letters(fd, 41, w, h)
        rr = np.hypot(X, Y - cy); th = np.arctan2(X, cy - Y)
        word = warp(m, lambda x, y: (np.arctan2(x, cy - y) * R, R - np.hypot(x, y - cy)))
        a = np.abs(th) < .93
        rings = [(grow((np.abs(rr - r0) < 1.2) & (np.abs(th) < .80 - .035 * i), 1.5), z, c) for i, (r0, z, c) in enumerate(((90, 4.4, "dark"), (82.5, 3.2, "mid"), (75, 2.2, "amber")))]
        return [(polys(r & (Y < 36)), z, c) for r, z, c in rings] + [(polys(word), 7, "top")]
    if kind == "cassette":                   # the word is the tape between two hubs, inside the shell's window
        ring = lambda d, t: np.abs(sdpill(X, Y, 143 - d, 34 - d)) < t
        out = [(polys(ring(3, 2.2)), 5.6, "top"), (polys(sdpill(X, Y, 134, 25) < 0), 1.6, "dark")]
        for sx in (-1, 1):
            q, a = np.hypot(X - sx * 106, Y), np.arctan2(Y, X - sx * 106)
            teeth = (q < 12.5) & (q > 6) & (np.abs(((a + .3) / (np.pi / 3) + .5) % 1 - .5) < .17)
            out.append((polys(((q < 17) & (q > 11.5)) | teeth), 4.6, "amber"))
        return out + [(polys(letters(fd, 31, w, h)), 6.2, "top")]
    if kind == "slices":                     # the word, then ever thinner slices of itself, like a decaying repeat
        m = letters(fd, 38, w, h, dy=-15); ys = np.where((m > .5).any(1))[0]; y0, y1 = ys[0], ys[-1]; H = y1 - y0
        out, y = [(polys(m), 7, "top")], y1 + 2.4 * K
        for frac, z, c in ((.26, 5, "dark"), (.16, 3.6, "mid"), (.09, 2.4, "amber")):
            n = int(H * frac); s = np.zeros_like(m); src = m[y1 - int(H * .16) - n:y1 - int(H * .16)]
            s[int(y):int(y) + n] = src[:max(0, min(n, m.shape[0] - int(y)))]; out.append((polys(s), z, c)); y += n + 2.0 * K
        return out
    if kind == "emblem":                     # only the first letter, ringed by its own echoes
        m = letters(fd, 37, w, h, word=FIRST)
        fill = lambda r: ndi.binary_fill_holes(grow(m, r))
        band = lambda r, t: fill(r) & ~fill(r - t)
        return [(polys(band(r, 2.6)), z, c) for r, z, c in ((18, 1.8, "pale"), (13, 2.8, "mid"), (8.2, 4, "amber"))] + [(polys(fill(4)), 4.6, "dark"), (polys(m), 7.6, "top")]
    raise SystemExit(f"no logo '{kind}'")
