#!/usr/bin/env python3
"""Gera android/app/src/main/assets/ui_icons.png: atlas RGBA 8 colunas x 3 linhas, celulas de 128 px.
Icones brancos (tingidos no jogo) ou coloridos (moeda, diamante, estrela, trofeu, presente dourado).
Indices (devem bater com game/lobby/Lobby.h, enum Icon): 0 user, 1 cart, 2 star, 3 clipboard, 4 trophy, 5 calendar, 6 gift, 7 people,
8 gear, 9 chart, 10 backpack, 11 pistol, 12 shirt, 13 flask, 14 crown, 15 coin, 16 diamond, 17 chat, 18 plus, 19 gift gold, 20 lock, 21 check"""
import math, sys
from PIL import Image, ImageDraw

S = 512
W = (255, 255, 255, 255)
CLEAR = (0, 0, 0, 0)

def canvas():
    im = Image.new("RGBA", (S, S), CLEAR)
    return im, ImageDraw.Draw(im)

def user(d):
    d.ellipse((176, 70, 336, 230), fill=W)
    d.ellipse((90, 270, 422, 640), fill=W)

def cart(d):
    d.polygon([(30, 90), (120, 90), (150, 150), (480, 150), (430, 320), (170, 320), (200, 370), (440, 370), (440, 405), (160, 405), (110, 140), (30, 140)], fill=W)
    d.ellipse((170, 410, 240, 480), fill=W); d.ellipse((350, 410, 420, 480), fill=W)

def star(d):
    pts = []
    for i in range(10):
        r = 235 if i % 2 == 0 else 100
        a = -math.pi / 2 + i * math.pi / 5
        pts.append((256 + r * math.cos(a), 270 + r * math.sin(a)))
    d.polygon(pts, fill=(255, 200, 40, 255))

def clipboard(d):
    d.rounded_rectangle((100, 70, 412, 480), 40, fill=W)
    d.rounded_rectangle((180, 30, 332, 120), 28, fill=(150, 150, 150, 255))
    d.line([(165, 300), (235, 370), (355, 225)], fill=(30, 30, 36, 255), width=44, joint="curve")

def trophy(d):
    g = (255, 200, 40, 255)
    d.polygon([(130, 60), (382, 60), (356, 250), (256, 340), (156, 250)], fill=g)
    d.arc((40, 90, 190, 250), 90, 270, fill=g, width=26); d.arc((322, 90, 472, 250), 270, 90, fill=g, width=26)
    d.rectangle((226, 330, 286, 400), fill=g); d.rounded_rectangle((150, 395, 362, 455), 14, fill=g)

def calendar(d):
    d.rounded_rectangle((60, 90, 452, 460), 46, fill=W)
    d.rectangle((60, 90, 452, 190), fill=(210, 210, 210, 255)); d.rounded_rectangle((60, 90, 452, 190), 46, fill=(210, 210, 210, 255))
    d.rectangle((60, 150, 452, 190), fill=(210, 210, 210, 255))
    d.rounded_rectangle((130, 40, 170, 130), 14, fill=W); d.rounded_rectangle((342, 40, 382, 130), 14, fill=W)
    for r in range(3):
        for c in range(4):
            x = 100 + c * 85; y = 220 + r * 75
            d.rounded_rectangle((x, y, x + 55, y + 48), 10, fill=(60, 60, 72, 255))

def gift(d, body=W, rib=(220, 40, 50, 255)):
    d.rounded_rectangle((90, 230, 422, 460), 20, fill=body)
    d.rounded_rectangle((60, 160, 452, 250), 20, fill=body)
    d.rectangle((226, 160, 286, 460), fill=rib)
    d.ellipse((130, 50, 260, 170), outline=rib, width=34); d.ellipse((252, 50, 382, 170), outline=rib, width=34)

def people(d):
    d.ellipse((290, 100, 420, 230), fill=(190, 190, 190, 255)); d.ellipse((250, 250, 480, 520), fill=(190, 190, 190, 255))
    d.ellipse((90, 90, 250, 250), fill=W); d.ellipse((40, 280, 300, 620), fill=W)

def gear(d):
    pts = []
    n = 8
    for i in range(n * 4):
        a = i * 2 * math.pi / (n * 4)
        k = i % 4
        r = 238 if k in (0, 1) else 178
        pts.append((256 + r * math.cos(a), 256 + r * math.sin(a)))
    d.polygon(pts, fill=W); d.ellipse((86, 86, 426, 426), fill=W)
    d.ellipse((176, 176, 336, 336), fill=CLEAR)

def chart(d):
    d.rounded_rectangle((70, 290, 170, 460), 12, fill=W); d.rounded_rectangle((206, 180, 306, 460), 12, fill=W); d.rounded_rectangle((342, 70, 442, 460), 12, fill=W)

def backpack(d):
    d.rounded_rectangle((130, 40, 382, 130), 70, outline=W, width=26)
    d.rounded_rectangle((100, 100, 412, 480), 80, fill=W)
    d.rounded_rectangle((160, 300, 352, 430), 26, fill=(60, 60, 72, 255))
    d.rectangle((100, 205, 412, 225), fill=(60, 60, 72, 255))

def pistol(d):
    d.rounded_rectangle((50, 150, 470, 250), 22, fill=W)
    d.polygon([(290, 240), (400, 240), (366, 440), (285, 440)], fill=W)
    d.arc((190, 210, 330, 340), 0, 180, fill=W, width=26)
    d.rectangle((80, 120, 130, 150), fill=W)

def shirt(d):
    d.polygon([(170, 60), (256, 120), (342, 60), (470, 150), (410, 250), (360, 215), (360, 460), (152, 460), (152, 215), (102, 250), (42, 150)], fill=W)

def flask(d):
    d.polygon([(200, 50), (312, 50), (312, 210), (440, 410), (420, 470), (92, 470), (72, 410), (200, 210)], fill=W)
    d.polygon([(130, 340), (382, 340), (440, 410), (420, 470), (92, 470), (72, 410)], fill=(120, 230, 250, 255))
    d.rectangle((180, 30, 332, 62), fill=W)

def crown(d):
    d.polygon([(50, 390), (40, 130), (170, 255), (256, 90), (342, 255), (472, 130), (462, 390)], fill=W)
    d.rounded_rectangle((50, 410, 462, 470), 14, fill=W)
    d.ellipse((236, 270, 276, 310), fill=(230, 50, 60, 255))

def coin(d):
    d.ellipse((30, 30, 482, 482), fill=(205, 140, 20, 255)); d.ellipse((60, 60, 452, 452), fill=(255, 205, 60, 255))
    d.ellipse((100, 100, 412, 412), outline=(225, 160, 30, 255), width=22)
    d.polygon([(256, 150), (290, 235), (370, 240), (308, 292), (330, 372), (256, 326), (182, 372), (204, 292), (142, 240), (222, 235)], fill=(225, 160, 30, 255))

def diamond(d):
    c = (70, 200, 255, 255)
    d.polygon([(256, 480), (50, 200), (140, 60), (372, 60), (462, 200)], fill=c)
    d.polygon([(140, 60), (256, 200), (372, 60)], fill=(150, 235, 255, 255))
    d.polygon([(50, 200), (256, 200), (140, 60)], fill=(110, 215, 255, 255)); d.polygon([(462, 200), (256, 200), (372, 60)], fill=(60, 170, 235, 255))
    d.polygon([(256, 480), (50, 200), (256, 200)], fill=(45, 150, 225, 255)); d.polygon([(256, 480), (462, 200), (256, 200)], fill=(30, 120, 205, 255))

def chat(d):
    d.rounded_rectangle((40, 70, 472, 350), 70, fill=W)
    d.polygon([(120, 330), (130, 460), (250, 340)], fill=W)
    for x in (150, 256, 362): d.ellipse((x - 26, 190, x + 26, 242), fill=(60, 60, 72, 255))

def plus(d):
    d.rounded_rectangle((210, 60, 302, 452), 24, fill=W); d.rounded_rectangle((60, 210, 452, 302), 24, fill=W)

def lock(d):
    d.arc((130, 40, 382, 280), 180, 360, fill=W, width=44); d.rectangle((130, 150, 174, 230), fill=W); d.rectangle((338, 150, 382, 230), fill=W)
    d.rounded_rectangle((90, 210, 422, 470), 40, fill=W); d.ellipse((226, 300, 286, 360), fill=(60, 60, 72, 255)); d.rectangle((246, 330, 266, 410), fill=(60, 60, 72, 255))

def check(d):
    d.line([(90, 280), (210, 400), (430, 130)], fill=W, width=70, joint="curve")

ICONS = [user, cart, star, clipboard, trophy, calendar, gift, people, gear, chart, backpack, pistol, shirt, flask, crown, coin, diamond, chat, plus,
         lambda d: gift(d, (255, 200, 40, 255), (120, 60, 20, 255)), lock, check]

def main(out):
    cell = 128
    atlas = Image.new("RGBA", (8 * cell, 3 * cell), CLEAR)
    for i, fn in enumerate(ICONS):
        im, d = canvas(); fn(d)
        small = im.resize((cell, cell), Image.LANCZOS)
        atlas.paste(small, ((i % 8) * cell, (i // 8) * cell))
    atlas.save(out)

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "ui_icons.png")
