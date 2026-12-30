"""Mahallenin cevre modelleri: /Game/Models/SM_* ve BlenderSources/SM_*.glb

Olcu santimetre. +X on yuz (duvara takilan parcada duvar x=0'dadir), pivot tabanin ortasi, z yukari.
Basit baslangic modelleridir. Blender'da islenen .glb ayni adla geri alininca haritada yeri degismez.
"""
import math
import os
import random
import sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ag import Mesh

R = random.Random(3)


def posts(m, xs, ys, h, t):
    for x in xs:
        for y in ys:
            m.box(x - t, x + t, y - t, y + t, 0, h)
    return m


def tube(m, y0, z0, y1, z1, t=2.0, x=0.0):
    """YZ duzleminde iki nokta arasi cubuk."""
    L, a = math.hypot(y1 - y0, z1 - z0), math.degrees(math.atan2(z1 - z0, y1 - y0))
    return m.box(x - t, x + t, -t * 0.8, L + t * 0.8, -t, t, rot=a, at=(0, y0, z0))


# --- Istenen on iki parca (konteyner, sokak lambasi, depo kapisi ve raf model_uret.py'dedir)
m = Mesh()                                                      # tel cit, 250 x 200
posts(m, (0,), (-125, 0, 125), 205, 3)
for z in (8, 196):
    m.box(-1.8, 1.8, -125, 125, z - 1.8, z + 1.8)
for i in range(-9, 13):
    for s in (1, -1):
        y0 = i * 20 - 10
        a, b = (y0, y0 + 188) if s > 0 else (y0 + 188, y0)
        z0, z1 = 8, 196
        lo, hi = -125, 125
        # kenara tasan teli kirp
        t0, t1 = 0.0, 1.0
        d = b - a
        for lim, sg in ((lo, 1), (hi, -1)):
            t = (lim - a) / d
            if (d * sg) > 0:
                t0 = max(t0, t)
            else:
                t1 = min(t1, t)
        if t1 - t0 > 0.02:
            tube(m, a + d * t0, z0 + 188 * t0, a + d * t1, z0 + 188 * t1, 0.35)
m.save("SM_Cit")

m = Mesh()                                                      # palet 120 x 80 x 14
for y in (-36, 0, 36):
    m.box(-60, 60, y - 4, y + 4, 0, 2.2)
    for x in (-54, 0, 54):
        m.box(x - 6, x + 6, y - 4, y + 4, 2.2, 10)
for i in range(7):
    x = -60 + i * 18.2
    m.box(x, x + 10.8, -40, 40, 10, 14)
m.save("SM_Palet")
Mesh().box(-20, 20, -15, 15, 0, 29).box(-20.4, 20.4, -15.4, -0.3, 29, 29.7).box(-20.4, 20.4, 0.3, 15.4, 29, 29.7).save("SM_KartonKutu")

m = Mesh()                                                      # cop konteyneri 120 x 80 x 125
for i in range(5):
    k = i * 1.6
    m.box(-34 - k, 34 + k, -54 - k, 54 + k, 18 + i * 18, 36 + i * 18)
m.box(-44, 44, -63, 63, 106, 111).box(-43, 40, -61, 61, 111, 116).box(36, 44, -50, 50, 112, 119)
for x in (-28, 28):
    for y in (-46, 46):
        m.box(x - 7, x + 7, y - 2.5, y + 2.5, 0, 14).box(x - 3, x + 3, y - 3, y + 3, 12, 18)
for y in (-66, 66):
    m.box(-12, 12, y - 3, y + 3, 84, 90)
m.save("SM_CopKonteyneri")

# --- Yapi parcalari. Duvar x=0, disari +X.
m = Mesh().box(0, 7, -62, -54, -4, 146).box(0, 7, 54, 62, -4, 146).box(0, 7, -62, 62, 138, 146).box(0, 14, -68, 68, -11, -4)
m.box(1, 5, -2, 2, 0, 138).box(1, 5, -54, 54, 92, 96).box(0, 11, -66, 66, 146, 152)
m.save("SM_PencereCerceve")
Mesh().box(0, 2, -54, 54, 0, 138).save("SM_PencereCam")
m = Mesh().box(0, 9, -62, -52, 0, 226).box(0, 9, 52, 62, 0, 226).box(0, 12, -66, 66, 218, 232).box(0, 16, -58, 58, 0, 5)
m.save("SM_KapiCerceve")
m = Mesh().box(0, 3, -52, 52, 5, 218)
for z0, z1 in ((20, 95), (110, 200)):
    m.box(3, 5, -42, -4, z0, z1).box(3, 5, 4, 42, z0, z1)
m.box(3, 9, 42, 46, 100, 108).save("SM_SokakKapisi")
m = Mesh().box(0, 6, -150, 150, 0, 12).box(0, 11, -150, 150, 12, 20).box(0, 15, -150, 150, 20, 25)
m.save("SM_Silme")
m = Mesh().lathe([(5, 0), (5, 300)], (8, 0), seg=10)
for z in (40, 150, 260):
    m.lathe([(6.2, z), (6.2, z + 5)], (8, 0), seg=10).box(0, 8, -1.5, 1.5, z, z + 5)
m.save("SM_YagmurBorusu")
m = Mesh().box(0, 16, -200, 200, 0, 2).box(14, 16, -200, 200, 0, 13).box(0, 2, -200, 200, 0, 13)
m.save("SM_SacakOlugu")
m = Mesh()                                                      # dukkan kepengi 240 x 230
for i in range(23):
    m.box(0, 4 if i % 2 else 6, -118, 118, i * 10, i * 10 + 10)
m.box(0, 18, -124, 124, 230, 256).box(0, 9, -124, -118, 0, 230).box(0, 9, 118, 124, 0, 230).box(6, 10, -14, 14, 12, 16)
m.save("SM_Kepenk")
m = Mesh().box(0, 34, -40, 40, 0, 56).box(-2, 0, -36, 36, -6, 62)
m.lathe([(0.1, 0), (22, 0), (22, 1)], (0, 0), seg=4)
for i in range(7):
    m.box(34, 35.5, -34, 14, 6 + i * 7, 9 + i * 7)
m.box(4, 30, -36, -32, -10, 0).box(4, 30, 32, 36, -10, 0)
m.save("SM_Klima")
m = Mesh().box(0, 95, -130, 130, 0, 10)                          # Fransiz balkonu
for i in range(14):
    y = -126 + i * 19.4
    m.box(90, 92, y - 1, y + 1, 10, 100)
for y in (-129, 127):
    for x in (20, 45, 70):
        m.box(x - 1, x + 1, y, y + 2, 10, 100)
    m.box(0, 93, y - 0.5, y + 2.5, 98, 102)
m.box(89, 93, -129, 129, 98, 102).save("SM_Balkon")
Mesh().box(0, 6, -100, 100, 0, 60).box(6, 8, -100, 100, 0, 3).box(6, 8, -100, 100, 57, 60).box(6, 8, -100, -97, 0, 60).box(6, 8, 97, 100, 0, 60).save("SM_TabelaPano")
m = Mesh()                                                      # camasir ipi
m.box(-0.4, 0.4, -200, 200, 0, 0.8)
for i in range(9):
    y, w, h = -175 + i * 42 + R.uniform(-6, 6), R.uniform(16, 30), R.uniform(40, 80)
    m.box(-0.8, 0.8, y, y + w, -h, 0)
m.save("SM_Camasir")

# --- Yazi. Tabela harfleri 60 cm boyunda, 4 x 6 kafeste cizgi.
F = {"A": "00-04-26-44-40 02-42", "B": "00-06-36-45-43-33-03 33-42-41-30-00", "D": "00-06-26-44-42-20-00", "E": "40-00-06-46 03-33", "H": "00-06 40-46 03-43",
     "I": "20-26", "İ": "20-24 256-26", "K": "00-06 46-02 13-40", "L": "06-00-40", "M": "00-06-23-46-40", "N": "00-06-40-46", "O": "10-01-05-16-36-45-41-30-10",
     "P": "00-06-36-45-43-33-03", "R": "00-06-36-45-43-33-03 23-40", "S": "45-36-16-05-04-42-41-30-10-01", "T": "20-26 06-46", "V": "06-20-46", "Y": "06-23-46 23-20", "7": "06-46-10"}


def letters(text, cell=10.0, t=2.2, depth=2.0):
    m = Mesh()
    width = sum((2.5 if c == " " else 1.6 if c in "Iİ" else 5.4) * cell for c in text)
    at = width / 2
    for c in text:
        w = (2.5 if c == " " else 1.6 if c in "Iİ" else 5.4) * cell
        for stroke in F.get(c, "").split():
            p = [(int(q[0]) if c not in "Iİ" else 0.5, float(q[1]) + (0.6 if len(q) > 2 else 0)) for q in stroke.split("-")]
            for (a, b), (d, e) in zip(p, p[1:]):
                L = math.hypot(d - a, e - b) * cell
                ang = math.degrees(math.atan2((e - b), -(d - a)))
                m.box(-depth, depth, -t * 0.7, L + t * 0.7, -t, t, rot=ang, at=(0, at - a * cell, b * cell))
        at -= w
    return m


for word, name in (("TAMİRHANE", "Tamirhane"), ("DEPO", "Depo"), ("DEPO 7", "Depo7"), ("PANSİYON", "Pansiyon"), ("BALIKHANE", "Balikhane"), ("KIRTASİYE", "Kirtasiye"), ("BERBER", "Berber"), ("BAKKAL", "Bakkal"), ("TERZİ", "Terzi")):
    F.setdefault("Z", "06-46-00-40")
    letters(word).save("SM_Yazi" + name)
letters("LOKANTA", 11, 1.6, 1.6).save("SM_LokantaNeon")
m = Mesh()                                                      # neonun cevresindeki ikinci renk cizgi
for a, b, c, d in ((-235, -14, 235, -14), (-235, 82, 235, 82), (-235, -14, -235, 82), (235, -14, 235, 82)):
    tube(m, a, b, c, d, 1.3)
m.save("SM_LokantaNeonCerceve")
m = Mesh().box(-14, -6, -250, 250, -24, 92).box(-6, -3, -250, 250, -24, -20).box(-6, -3, -250, 250, 88, 92)
for y in (-200, 200):
    m.box(-22, -14, y - 4, y + 4, -10, 80)
m.save("SM_LokantaTabela")

# --- Rihtim
m = Mesh().lathe([(24, 0), (24, 4), (13, 8), (12, 34), (21, 40), (22, 47), (15, 52), (0.1, 53)], seg=18).save("SM_Baba")
m = Mesh()
for k in range(5):
    r = 34 - (k % 2) * 3
    m.lathe([(r - 4, 4 + k * 6), (r - 2.8, 6.8 + k * 6), (r, 8 + k * 6), (r + 2.8, 6.8 + k * 6), (r + 4, 4 + k * 6), (r, k * 6), (r - 4, 4 + k * 6)], seg=22)
m.save("SM_Halat")
Mesh().lathe([(20, 4), (22, 0), (34, 0), (38, 5), (38, 17), (34, 22), (22, 22), (20, 18), (24, 11), (20, 4)], seg=22).save("SM_Lastik")
m = Mesh()                                                      # rihtim yuzu: merdiven ve usturmaca kirisi, 400 cm
m.box(0, 14, -200, 200, -40, -16).box(0, 14, -200, 200, -120, -98)
for y in (-190, -70, 70, 190):
    m.box(0, 18, y - 9, y + 9, -230, 0)
for y in (-20, 20):
    m.box(16, 20, y - 2, y + 2, -260, 20)
for i in range(9):
    m.box(16, 19, -20, 20, -250 + i * 30, -247 + i * 30)
m.save("SM_RihtimDuvari")
m = Mesh()                                                      # kucuk balikci sandali, 420 cm
for i in range(12):
    t0, t1 = i / 12, (i + 1) / 12
    w = lambda t: 75 * math.sin(math.pi * min(1, 0.18 + t * 0.95)) ** 0.7
    x0, x1, wd = -210 + 420 * t0, -210 + 420 * t1, (w(t0) + w(t1)) / 2
    m.box(x0, x1, -wd, -wd + 6, -10, 45 + 18 * t0 ** 2).box(x0, x1, wd - 6, wd, -10, 45 + 18 * t0 ** 2).box(x0, x1, -wd + 3, wd - 3, -16, -6)
for x in (-90, 20, 110):
    m.box(x - 12, x + 12, -66, 66, 24, 28)
m.box(-214, -206, -34, 34, -10, 45).save("SM_Sandal")


def crane():
    """Liman vinci: 30 m ayak, 60 m kol. Uzaktan gorulur, sade tutuldu."""
    m = Mesh()
    for x in (-900, 900):
        for y in (-800, 800):
            m.box(x - 55, x + 55, y - 45, y + 45, 0, 3000)
        m.box(x - 60, x + 60, -800, 800, 500, 610).box(x - 45, x + 45, -800, 800, 2900, 3000)
        for s in (-1, 1):
            m.box(x - 25, x + 25, -25, math.hypot(1600, 1100), -25, 25, rot=math.degrees(math.atan2(1100, 1600)) if s > 0 else 180 - math.degrees(math.atan2(1100, 1600)), at=(0, -800 * s, 700))
    for y in (-260, 260):
        m.box(-2300, 3700, y - 40, y + 40, 3000, 3190)
    for i in range(20):
        x = -2250 + i * 310
        m.box(x, x + 40, -260, 260, 3040, 3100)
    m.box(-2200, -1300, -330, 330, 3190, 3620)                    # makine dairesi
    for y in (-260, 260):
        m.box(-960, -880, y - 35, y + 35, 3190, 4700)
    m.box(-960, -880, -260, 260, 4620, 4700)
    n = 26
    for y in (-260, 260):                                         # aski halatlari, basamakli
        for i in range(n):
            t = i / n
            m.box(-900 + 4300 * t, -900 + 4300 * (t + 1 / n) + 10, y - 9, y + 9, 4680 - 1480 * t - 30, 4680 - 1480 * t)
        for i in range(12):
            t = i / 12
            m.box(-900 - 1300 * (t + 1 / 12) - 10, -900 - 1300 * t, y - 9, y + 9, 4680 - 1060 * t - 45, 4680 - 1060 * t)
    m.box(1500, 1900, -180, 180, 2760, 3000).box(1200, 1380, -90, 90, 2700, 2980)   # araba ve kabin
    for y in (-60, 60):
        m.box(1690, 1702, y - 6, y + 6, 1500, 2760)
    return m.box(1390, 2010, -120, 120, 1440, 1500)


crane().save("SM_Vinc")

# --- Tamirhane ve sokak
m = Mesh().lathe([(28.5, 0), (29.5, 1), (28.5, 2), (28.5, 28), (29.8, 30), (28.5, 32), (28.5, 58), (29.8, 60), (28.5, 62), (28.5, 87), (29.5, 88), (27, 88), (27, 85), (0.1, 85)], seg=20).save("SM_Varil")
m = Mesh().box(0, 3, -110, 110, 0, 110)
for i in range(11):
    y, h = -98 + i * 19.5, 26 + (i * 37 % 34)
    m.box(3, 5, y - 1.6, y + 1.6, 100 - h, 100).box(3, 6, y - 4 - (i % 3) * 1.5, y + 4 + (i % 3) * 1.5, 100 - h - 6, 100 - h + 3)
m.box(3, 16, -110, 110, 0, 3).save("SM_AletPanosu")
m = Mesh()                                                      # iki direkli kaldirac
for y in (-125, 125):
    m.box(-18, 18, y - 13, y + 13, 0, 260).box(-34, 34, y - 22, y + 22, 0, 3)
    s = -1 if y > 0 else 1
    m.box(-70, -60, min(y, y + s * 70), max(y, y + s * 70), 46, 54).box(60, 70, min(y, y + s * 70), max(y, y + s * 70), 46, 54).box(-70, 70, y - 8, y + 8, 46, 56)
m.box(-9, 9, -125, 125, 260, 272).save("SM_Kaldirac")
m = Mesh().box(-60, 62, -34, 34, 0, 82).box(-62, 64, -36, 36, 82, 86)   # tekerlekli alet dolabi
for i in range(5):
    m.box(62, 64, -30, 30, 6 + i * 15, 18 + i * 15).box(64, 67, -12, 12, 13 + i * 15, 15 + i * 15)
m.save("SM_AletDolabi")


def trike(part):
    """Triportor 260 cm. Govde, karartilar ve far ve on cam ayri malzeme alir diye dort parca."""
    m = Mesh()
    if part == 0:
        m.box(-130, 10, -64, 64, 48, 54)
        for y in (-64, 60):
            m.box(-130, 10, y, y + 4, 54, 88)
        m.box(-130, -126, -64, 64, 54, 88).box(6, 10, -64, 64, 54, 150)
        m.box(10, 92, -56, 56, 34, 92).box(92, 112, -40, 40, 40, 84).box(10, 80, -56, 56, 146, 152)
        for y in (-56, 52):
            m.box(76, 80, y, y + 4, 92, 148).box(10, 14, y, y + 4, 92, 148)
        m.box(102, 126, -13, 13, 58, 64)
    elif part == 1:
        for x, y in ((-86, -58), (-86, 58), (112, 0)):
            for i in range(12):
                a = i * 30
                m.box(-26 * 0.27, 26 * 0.27, y - 7, y + 7, 19, 26, at=(x, 0, 26)) if a == 0 else None
            # teker: X-Z duzleminde cokgen
            for i in range(14):
                a0, a1 = TAU * i / 14, TAU * (i + 1) / 14
                p = [(x + math.cos(a) * 26, z) for a, z in ((a0, 26 + math.sin(a0) * 26), (a1, 26 + math.sin(a1) * 26))]
                for yy, ny in ((y - 7, -1), (y + 7, 1)):
                    m.tri((x, yy, 26), (p[0][0], yy, p[0][1]), (p[1][0], yy, p[1][1]), (0, ny, 0), (0, ny, 0), (0, ny, 0))
                n0, n1 = (math.cos(a0), 0, math.sin(a0)), (math.cos(a1), 0, math.sin(a1))
                q = [(p[0][0], y - 7, p[0][1]), (p[1][0], y - 7, p[1][1]), (p[1][0], y + 7, p[1][1]), (p[0][0], y + 7, p[0][1])]
                m.tri(q[0], q[1], q[2], n0, n1, n1).tri if False else m.tri(q[0], q[1], q[2], n0, n1, n1)
                m.tri(q[0], q[2], q[3], n0, n1, n0)
        m.box(22, 46, -46, 46, 60, 66)
        # gidon: iki elcik ve direksiyon borusu
        m.box(56, 60, -34, 34, 101, 105).box(57, 63, -3, 3, 60, 103)
    elif part == 3:
        m.box(78, 79, -52, 52, 94, 146)
    else:
        m.box(112, 115, -30, -16, 62, 76).box(112, 115, 16, 30, 62, 76)
    return m


TAU = 2 * math.pi
for i, n in enumerate(("Govde", "Kara", "Far", "Cam")):
    trike(i).save("SM_Triportor" + n)
m = Mesh()
for y in (-70, 70):
    m.box(-18, 20, y - 4, y + 4, 0, 5).box(-14, -8, y - 4, y + 4, 0, 82).box(10, 16, y - 4, y + 4, 0, 42).box(-14, 16, y - 4, y + 4, 38, 43)
for x in (-6, 6, 18):
    m.box(x - 5, x + 5, -85, 85, 43, 47)
for z in (56, 70, 84):
    m.box(-15, -11, -85, 85, z - 5, z + 5)
m.save("SM_Bank")
m = Mesh().lathe([(17, 0), (22, 30), (24, 30), (24, 35), (20, 35), (19, 30), (0.1, 30)], seg=14).save("SM_Saksi")
m = Mesh()
for i in range(46):
    a, t = R.uniform(0, TAU), R.uniform(0.15, 1)
    x, y, z = math.cos(a) * 20 * t, math.sin(a) * 20 * t, 32 + 34 * (1 - t * t) + R.uniform(-4, 6)
    s = R.uniform(3, 7)
    m.box(-s, s, -s * 0.8, s * 0.8, -0.6, 0.6, rot=R.uniform(-50, 50), at=(x, y, z))
m.save("SM_Bitki")
Mesh().lathe([(0.8, 34), (0.8, 90)], seg=6).lathe([(0.1, 34), (6, 33), (22, 16), (24, 12), (22, 12), (5, 30), (0.1, 31)], seg=20).save("SM_SarkitLamba")
Mesh().lathe([(0.1, 0), (5, 2), (7, 8), (5, 14), (0.1, 16)], seg=12).save("SM_Ampul")
Mesh().lathe([(0.1, -9), (16, -8), (17, -3), (14, 0)], seg=14).save("SM_LambaCami")
m = Mesh().box(0, 6, -30, 30, 0, 85).box(6, 7, -26, 26, 45, 80)
for y in (-18, 0, 18):
    m.box(6, 9, y - 3, y + 3, 14, 24)
m.box(1, 4, -2, 2, 85, 300).save("SM_ElektrikPanosu")
Mesh().lathe([(36, 0), (36, 1.5), (31, 2.5), (31, 1.8), (0.1, 1.8)], seg=24).save("SM_Rogar")
m = Mesh()
for i in range(6):
    m.box(-18, 18, -44 + i * 15, -36 + i * 15, 0, 3)
m.box(-20, 20, -48, -44, 0, 3.4).box(-20, 20, 40, 44, 0, 3.4).save("SM_Izgara")

# --- Deniz yuzeyi: rihtima yakin sik, uzakta seyrek ag. Dalga malzemededir.
m = Mesh()
up = (0, 0, 1)


def sheet(x0, x1, y0, y1, d):
    nx, ny = round((x1 - x0) / d), round((y1 - y0) / d)
    for i in range(nx):
        for j in range(ny):
            a, b, c, e = x0 + i * d, x0 + (i + 1) * d, y0 + j * d, y0 + (j + 1) * d
            m.tri((a, c, 0), (b, c, 0), (b, e, 0), up, up, up)
            m.tri((a, c, 0), (b, e, 0), (a, e, 0), up, up, up)


sheet(-6000, 24000, 500, 3500, 100)
sheet(-6000, 24000, 3500, 12500, 250)
m.save("SM_DenizYuzeyi")
unreal.log("MODELLER BITTI")
