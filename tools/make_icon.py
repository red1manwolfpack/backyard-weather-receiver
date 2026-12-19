# Draws the phone page's Home Screen icon (sky, sun, cloud, hills) as a PNG, no libraries needed.
import zlib, struct, math, sys
N = 180; SS = 4  # size and supersampling
def lerp(a, b, t): return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))
top, bot = (20, 70, 140), (110, 175, 232)
sun = (255, 198, 92); glow = (255, 214, 140)
cloud = (246, 249, 253); cloud_sh = (205, 220, 238)
hill1, hill2 = (34, 74, 120), (18, 44, 78)
def inside_cloud(x, y, dy=0):
    y -= dy
    for cx, cy, r in ((96, 112, 24), (122, 100, 30), (148, 114, 21)):
        if (x - cx) ** 2 + (y - cy) ** 2 <= r * r: return True
    return 74 <= x <= 166 and 112 <= y <= 135 and not ((x < 84 and y > 125 and (x - 84) ** 2 + (y - 125) ** 2 > 100) or (x > 156 and y > 125 and (x - 156) ** 2 + (y - 125) ** 2 > 100))
def color(x, y):
    c = lerp(top, bot, y / N)
    d = math.hypot(x - 64, y - 66)
    if d < 50: c = lerp(c, glow, max(0, (50 - d) / 50) ** 2 * 0.55)
    if d <= 30: c = sun
    if inside_cloud(x, y, -4) and not inside_cloud(x, y): c = lerp(c, cloud_sh, 0.85)
    if inside_cloud(x, y): c = cloud
    if y > 150 + 7 * math.sin(x / 23 + 1.2): c = hill1
    if y > 160 + 6 * math.sin(x / 17 + 4.0): c = hill2
    return c
rows = []
for py in range(N):
    row = bytearray([0])
    for px in range(N):
        acc = [0, 0, 0]
        for sy in range(SS):
            for sx in range(SS):
                c = color(px + (sx + .5) / SS, py + (sy + .5) / SS)
                for i in range(3): acc[i] += c[i]
        row += bytes(int(round(a / SS / SS)) for a in acc)
    rows.append(bytes(row))
raw = b"".join(rows)
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", N, N, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png); print(len(png), "bytes")
