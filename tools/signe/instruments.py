# SPDX-License-Identifier: GPL-3.0-only
"""Source drawings for the FM-1 tone shelves. Run from the firmware root.

Geometry uses local pixel coordinates, inclusive endpoints, and the same
inks as the live scenes. Rasterize once here so the player only ever
decodes a scanline. No imaging library or external artwork required.
"""
from collections import Counter
from pathlib import Path
import re

WIDTH, HEIGHT = 64, 48
# Local's printing inks, from signe_art.h
(INK, PLUM, SLATE, BLUE, LILAC, PINK, BRICK, RUST, RED, ORANGE,
 GOLD, LIGHT, PAPER, TEAL, MINT, OLIVE, LIME, FOG) = range(18)
STEEL = BLUE + 42
BRASS = GOLD + 24
SEA = MINT + 42
WINE = RUST + 24
art = {}
pixels = {}


def new(name):
    global pixels
    pixels = art[name] = {}


def dot(c, x, y):
    pixels[x, y] = c


def rect(c, x, y, w, h):
    for j in range(y, y+h):
        for i in range(x, x+w):
            dot(c, i, j)


def line(c, *coords):
    for i in range(0, len(coords)-2, 2):
        x, y, a, b = coords[i:i+4]
        n = max(abs(a-x), abs(b-y), 1)
        for j in range(n+1):
            dot(c, x+((a-x)*j+n//2)//n, y+((b-y)*j+n//2)//n)


def shape(c, *coords):
    points = list(zip(coords[::2], coords[1::2]))
    for y in range(min(coords[1::2]), max(coords[1::2])+1):
        edges = sorted(x+(a-x)*(y-j)/(b-j) for (x,j),(a,b) in
                       zip(points, points[1:]+points[:1]) if min(j,b) <= y < max(j,b))
        for a,b in zip(edges[::2], edges[1::2]):
            line(c, round(a), y, round(b), y)
    line(c, *coords, *coords[:2])


def oval(c, x, y, rx, ry):
    for j in range(-ry, ry+1):
        width = int((rx+0.45)*(1-(j/(ry+0.45))**2)**0.5)
        rect(c, x-width, y+j, 2*width+1, 1)


def disc(c, x, y, r):
    oval(c, x, y, r, r)


def knob(x, y, cap=STEEL):
    disc(INK, x, y, 2)
    rect(SLATE, x-1, y-1, 3, 3)
    rect(cap, x-1, y-1, 2, 2)
    dot(PAPER, x-1, y-1)


def keys(x, y, count, w=3, h=7):
    rect(INK, x-1, y-1, count*w+2, h+3)
    for i in range(count):
        a = x+i*w
        rect(STEEL, a, y, w-1, h+1)
        rect(PAPER, a, y+1, w, h-2)
        rect(FOG, a+w-1, y+h-4, 1, 3)
        if i%7 not in (0,3):
            rect(INK, a-1, y, 2, h-3)
            rect(SLATE, a-1, y, 1, h-4)


def acoustic_guitar(x, y, main, edge, light):
    # Diagonal neck, sound hole and chrome ferrules. Body centre at x,y.
    def path(c, *xy):
        line(c, *(v+(x if i%2==0 else y) for i,v in enumerate(xy)))
    oval(edge, x-4, y+2, 12, 11)
    oval(main, x-5, y+1, 11, 10)
    disc(main, x+2, y-6, 7)
    path(light, -16,0, -15,-4, -10,-8, -7,-8)
    path(light, -3,-10, 0,-12, 4,-12)
    path(edge, -14,6, -9,10, -3,11, 3,8)
    oval(light, x-4, y, 8, 7)
    disc(BRICK, x, y-2, 5)
    disc(LIGHT, x, y-2, 4)
    disc(INK, x, y-2, 3)
    for i,c in enumerate((GOLD, BRICK, INK, PLUM, INK, edge)):
        path(c, 2,-6+i, 25,-29+i)
    for j in (5,8,11,14,18,22):
        path(STEEL, j,-j-3, j+2,-j-1)
    for j in range(3):
        path(INK, -10+j,4, -5+j,9)
    path(PAPER, -9,4, -5,8)
    for j in (0,2):
        path(STEEL, -8+j,4, 24+j,-28)
    path(PAPER, -2,0, 4,-6)
    shape(main,x+22,y-27,x+30,y-32,x+33,y-31,x+32,y-28,x+26,y-23)
    path(light,22,-27,30,-32,32,-32)
    for j in range(3):
        a = x+23+j*2
        b = y-29-j
        rect(PAPER,a-1,b-1,2,2)
        dot(INK,a+1,b+1)
        rect(STEEL,a+5,b+4,2,2)


def keyboard(body, edge, lid, legs=True):
    if legs:
        for x,dx in ((11,-4),(15,2),(47,-2),(51,4)):
            for s,c in enumerate((INK,STEEL,PAPER)):
                line(c,x+s,25,x+dx+s,43)
            rect(INK,x+dx,42,3,3)
    shape(edge, 5,19, 10,10, 53,10, 58,19, 58,31, 5,31)
    shape(lid, 6,19, 10,10, 53,10, 57,19)
    rect(body,6,19,51,11)
    rect(INK,9,21,45,9)
    rect(PAPER,7,18,49,1)
    keys(11,22,14,3,6)


def pulse_synth():
    shape(BRICK,4,15, 9,6, 54,6, 59,15, 59,39, 4,39)
    shape(GOLD,4,15, 9,6, 54,6, 59,15)
    for x in (5,55):
        rect(RED,x,14,4,24)
        rect(ORANGE,x,15,1,21)
    rect(INK,9,8,46,30)
    rect(SLATE,10,9,44,16)
    rect(PLUM,10,10,44,14)
    for i in range(4):
        knob(14+i*6,14)
        rect(RED if i==1 else STEEL,12+i*6,20,4,2)
    rect(INK,36,11,16,11)
    line(LIME,37,18,39,18,39,14,45,14,45,18,50,18)
    keys(11,28,14,3,8)


# PORTER ST
# The instruments hang under the upper rail, seen from bridge to fretboard.
# The four bass strings and six guitar strings line up with these saddles.
def fingerboard(x, width, stop):
    rect(INK, x-1,0,width+2,stop+1)
    rect(PLUM, x,0,width,stop)
    rect(GOLD, x,0,1,stop)
    rect(RUST, x+width-1,0,1,stop)
    for y in (3,7,11,14):
        if y<stop:
            rect(BLUE,x+1,y,width-2,1)
            dot(FOG,x,y)
    dot(PAPER,32,5)
    dot(PAPER,30,12)
    dot(PAPER,34,12)


def saddle(start, y, spacing, count):
    w=spacing*(count-1)+5
    rect(INK,start-2,y-2,w,6)
    rect(BLUE,start-1,y-1,w-2,4)
    rect(FOG,start-1,y-1,w-2,1)
    for i in range(count):
        x=start+i*spacing
        rect(INK,x,y,1,3)
        dot(PAPER,x,y+1)
        dot(FOG,x-1,y+2)


new("FINGER")
# Sea-glass lacquer. A long bass horn, scooped waist and rolled lower edge.
shape(SLATE, 14,34, 20,25, 15,14, 21,5, 24,7, 26,15, 36,17, 45,14,
      47,18, 45,23, 50,33, 49,39, 45,43, 37,46, 27,46, 19,43)
shape(TEAL, 14,34, 18,26, 18,22, 14,15, 15,9, 20,3, 24,3, 24,7, 22,11,
      24,14, 28,15, 39,17, 44,12, 46,13, 46,17, 43,22, 49,31, 49,36,
      46,41, 38,44, 30,45, 22,43, 16,39)
shape(MINT, 14,34, 18,26, 18,22, 14,15, 15,9, 20,3, 23,3, 22,7, 21,11,
      24,15, 39,18, 44,13, 45,15, 41,22, 47,31, 46,37, 42,40,
      34,43, 24,42, 18,39)
line(FOG, 15,15, 16,9, 20,4, 23,3)
line(PAPER, 16,9, 18,6, 21,4)
line(FOG, 17,18, 19,22, 19,26, 15,32, 15,35, 18,39, 25,42)
line(PAPER, 18,28, 15,32, 15,34)
line(TEAL, 21,7, 20,12, 24,17)
line(FOG, 31,42, 37,41, 41,39)
line(BLUE, 44,26, 47,32, 46,38)
line(PAPER, 41,17, 44,13)
line(TEAL, 16,35, 19,38, 23,39)
# Tortoiseshell guard and staggered pickup halves.
shape(PAPER, 18,13, 20,10, 24,16, 37,16, 42,18, 41,23, 46,31,
      44,37, 40,38, 37,31, 27,29, 21,27, 21,21)
shape(BRICK, 19,13, 20,12, 24,17, 37,17, 41,18, 40,23, 45,31,
      43,36, 41,37, 37,30, 28,28, 22,26, 22,21)
line(RUST, 20,15, 24,19, 28,19)
line(RUST, 23,25, 32,27, 35,26)
line(ORANGE, 38,19, 40,19)
for x,y in ((23,17),(21,15),(32,25),(35,18),(39,24),(27,27),(39,31),(41,28)):
    dot(RED,x,y)
fingerboard(27,9,16)
for x,y in ((23,20),(31,23)):
    rect(INK,x,y,9,5)
    rect(SLATE,x+1,y,7,1)
    dot(FOG,x,y+2)
    dot(FOG,x+8,y+2)
saddle(27,35,3,4)
knob(42,30,FOG)
knob(42,35,FOG)
rect(INK,46,36,3,3)
dot(FOG,47,36)

new("PICK")
for x,y,c,d in ((13,13,BLUE,PLUM),(6,10,RED,RUST),(0,6,GOLD,RUST)):
    shape(d,x+10,y+10,x+14,y+5,x+26,y+3,x+40,y+6,x+43,y+10,x+41,y+17,
          x+30,y+31,x+26,y+32,x+22,y+31,x+12,y+19)
    shape(c,x+10,y+10,x+14,y+5,x+26,y+3,x+40,y+6,x+42,y+10,x+40,y+16,
          x+28,y+29,x+25,y+29,x+13,y+17)
    line(PAPER,x+11,y+10,x+14,y+6,x+23,y+4,x+29,y+4)
    line(LIGHT,x+33,y+5,x+39,y+7,x+41,y+10)
for j in range(3):
    for i in range(4-j):
        disc(RUST,19+i*5+j*2,18+j*4,1)
        dot(LIGHT,19+i*5+j*2,20+j*4)
line(ORANGE,17,26,25,34,29,33,38,23)

new("PULSE")
pulse_synth()

new("TINES")
keyboard(SLATE,INK,BLUE,False)
rect(INK,7,31,50,13)
rect(STEEL,8,31,48,1)
rect(SLATE,9,33,46,10)
for i in range(15):
    rect(PLUM,10+i*3,33,2,9)
    rect(BLUE,10+i*3,34,1,7)
for x in (8,52):
    rect(FOG,x,40,4,3)
    rect(INK,x,44,4,2)
rect(PAPER,29,35,6,2)
rect(PLUM,9,12,45,6)
rect(STEEL,11,11,42,1)
rect(INK,9,14,45,3)
for x in (13,17,21):
    rect(PAPER,x,14,2,2)
rect(FOG,38,15,12,1)
rect(STEEL,9,30,45,1)
line(STEEL,6,17,10,11,15,10,48,10,54,13,56,16)

new("REED")
keyboard(MINT,TEAL,SEA)
for x in (13,38):
    for i in range(6):
        rect(TEAL,x+i*2,12,1,4)
knob(28,14)
knob(34,14)
rect(PAPER,8,19,48,1)
rect(SEA,6,22,2,5)
rect(RED,44,20,3,1)
line(INK,45,32,43,40,36,42)
rect(TEAL,31,41,7,3)
rect(FOG,32,41,5,1)

new("CLAV")
keyboard(RUST,BRICK,ORANGE,False)
rect(INK,9,12,46,6)
rect(SLATE,21,13,32,4)
for x in range(9,21,3):
    rect(LIGHT if x<15 else RED,x,13,2,4)
for x in range(24,51,4):
    rect(BLUE,x,14,2,1)
rect(GOLD,5,20,2,10)
rect(INK,6,32,52,5)
rect(BRICK,7,33,50,2)
rect(GOLD,10,34,7,1)
for x in (9,51):
    rect(SLATE,x,37,4,2)

new("WIRE")
# Cherry semi-hollow. Carved bouts, cream binding and paired sound holes.
outline = [(32,15),(39,15),(41,11),(44,9),(47,9),(49,11),(49,15),
           (45,20),(45,23),(51,29),(53,33),(53,37),(50,41),
           (46,44),(39,46),(32,46)]
outline += [(64-x,y) for x,y in reversed(outline[1:-1])]

def bout(colour, inset, lift):
    shape(colour, *(v for x,y in outline for v in
                    (x+(inset if x<32 else -inset if x>32 else 0),y-(lift if y>25 else 0))))

bout(BRICK,0,0)
bout(LIGHT,0,2)
bout(RUST,1,3)
bout(RED,2,4)
for side in (-1,1):
    def stroke(c,*coords):
        line(c,*(32+side*v if i%2==0 else v for i,v in enumerate(coords)))
    stroke(PINK, 8,15, 11,10, 14,10, 16,12)
    stroke(ORANGE, 15,15, 11,20, 11,24, 17,31)
    stroke(ORANGE, 18,35, 16,38, 10,41, 4,41)
    stroke(RUST, 9,17, 10,14, 12,13)
    stroke(RUST, 8,39, 8,30, 9,27)
    stroke(GOLD, 8,23, 10,25, 11,30, 15,33, 14,35)
    stroke(INK, 8,23, 10,26, 11,30, 15,33, 14,35)
    stroke(INK, 9,24, 10,29, 12,31)
    stroke(INK, 8,23, 8,24)
    stroke(INK, 14,35, 13,35)
line(PAPER, 15,15, 15,12, 18,9)
line(PAPER, 12,35, 14,30, 17,27)
line(BRICK,32,18,32,41)
fingerboard(26,13,15)
# Two black pickup rings, nickel covers and the stop tail.
for y in (17,26):
    rect(INK,24,y-1,17,6)
    rect(SLATE,25,y,15,4)
    rect(FOG,25,y,15,1)
    rect(BLUE,25,y+2,15,1)
    dot(PAPER,24,y+1)
    dot(PAPER,40,y+1)
saddle(27,33,2,6)
rect(BRICK,25,39,15,3)
rect(GOLD,25,39,15,2)
line(LIGHT,26,39,34,39)
for x,y in ((42,35),(46,38),(41,40)):
    knob(x,y,GOLD)
knob(20,15,FOG)

new("SAW")
# A desktop oscillator with a long phosphor trace and steel verniers.
rect(BRICK,6,10,52,32)
rect(ORANGE,6,10,51,30)
rect(INK,9,10,46,31)
rect(BLUE,10,11,44,1)
rect(SLATE,10,26,44,13)
rect(TEAL,12,14,40,10)
for i in range(4):
    x=12+i*10
    line(LIME,x,22,x+8,15,x+8,22)
    dot(PAPER,x+8,15)
for x in (18,45):
    disc(INK,x,32,6)
    disc(STEEL,x,32,4)
    disc(PLUM,x,32,3)
    line(PAPER,x,32,x+(2 if x==18 else -2),29)
for x in (26,31,36):
    rect(INK,x,28,2,9)
    rect(ORANGE,x-1,29+x%6,4,2)
for i in range(3):
    line(INK,14+i*5,11,18+i*5,3,30+i*5,4,32+i*5,11)
    line((RED,GOLD,STEEL)[i],14+i*5,9,18+i*5,2,30+i*5,3,32+i*5,9)

new("BARK")
rect(INK,9,16,46,28)
rect(RUST,10,17,44,26)
rect(ORANGE,10,17,43,24)
rect(BRICK,12,19,40,21)
for x in (22,41):
    for r,c in ((9,INK),(8,BLUE),(7,PLUM),(4,SLATE),(3,INK),(2,STEEL)):
        disc(c,x,29,r)
    line(FOG,x-6,25,x-3,22,x-1,22)
for y in (21,25,33,37):
    for x in range(14,51,3):
        dot(SLATE,x,y)
rect(INK,12,6,40,11)
rect(RED,13,7,38,9)
rect(ORANGE,13,7,37,7)
rect(LIGHT,15,9,34,5)
rect(INK,24,3,16,4)
rect(STEEL,25,3,14,1)
for x in range(18,44,4):
    rect(INK,x,11,2,2)
dot(RED,46,11)
rect(PAPER,27,18,10,2)


# DOWNSHORE
new("DEEP")
# Brass depth sounder in its yoke. The sweep ends at a return on the dial.
rect(INK,8,19,48,8)
rect(BRASS,9,20,46,5)
rect(LIGHT,9,21,46,1)
for x in (10,51):
    rect(BRICK,x,17,3,23)
    rect(GOLD,x,19,1,18)
    knob(x+1,21)
rect(INK,10,38,44,4)
rect(BRASS,11,39,42,1)
for r,c in ((20,INK),(19,BRASS),(18,GOLD),(16,BRICK),(15,TEAL),(14,INK),
            (12,TEAL),(11,INK),(7,TEAL),(6,INK),(3,TEAL),(2,INK)):
    disc(c,32,21,r)
line(LIGHT,15,15,20,8,26,5,32,4)
line(PAPER,19,10,23,7)
for x,y in ((32,4),(32,38),(15,21),(49,21)):
    dot(BRICK,x,y)
line(MINT,21,21,43,21)
line(MINT,32,10,32,32)
shape(MINT,32,21,36,11,42,15)
line(LIME,32,21,42,15)
disc(LIGHT,26,26,1)
dot(PAPER,36,17)

new("RUBBER")
# An old red dive float, four canvas bands and a loop of braided rope.
for r,c in ((22,BRASS),(21,LIGHT),(20,None),(19,BRICK),(18,RED),(15,ORANGE),
            (13,RED),(11,BRICK),(10,INK),(9,None)):
    disc(c,32,23,r)
for (x,y),c in list(pixels.items()):
    if c in (RED,BRICK,ORANGE) and min(abs(x-32),abs(y-23)) < 5:
        dot({RED:LIGHT, ORANGE:PAPER, BRICK:BRASS}[c],x,y)
for pos in [12,52]:
    rect(RUST,pos-1,20,3,7)
    rect(GOLD,pos,20,1,6)
for pos in [3,43]:
    rect(RUST,29,pos-1,7,3)
    rect(GOLD,30,pos,6,1)
line(LIGHT,18,17,22,12,26,10)
line(PAPER,18,18,19,16)

new("THUMB")
acoustic_guitar(22,33,ORANGE,RUST,GOLD)
line(BRICK,8,36,11,41,15,43)
line(PAPER,14,37,17,40)
for i in range(3):
    dot(BRICK,13+i,39+i)

new("TIDE")
# Curled lip and strands of foam with a broken reflection in the trough.
disc(GOLD,45,19,11)
disc(LIGHT,44,18,9)
for x,y,l in ((40,16,14),(37,19,21),(42,22,15)):
    rect(ORANGE,x,y,l,1)
shape(TEAL,4,37,12,32,16,22,18,16,24,10,29,8,35,10,41,14,42,19,36,16,
      31,19,32,26,37,34,48,36,56,32,60,40,50,43,16,43)
shape(MINT,7,38,14,31,18,22,22,15,31,10,37,12,29,15,26,20,26,27,32,36,
      48,39,29,39,22,34,19,31)
for i in range(3):
    line(FOG,11+i*3,36+i,17+i*2,29+i,19+i*2,23,24+i,17)
line(SEA,29,19,28,25,32,32,40,37,50,37,56,34)
for x,y,r in ((18,17,2),(22,12,3),(27,9,3),(32,10,4),(36,11,3),(40,14,3),
              (43,18,2),(35,16,1),(14,23,1),(29,15,1),(49,37,2),(53,35,2),(56,33,2)):
    disc(FOG,x,y,r)
    disc(PAPER,x-1,y-1,max(0,r-1))
for x,y in ((13,16),(14,13),(24,5),(32,2),(39,6),(43,8),(47,14),(44,22),(48,19),(37,25)):
    dot(PAPER,x,y)
for x,y,l in ((9,40,11),(19,42,16),(32,40,7),(44,41,10)):
    rect(FOG,x,y,l,1)

new("VELVET")
shape(WINE,4,16,13,14,24,10,43,11,53,15,59,13,56,23,60,37,49,36,
      40,40,17,39,9,36,4,38,7,25)
shape(RUST,5,16,13,14,24,10,43,11,52,15,58,14,54,24,57,33,42,35,
      23,35,9,32,10,24)
shape(RED,12,16,26,11,42,12,51,16,44,21,32,18,18,21)
line(PINK,16,15,26,12,36,12)
line(GOLD,6,32,18,36,43,37,53,34,59,34)
for x in (6,57):
    for y in (16,35):
        rect(BRASS,x-1,y+1,3,6)
        rect(LIGHT,x-1,y+2,1,4)
        disc(GOLD,x,y,1)
for x in (17,31,45):
    for y in (19,29):
        line(BRICK,x-4,y-3,x,y,x+5,y-4)
        line(RED,x-3,y+2,x,y,x+4,y+3)
        disc(WINE,x,y,1)
        dot(GOLD,x,y-1)

new("TAPE")
rect(INK,5,6,54,34)
rect(SLATE,6,7,52,31)
rect(PLUM,7,8,50,29)
rect(FOG,9,10,46,19)
rect(PAPER,10,11,44,8)
rect(ORANGE,9,18,46,5)
rect(RED,9,22,46,5)
rect(INK,15,16,34,11)
rect(TEAL,26,19,12,5)
for x in (20,43):
    disc(STEEL,x,21,4)
    disc(INK,x,21,3)
    for i,j in ((0,2),(0,-2),(2,0),(-2,0)):
        dot(PAPER,x+i,21+j)
rect(SLATE,26,20,4,3)
rect(MINT,31,20,3,3)
line(BLUE,15,38,18,31,45,31,48,38)
for x in (19,26,37,44):
    rect(INK,x,34,2,3)
for x in (7,56):
    for y in (8,36):
        dot(PAPER,x,y)
line(RUST,16,13,22,14,25,12,31,14,40,13)
rect(BRICK,48,12,4,3)

new("GLASS")
# A cut-glass bottle catching the sky in its facets.
shape(TEAL,14,28,20,18,27,15,27,7,37,7,37,15,44,18,50,28,44,42,20,42)
shape(FOG,15,27,21,18,28,16,28,9,35,9,35,17,43,19,48,27,43,40,20,40)
shape(MINT,21,19,28,17,37,18,46,26,38,22,28,21,16,27)
shape(TEAL,17,28,47,28,42,39,24,39)
shape(MINT,22,28,42,28,38,39,28,39)
shape(SEA,27,28,37,28,34,39,30,39)
line(PAPER,19,28,22,23,27,21,24,28,27,38)
line(PAPER,17,27,46,27)
line(FOG,40,37,44,29)
line(PAPER,28,10,28,16,25,17)
rect(BRICK,26,2,12,7)
rect(GOLD,27,3,10,5)
rect(BRASS,26,5,12,1)
rect(FOG,24,8,16,3)
rect(PAPER,25,8,9,1)
rect(TEAL,26,11,12,1)
line(PAPER,21,40,41,40)

new("KALIMBA")
shape(RUST,14,6,49,6,54,36,49,42,15,42,10,36)
shape(ORANGE,15,6,48,6,52,35,48,39,16,39,12,35)
for x in range(16,49,5):
    line(GOLD,x,7,x-1,29,x,36)
disc(BRICK,32,30,7)
disc(LIGHT,32,30,6)
disc(INK,32,30,5)
rect(BRICK,13,10,38,5)
rect(STEEL,14,11,36,1)
for a in range(-5,6):
    x=32+a*3
    h=21-abs(a)*2
    rect(BRICK,x,5,2,h+1)
    rect(STEEL,x-1,4,2,h)
    rect(PAPER,x-1,4,1,h-2)
    if not a%3:
        rect(RED,x-1,16,2,3)
rect(INK,13,12,38,1)
rect(FOG,14,13,36,1)
for x in (17,46):
    disc(BRICK,x,33,1)

new("FLUTE")
for j,c in enumerate((BRICK,GOLD,LIGHT,GOLD,ORANGE,RUST,BRICK)):
    line(c,5,36+j,55,3+j)
for x,y in ((6,36),(11,32),(37,15),(50,6),(54,3)):
    for j,c in enumerate((RUST,BRICK,LIGHT)):
        line(c,x+j,y,x+j+3,y+5)
for i in range(6):
    disc(INK,16+4*i,32-round(i*2.64),1)
disc(BRICK,46,12,2)
disc(INK,46,12,1)
line(RED,41,15,46,24,52,28)
line(GOLD,43,14,48,23,52,27)
disc(RUST,52,28,3)
disc(RED,51,27,2)
dot(PAPER,50,26)
shape(RED,51,31,53,31,57,41,48,40)
rect(LIGHT,50,32,5,2)
line(ORANGE,51,34,50,39)
line(BRICK,53,35,54,40)


# HUDSON
new("BOW")
# Double bass with an arched bridge, scroll and endpin.
rect(STEEL,29,38,2,9)
for x in (23,34):
    disc(BRICK,x,22,6)
    disc(BRICK,x,35,8)
    disc(RUST,x,21,5)
    disc(RUST,x,34,7)
rect(RUST,22,20,13,21)
oval(ORANGE,28,25,7,8)
oval(ORANGE,28,34,10,7)
line(GOLD,18,35,20,30,23,29,21,26,19,24,19,21,22,18)
line(LIGHT,20,39,18,36,18,34)
line(BRICK,38,36,35,40,32,40)
for d in (-1,1):
    line(BRICK,29+5*d,25,29+7*d,26,29+5*d,32,29+7*d,33)
    dot(INK,29+5*d,25)
    dot(INK,29+7*d,33)
rect(INK,27,3,5,25)
rect(GOLD,27,9,1,11)
disc(BRICK,29,4,3)
disc(ORANGE,28,3,2)
dot(LIGHT,28,3)
for a in (6,9):
    rect(BRICK,24,a,10,1)
    rect(GOLD,24,a-1,2,2)
    rect(GOLD,33,a,2,2)
shape(INK,26,35,32,35,30,42,28,42)
for x in (28,30):
    rect(LIGHT,x,10,1,26)
rect(PAPER,25,31,9,1)
line(INK,44,43,49,5,51,4)
line(ORANGE,45,43,50,5,52,4)
line(PAPER,46,43,52,6,52,4)
rect(BRICK,43,37,5,5)
rect(GOLD,44,38,4,1)

new("FLOOR")
for x,d in ((13,-3),(48,3),(33,1)):
    line(STEEL,x,28,x+d,42)
    line(PAPER,x+1,28,x+d+1,42)
    rect(INK,x+d-1,42,4,2)
oval(INK,31,32,21,6)
oval(STEEL,31,31,21,6)
rect(INK,10,10,43,22)
rect(BRICK,11,10,41,21)
oval(BRICK,31,29,20,5)
for x,w,c in ((13,28,RUST),(16,14,RED),(17,6,ORANGE),(19,2,GOLD),(44,3,RUST)):
    rect(c,x,13,w,19)
oval(INK,31,11,21,7)
oval(FOG,31,10,21,7)
oval(PLUM,31,10,19,6)
oval(STEEL,31,11,18,4)
oval(PAPER,31,12,17,3)
for x,y in ((11,13),(17,17),(30,18),(44,17),(50,13)):
    rect(INK,x,y,2,17)
    rect(FOG,x,y,1,16)
    rect(BLUE,x-1,y+5,4,6)
    rect(PAPER,x,y+5,2,3)

new("BELLOWS")
shape(BRICK,4,13,12,6,51,6,59,12,59,35,53,42,10,42,4,36)
rect(PLUM,12,9,40,30)
for i in range(8):
    x=16+i*4
    rect(RED,x,10,2,29)
    rect(INK,x+2,9,2,31)
    rect(ORANGE,x,11,1,23)
    rect(RUST,x,33,1,5)
    line(GOLD,x,10,x+3,12)
    line(GOLD,x,38,x+3,36)
for x in (5,47):
    rect(RUST,x,11,12,26)
    rect(RED,x+1,11,9,25)
    rect(LIGHT,x,12,12,1)
    rect(GOLD,x,34,12,1)
    rect(INK,x+2,15,8,17)
for a in range(3):
    for j in range(5):
        rect(PAPER,7+a*3,16+j*3+a%2,2,2)
for j in range(7):
    rect(LIGHT,49,15+j*2,7,1)
    if j not in (2,6):
        rect(INK,49,15+j*2,3,1)
line(INK,11,7,5,4,1,13,1,34,6,41)
line(GOLD,11,8,5,5,2,13,2,34,7,41)

new("ROSEWOOD")
for x in (9,51):
    rect(BRICK,x,29,4,13)
    rect(GOLD,x,31,1,10)
    rect(INK,x-1,41,6,2)
rect(BRICK,6,18,52,13)
rect(RUST,7,20,50,8)
for i in range(8):
    x = 9+i*6
    rect(BRASS,x,25,4,14-i)
    rect(GOLD,x+1,25,1,13-i)
    rect(LIGHT,x+2,25,1,11-i)
rect(INK,6,26,52,3)
for i in range(9):
    x=5+i*6
    rect(INK,x,11+i,6,16-i)
    rect(RUST if i%2 else BRICK,x,11+i,5,15-i)
    rect(ORANGE if i%2 else RED,x,11+i,4,12-i)
    rect(LIGHT,x,11+i,4,1)
    dot(BRICK,x+2,21)
for x,a,y in ((17,38,20),(43,21,20)):
    line(BRICK,x,5,a,y)
    line(GOLD,x,4,a,y-1)
    disc(INK,x,4,4)
    disc(STEEL,x,4,3)
    disc(PAPER,x-1,3,1)

new("FELT")
rect(BRICK,8,5,48,33)
rect(RUST,9,6,45,30)
rect(BRICK,11,8,40,13)
for x in (14,32):
    rect(RUST,x,10,16,10)
    rect(ORANGE,x,10,16,1)
    rect(RED,x,11,1,9)
    rect(INK,x+1,19,14,1)
rect(GOLD,7,4,50,2)
rect(RUST,6,3,52,2)
rect(ORANGE,6,3,52,1)
rect(INK,6,22,52,10)
keys(8,23,16,3,7)
rect(GOLD,6,31,52,1)
for x in (8,51):
    rect(BRICK,x,30,5,14)
    rect(ORANGE,x,32,1,11)
    rect(INK,x-1,42,7,3)
    dot(GOLD,x+1,43)
rect(BRICK,10,40,44,2)
rect(INK,17,33,30,7)
rect(RUST,18,34,28,5)
for x in (28,31,34):
    rect(GOLD,x,39,2,4)
    dot(PAPER,x,42)
rect(RED,20,21,25,1)
for x in (22,32):
    rect(LIGHT,x,12,10,9)
    rect(PAPER,x,12,9,8)
    for j in (14,16,18):
        rect(BRASS,x+1,j,6,1)
        dot(INK,x+j%5+1,j)

new("VIOLAS")
for x,y,c,edge in ((21,4,RED,BRICK),(40,1,ORANGE,RUST)):
    rect(BRICK,x-1,y+4,3,22)
    disc(edge,x,y+3,2)
    dot(LIGHT,x,y+2)
    for j in (5,8):
        rect(BRICK,x-3,y+j,7,1)
        dot(GOLD,x-3,y+j)
    for dy,r in ((21,7),(33,9)):
        oval(edge,x,y+dy,r,r-1)
        oval(c,x-1,y+dy-1,r-1,r-2)
        line(GOLD,x-r+1,y+dy,x-r+2,y+dy-3,x-3,y+dy-r+2)
    rect(c,x-4,y+20,9,14)
    rect(INK,x-1,y+9,3,15)
    rect(INK,x-2,y+32,5,3)
    rect(INK,x-1,y+34,3,6)
    rect(LIGHT,x,y+9,1,24)
    rect(PAPER,x-3,y+28,7,1)
    for d in (-1,1):
        line(BRICK,x+4*d,y+24,x+3*d,y+29,x+5*d,y+30)
    oval(PLUM,x-4,y+37,3,2)
line(BRICK,52,43,55,5)
line(PAPER,54,43,56,6)

new("GUT")
# Gut strings crossing a carved lute belly.
oval(BRICK,23,29,17,15)
oval(RUST,22,28,16,14)
shape(RUST,13,16,31,12,39,18,39,28,33,39)
oval(GOLD,21,28,14,13)
shape(GOLD,16,16,30,13,37,18,36,28,26,39)
line(LIGHT,8,29,11,21,17,17,30,14)
for i in range(7):
    line((RUST,BRICK,INK,GOLD,INK,BRICK,RUST)[i],29,14+i,49,2+i)
for i in range(5):
    line(BRASS,32+i*3,14-i*2,35+i*3,17-i*2)
disc(RUST,26,24,6)
disc(LIGHT,26,24,5)
disc(BRICK,26,24,4)
for a in (-2,0,2):
    dot(GOLD,26+a,24)
    dot(GOLD,26,24+a)
line(BRICK,11,28,20,38)
for i in range(3):
    line(PAPER,14+i,30+i,48+i,5+i)
shape(RUST,47,2,50,1,59,10,55,12,46,6)
line(ORANGE,48,2,57,10)
for i in range(4):
    rect(GOLD,50+2*i,1+2*i,2,2)

new("BRONZE")
oval(BRICK,31,40,18,4)
oval(RED,31,39,16,3)
shape(BRASS,7,18,55,18,53,28,45,36,36,39,25,39,15,35,9,28)
shape(GOLD,8,19,51,17,49,27,42,33,25,36,15,32,10,26)
shape(LIGHT,12,21,19,23,26,34,18,31)
oval(ORANGE,31,18,24,7)
oval(LIGHT,31,17,24,6)
oval(BRICK,31,17,22,5)
oval(RUST,31,19,19,3)
line(BRASS,10,25,18,29,31,31,43,29,52,25)
line(PAPER,10,20,19,23,33,24,45,22)
for i in range(7):
    x=16+5*i
    dot(RUST,x,30-abs(3-i))
for j,c in enumerate((BRICK,ORANGE,GOLD,BRICK)):
    line(c,29,16+j,53,2+j)
disc(BRICK,28,17,5)
disc(RUST,27,16,4)
disc(RED,26,15,2)
line(LIGHT,29,21,39,20)

new("BREATH")
for i in range(9):
    x=10+5*i
    h=38-i*3
    rect(BRICK,x,6,5,h)
    rect(BRASS,x,6,4,h-1)
    rect(GOLD,x+1,6,2,h-1)
    rect(LIGHT,x+1,7,1,h-4)
    rect(PAPER,x,5,4,2)
    rect(BRICK,x+1,5,2,1)
    rect(RUST,x,2+h,4,1)
for y in (10,16):
    rect(BRICK,9,y,46,4)
    rect(RED,9,y,46,2)
    for x in range(10,54,5):
        line(LIGHT,x,y,x+2,y+2,x+4,y)
line(RUST,6,34,14,35,34,32,49,25,54,20)
line(GOLD,7,33,14,34,34,31,49,24,54,19)


# UNDERCITY
new("SUB")
rect(PLUM,9,2,46,43)
rect(BLUE,9,2,46,41)
rect(INK,10,3,44,39)
for r,c in ((19,SLATE),(18,INK),(17,PINK),(16,RUST),(15,PLUM),(14,INK),
            (13,SLATE),(12,BLUE),(11,SLATE),(10,PLUM),(8,INK),(6,SLATE),(5,PLUM)):
    disc(c,32,22,r)
line(PAPER,18,13,23,8,28,6)
line(FOG,22,17,26,13,29,12)
line(STEEL,28,20,30,18,33,18)
line(PINK,39,37,45,32,48,26)
for x in (12,51):
    for y in (5,39):
        rect(STEEL,x,y,2,2)
        dot(INK,x+1,y)
rect(RED,28,42,8,1)

new("KNOCK")
# Bank of velocity pads, with one of the translucent caps lit.
shape(SLATE,5,17,11,5,52,5,58,17,58,41,5,41)
shape(STEEL,5,17,11,5,52,5,58,17)
shape(PLUM,7,17,12,6,51,6,56,17,56,36,7,36)
rect(INK,6,36,52,4)
rect(BLUE,9,38,29,1)
rect(PINK,47,38,7,1)
rect(INK,12,8,14,6)
rect(MINT,13,9,12,3)
for x in range(15,24,3):
    dot(TEAL,x,10)
for x in (32,39,46):
    knob(x,10)
for i in range(4):
    for j in range(3):
        x=10+i*11
        y=15+j*7
        lit=(i,j)==(2,1)
        rect(INK,x,y,10,7)
        rect(RED if lit else BLUE,x+1,y,8,6)
        rect(GOLD if lit else LILAC,x+1,y,8,4)
        rect(PAPER if lit else FOG,x+1,y,8,1)
        if lit:
            rect(LIGHT,x+2,y+1,6,2)

new("GRIT")
shape(BRICK,15,9,19,3,44,3,48,9,48,43,15,43)
rect(RED,16,9,32,31)
rect(ORANGE,16,9,31,29)
rect(GOLD,16,9,1,27)
rect(PAPER,17,9,30,1)
rect(RUST,19,5,26,3)
for x in (20,29,38):
    rect(INK,x,1,6,6)
    rect(SLATE,x+1,2,4,3)
    dot(PAPER,x+1,2)
rect(INK,19,13,26,13)
for i in range(8):
    rect(RUST,20+i*3,15,2,9)
    rect(GOLD,20+i*3,15,1,9)
for x in (23,32,41):
    knob(x,11,LIGHT)
for r,c in ((5,BRICK),(4,PAPER),(3,SLATE),(2,STEEL)):
    disc(c,32,32,r)
rect(PAPER,31,30,2,1)
rect(RED,40,30,3,3)
dot(LIGHT,41,31)
for x in (10,48):
    rect(INK,x,16,6,8)
    rect(STEEL,x,17,6,5)
    rect(PAPER,x,18,6,1)
line(INK,11,20,4,20,4,38,14,40)
line(PINK,10,19,3,19,3,36,8,39)

new("PIANO")
for x in (9,43,51):
    rect(INK,x,21,4,21)
    rect(BLUE,x,31,1,9)
    rect(GOLD,x,41,4,2)
    dot(PAPER,x,41)
rect(PLUM,7,18,49,8)
shape(INK,6,22,21,13,54,11,58,20,48,31,6,31)
shape(RUST,11,21,22,15,51,13,54,20)
for i in range(7):
    line(GOLD,13+5*i,20,24+4*i,15)
shape(PLUM,7,13,10,10,22,8,34,3,46,2,54,6,56,9,40,11,26,15,8,16)
line(LILAC,7,13,22,9,34,4,46,3,53,6)
line(BLUE,12,14,36,7,47,6)
line(FOG,11,15,11,20)
line(LILAC,56,10,53,19)
rect(SLATE,7,22,41,10)
keys(8,23,13,3,6)
rect(PINK,7,31,41,1)
line(STEEL,23,32,23,37,32,37,32,32)
for x in range(24,32,3):
    rect(GOLD,x,37,1,3)

new("BRASS")
# Trumpet flare, valve slides, two loops of tubing.
for dy in (0,6):
    line(BRASS,19,23+dy,16,26+dy,18,31+dy,39,31+dy,42,28+dy,40,24+dy)
    line(LIGHT,18,23+dy,15,26+dy,17,30+dy,39,30+dy,41,28+dy,39,24+dy)
rect(BRASS,3,19,47,5)
rect(GOLD,4,19,45,3)
rect(PAPER,5,20,44,1)
rect(STEEL,3,17,3,8)
rect(PAPER,3,17,1,6)
shape(BRASS,32,19,42,16,53,6,53,37,42,27,32,24)
shape(GOLD,32,19,42,16,52,8,52,31,42,24,32,22)
line(LIGHT,33,20,44,18,50,13)
oval(LIGHT,53,21,7,16)
oval(RUST,54,21,5,14)
oval(BRICK,53,22,4,11)
line(PAPER,49,9,52,6,55,6)
for x in (16,22,28):
    rect(BRASS,x,12,4,22)
    rect(GOLD,x,12,3,21)
    rect(PAPER,x,13,1,19)
    rect(STEEL,x+1,8,2,5)
    rect(LIGHT,x-1,8,6,2)
    rect(RUST,x,17,4,1)
    rect(BRICK,x,28,4,1)

new("STRINGS")
# Swept gold column of a concert harp and staggered tuning pins.
shape(BRASS,8,4,15,6,24,13,33,12,44,5,51,6,54,12,48,15,38,17,
      22,16,16,13,16,39,11,40)
rect(GOLD,10,8,5,32)
rect(LIGHT,11,10,1,28)
line(GOLD,10,5,15,7,23,13,34,13,45,6,51,7,53,11)
for i in range(10):
    x=18+3*i
    y=15-abs(4-i)
    rect((FOG,PINK,STEEL,FOG)[i%4],x,y,1,40-i*3-y+1)
    dot(PAPER,x,y)
shape(BRICK,12,39,22,37,51,10,54,14,27,42,12,43)
line(ORANGE,15,40,23,38,51,11)
line(LIGHT,23,37,49,12)
rect(GOLD,8,40,22,3)
rect(BRASS,7,43,25,2)
for x in (8,44):
    disc(GOLD,x+3,6,3)
    dot(PAPER,x+2,5)
rect(BRICK,9,12,7,2)

new("VOICE")
rect(STEEL,30,31,4,13)
oval(SLATE,32,43,13,3)
oval(FOG,32,42,12,2)
oval(INK,32,42,8,1)
rect(PAPER,30,32,1,9)
for x in (16,46):
    rect(BLUE,x,13,3,15)
    rect(FOG,x,14,1,13)
    knob(x+1,16)
for i,c in enumerate((INK,FOG,SLATE)):
    line(c,17,25+i,22,31+i,41,31+i,47,25+i)
rect(BLUE,21,6,22,19)
oval(FOG,32,7,10,6)
oval(STEEL,32,24,10,5)
rect(FOG,22,6,19,19)
rect(PAPER,24,5,5,19)
for y in range(7,26,4):
    rect(INK,22,y,8,2)
    rect(PLUM,34,y,8,2)
    rect(SLATE,26,y+2,4,1)
rect(STEEL,31,4,2,22)
rect(PAPER,32,5,1,20)
rect(PINK,30,19,4,4)
rect(RED,31,20,2,2)

new("TALKBOX")
# Coiled translucent hose plugged into the front of the stompbox.
shape(INK,8,26,14,13,46,13,51,26,51,41,8,41)
shape(MINT,9,26,15,14,45,14,50,26)
rect(TEAL,9,27,41,12)
rect(FOG,9,26,41,1)
rect(SLATE,10,37,39,1)
for x in (18,26,34):
    knob(x,18)
    rect(TEAL,x-2,22,5,1)
disc(INK,19,32,4)
disc(PAPER,19,32,3)
disc(BLUE,19,33,2)
disc(RED,28,31,1)
disc(INK,41,31,5)
for i,c in enumerate((INK,BLUE,FOG,PAPER,STEEL,INK)):
    line(c,40,28+i,46,30+i,54,27+i,58,21+i,58,9+i,52,3+i,40,1+i,20,1+i,
         9,4+i,5,8+i,5,14+i,9,16+i)
rect(PLUM,6,14,8,9)
rect(PINK,8,14,4,8)
rect(PAPER,8,14,1,7)

new("FOLD")
rect(SLATE,8,4,48,38)
rect(PLUM,9,5,46,35)
for x in (10,52):
    rect(STEEL,x,6,2,33)
    for y in (8,36):
        dot(INK,x,y)
rect(INK,14,7,36,16)
for x in range(16,50,4):
    rect(TEAL,x,8,1,14)
for y in (10,14,18):
    rect(TEAL,15,y,34,1)
line(PINK,15,16,20,9,25,18,29,11,33,20,38,9,42,18,46,11,49,15)
for x in (18,26,35,44):
    knob(x,27,FOG)
    disc(INK,x,35,3)
    disc(STEEL,x,35,2)
    dot(INK,x,35)
for x,c in ((18,GOLD),(26,MINT)):
    line(INK,x,35,x+4,43,x+12,43,x+17,35)
    line(c,x,35,x+4,44,x+12,44,x+17,35)
    line(c,x,34,x+4,42,x+12,42,x+17,34)



def sprite(name):
    # Ink the exposed edge. All instruments share the same baseline.
    p = {xy:c for xy,c in art[name].items() if c is not None}
    shift = HEIGHT - 2 - max(y for x,y in p)
    image = {(x,y+shift): c for (x,y),c in p.items()}
    assert all(0 <= x < WIDTH and 0 <= y < HEIGHT for x,y in image), name
    for x,y in list(image):
        for dx,dy in ((1,0), (-1,0), (0,-1), (0,1)):
            image.setdefault((x+dx,y+dy), INK)
    inks = [None] + sorted(set(image.values()))
    assert len(inks) <= 16, (name, inks)
    # The outline can extend a pixel past the drawing.
    left = max(0,min(x for x,y in image))
    top = max(0,min(y for x,y in image))
    width = min(WIDTH,1+max(x for x,y in image))-left
    # Every drawing ends on the shared baseline. Only visit its occupied
    # columns on the instrument, even in the lower LCD strip.
    indices = [inks.index(image.get((x,y))) for y in range(top,HEIGHT)
               for x in range(left,left+width)]
    # A pixel predicted from a neighbour never spells out its colour.
    # Give the same low numbers to frequent misses across the 36
    # palettes, so they can share a shorter code. Keep zero transparent.
    misses = Counter(code for ctx,code in symbols(width,indices,rank=True) if ctx == 33)
    order = sorted(range(1,len(inks)), key=lambda k: -misses[k])
    rank = {k:n for n,k in enumerate([0]+order)}
    header = bytes([left,top,width,len(order)]+[inks[k] for k in order])
    return header, [rank[k] for k in indices]


def symbols(width, data, rank=False):
    """Left, above, above left, above right, or a new palette index."""
    row = [0]*(width+2)
    for y in range(0,len(data),width):
        prior = left = corner = 0
        for x in range(1,width+1):
            pix = data[y+x-1]
            up,right = row[x:x+2]
            context = (left==up)+2*(left==corner)+4*(up==corner)+8*(right==up)
            # A flat run coming from the left is more likely to continue.
            context += 16 * (prior == left)
            prior = left
            if not (left|up|corner|right):
                context = 32
            prediction = [left,up,corner,right]
            if pix in prediction:
                yield context, prediction.index(pix)
            else:
                yield context, 4
                # Skip predicted inks in the literal alphabet. Rank misses
                # in the original palette before the final coding pass.
                skip = int(left < pix) + int(up != left and up < pix)
                yield 33, pix if rank else pix - skip
            row[x] = left = pix
            corner = up


def tables(objects):
    """One byte of precision permits single-byte renormalisation in C."""
    counts = [[0]*5 for _ in range(33)]+[[0]*16]
    for header,pixels in objects:
        for context,code in symbols(header[2],pixels):
            counts[context][code] += 1
    for i,row in enumerate(counts):
        total = sum(row)
        if total:
            freq = [max(round(256*n/total),int(n>0)) for n in row]
            freq[row.index(max(row))] += 256-sum(freq)
            assert all(x>=0 for x in freq) and sum(freq)==256
            counts[i] = [sum(freq[:j+1]) for j in range(len(freq))]
    return counts


def encode(header, pixels, cumulative):
    """Byte rANS. The forward decoder has a 24-bit state and a single row."""
    state, stream = 1<<16, bytearray()
    for context,code in reversed(list(symbols(header[2],pixels))):
        row = cumulative[context]
        low = row[code-1] if code else 0
        freq = row[code]-low
        assert freq>0
        if state>=freq<<16:
            stream.append(state&255)
            state >>= 8
        state = (state//freq<<8)+low+state%freq
        assert 1<<16 <= state < 1<<24
    return header+state.to_bytes(3,'little')+stream[::-1]


def emit():
    names = re.findall(r'SG_TONE\("([^"]+)"', Path('firmware/src/signe_tones.h').read_text())
    assert list(art) == names, 'Check SEL object order against the tone bank'
    objects = [sprite(name) for name in names]
    cumulative = tables(objects)
    data = bytearray()
    offsets = []
    lines = ['/* SPDX-License-Identifier: GPL-3.0-only */',
             '/* Generated by tools/signe/instruments.py */',
             'static const uint8_t sa_cdf[]={']
    for row in cumulative:
        # Store the last slot of each interval. Every used context
        # predicts the first symbol at least once, so 0..255 suffice.
        if row[-1]:
            assert row[0] and row[-1] == 256
            row = [end - 1 for end in row]
        lines.append('    '+','.join(map(str,row))+',')
    lines += ['};','static const uint8_t sa_objects[]={']
    for name,(header,pixels) in zip(names,objects):
        offsets.append(len(data))
        block = encode(header,pixels,cumulative)
        lines.append('    /* '+name+' */')
        for i in range(0,len(block),24):
            lines.append('    '+','.join(map(str,block[i:i+24]))+',')
        data.extend(block)
    assert len(data) < 65536
    lines += ['};', 'static const uint16_t sa_offset[]={']
    for i in range(0,len(offsets),9):
        lines.append('    '+','.join(map(str,offsets[i:i+9]))+',')
    lines.append('};')
    Path('firmware/gen/signe_instruments.inc').write_text('\n'.join(lines)+'\n')
    print(len(data), 'bytes in', len(art), 'objects')


if __name__ == '__main__':
    emit()
