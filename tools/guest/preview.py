"""a small z-buffered textured rasterizer for checking readers: meshes are (positions, uvs (0-1), triangles, PIL image)"""
import numpy as np
from PIL import Image

def render(meshes, path, size=500, yaw_list=(0, 90, 180)):
    allp = np.array([p for m in meshes for p in m[0]], dtype=float)
    lo, hi = allp.min(0), allp.max(0); centre = (lo + hi) / 2; span = (hi - lo).max()
    out = Image.new('RGB', (size * len(yaw_list), size), (30, 30, 36))
    for vi, yaw in enumerate(yaw_list):
        a = np.radians(yaw); rot = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])
        img = np.full((size, size, 3), (30, 30, 36), dtype=np.uint8); zb = np.full((size, size), -1e18)
        s = (size - 20) / span
        for pos, uvs, tris, tex in meshes:
            P = (np.array(pos, dtype=float) - centre) @ rot.T
            X = size / 2 + P[:, 0] * s; Y = size / 2 - P[:, 1] * s; Z = P[:, 2]
            T = np.asarray(tex.convert('RGB')) if tex is not None else None
            for t in tris:
                xs, ys = X[list(t)], Y[list(t)]
                x0, x1 = int(max(0, np.floor(xs.min()))), int(min(size - 1, np.ceil(xs.max())))
                y0, y1 = int(max(0, np.floor(ys.min()))), int(min(size - 1, np.ceil(ys.max())))
                if x0 > x1 or y0 > y1: continue
                gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
                (ax, bx, cx), (ay, by, cy) = xs, ys
                den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
                if abs(den) < 1e-9: continue
                w0 = ((by - cy) * (gx - cx) + (cx - bx) * (gy - cy)) / den
                w1 = ((cy - ay) * (gx - cx) + (ax - cx) * (gy - cy)) / den
                w2 = 1 - w0 - w1
                inside = (w0 >= 0) & (w1 >= 0) & (w2 >= 0)
                if not inside.any(): continue
                z = w0 * Z[t[0]] + w1 * Z[t[1]] + w2 * Z[t[2]]
                sub = zb[y0:y1 + 1, x0:x1 + 1]
                draw = inside & (z > sub)
                if T is not None:
                    uv = np.array([uvs[i] for i in t])
                    u = (w0 * uv[0, 0] + w1 * uv[1, 0] + w2 * uv[2, 0]) % 1.0
                    v = (w0 * uv[0, 1] + w1 * uv[1, 1] + w2 * uv[2, 1]) % 1.0
                    col = T[(v * T.shape[0]).astype(int).clip(0, T.shape[0] - 1), (u * T.shape[1]).astype(int).clip(0, T.shape[1] - 1)]
                else:
                    col = np.full(gx.shape + (3,), 180)
                img[y0:y1 + 1, x0:x1 + 1][draw] = col[draw]
                sub[draw] = z[draw]
        out.paste(Image.fromarray(img), (size * vi, 0))
    out.save(path)
