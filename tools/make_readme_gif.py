"""Draw the README animation: top-down doorway, packets, a person crossing, score graph, phone alert.

Usage (Windows fonts, Pillow): python tools/make_readme_gif.py docs/ghost-beam.gif bench/still.png
The second path gets two still frames for checking (crossing, alert). The numbers are illustrative,
shaped like a real crossing on the rig; they are not a recording.
"""
import math
import random
import sys

from PIL import Image, ImageDraw, ImageFont

S = 2                      # draw at 2x, scale down for smooth edges
W, H = 900, 400
N = 100                    # frames
MS = 75                    # ms per frame
F = "C:/Windows/Fonts/"

def font(name, size):
    return ImageFont.truetype(F + name, size * S)

f_lbl, f_sm, f_b, f_cap, f_title = (font("segoeuib.ttf", 13), font("segoeui.ttf", 12),
                                    font("segoeuib.ttf", 14), font("segoeui.ttf", 15), font("segoeuib.ttf", 15))

BG, FLOOR, WALL = (247, 247, 244), (236, 233, 226), (70, 72, 78)
BLUE, ORANGE, RED = (43, 123, 214), (232, 131, 58), (214, 69, 65)
BOARD, PERSON, GREY = (34, 49, 63), (107, 91, 149), (120, 120, 120)
LED_ON, GREEN = (255, 214, 0), (46, 160, 90)

LINK_Y, GAP_L, GAP_R = 185, 230, 330
DOOR_X = (GAP_L + GAP_R) // 2
THRESH = 3.0

def person_y(f):
    return None if f < 8 or f > 82 else 20 + (f - 8) * 340 / 74

random.seed(7)
noise = [random.uniform(-0.25, 0.25) for _ in range(N)]
score = []
for f in range(N):
    py = person_y(f)
    bump = 0 if py is None else 5.2 * math.exp(-((py - LINK_Y) / 30) ** 2)
    score.append(0.7 + noise[f] + bump)
CROSS = next(f for f in range(N) if score[f] > THRESH)
LED_UNTIL = CROSS + 7              # solid ~0.5 s
NOTE_AT = CROSS + 15               # alert ~1 s later

def r(xy):                          # scale coordinates
    return [v * S for v in xy]

def caption(f):
    if f < 14:
        return "node-a sends 100 Wi-Fi packets a second across the doorway to node-b"
    if f < CROSS - 6:
        return "node-b measures the radio channel (CSI) and has learned the empty doorway"
    if f < NOTE_AT:
        return "a person in the doorway changes the signal: the score jumps over the alarm line"
    return "sensor armed: node-b flashes its LED and sends an alert to your phone"

def draw_scene(d, f):
    d.rectangle(r((0, 0, 560, 355)), fill=FLOOR)
    d.text(r((16, 12)), "ghost-beam: a camera-free doorway sensor", font=f_title, fill=BOARD)
    d.text(r((40, 60)), "hall", font=f_sm, fill=GREY)
    d.text(r((40, 320)), "room", font=f_sm, fill=GREY)
    # wall with a doorway gap
    d.rectangle(r((20, LINK_Y - 14, GAP_L - 30, LINK_Y + 14)), fill=WALL)
    d.rectangle(r((GAP_R + 30, LINK_Y - 14, 540, LINK_Y + 14)), fill=WALL)
    py = person_y(f)
    near = py is not None and abs(py - LINK_Y) < 40
    beam = (255, 200, 160) if near else (185, 212, 245)
    d.line(r((GAP_L, LINK_Y, GAP_R, LINK_Y)), fill=beam, width=3 * S)
    # packets flowing node-a -> node-b
    for k in range(6):
        x = GAP_L + ((f * 9 + k * 17) % (GAP_R - GAP_L))
        y = LINK_Y + (random.Random(f * 31 + k).uniform(-16, 16) if near else 0)
        c = ORANGE if near else BLUE
        d.ellipse(r((x - 3.5, y - 3.5, x + 3.5, y + 3.5)), fill=c)
    # boards on the door frame
    for x0, name, lx in ((GAP_L - 30, "node-a", GAP_L - 78), (GAP_R, "node-b", GAP_R + 34)):
        d.rounded_rectangle(r((x0, LINK_Y - 13, x0 + 30, LINK_Y + 13)), radius=4 * S, fill=BOARD)
        d.text(r((lx, LINK_Y - 38)), name, font=f_lbl, fill=BOARD)
    led = LED_ON if CROSS <= f < LED_UNTIL else (90, 90, 90)
    d.ellipse(r((GAP_R + 20, LINK_Y - 9, GAP_R + 27, LINK_Y - 2)), fill=led)
    if CROSS <= f < LED_UNTIL:
        d.ellipse(r((GAP_R + 15, LINK_Y - 14, GAP_R + 32, LINK_Y + 3)), outline=LED_ON, width=2 * S)
    d.rounded_rectangle(r((GAP_R + 34, LINK_Y + 18, GAP_R + 92, LINK_Y + 36)), radius=8 * S, fill=GREEN)
    d.text(r((GAP_R + 43, LINK_Y + 19)), "ARMED", font=f_sm, fill=(255, 255, 255))
    # person, seen from above: shoulders + head, walking down through the doorway
    if py is not None:
        sway = 3 * math.sin(f * 0.9)
        d.ellipse(r((DOOR_X - 20 + sway, py - 10, DOOR_X + 20 + sway, py + 10)), fill=PERSON)
        d.ellipse(r((DOOR_X - 8 + sway, py - 8, DOOR_X + 8 + sway, py + 8)), fill=(230, 196, 160))

def draw_graph(d, f):
    x0, y0, x1, y1 = 585, 30, 880, 170
    d.text(r((x0, y0 - 22)), "node-b: how much the signal changed", font=f_title, fill=BOARD)
    d.rectangle(r((x0, y0, x1, y1)), fill=(255, 255, 255), outline=(210, 210, 210), width=S)
    ymax = 6.5
    ty = y1 - (THRESH / ymax) * (y1 - y0)
    for xx in range(x0 + 4, x1 - 4, 10):
        d.line(r((xx, ty, xx + 5, ty)), fill=RED, width=S)
    d.text(r((x1 - 78, ty - 18)), "alarm line", font=f_sm, fill=RED)
    pts = [(x0 + 4 + i * (x1 - x0 - 8) / (N - 1), y1 - min(score[i], ymax) / ymax * (y1 - y0)) for i in range(f + 1)]
    if len(pts) > 1:
        d.line([v * S for p in pts for v in p], fill=BLUE, width=2 * S, joint="curve")
    if f >= CROSS:
        cx, cy = pts[CROSS]
        d.ellipse(r((cx - 5, cy - 5, cx + 5, cy + 5)), outline=RED, width=2 * S)

def draw_phone(d, f):
    x0, y0, x1, y1 = 655, 212, 825, 392
    d.rounded_rectangle(r((x0, y0, x1, y1)), radius=18 * S, fill=(30, 30, 34))
    d.rounded_rectangle(r((x0 + 7, y0 + 18, x1 - 7, y1 - 14)), radius=8 * S, fill=(232, 236, 244))
    d.text(r((x0 + 68, y0 + 22)), "12:04", font=f_sm, fill=GREY)
    if f >= NOTE_AT:
        t = min(1.0, (f - NOTE_AT) / 4)
        top = y0 + 40 - (1 - t) * 30
        d.rounded_rectangle(r((x0 + 10, top, x1 - 10, top + 62)), radius=8 * S, fill=(255, 255, 255),
                            outline=(200, 200, 200), width=S)
        d.ellipse(r((x0 + 19, top + 9, x0 + 29, top + 19)), fill=ORANGE)
        d.text(r((x0 + 34, top + 5)), "ntfy · now", font=f_sm, fill=GREY)
        d.text(r((x0 + 19, top + 23)), "Doorway crossing", font=f_b, fill=BOARD)
        d.text(r((x0 + 19, top + 42)), "while armed", font=f_sm, fill=GREY)
    d.text(r((x0 + 40, y0 - 22)), "your phone", font=f_title, fill=BOARD)

def frame(f):
    im = Image.new("RGB", (W * S, H * S), BG)
    d = ImageDraw.Draw(im)
    draw_scene(d, f)
    draw_graph(d, f)
    draw_phone(d, f)
    d.rectangle(r((0, 355, 560, 400)), fill=(255, 255, 255))
    d.text(r((16, 366)), caption(f), font=f_cap, fill=BOARD)
    return im.resize((W, H), Image.LANCZOS)

frames = [frame(f) for f in range(N)]
frames[CROSS + 2].save(sys.argv[2]); frames[NOTE_AT + 8].save(sys.argv[2].replace(".png", "-alert.png"))                      # still for checking
pal = frames[NOTE_AT + 6].quantize(colors=96, method=Image.Quantize.MEDIANCUT)
q = [fr.quantize(palette=pal, dither=Image.Dither.NONE) for fr in frames]
durations = [MS] * N
durations[-1] = 1500                                      # hold the alert before looping
q[0].save(sys.argv[1], save_all=True, append_images=q[1:], duration=durations, loop=0, optimize=True)
print("cross frame", CROSS, "note frame", NOTE_AT)
