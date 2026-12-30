"""Baslangic modellerini uretir: /Game/Models/SM_* ve BlenderSources/SM_*.glb

Olcu santimetre. Sahne esyasinda +X on yuz, taban z=0 (koli haric: merkezi). Giyilen parcalar mankenin
durus uzayindadir: +Y yuz, +X sol, z=0 taban. Blender'da duzenlenen dosya ayni adla uzerine alinir.
Editorde calisir: UnrealEditor-Cmd ... -EnablePlugins=GeometryScripting -ExecutePythonScript=Tools/model_uret.py
"""
import math
import os
import sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ag import Mesh

# --- Sahne esyasi
m = Mesh().box(-18.5, 18.5, -22.5, 22.5, -15, 15)
for z in (-12, 0, 12):                       # govdeyi saran tahtalar
    m.box(-20, -18.5, -24, 24, z - 3.4, z + 3.4).box(18.5, 20, -24, 24, z - 3.4, z + 3.4)
    m.box(-18.5, 18.5, -24, -22.5, z - 3.4, z + 3.4).box(-18.5, 18.5, 22.5, 24, z - 3.4, z + 3.4)
for x in (-1, 1):
    for y in (-1, 1):
        m.box(min(x*18, x*20.8), max(x*18, x*20.8), min(y*20, y*24.6), max(y*20, y*24.6), -16, 16)
for y in (-16, -5.4, 5.4, 16):
    m.box(-20, 20, y - 4.6, y + 4.6, 15, 16)
m.save("SM_Koli")

m = Mesh()
for x in (-23, 23):
    for y in (-113, 113):
        m.box(x - 2, x + 2, y - 2, y + 2, 0, 190)
for z in (25, 85, 145):
    m.box(-25, 25, -115, 115, z - 4, z)
m.box(-24, -23, -113, 113, 60, 66).box(-24, -23, -113, 113, 120, 126).box(23, 27, -40, 40, 190, 220)
m.save("SM_Raf")

Mesh().box(-2.5, 2.5, 0, 100, 0, 100).save("SM_KapiKanadi")
m = Mesh().box(-100, 100, -45, 45, 22, 30).box(-104, -100, -47, 47, 0, 92).box(100, 104, -47, 47, 0, 60)
m.save("SM_Yatak")
Mesh().box(-98, 98, -43, 43, 30, 47).box(-94, -60, -32, 32, 47, 57).box(-52, 99, -45, 45, 47, 51).save("SM_YatakOrtusu")
m = Mesh().box(-35, 35, -70, 70, 84, 88).box(-33, 33, -68, 68, 74, 84)
for x in (-31, 31):
    for y in (-65, 65):
        m.box(x - 3, x + 3, y - 3, y + 3, 0, 84)
m.save("SM_Masa")
# Paketleme masasi: on yuzu +X. Arkada kagit rulosu ve alet panosu, yanda bant.
m = Mesh().box(-35, 35, -70, 70, 82, 88).box(-33, 33, -66, 66, 20, 24).box(-36, -33, -70, 70, 88, 134).box(-33, -22, -60, 10, 112, 123).box(-33, -26, 24, 58, 100, 104).box(-24, -14, 46, 60, 88, 98)
for x in (-31, 31):
    for y in (-65, 65):
        m.box(x - 3, x + 3, y - 3, y + 3, 0, 82)
m.save("SM_PaketMasasi")
Mesh().box(-30, 30, -30, 30, 0, 5).box(-5, 5, -5, 5, 5, 74).box(-24, 24, -24, 24, 74, 79).box(-30, -25, -4, 4, 40, 108).box(-31, -23, -14, 14, 104, 122).save("SM_Tarti")
# Lokanta masasi ve iskemle: 46 cm oturma yuksekligi, oturma pozu buna gore.
m = Mesh().box(-36, 36, -36, 36, 71, 74).lathe([(4, 3), (4, 71)], seg=12).lathe([(24, 0), (24, 2), (4, 4)], seg=16)
m.save("SM_LokantaMasasi")
m = Mesh().lathe([(0.1, 43), (17, 43), (18, 45), (0.1, 46)], seg=16)
for x in (-1, 1):
    for y in (-1, 1):
        m.box(min(x*9, x*12), max(x*9, x*12), min(y*9, y*12), max(y*9, y*12), 0, 43)
m.save("SM_Iskemle")
# Semsiye: merkez tutma noktasi, sap yukari uzar.
m = Mesh().lathe([(1.1, -10), (1.1, 92)], seg=8).lathe([(0.1, 96), (18, 92), (38, 83), (54, 70)], seg=10).lathe([(54, 69.6), (38, 82), (18, 91), (0.1, 95)], seg=10)
m.save("SM_Semsiye")
m = Mesh().box(-3, 3, -55, 55, 150, 164)
for y in (-40, -13, 13, 40):
    m.box(3, 14, y - 1.5, y + 1.5, 154, 157).box(11, 14, y - 1.5, y + 1.5, 157, 163)
m.box(4, 10, -48, -30, 78, 154).box(4, 9, 5, 22, 95, 154)
m.save("SM_Aski")
m = Mesh().lathe([(11, 0), (11, 18), (6, 26), (5, 380), (0.1, 384)], seg=12).box(-4, 70, -3, 3, 378, 384)
m.lathe([(0.1, 384), (10, 382), (24, 368), (25, 364), (0.1, 364)], center=(62, 0), seg=16)
m.save("SM_SokakLambasi")
m = Mesh().box(-303, 303, -119, 119, 8, 250)
for i in range(24):
    x = -290 + i * 25
    m.box(x, x + 12, -122, -119, 14, 246).box(x, x + 12, 119, 122, 14, 246)
for x in (-303, 291):
    for y in (-122, 110):
        m.box(x, x + 12, y, y + 12, 0, 259)
for y in (-60, -20, 20, 60):
    m.box(303, 308, y - 2, y + 2, 14, 246)
m.save("SM_Konteyner")
m = Mesh()
for i in range(10):
    m.box(-4, 4, i * 60 + 2, i * 60 + 58, 0, 400)
m.box(-7, 7, 0, 600, 60, 72).box(-7, 7, 0, 600, 300, 312)
m.save("SM_DepoKapisi")

# --- Giyilen parcalar. Olculen bas: x 8.8, y 11.3 yaricap, orta (0, 2.7), tepe 180.5; yuz y = +14
H = (0, 2.7)
m = Mesh().lathe([(10.4, 172.5), (10.8, 175), (12.6, 178), (11.8, 182), (7, 184.6), (0.1, 185.2)], H, 0.95, 1.12, tilt=0.05)
m.lathe([(0.1, 173.4), (11.2, 172.6), (11.4, 173.4), (0.1, 174.6)], (0, 10.5), 0.86, 0.95, seg=20, tilt=0.12)
m.up(2.2).save("SM_Kasket")
Mesh().lathe([(10.2, 171), (11.1, 172), (11.1, 176), (10.2, 176.6), (10.0, 179), (7.8, 183.2), (3.4, 185.6), (0.1, 186)], H, 0.93, 1.13).up(2).save("SM_Bere")
# Kapuson: yuz acik kalir, arkasi omuza iner
m = Mesh().lathe([(12.6, 156), (13.0, 164), (12.6, 172), (10.6, 179), (6.0, 184), (0.1, 186)], (0, 1.0), 0.93, 1.05, seg=26, a0=128, a1=412)
m.lathe([(11.8, 156), (12.2, 164), (11.8, 172), (9.8, 178.2), (5.4, 183), (0.1, 185)], (0, 1.0), 0.93, 1.05, seg=26, a0=128, a1=412)
m.lathe([(9, 159), (15, 156), (17, 151), (13, 148)], (0, -2), 1.0, 0.8, seg=24, a0=170, a1=370)
m.save("SM_Kapuson")
m = Mesh().lathe([(10.4, 171), (11.6, 172), (11.8, 177), (10.4, 181), (6, 184.6), (0.1, 185.4)], H, 0.95, 1.12)
for s in (-1, 1):
    m.box(min(s*9.2, s*11), max(s*9.2, s*11), -3.5, 6, 160.5, 174)
m.lathe([(11.0, 173.5), (13.2, 174), (13.2, 178.6), (11.2, 179.6)], H, 0.95, 1.12, a0=50, a1=130, seg=12)
m.up(2.4).save("SM_Kulaklikli")
# Atki: boyunda kalin halka ve onde sarkan uc
m = Mesh().lathe([(8.6, 150.5), (11.6, 150), (13.0, 152.6), (12.2, 156), (9.4, 157.4)], (0, 0.5), 0.98, 0.95, tilt=0.1)
m.box(1.5, 8.5, 13.6, 16.4, 128, 152)
m.save("SM_Atki")
Mesh().lathe([(0.1, 171), (3, 171.6), (4.4, 174.5), (3.2, 177.6), (0.1, 178.4)], (0, -10.5), 1, 1, 16).save("SM_Topuz")
# Mont ve palto etegi: kalcaya bagli, disa acilir. Bacak icinden gecmesin diye onde ve arkada bol.
def skirt(z0, r, sy):
    s = Mesh().lathe([(17.6, 104), (19.8, 97), (22.4, 88), (r, z0), (r - 1.0, z0), (18.4, 95)], (0, 2.2), 1.0, sy, seg=30)
    return s.box(-0.8, 0.8, 0, 1.2, 0, 98 - z0, at=(0, 2.2 + r * sy - 1.2, z0))
skirt(78, 25.5, 0.86).save("SM_MontEtek")
skirt(55, 32.0, 0.92).save("SM_PaltoEtek")
# Cantalar
m = Mesh().box(-23.5, -17.5, -14, 10, 78, 99).box(-24.5, -23.5, -13, 9, 86, 99.5)
m.box(-1.8, 1.8, 16.6, 17.8, -31, 28, rot=0, at=(0, 0, 122))
m.save("SM_PostaCantasi")
m = Mesh().box(-14, 14, -27, -13.5, 104, 144).box(-11, 11, -30.5, -27, 107, 124).box(-14.5, 14.5, -28.5, -13, 141, 147)
for s in (-1, 1):
    m.box(min(s*8, s*12), max(s*8, s*12), 14.6, 17, 112, 146).box(min(s*8, s*12), max(s*8, s*12), -14, 14, 147.5, 149.5)
m.save("SM_SirtCantasi")
m = Mesh()
for i in range(9):                            # sirtta capraz uzun cuval
    r = 9.5 if 0 < i < 8 else 7
    m.box(-24 + i * 5.4, -18.6 + i * 5.4, -14 - 2 * r, -14, 104 + i * 4.6 - r, 104 + i * 4.6 + r)
m.save("SM_Cuval")
m = Mesh().box(-25, -18, -9, 9, 82, 98).box(-26.2, -25, -6, 6, 84, 92).box(-19.5, 19.5, 13.4, 15, 95, 99.5)
m.box(-24, -21.5, -7, -4, 98, 106).box(-23, -21, 1, 3, 98, 104)
m.save("SM_AletCantasi")
unreal.log("MODELLER BITTI")
