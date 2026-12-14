from pathlib import Path
import random
import struct
import sys
import zlib


SIZE = 256


def texture_bytes():
    randomizer = random.Random(802)
    cell_count = 32
    grid = [[randomizer.random() for _ in range(cell_count)] for _ in range(cell_count)]

    def smooth(alpha):
        return alpha * alpha * (3 - 2 * alpha)

    def mix(a, b, alpha):
        return a + (b - a) * alpha

    result = bytearray()
    for y in range(SIZE):
        result.append(0)
        grid_y, dy = divmod(y * cell_count, SIZE)
        for x in range(SIZE):
            grid_x, dx = divmod(x * cell_count, SIZE)
            right = (grid_x + 1) % cell_count
            bottom = (grid_y + 1) % cell_count
            sx, sy = smooth(dx / SIZE), smooth(dy / SIZE)
            top = mix(grid[grid_y][grid_x], grid[grid_y][right], sx)
            lower = mix(grid[bottom][grid_x], grid[bottom][right], sx)
            grain = round(11 * (mix(top, lower, sy) - 0.5) + randomizer.uniform(-2, 2))
            result += bytes(channel + grain for channel in (56, 63, 66))
    return result


def chunk(name, data):
    return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))


if __name__ == "__main__":
    header = struct.pack(">IIBBBBB", SIZE, SIZE, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
    png += chunk(b"sRGB", b"\x00")
    png += chunk(b"IDAT", zlib.compress(texture_bytes(), level=9)) + chunk(b"IEND", b"")
    Path(sys.argv[1]).write_bytes(png)

