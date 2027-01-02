#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Palettes for the AGA screen: assets/aga0.pal (title) to aga6.pal (backgrounds 1 to 6).

Run from the repository root; needs numpy and Pillow. Each file holds 256 RGB colours and, for
every 15 bit colour rrrrrgggggbbbbb, the pen that comes closest (768 + 32768 bytes).
Pen 0 is black (border), 17 to 19 are the colours of the mouse pointer.
"""
import sys
from pathlib import Path
import numpy as np
from PIL import Image
from generate_tiles import unpack

FIXED = {0: (0, 0, 0), 17: (224, 64, 64), 18: (0, 0, 0), 19: (224, 224, 192)}
A = Path('assets')
rng = np.random.default_rng(1)


def sample(data, n):
    data = data.reshape(-1, data.shape[-1])
    data = data[data[:, 3] >= 128] if data.shape[1] == 4 and data[:, 3].min() < 128 else data
    return data[rng.integers(0, len(data), n), :3].astype(np.float32)


def raw(name, channels):
    return np.frombuffer((A / name).read_bytes(), np.uint8).reshape(-1, channels)


def tileset(i):
    return np.concatenate([np.array(t.resize((48, 60), Image.Resampling.BOX)).reshape(-1, 4) for t in unpack(A / f'tileset{i}.dat')])


def hud():
    text = Path('src/gameplay_ui.h').read_text()
    text = text[text.index('hud_marble[49152]={') + 19:]
    return np.array(text[:text.index('}')].split(','), np.uint8).reshape(-1, 3)


def kmeans(points, k, rounds=14):
    im = Image.fromarray(points.astype(np.uint8).reshape(1, -1, 3))
    c = np.array(im.quantize(k, Image.Quantize.MEDIANCUT).getpalette()[:3 * k], np.float32).reshape(-1, 3)
    c = np.vstack([c, points[rng.integers(0, len(points), k - len(c))]])
    for _ in range(rounds):
        near = nearest(points, c)
        for ch in range(3):
            total = np.bincount(near, points[:, ch], k)
            count = np.bincount(near, minlength=k)
            c[:, ch] = np.where(count, total / np.maximum(count, 1), c[:, ch])
        empty = np.flatnonzero(np.bincount(near, minlength=k) == 0)
        c[empty] = points[rng.integers(0, len(points), len(empty))]
    return c


def nearest(points, colours):
    w = np.sqrt(np.array([3, 5, 2], np.float32))
    p, c = points * w, colours * w
    out = np.empty(len(p), np.int64)
    for i in range(0, len(p), 8192):
        q = p[i:i + 8192]
        out[i:i + 8192] = ((c * c).sum(1) - 2 * q @ c.T).argmin(1)
    return out


def build(points):
    free = [i for i in range(256) if i not in FIXED]
    pal = np.zeros((256, 3), np.float32)
    pal[free] = kmeans(points, len(free))
    for i, c in FIXED.items():
        pal[i] = c
    pal = pal.round().astype(np.uint8)
    v = np.arange(32768)
    cube = np.stack([v >> 10, v >> 5 & 31, v & 31], 1) * 255 / 31
    return pal.tobytes() + nearest(cube.astype(np.float32), pal.astype(np.float32)).astype(np.uint8).tobytes()


if __name__ == '__main__':
    gold = np.array([[255, 235 - g, 140 - g] for g in range(48)] + [[255, 224, 121], [255, 214, 99], [160, 94, 15]], np.uint8)
    ui = [sample(np.concatenate([tileset(i) for i in (1, 2, 3, 4, 5)]), 42000),
          sample(raw('panel.rgb', 3), 7000), sample(raw('mb15.rgb', 3), 5000), sample(hud(), 5000), sample(gold, 2500)]
    (A / 'aga0.pal').write_bytes(build(sample(raw('title.rgb', 3), 60000)))
    for n in range(6):
        picture = sample(raw(f'background{n + 1 if n else ""}.rgba', 4), 34000)
        (A / f'aga{n + 1}.pal').write_bytes(build(np.concatenate([picture] + ui)))
