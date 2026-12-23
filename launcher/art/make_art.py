# The picture on the front of the launcher's box while there is no game folder: a patrol car of our own that hovers
# above a street of night towers, drawn from shapes, so that the repository holds nothing of the game. Run after a
# change:
#   uv run --no-project --with pillow launcher/art/make_art.py
#   pwsh -File tools/make-icon.ps1 -Out <any.ico> -Png launcher/art/icon.png
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

HERE = Path(__file__).resolve().parent
SCALE = 2  # drawn twice as large and scaled down, for smooth edges
W, H = 900, 1000
SKY_TOP, SKY_LOW = (6, 10, 20), (40, 56, 104)
CYAN, PALE = (95, 224, 216), (196, 250, 246)
RED, BLUE = (226, 46, 52), (56, 118, 232)
HULL, SHADE, EDGE = (30, 42, 70), (15, 22, 40), (80, 110, 160)
HORIZON = 640


def pts(*points):
    return [(x * SCALE, y * SCALE) for x, y in points]


def box(d, x0, y0, x1, y1, fill):
    d.rectangle(pts((x0, y0), (x1, y1)), fill=fill)


def poly(d, points, fill, edge=EDGE):
    d.polygon(pts(*points), fill=fill)
    if edge:
        d.line(pts(*points, points[0]), fill=edge, width=3 * SCALE)


def towers(d, rng, low, high, colour, lit):
    x = -20
    while x < W:
        width, top = rng.randint(40, 96), rng.randint(low, high)
        box(d, x, top, x + width, HORIZON, colour)
        for wy in range(top + 12, HORIZON - 14, 20):
            for wx in range(x + 8, x + width - 10, 15):
                if rng.random() < lit:
                    box(d, wx, wy, wx + 7, wy + 5, rng.choice([CYAN, PALE, (232, 170, 90)]))
        x += width + rng.randint(4, 18)


def glow(image, centre, radius, colour):
    layer = Image.new("RGB", image.size, (0, 0, 0))
    d = ImageDraw.Draw(layer)
    x, y = centre
    d.ellipse(pts((x - radius, y - radius / 2), (x + radius, y + radius / 2)), fill=colour)
    layer = layer.filter(ImageFilter.GaussianBlur(radius * SCALE * 0.45))
    return Image.blend(image, Image.composite(layer, image, layer.convert("L").point(lambda v: min(255, v * 3))), 0.6)


def car(d, cx, cy):
    def p(points, fill, edge=EDGE):
        poly(d, [(cx + x, cy + y) for x, y in points], fill, edge)

    for side in (-1, 1):  # two lift pods with their glowing mouths
        p([(side * 150, -6), (side * 262, 10), (side * 252, 78), (side * 160, 86)], SHADE)
        p([(side * 170, 86), (side * 242, 80), (side * 232, 100), (side * 180, 104)], CYAN, None)
        p([(side * 108, 20), (side * 158, 22), (side * 158, 48), (side * 108, 50)], HULL)  # arm
    p([(-132, -4), (132, -4), (164, 46), (110, 92), (-110, 92), (-164, 46)], HULL)  # the hull, pointed at both sides
    p([(-84, -70), (84, -70), (122, -4), (-122, -4)], SHADE)  # cabin
    p([(-70, -58), (-8, -58), (-8, -14), (-98, -14)], (38, 86, 120))  # windscreen, two panes
    p([(8, -58), (70, -58), (98, -14), (8, -14)], (38, 86, 120))
    p([(-60, -50), (-32, -50), (-56, -22), (-84, -22)], (120, 180, 200), None)
    p([(-66, -92), (-6, -92), (-6, -72), (-66, -72)], RED)  # the light bar
    p([(6, -92), (66, -92), (66, -72), (6, -72)], BLUE)
    for x in (-118, 82):  # head lamps
        p([(x, 30), (x + 36, 30), (x + 36, 46), (x, 46)], PALE, None)
    p([(-52, 56), (52, 56), (42, 74), (-42, 74)], SHADE)  # intake


def draw():
    rng = random.Random(1998)
    image = Image.new("RGB", (W * SCALE, H * SCALE), SKY_TOP)
    d = ImageDraw.Draw(image)
    for y in range(HORIZON * SCALE):
        t = y / (HORIZON * SCALE)
        d.line([(0, y), (W * SCALE, y)], fill=tuple(int(a + (b - a) * t * t) for a, b in zip(SKY_TOP, SKY_LOW)))
    for _ in range(90):
        x, y = rng.randint(0, W), rng.randint(0, HORIZON - 260)
        box(d, x, y, x + 2, y + 2, (120, 140, 180))
    towers(d, rng, 330, 520, (24, 34, 66), 0.10)
    towers(d, rng, 470, 590, (12, 18, 36), 0.16)

    box(d, 0, HORIZON, W, H, (10, 14, 26))  # the street, its lines running to the middle
    for x in range(-900, 1900, 200):
        d.line(pts((W / 2 + (x - W / 2) * 0.12, HORIZON), (x, H)), fill=(30, 56, 92), width=3 * SCALE)
    for step in range(9):
        y = HORIZON + 6 + step * step * 5
        d.line(pts((0, y), (W, y)), fill=(30, 56, 92), width=2 * SCALE)

    image = glow(image, (W / 2 - 150, 360), 170, RED)
    image = glow(image, (W / 2 + 150, 360), 170, BLUE)
    image = glow(image, (W / 2, 790), 230, (30, 120, 130))  # light of the pods on the street
    car(ImageDraw.Draw(image), W / 2, 500)
    image.resize((W, H), Image.LANCZOS).save(HERE / "title.png", optimize=True)


if __name__ == "__main__":
    draw()
