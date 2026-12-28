#!/usr/bin/env python3
"""Draw the CrossLink theme icons and pack them into Icons.h.

Classic, Cyber Sigil and Y2K are vector shapes on a 48 unit grid, rasterised at
the sizes the UI uses. Pixel is hand-placed 16 x 16 art, enlarged on the device.
Needs rsvg-convert and ImageMagick. Pass a PNG path to also write a contact sheet.
"""
import math
import pathlib
import subprocess
import sys

NAMES = ("Book Shelf Transfer Sliders Display Buttons Clock Gear Wifi Hotspot Bluetooth Cloud Notes "
         "History Computer Capsule Catalog").split()
OUT = pathlib.Path(__file__).resolve().parent.parent / "src/components/themes/crosslink/Icons.h"
SIZES = (32, 48)


# --- SVG helpers -------------------------------------------------------------------------------
def fill(d, c="#000"):
    return f'<path d="{d}" fill="{c}" fill-rule="evenodd"/>'


def line(d, w, c="#000", cap="round"):
    join = "round" if cap == "round" else "miter"
    return f'<path d="{d}" fill="none" stroke="{c}" stroke-width="{w}" stroke-linecap="{cap}" stroke-linejoin="{join}"/>'


def rect(x, y, w, h, r=0, c="#000"):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{c}"/>'


def dot(x, y, r, c="#000"):
    return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{c}"/>'


def flip(s):
    return s + f'<g transform="matrix(-1 0 0 1 48 0)">{s}</g>'


def turn(s, n, x=24, y=24, start=0):
    return "".join(f'<g transform="rotate({start + 360 * i / n} {x} {y})">{s}</g>' for i in range(n))


W = "#fff"


# --- CrossLink 2.0: solid, rounded silhouettes with cut-out detail --------------------------------
def classic():
    page = fill("M22.5 12C18 7.5 10 7 5 8.5Q3 9 3 11V36Q3 38.5 5.5 38C11 37 18 37.5 22.5 41.5Z")
    cloud = fill("M13 34A10 10 0 0 1 11.5 14.6A13 13 0 0 1 36 15.5A9.5 9.5 0 0 1 36.5 34Z")
    waves = line("M5 19Q24 1 43 19", 5.5) + line("M12.5 27.5Q24 17 35.5 27.5", 5.5)
    cog = turn(rect(19, 2, 10, 12, 2.5), 8) + dot(24, 24, 16)
    return dict(
        Book=flip(page) + line("M29 18Q34 15.5 39 16M29 25Q34 22.5 39 23", 2.6, W),
        Shelf=rect(4, 7, 11, 34, 2.5) + rect(17, 13, 10, 28, 2.5)
        + f'<g transform="rotate(-14 37 27)">{rect(32, 9, 10.5, 33, 2.5)}{rect(32, 15, 10.5, 2.8, 0, W)}</g>'
        + rect(4, 13, 11, 2.8, 0, W) + rect(4, 32, 11, 2.8, 0, W) + rect(17, 32, 10, 2.8, 0, W),
        Transfer=line("M15 40V10M5.5 19L15 9L24.5 19", 6) + line("M33 8V38M23.5 29L33 39L42.5 29", 6),
        Sliders=line("M5 11H43M5 24H43M5 37H43", 4.5) + "".join(
            dot(x, y, 8, W) + dot(x, y, 6.2) for x, y in ((32, 11), (15, 24), (30, 37))),
        Display=rect(3, 5, 42, 30, 5) + rect(20, 34, 8, 7) + rect(12, 39, 24, 5, 2.5)
        + dot(24, 20, 5, W) + turn(line("M24 10.5V11.5", 2.8, W), 8, 24, 20),
        Buttons=rect(2, 10, 44, 28, 14) + rect(13.4, 17, 4.2, 14, 1, W) + rect(8.5, 21.9, 14, 4.2, 1, W)
        + dot(31, 28, 3.3, W) + dot(37.5, 20.5, 3.3, W),
        Clock=dot(24, 24, 21) + line("M24 12V25L32.5 30", 4.2, W),
        Gear=cog + dot(24, 24, 6.8, W),
        Wifi=waves + dot(24, 37.5, 5),
        Hotspot=dot(24, 19, 5.5) + line("M24 22V43", 5) + flip(
            line("M14.5 10Q8.5 19 14.5 28", 4.6) + line("M7 4.5Q-2 19 7 33.5", 4.6)),
        Bluetooth=rect(9, 2, 30, 44, 15) + line("M17 17L31 31L24 38V10L31 17L17 31", 3.4, W),
        Cloud=cloud + line("M24 24V44M14 33L24 43L34 33", 10.5, W) + line("M24 24V42M15.5 35L24 43.5L32.5 35", 5),
        Notes=rect(7, 3, 34, 42, 5) + line("M20 14H34M20 23H34M20 32H29", 3, W) + rect(12, 3, 2.8, 42, 0, W),
        History=line("M9.5 14.5A17.5 17.5 0 1 1 6.8 27", 5.6) + fill("M3 5V20.5H18.5Z") + line("M24.5 15V25L31 29.5", 4.4),
        Computer=rect(7, 7, 34, 27, 4) + rect(11.5, 11.5, 25, 18, 1, W) + rect(1, 36, 46, 6.5, 3)
        + line("M24 14V23M19.5 20L24 24.5L28.5 20", 3.2),
        Capsule=f'<g transform="rotate(45 24 24)">{rect(12.5, 1, 23, 46, 11.5)}'
        + fill("M17 22V12.5a7 7 0 0 1 14 0V22Z", W) + "</g>",
        Catalog=dot(24, 24, 21) + '<ellipse cx="24" cy="24" rx="9.5" ry="21" fill="none" stroke="#fff" stroke-width="2.8"/>'
        + line("M3 24H45M7 13.5H41M7 34.5H41", 2.8, W),
    )


# --- Cyber Sigil: every stroke is a blade that swells and tapers to a point --------------------------
def blade(at, w, peak=0.4):
    left, right = [], []
    n = 40
    for i in range(n + 1):
        t = i / n
        x, y = at(t)
        a, b = at(max(0, t - 0.01)), at(min(1, t + 0.01))
        dx, dy = b[0] - a[0], b[1] - a[1]
        size = math.hypot(dx, dy) or 1
        k = t / peak if t < peak else (1 - t) / (1 - peak)
        half = w / 2 * math.sin(k * math.pi / 2) ** 0.85 if k > 0 else 0
        left.append((x - dy / size * half, y + dx / size * half))
        right.append((x + dy / size * half, y - dx / size * half))
    return fill("M" + "L".join(f"{x:.2f} {y:.2f}" for x, y in left + right[::-1]) + "Z")


def cut(x0, y0, cx, cy, x1, y1, w, peak=0.4):
    return blade(lambda t: ((1 - t) ** 2 * x0 + 2 * t * (1 - t) * cx + t * t * x1,
                            (1 - t) ** 2 * y0 + 2 * t * (1 - t) * cy + t * t * y1), w, peak)


def stab(x0, y0, x1, y1, w, peak=0.4):
    return cut(x0, y0, (x0 + x1) / 2, (y0 + y1) / 2, x1, y1, w, peak)


def hook(x, y, r, a0, a1, w, peak=0.5):
    return blade(lambda t: (x + r * math.cos(math.radians(a0 + (a1 - a0) * t)),
                            y + r * math.sin(math.radians(a0 + (a1 - a0) * t))), w, peak)


def gem(x, y, w, h, hole=0.0):
    def d(k):
        return f"M{x} {y - h * k}Q{x + w * k * .25} {y - h * k * .25} {x + w * k} {y}Q{x + w * k * .25} {y + h * k * .25} {x} {y + h * k}" \
               f"Q{x - w * k * .25} {y + h * k * .25} {x - w * k} {y}Q{x - w * k * .25} {y - h * k * .25} {x} {y - h * k}Z"
    return fill(d(1) + (d(hole) if hole else ""))


def spine(x, top, bottom, half):
    """A book spine with waisted sides, horned corners and a slit."""
    mid = (top + bottom) / 2
    side = f"M{x - half} {top - 3}Q{x} {top + 4} {x + half} {top - 3}Q{x + half * .45} {mid} {x + half} {bottom + 2}" \
           f"Q{x} {bottom - 3} {x - half} {bottom + 2}Q{x - half * .45} {mid} {x - half} {top - 3}Z"
    return fill(side) + stab(x, mid - 11, x, mid + 11, 3.6, .5).replace("#000", W)


def sigil():
    ring = hook(24, 24, 17, 100, 285, 8) + hook(24, 24, 17, -80, 105, 8)
    screen = flip(cut(9, 0, 5, 18, 8, 39, 6)) + cut(-1, 8, 24, 3, 49, 8, 6, .5) + cut(0, 33, 24, 37, 48, 33, 6, .5)
    down = stab(24, 14, 24, 48, 7, .6) + flip(cut(12, 29, 14, 40, 24, 46, 6, .5))
    return dict(
        Book=stab(24, 7, 24, 48, 7, .7) + flip(cut(25, 17, 14, 3, 0, 7, 8) + cut(3, 3, 7, 22, 1, 41, 6.5, .5)
                                                + cut(25, 43, 14, 28, -1, 38, 8) + cut(22, 27, 15, 18, 8, 20, 5)),
        Shelf=spine(8, 4, 41, 8) + spine(22.5, 10, 41, 6.5) + f'<g transform="rotate(-13 37 24)">{spine(37, 5, 42, 8.5)}</g>'
        + cut(-2, 42, 24, 38, 50, 42, 7, .5),
        Transfer=stab(14, 47, 14, 0, 8, .65) + cut(0, 22, 11, 16, 14, 1, 7.5, .5) + cut(28, 20, 17, 16, 14, 1, 6, .5)
        + stab(34, 1, 34, 48, 8, .65) + cut(48, 26, 37, 32, 34, 47, 7.5, .5) + cut(20, 28, 31, 32, 34, 47, 6, .5),
        Sliders="".join(stab(0, y, 48, y, 5.5, .5) + gem(x, y, 11, 11.5, .3) for x, y in ((33, 9), (14, 24), (32, 39))),
        Display=screen + stab(24, 33, 24, 48, 7, .3) + cut(10, 47, 24, 40, 38, 47, 5, .5) + gem(24, 20, 9, 11),
        Buttons=turn(fill("M24 -1Q26.5 7 34 12Q27 14 24 20Q21 14 14 12Q21.5 7 24 -1Z"), 4) + gem(24, 24, 5.5, 5.5),
        Clock=ring + turn(stab(24, 12, 24, -1, 6, .45), 4) + stab(24, 29, 24, 10, 5.5, .3) + stab(21, 23, 34, 31, 5.5, .3),
        Gear=turn(cut(16, 14, 27, 12, 29, -1, 8.5, .35), 8) + hook(24, 24, 11.5, 0, 180, 8) + hook(24, 24, 11.5, 180, 360, 8)
        + dot(24, 24, 13) + gem(24, 24, 9.5, 9.5).replace("#000", W),
        Wifi=cut(-1, 22, 24, -15, 49, 22, 9, .5) + cut(8, 30, 24, 4, 40, 30, 8, .5) + gem(24, 36, 8.5, 12),
        Hotspot=stab(24, 7, 24, 48, 8, .35) + gem(24, 17, 8, 10) + flip(cut(16, 4, 5, 18, 16, 33, 6.5, .5)
                                                                       + cut(8, -1, -9, 18, 7, 40, 6.5, .5)),
        Bluetooth=stab(24, -1, 24, 49, 7, .5) + stab(22, 1, 40, 17, 7, .5) + stab(40, 13, 7, 39, 7, .45)
        + stab(22, 47, 40, 31, 7, .5) + stab(40, 35, 7, 9, 7, .45),
        Cloud=cut(10, 37, -7, 26, 13, 15, 8, .5) + cut(8, 20, 20, -9, 37, 15, 9, .5) + cut(32, 13, 57, 20, 37, 37, 8, .5) + down,
        Notes=cut(10, -1, 6, 24, 10, 49, 7, .5) + cut(38, -1, 42, 24, 38, 49, 7, .5) + cut(2, 6, 24, 2, 46, 6, 6, .5)
        + cut(2, 42, 24, 46, 46, 42, 6, .5) + stab(14, 16, 36, 16, 4.6) + stab(14, 25, 36, 25, 4.6) + stab(14, 34, 30, 34, 4.6),
        History=hook(25, 25, 18, -150, 150, 9, .6) + cut(17, 20, 8, 20, 5, 0, 8, .4) + cut(5, 21, 13, 17, 26, 21, 5, .3)
        + stab(25, 30, 25, 11, 5.5, .35) + stab(22, 24, 35, 32, 5.5, .35),
        Computer=flip(cut(11, 0, 7, 16, 9, 35, 6)) + cut(1, 6, 24, 1, 47, 6, 6, .5) + cut(-2, 37, 24, 46, 50, 37, 12, .5)
        + stab(6, 32, 42, 32, 4.6, .5) + stab(24, 8, 24, 30, 5, .5) + flip(cut(15, 19, 18, 26, 24, 30, 5, .5)),
        Capsule=f'<g transform="rotate(45 24 24)">{fill("M24 -7Q36 2 35.5 24Q36 46 24 55Q12 46 12.5 24Q12 2 24 -7Z")}'
        + fill("M24 -1Q31 6 31 20Q24 16.5 17 20Q17 6 24 -1Z", W) + stab(2, 25, 46, 25, 7, .5)
        + "</g>",
        Catalog=ring + cut(24, 4, 8, 24, 24, 44, 6, .5) + cut(24, 4, 40, 24, 24, 44, 6, .5) + stab(-2, 24, 50, 24, 6, .5)
        + turn(stab(24, 9, 24, -2, 5, .5), 2),
    )


# --- Y2K: angular italic silhouettes sliced by speed lines -------------------------------------------
def y2k():
    def go(s, ys=(28, 34, 40)):
        cuts = "".join(rect(-20, y, 90, 1.7 + i * .4, 0, W) for i, y in enumerate(ys))
        return f'<g transform="matrix(1 0 -.18 1 4.3 0)">{s}{cuts}</g>'

    head = "M{0} 1L{1} 18H{2}V47H{3}V18H{4}Z"
    ring = fill("M14 2H34L46 14V34L34 46H14L2 34V14ZM17 9L9 17V31L17 39H31L39 31V17L31 9Z")
    return dict(
        Book=go(flip(fill("M1 5H16L22.6 11V45H1Z")) + rect(28.5, 14, 13, 3, 0, W) + rect(28.5, 21, 13, 3, 0, W), (30, 36)),
        Shelf=go(fill("M3 4H14V46H3ZM17 12H28V46H17ZM31 4H41L45 8V46H31Z") + rect(3, 11, 11, 3, 0, W) + rect(17, 19, 11, 3, 0, W)
                 + rect(35, 11, 6, 11, 0, W)),
        Transfer=go(fill(head.format(13, 25, 18, 8, 1)) + f'<g transform="rotate(180 24 24)">{fill(head.format(13, 25, 18, 8, 1))}</g>', (24.5,)),
        Sliders=go("".join(rect(1, y - 2.2, 46, 4.4) + rect(x - 8, y - 7, 16, 14, 0, W) + fill(
            f"M{x - 6} {y - 7}H{x + 3}L{x + 6} {y - 4}V{y + 7}H{x - 3}L{x - 6} {y + 4}Z") for x, y in ((33, 9), (15, 24), (31, 39))), ()),
        Display=go(fill("M7 3H46V29L41 35H2V8Z") + fill("M10 9H40V26L37 29H8V11Z", W) + fill("M19 35H29V40H38V46H10V40H19Z")
                   + fill("M13 26L22 13H28L19 26ZM25 26L34 13H37V17L31 26Z"), ()),
        Buttons=go(fill("M12 8H36L46 18V32L38 40H31L27 35H21L17 40H10L2 32V18Z") + rect(12, 15, 4.4, 14, 0, W)
                   + rect(7.2, 19.8, 14, 4.4, 0, W) + rect(28, 23, 5.5, 5.5, 0, W) + rect(35, 16, 5.5, 5.5, 0, W), ()),
        Clock=go(ring + line("M24 13V26H33", 5, cap="butt"), ()),
        Gear=go(turn(fill("M18 13L20 1H28L30 13Z"), 8) + fill("M16 6H32L42 16V32L32 42H16L6 32V16ZM20 16L16 20V28L20 32H28L32 28V20L28 16Z"), ()),
        Wifi=go(fill("M1 18L14 5H34L47 18L42 23L31 12H17L6 23ZM10 27L18 18H30L38 27L33 32L27 25H21L15 32ZM24 32L31 39L24 46L17 39Z"), ()),
        Hotspot=go(fill("M24 11L31 18L27 23V47H21V23L17 18Z") + flip(
            fill("M14 6L9 12V24L14 30L18 26L15 22V14L18 10ZM6 0L0 8V28L6 36L10 32L6 26V10L10 4Z")), (37, 42)),
        Bluetooth=go(fill("M20 1H26L39 13L29 24L39 35L26 47H20V31L12 39L7 34L18 24L7 14L12 9L20 17ZM27 11V18L31 14ZM27 30V37L31 34Z"), ()),
        Cloud=go(fill("M12 11L19 3H32L39 11V15L47 21V30L42 35H6L1 30V20L7 14H12Z") + fill("M16.5 17H31.5V26H43L24 47L5 26H16.5Z", W)
                 + fill("M21 21H27V31H35.5L24 44.5L12.5 31H21Z"), ()),
        Notes=go(fill("M7 2H35L43 10V46H7Z") + rect(12, 2, 3, 44, 0, W) + rect(20, 12, 15, 3.4, 0, W) + rect(20, 20, 18, 3.4, 0, W),
                 (29, 35, 41)),
        History=go(fill("M16 3H35L46 14V34L35 45H14L4 35L9 30L17 38H32L39 31V17L32 10H19L15 14L21 20H1V1L10 9Z")
                   + line("M25 16V27H33", 5, cap="butt"), ()),
        Computer=go(fill("M10 4H41V32H7V7Z") + fill("M13 10H35V26H13Z", W) + fill("M4 35H44L48 44H0Z")
                    + fill("M21.5 11H26.5V17H32L24 25L16 17H21.5Z"), ()),
        Capsule=f'<g transform="rotate(38 24 24)">{fill("M18 -2H30L37 5V43L30 50H18L11 43V5Z")}'
        + fill("M20 4H28L31 7V21H17V7Z", W) + "".join(rect(8, y, 32, 2.2, 0, W) for y in (30, 36, 42)) + "</g>",
        Catalog='<g transform="rotate(-24 24 24)">' + dot(24, 24, 16.5)
        + '<g fill="none"><ellipse cx="24" cy="26" rx="23" ry="7.5" stroke="#fff" stroke-width="9"/>'
          '<ellipse cx="24" cy="26" rx="23" ry="7.5" stroke="#000" stroke-width="3.8"/></g>'
        + fill("M5.5 24A18.5 18.5 0 0 1 42.5 24Z", W) + fill("M7.5 24A16.5 16.5 0 0 1 40.5 24Z") + rect(6, 14, 36, 2, 0, W) + "</g>",
    )


# --- Pixel: 16 x 16 inventory sprites with dark spines and drop shadows --------------------------------
PIXEL = {
    "Book": """
................
.######..######.
#......##......#
#.####.##.####.#
#......##......#
#.####.##.####.#
#......##......#
#.####.##.###..#
#......##......#
#.###..##......#
#......##......#
#......##......#
#######..#######
#.....####.....#
################
.######..######.""",
    "Shelf": """
.####...........
.#..#.####......
.####.#..#.###..
.#..#.####.#.##.
.#..#.#..#.##.#.
.#..#.#..#.#.##.
.#..#.#..#..#.#.
.#..#.#..#..#.##
.#..#.#..#..#..#
.#..#.#..#..##.#
.####.#..#...#.#
.#..#.####...###
.####.####...###
################
################
.##..........##.""",
    "Transfer": """
...##...........
..####....####..
.######...####..
########..####..
########..####..
..####....####..
..####....####..
..####....####..
..####....####..
..####....####..
..####....####..
..####..########
..####..########
..####...######.
..####....####..
...........##...""",
    "Sliders": """
..........####..
..........#..#..
###########..###
###########..###
..........####..
...####.........
...#..#.........
####..##########
####..##########
...####.........
.........####...
.........#..#...
##########..####
##########..####
.........####...
................""",
    "Display": """
################
#..............#
#.############.#
#.#..........#.#
#.#.......##.#.#
#.#.......##.#.#
#.#...#......#.#
#.#..###..#..#.#
#.#.#####.##.#.#
#.############.#
#..............#
#.........##.#.#
################
.....######.....
...##########...
...##########...""",
    "Buttons": """
................
................
..####....####..
.######..######.
################
###..#######.###
###..######...##
#......#####.###
#......###.#####
###..####...####
###..#####.#####
################
######....######
#####......#####
.###........###.
................""",
    "Clock": """
.###........###.
####.######.####
###.########.###
.#.##......##.#.
..##...##...##..
.##....##....##.
.##....##....##.
.##....##....##.
.##....#####.##.
.##....#####.##.
.##..........##.
..##........##..
...##......##...
....########....
...##.####.##...
..##........##..""",
    "Gear": """
......####......
..##..####..##..
.##############.
.##############.
..############..
..####....####..
#####......#####
#####......#####
#####......#####
#####......#####
..####....####..
..############..
.##############.
.##############.
..##..####..##..
......####......""",
    "Wifi": """
................
....########....
..############..
.####......####.
###..........###
##...######...##
....########....
...###....###...
..###......###..
..##...##...##..
......####......
.....######.....
.....######.....
......####......
.......##.......
................""",
    "Hotspot": """
..##........##..
.##..........##.
##..##....##..##
##.##......##.##
##.##..##..##.##
##.##.####.##.##
##.##.####.##.##
##..##.##.##..##
.##....##....##.
..##..####..##..
......#..#......
.....##..##.....
.....######.....
....##....##....
....##....##....
...############.""",
    "Bluetooth": """
...##########...
..############..
.######.#######.
.######..######.
.######...#####.
.###.##.#..####.
.###..#.##..###.
.####...#..####.
.#####....#####.
.####...#..####.
.###..#.##..###.
.###.##.#..####.
.######...#####.
.######..######.
..#####.######..
...##########...""",
    "Cloud": """
.....#####......
...###...###....
..##.......##...
.##.........###.
##............##
#..............#
#.....####.....#
##....####....##
.####.####.####.
......####......
......####......
...##########...
....########....
.....######.....
......####......
.......##.......""",
    "Notes": """
..############..
.##...........#.
####.########.#.
.##..........##.
####.#######.##.
.##..........##.
####.########.#.
.##..........##.
####.#####...##.
.##..........##.
####......###.#.
.##.......#.#.#.
####......###.#.
.##..........##.
..#############.
...############.""",
    "History": """
##....#####.....
##.###########..
#####.......##..
####....##...##.
#####...##....##
######..##....##
........##....##
........##....##
........#####.##
##......#####.##
##............##
.##..........##.
..##........##..
...##########...
.....######.....
................""",
    "Computer": """
..############..
..#..........#..
..#.########.#..
..#.#......#.#..
..#.#..##..#.#..
..#.#..##..#.#..
..#.#.####.#.#..
..#.#..##..#.#..
..#.########.#..
..#..........#..
..############..
.##.#.#.#.#.###.
##.#.#.#.#.#.###
################
#......##......#
################""",
    "Capsule": """
..........####..
........##....#.
.......#......##
......#..##....#
.....#..#......#
....#..#.......#
...#..........##
..####........#.
.#######.....#..
##########..#...
###########.....
##########......
#########.......
########........
.######.........
..####..........""",
    "Catalog": """
.....######.....
...###.##.###...
..##..#..#..##..
.##..##..##..##.
.############.#.
##..##....##..##
#...##....##...#
################
################
#...##....##...#
##..##....##..##
.############.#.
.##..##..##..##.
..##..#..#..##..
...###.##.###...
.....######.....""",
}


# --- Output ------------------------------------------------------------------------------------
def raster(body, size):
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 48 48"><rect x="-9" y="-9" width="66" height="66" fill="#fff"/>{body}</svg>'
    png = subprocess.run(["rsvg-convert", "-w", str(size * 8), "-h", str(size * 8)], input=svg.encode(),
                         stdout=subprocess.PIPE, check=True).stdout
    raw = subprocess.run(["magick", "png:-", "-filter", "box", "-resize", f"{size}x{size}!", "-colorspace", "gray",
                          "-depth", "8", "gray:-"], input=png, stdout=subprocess.PIPE, check=True).stdout
    return [[raw[y * size + x] < 128 for x in range(size)] for y in range(size)]


def pack(rows):
    return [sum(128 >> i for i in range(8) if row[x + i]) for row in rows for x in range(0, len(row), 8)]


def main():
    families = {"classic": classic(), "sigil": sigil(), "y2k": y2k()}
    out = ["#pragma once", "", "#include <cstdint>", "",
           "// Generated by scripts/generate_crosslink_icons.py, in CrossLink::Icon order. MSB first, one bit per pixel.",
           "namespace CrossLink {", "namespace Icons {"]
    sheet = []

    def emit(name, size, art):
        assert all(len(a) == size and all(len(r) == size for r in a) for a in art), name
        out.append(f"inline constexpr uint8_t {name}[][{size * size // 8}] = {{")
        for label, a in zip(NAMES if len(art) > 1 else ["Book"], art):
            data = pack(a)
            out.append(f"  {{  // {label}")
            out.extend("    " + ",".join(f"0x{b:02x}" for b in data[i:i + 24]) + "," for i in range(0, len(data), 24))
            out.append("  },")
        out.append("};")

    for family, icons in families.items():
        assert sorted(icons) == sorted(NAMES)
        for size in SIZES:
            art = [raster(icons[n], size) for n in NAMES]
            emit(f"{family}{size}", size, art)
            sheet.append((art, 1))
        emit(f"{family}80", 80, [raster(icons["Book"], 80)])
    pixel = []
    for n in NAMES:
        rows = PIXEL[n].strip("\n").split("\n")
        assert len(rows) == 16, (n, len(rows))
        for i, r in enumerate(rows):
            assert len(r) == 16, (n, i, len(r), r)
        pixel.append([[c == "#" for c in r] for r in rows])
    emit("pixel16", 16, pixel)
    sheet += [(pixel, 2), (pixel, 3)]
    out += ["}  // namespace Icons", "}  // namespace CrossLink", ""]
    OUT.write_text("\n".join(out))

    if len(sys.argv) > 1:
        width = 60 * len(NAMES)
        rows = []
        for art, k in sheet:
            size = len(art[0]) * k
            for y in range(-6, size + 6):
                row = []
                for a in art:
                    row += [0 if 0 <= y < size and 0 <= x < size and a[y // k][x // k] else 255 for x in range(-6, 54)]
                rows.append(bytes(row))
        subprocess.run(["magick", "-size", f"{width}x{len(rows)}", "-depth", "8", "gray:-", "-filter", "point", "-resize", "200%",
                        sys.argv[1]], input=b"".join(rows), check=True)


main()
