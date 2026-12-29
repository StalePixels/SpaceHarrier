"""Shades from the original's dither: what the painting programs share."""
import numpy as np


def rgb(r, g, b):
    """A colour of the Next from three levels, 0 to 7."""
    return tuple((v * 255 + 3) // 7 for v in (r, g, b))


def mix(a, b, n):
    """n steps from colour a to colour b, in levels."""
    return [tuple(int(a[k] + (b[k] - a[k]) * i / (n - 1) + .5) for k in range(3)) for i in range(n)]


def density(ink):
    """How much ink is round each pixel, 0 to 1. The pixel itself counts most."""
    p = np.pad(ink.astype(float), 1, mode='edge')
    w = ((1, 2, 1), (2, 4, 2), (1, 2, 1))
    return sum(w[y][x] * p[y:y + ink.shape[0], x:x + ink.shape[1]] for y in range(3) for x in range(3)) / 16


def gaps(solid, least):
    """What is not solid, in connected parts of at least `least` pixels."""
    h, w = solid.shape
    seen, out = solid.copy(), np.zeros_like(solid, bool)
    for sy in range(h):
        for sx in range(w):
            if seen[sy, sx]:
                continue
            todo, part = [(sy, sx)], []
            seen[sy, sx] = True
            while todo:
                y, x = todo.pop()
                part.append((y, x))
                for v, u in ((y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)):
                    if 0 <= v < h and 0 <= u < w and not seen[v, u]:
                        seen[v, u] = True
                        todo.append((v, u))
            if len(part) >= least:
                for y, x in part:
                    out[y, x] = True
    return out
