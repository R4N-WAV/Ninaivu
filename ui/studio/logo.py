"""The நினைவு logo as a moulded part. The letterforms come from a shaped, correct Tamil outline (Anek Tamil Expanded,
OFL) and are reworked as raster shapes, then traced into solid geometry.
echo   raised letters with their own repeats stepping away behind them, each lower and fainter: a delay, as an object
badge  cast nameplate: raised letters and rim in a sunk plate, a rivet at each end
both   the nameplate with the repeats inside it"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as ndi
from skimage import measure

WORD = "நினைவு"
K = 10   # px per unit


def letters(font_dir, size, w, h, dx=0.0, dy=0.0, round_=0.5):
    """coverage mask of the word centred in a w x h unit field; corners softened like a moulding"""
    f = ImageFont.truetype(os.path.join(font_dir, "AnekTamilExpanded-800.ttf"), round(size * K), layout_engine=ImageFont.Layout.RAQM)
    x0, y0, x1, y1 = f.getbbox(WORD)
    im = Image.new("L", (round(w * K), round(h * K)), 0)
    ImageDraw.Draw(im).text((w * K / 2 - (x0 + x1) / 2 + dx * K, h * K / 2 - (y0 + y1) / 2 + dy * K), WORD, font=f, fill=255)
    return ndi.gaussian_filter(np.asarray(im, np.float32) / 255, round_ * K)


def polys(mask, ox, oy, tol=0.35):
    out = []
    for c in measure.find_contours(np.pad(mask, 1), 0.5):
        c = measure.approximate_polygon(c, tol)[:-1]
        if len(c) > 5:
            out.append([(ox + (x - 1 + .5) / K, oy + (y - 1 + .5) / K) for y, x in c])
    return out

