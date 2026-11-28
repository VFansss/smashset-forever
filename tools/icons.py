"""Platform icon generator for SmashSet Forever (pure Python 3 standard library).

Rasterizes the master logo `media/logo.svg` and writes committed, platform-specific icon files:

    windows  packaging/windows/smashset.ico            (16..256, embedded in smashset.exe via smashset.rc)
    linux    packaging/linux/icons/hicolor/<N>x<N>/apps/smashset-forever.png + scalable SVG
    macos    packaging/macos/smashset.icns
    web      web/favicon.ico, web/apple-touch-icon.png, web/icon-192.png, web/icon-512.png
    android  android/app/src/main/res/mipmap-<density>/ic_launcher.png

Only the SVG subset used by the logo is supported: a square `viewBox`, `<polygon>` with a solid `#rrggbb`
or `url(#id)` fill and an optional solid stroke, and `<linearGradient gradientUnits="userSpaceOnUse">`.
Anything else fails loudly instead of rendering wrongly.

Invoked through `py build.py icons [platform ...]`.
"""

from __future__ import annotations

import math
import pathlib
import shutil
import struct
import xml.etree.ElementTree as ET
import zlib
from dataclasses import dataclass

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
LOGO_SVG = REPO_ROOT / "media" / "logo.svg"
SVG_NS = "{http://www.w3.org/2000/svg}"
PLATFORMS = ("windows", "linux", "macos", "web", "android")

RGB = tuple[float, float, float]


class IconError(RuntimeError):
    """Unsupported SVG input or failed icon generation."""


# --------------------------------------------------------------------------------------------- SVG model


@dataclass(frozen=True)
class Gradient:
    x1: float
    y1: float
    x2: float
    y2: float
    stops: tuple[tuple[float, RGB], ...]

    def color_at(self, x: float, y: float) -> RGB:
        dx, dy = self.x2 - self.x1, self.y2 - self.y1
        length2 = dx * dx + dy * dy
        t = 0.0 if length2 == 0 else ((x - self.x1) * dx + (y - self.y1) * dy) / length2
        t = min(1.0, max(0.0, t))
        stops = self.stops
        if t <= stops[0][0]:
            return stops[0][1]
        for (o0, c0), (o1, c1) in zip(stops, stops[1:]):
            if t <= o1:
                k = 0.0 if o1 == o0 else (t - o0) / (o1 - o0)
                return (c0[0] + (c1[0] - c0[0]) * k, c0[1] + (c1[1] - c0[1]) * k, c0[2] + (c1[2] - c0[2]) * k)
        return stops[-1][1]


@dataclass(frozen=True)
class Shape:
    points: tuple[tuple[float, float], ...]
    fill: Gradient | RGB
    stroke: RGB | None
    stroke_width: float


def _hex(value: str) -> RGB:
    value = value.strip()
    if len(value) != 7 or not value.startswith("#"):
        raise IconError(f"Unsupported color '{value}' (expected #rrggbb).")
    return (int(value[1:3], 16), int(value[3:5], 16), int(value[5:7], 16))


def load_svg(path: pathlib.Path = LOGO_SVG) -> tuple[float, list[Shape]]:
    """Returns (viewBox size, shapes in paint order)."""
    root = ET.parse(path).getroot()
    vb = [float(v) for v in root.get("viewBox", "").split()]
    if len(vb) != 4 or vb[0] != 0 or vb[1] != 0 or vb[2] != vb[3]:
        raise IconError(f"{path.name}: viewBox must be '0 0 N N' (square).")
    gradients: dict[str, Gradient] = {}
    for grad in root.iter(f"{SVG_NS}linearGradient"):
        if grad.get("gradientUnits") != "userSpaceOnUse":
            raise IconError(f"Gradient '{grad.get('id')}' must use gradientUnits='userSpaceOnUse'.")
        stops = tuple(
            (float(s.get("offset", "0")), _hex(s.get("stop-color", ""))) for s in grad.iter(f"{SVG_NS}stop")
        )
        if not stops:
            raise IconError(f"Gradient '{grad.get('id')}' has no stops.")
        gradients[grad.get("id", "")] = Gradient(
            float(grad.get("x1", "0")), float(grad.get("y1", "0")),
            float(grad.get("x2", "0")), float(grad.get("y2", "0")), stops,
        )
    shapes: list[Shape] = []
    for el in root.iter():
        tag = el.tag.replace(SVG_NS, "")
        if tag in ("svg", "title", "defs", "linearGradient", "stop"):
            continue
        if tag != "polygon":
            raise IconError(f"Unsupported SVG element <{tag}> in {path.name}.")
        nums = [float(n) for n in el.get("points", "").replace(",", " ").split()]
        points = tuple(zip(nums[0::2], nums[1::2]))
        fill_attr = el.get("fill", "")
        if fill_attr.startswith("url(#"):
            gid = fill_attr[5:-1]
            if gid not in gradients:
                raise IconError(f"Unknown gradient reference '{gid}'.")
            fill: Gradient | RGB = gradients[gid]
        else:
            fill = _hex(fill_attr)
        stroke_attr = el.get("stroke")
        shapes.append(
            Shape(points, fill, _hex(stroke_attr) if stroke_attr else None, float(el.get("stroke-width", "0")))
        )
    return vb[2], shapes


# --------------------------------------------------------------------------------------------- rasterizer


def _fill_polygon(buf: list[list[float] | None], size: int, pts: list[tuple[float, float]], color_fn) -> None:
    """Even-odd scanline fill at pixel centers; buf holds [r, g, b] per opaque pixel or None."""
    ys = [p[1] for p in pts]
    y_start = max(0, math.ceil(min(ys) - 0.5))
    y_end = min(size - 1, math.floor(max(ys) - 0.5))
    n = len(pts)
    for py in range(y_start, y_end + 1):
        cy = py + 0.5
        xs = []
        for i in range(n):
            (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
            if (y0 <= cy < y1) or (y1 <= cy < y0):
                xs.append(x0 + (cy - y0) * (x1 - x0) / (y1 - y0))
        xs.sort()
        row = py * size
        for a, b in zip(xs[0::2], xs[1::2]):
            for px in range(max(0, math.ceil(a - 0.5)), min(size - 1, math.floor(b - 0.5)) + 1):
                buf[row + px] = color_fn(px + 0.5, cy)


def _stroke_polys(pts: tuple[tuple[float, float], ...], width: float) -> list[list[tuple[float, float]]]:
    """Approximates a round-joined closed stroke as edge quads plus octagonal joins."""
    half = width / 2
    polys = []
    n = len(pts)
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        dx, dy = x1 - x0, y1 - y0
        length = math.hypot(dx, dy) or 1.0
        nx, ny = -dy / length * half, dx / length * half
        polys.append([(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)])
    for x, y in pts:
        polys.append([(x + half * math.cos(a * math.pi / 4), y + half * math.sin(a * math.pi / 4)) for a in range(8)])
    return polys


def render_rgba(size: int, background: RGB | None = None, svg: pathlib.Path = LOGO_SVG) -> bytes:
    """Renders the logo to size x size RGBA8 (supersampled, box-filtered)."""
    view, shapes = load_svg(svg)
    ss = 8 if size <= 64 else 4 if size <= 256 else 2
    hi = size * ss
    scale = hi / view
    buf: list = [None] * (hi * hi)
    for shape in shapes:
        pts = [(x * scale, y * scale) for x, y in shape.points]
        fill = shape.fill
        if isinstance(fill, Gradient):
            color_fn = lambda x, y, g=fill: g.color_at(x / scale, y / scale)  # noqa: E731
        else:
            color_fn = lambda x, y, c=fill: c  # noqa: E731
        _fill_polygon(buf, hi, pts, color_fn)
        if shape.stroke is not None and shape.stroke_width > 0:
            stroke = shape.stroke
            for poly in _stroke_polys(tuple(pts), shape.stroke_width * scale):
                _fill_polygon(buf, hi, poly, lambda x, y, c=stroke: c)

    out = bytearray(size * size * 4)
    area = ss * ss
    for oy in range(size):
        for ox in range(size):
            r = g = b = 0.0
            covered = 0
            for sy in range(ss):
                base = (oy * ss + sy) * hi + ox * ss
                for sx in range(ss):
                    px = buf[base + sx]
                    if px is not None:
                        r += px[0]
                        g += px[1]
                        b += px[2]
                        covered += 1
            alpha = covered / area
            if background is not None:
                inv = area - covered
                r += background[0] * inv
                g += background[1] * inv
                b += background[2] * inv
                covered, alpha = area, 1.0
            i = (oy * size + ox) * 4
            if covered:
                out[i] = round(r / covered)
                out[i + 1] = round(g / covered)
                out[i + 2] = round(b / covered)
                out[i + 3] = round(alpha * 255)
    return bytes(out)


# --------------------------------------------------------------------------------------------- encoders


def encode_png(size: int, rgba: bytes) -> bytes:
    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    stride = size * 4
    raw = b"".join(b"\x00" + rgba[y * stride:(y + 1) * stride] for y in range(size))
    ihdr = struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")


def encode_ico(pngs: dict[int, bytes]) -> bytes:
    """ICO container with PNG-compressed entries (supported by Windows Vista+ and windres)."""
    sizes = sorted(pngs)
    header = struct.pack("<HHH", 0, 1, len(sizes))
    offset = 6 + 16 * len(sizes)
    entries, blobs = b"", b""
    for s in sizes:
        data = pngs[s]
        dim = 0 if s >= 256 else s
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset)
        blobs += data
        offset += len(data)
    return header + entries + blobs


ICNS_TYPES = {16: b"icp4", 32: b"icp5", 64: b"icp6", 128: b"ic07", 256: b"ic08", 512: b"ic09", 1024: b"ic10"}


def encode_icns(pngs: dict[int, bytes]) -> bytes:
    body = b"".join(ICNS_TYPES[s] + struct.pack(">I", len(pngs[s]) + 8) + pngs[s] for s in sorted(pngs))
    return b"icns" + struct.pack(">I", len(body) + 8) + body


# --------------------------------------------------------------------------------------------- platforms


class _Cache:
    def __init__(self) -> None:
        self._png: dict[tuple[int, RGB | None], bytes] = {}

    def png(self, size: int, background: RGB | None = None) -> bytes:
        key = (size, background)
        if key not in self._png:
            self._png[key] = encode_png(size, render_rgba(size, background))
        return self._png[key]


def _write(path: pathlib.Path, data: bytes, written: list[pathlib.Path]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    written.append(path)


WEB_BACKGROUND: RGB = (12, 16, 24)  # web/style.css --bg (iOS renders transparent touch icons on black)
ANDROID_DENSITIES = {"mdpi": 48, "hdpi": 72, "xhdpi": 96, "xxhdpi": 144, "xxxhdpi": 192}
LINUX_SIZES = (16, 22, 24, 32, 48, 64, 128, 256, 512)
LINUX_APP_ID = "smashset-forever"


def generate(platforms: list[str], root: pathlib.Path = REPO_ROOT) -> list[pathlib.Path]:
    unknown = [p for p in platforms if p not in PLATFORMS]
    if unknown:
        raise IconError(f"Unknown icon platform(s): {', '.join(unknown)}. Choose from: {', '.join(PLATFORMS)}")
    cache = _Cache()
    written: list[pathlib.Path] = []
    for platform in platforms:
        if platform == "windows":
            sizes = (16, 24, 32, 48, 64, 128, 256)
            _write(root / "packaging" / "windows" / "smashset.ico",
                   encode_ico({s: cache.png(s) for s in sizes}), written)
        elif platform == "linux":
            base = root / "packaging" / "linux" / "icons" / "hicolor"
            for s in LINUX_SIZES:
                _write(base / f"{s}x{s}" / "apps" / f"{LINUX_APP_ID}.png", cache.png(s), written)
            scalable = base / "scalable" / "apps" / f"{LINUX_APP_ID}.svg"
            scalable.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(LOGO_SVG, scalable)
            written.append(scalable)
        elif platform == "macos":
            _write(root / "packaging" / "macos" / "smashset.icns",
                   encode_icns({s: cache.png(s) for s in (16, 32, 64, 128, 256, 512, 1024)}), written)
        elif platform == "web":
            web = root / "web"
            _write(web / "favicon.ico", encode_ico({s: cache.png(s) for s in (16, 32, 48)}), written)
            _write(web / "apple-touch-icon.png", cache.png(180, WEB_BACKGROUND), written)
            _write(web / "icon-192.png", cache.png(192), written)
            _write(web / "icon-512.png", cache.png(512), written)
        elif platform == "android":
            res = root / "android" / "app" / "src" / "main" / "res"
            for density, s in ANDROID_DENSITIES.items():
                _write(res / f"mipmap-{density}" / "ic_launcher.png", cache.png(s), written)
    return written
