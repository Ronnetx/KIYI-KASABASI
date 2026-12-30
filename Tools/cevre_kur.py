"""Mahalleyi giydirir: cephe, tabela, kaldirim, rihtim, deniz, vincler, saat ve havaya bagli isik ve ses kaynaklari.

harita_kur.py cagirir. Sus parcalari carpismasizdir: rota, NPC noktalari ve yol agi degismez.
"""
import math
import random
import unreal
import harita_kur as H
import malzeme_kur

R = random.Random(11)
ARKA = H.ARKA
NIGHT = (1034, 1740)
M = {}


def m(n):
    if n not in M:
        M[n] = unreal.load_asset(f"/Game/Materials/{n}")
        if not M[n]:
            raise RuntimeError("Malzeme yok: " + n)
    return M[n]


def dec(model, x, y, z, yaw, mat, folder, label=None, solid=False, scale=None, far=70, rot=None):
    a = H.prop(model, x, y, z, yaw, m(mat), "Cevre/" + folder, label or model[3:])
    c = a.static_mesh_component
    c.set_collision_profile_name("BlockAll" if solid else "NoCollision")
    if not solid:
        c.set_editor_property("can_ever_affect_navigation", False)
    if rot:
        a.set_actor_rotation(rot, False)
    if scale:
        a.set_actor_scale3d(unreal.Vector(*scale))
    if far:
        c.set_editor_property("ld_max_draw_distance", far * 100.0)
    return a


def plate(x0, x1, y0, y1, z0, z1, mat, folder, label, solid=False):
    return H.box(x0, x1, y0, y1, z0, z1, m(mat), "Cevre/" + folder, label, solid=solid)


def light(x, y, z, cd, radius, color, label, hours=NIGHT, model=None, mat=None, flicker="YOK", yaw=0, pitch=0, cone=0, beam=1.0, shadow=False, scale=None):
    a = H.thing("KDLight", x, y, z, yaw, "Cevre/Isik", label, until=float(hours[1]), candela=float(cd), radius=float(radius), beam=float(beam),
                cone_light=cone > 0, shadow=shadow, flicker=getattr(unreal.KDFlicker, flicker), color=unreal.LinearColor(*H.lin(color), 1))
    a.set_editor_property("from", float(hours[0]))
    if cone:
        a.set_editor_property("cone", float(cone))
    a.set_actor_rotation(unreal.Rotator(pitch=pitch, yaw=yaw), False)
    if model:
        c = a.get_editor_property("mesh")
        c.set_static_mesh(unreal.load_asset("/Game/Models/" + model))
        c.set_material(0, m(mat))
        if scale:
            c.set_relative_scale3d(unreal.Vector(*scale))
    return a


def sound(x, y, z, name, radius, vol, hours=(420, 1740), every=0, indoor=False, fx=None, rain=0, yaw=0):
    a = H.thing("KDAmbient", x, y, z, yaw, "Cevre/Ses", name or fx, until=float(hours[1]), volume=float(vol), radius=float(radius), every=float(every), min_rain=float(rain), indoor=indoor)
    a.set_editor_property("from", float(hours[0]))
    if name:
        a.set_editor_property("sound", unreal.load_asset("/Game/Audio/" + name))
    if fx:
        a.set_editor_property("effect", unreal.load_asset("/Game/FX/" + fx))
    return a


def facade(x0, x1, y, south, z0, top, floors, shops=(), bare=False):
    """Bir bina yuzu. south: yuz guneye bakar. floors: pencere altlari. shops: (x, tur) zemin kati."""
    yaw, o = (90, -1) if south else (-90, 1)
    f = "Cepheler"
    n = max(1, int((x1 - x0 - 1.2) / 2.9))
    gap = (x1 - x0) / n
    for z in floors:
        for i in range(n):
            x = x0 + gap * (i + 0.5)
            lit = R.random() < 0.8
            dec("SM_PencereCam", x, y, z, yaw, "M_Pencere" if lit else "M_PencereSonuk", f, far=0)
            dec("SM_PencereCerceve", x, y, z, yaw, "M_AhsapGri", f)
            k = R.random()
            if k < 0.14 and z > 3:
                dec("SM_Klima", x + gap / 2, y, z - 0.1, yaw, "M_MetalGalvaniz", f)
            elif k < 0.28:
                dec("SM_Saksi", x - 0.3, y + o * 0.14, z - 0.08, yaw, "M_MetalKirmizi", f, scale=(0.45, 0.45, 0.5))
                dec("SM_Bitki", x - 0.3, y + o * 0.14, z - 0.10, yaw, "M_MetalYesil", f, scale=(0.5, 0.5, 0.6))
        k = max(1, round((x1 - x0) / 3))
        for i in range(k):
            dec("SM_Silme", x0 + (i + 0.5) * (x1 - x0) / k, y, z - 0.75, yaw, "M_Kaldirim", f, scale=(1, (x1 - x0) / k / 3, 1))
    k = max(1, round((x1 - x0) / 4))
    for i in range(k):
        dec("SM_SacakOlugu", x0 + (i + 0.5) * (x1 - x0) / k, y, top - 0.15, yaw, "M_MetalGalvaniz", f, scale=(1, (x1 - x0) / k / 4, 1))
    h = top - 0.15 - z0
    dec("SM_YagmurBorusu", x0 + 0.35, y, z0, yaw, "M_MetalGalvaniz", f, scale=(1, 1, h / 3))
    for x, kind in shops:
        if kind == "kapi":
            dec("SM_KapiCerceve", x, y, z0, yaw, "M_Kaldirim", f)
            dec("SM_SokakKapisi", x, y, z0, yaw, "M_Kapi", f)
            light(x + 0.9, y + o * 0.25, z0 + 2.3, 2.2, 5, "F2B65A", "Kapi lambasi", model="SM_Ampul", mat="M_AmpulSicak", scale=(0.8, 0.8, 0.8))
        elif kind.startswith("Yazi"):
            dec("SM_Kepenk", x, y, z0, yaw, R.choice(("M_MetalYesil", "M_MetalMavi", "M_MetalKoyu")), f)
            dec("SM_TabelaPano", x, y, z0 + 2.62, yaw, "M_AhsapGri", f, scale=(1, 1.3, 0.9))
            dec("SM_" + kind, x, y + o * 0.09, z0 + 2.75, yaw, "M_SivaKoyu", f, scale=(0.6, 0.52, 0.5))
        elif kind == "kepenk":
            dec("SM_Kepenk", x, y, z0, yaw, R.choice(("M_MetalYesil", "M_MetalMavi", "M_MetalGalvaniz")), f)


def dress():
    # --- Kaldirim ve zemin yamalari
    f = "Kaldirim"
    for x0, x1 in ((2.5, 38), (42, 142.5)):
        plate(x0, x1, 36.9, 38, 0, 0.05, "M_Kaldirim", f, "Carsi kaldirimi kuzey", True)
        plate(x0, x1, 36.75, 36.9, 0, 0.07, "M_TasAcik", f, "Bordur", True)
    for x0, x1 in ((7.5, 66), (70, 142.5)):
        plate(x0, x1, 32, 33.0, 0, 0.05, "M_Kaldirim", f, "Carsi kaldirimi guney", True)
        plate(x0, x1, 3.1, 4, 0, 0.05, "M_Kaldirim", f, "Rihtim kaldirimi", True)
        plate(x0, x1, 2.95, 3.1, 0, 0.07, "M_TasAcik", f, "Bordur", True)
    plate(2.5, 147.5, -1.7, 2.0, 0, 0.012, "M_Asfalt", f, "Rihtim asfalti")
    for x in range(10, 140, 22):
        dec("SM_Rogar", x, 0.6, 0.012, 0, "M_MetalKoyu", f)
        dec("SM_Rogar", x + 7, 35.1, 0.0, 0, "M_MetalKoyu", f)
        dec("SM_Izgara", x + 3, 2.7, 0.0, 90, "M_MetalKoyu", f)
        dec("SM_Izgara", x + 11, 33.3, 0.0, 90, "M_MetalKoyu", f)

    # --- Cepheler
    y = 38
    facade(7.5, 22, y, True, 0, 11, (4.3, 7.4), ((11, "YaziBerber"), (15, "kapi"), (18.8, "YaziBakkal")))
    facade(22, 38, y, True, 0, 10, (4.3, 7.2), ((25, "kepenk"), (28.6, "kapi"), (33, "YaziTerzi")))
    facade(42, 58, y, True, 0, 11, (4.3, 7.4), ((45, "YaziKirtasiye"), (49, "kapi"), (53.5, "kepenk")))
    facade(58, 74, y, True, 0, 10, (5.6, 8.0))
    facade(74, 92, y, True, 0, 12, (4.3, 7.4), ((77, "kepenk"), (81, "kapi"), (86.5, "kepenk")))
    facade(92, 112, y, True, 0, 12.5, (4.3, 7.4), ((95, "YaziBakkal"), (100, "kapi"), (106, "kepenk")))
    facade(112, 132, y, True, 0, 11.5, (4.3, 7.4), ((116, "kepenk"), (121, "kapi"), (127, "YaziBerber")))
    y = 32
    facade(7.5, 24, y, False, 0, 9, (4.0, 6.6), ((11, "kapi"), (17, "kepenk")))
    facade(24, 44, y, False, 0, 7, (3.8,), ((30, "kepenk"),))
    facade(84, 98, y, False, 0, 9, (4.0, 6.6), ((88, "kapi"), (94, "kepenk")))
    facade(98, 132, y, False, 0, 11.2, (6.5,), ((104, "kepenk"), (124, "kepenk")))
    y = 4
    facade(7.5, 24, y, True, 0, 9, (4.0, 6.6), ((11, "kepenk"), (16, "kapi"), (20.5, "kepenk")))
    facade(44, 66, y, True, 0, 10, (4.0, 7.0), ((48, "kepenk"), (54, "kapi"), (60, "kepenk")))
    facade(84, 98, y, True, 0, 9, (4.0, 6.6), ((88, "kapi"), (93, "kepenk")))
    facade(98, 132, y, True, 0, 11.2, (6.8,))
    facade(132, 142.5, y, True, 0, 8, (4.6,), ((137, "kepenk"),))
    y = 71.5
    for x0, x1, top, shops in ((2.5, 12, 11, ((8, "kapi"),)), (12, 30, 15, ()), (30, 58, 12, ((40, "kapi"), (55, "kapi"))), (58, 90, 14, ((66, "kapi"),)), (90, 120, 15, ()), (120, 160, 12, ((136, "kapi"),))):
        facade(x0, x1, y, True, ARKA, top, tuple(z for z in (ARKA + 3.6, ARKA + 6.4, ARKA + 8.6) if z < top - 1.8), shops)
    y = 68.5
    for x0, x1, top in ((7.5, 22, 11), (22, 38, 10), (42, 58, 11), (58, 74, 10), (74, 92, 12), (92, 112, 12.5), (112, 132, 11.5)):
        facade(x0, x1, y, False, ARKA, top, (ARKA + 3.4,) if top < 12 else (ARKA + 3.6,))
    for x, z in ((16, 7.0), (33, 6.9), (48, 7.0), (98, 7.0), (119, 7.0)):
        dec("SM_Balkon", x, 38, z, 90, "M_MetalKoyu", "Cepheler")
    for x, z in ((47, 9.3), (84, 9.8), (124, 8.6)):
        dec("SM_Camasir", x, 70, z, 0, "M_SivaYesil", "Cepheler", "Camasir ipi", scale=(1, 0.72, 1))
    for x, y, yaw, z in ((9.2, 32, -90, 0.4), (62.5, 38, 90, 5.2), (45.2, 4, 90, 0.4), (130.5, 4, 90, 0.4)):
        dec("SM_ElektrikPanosu", x, y, z, yaw, "M_MetalGalvaniz", "Cepheler")

    # --- Tabelalar
    f = "Tabelalar"
    for name, x, y, z, yaw, mat in (("Tamirhane", 35, 3.93, 4.2, 90, "M_MetalSari"), ("Depo", 115, 3.93, 5.2, 90, "M_Kaldirim"), ("Depo7", 77, 3.93, 5.1, 90, "M_MetalSari"),
                                    ("Pansiyon", 20, 71.42, ARKA + 2.55, 90, "M_MetalYesil"), ("Balikhane", 2.58, 0, 4.0, 0, "M_MetalMavi")):
        k = 0.5 if name == "Pansiyon" else 1.0 if name.startswith("Depo") else 0.85
        dec("SM_Yazi" + name, x, y, z, yaw, mat, f, "Yazi " + name, scale=(1, k, k), far=0)
    plate(66.6, 73.2, 38.1, 38.13, 0.9, 2.6, "M_Cam", f, "Lokanta vitrini")
    for x, y, z, yaw in ((62.4, 38, 1.0, 90), (23.6, 71.5, ARKA + 3.2, 90), (142.5, 41, 1.0, 180)):
        dec("SM_PencereCam", x, y, z, yaw, "M_Pencere", "Cepheler", far=0)
        dec("SM_PencereCerceve", x, y, z, yaw, "M_Kapi", "Cepheler")
    for x in (68.8, 71.0):
        plate(x - .03, x + .03, 38.06, 38.17, 0.9, 2.6, "M_Kapi", f, "Vitrin kayidi")
    dec("SM_LokantaTabela", 66, 37.78, 4.05, 90, "M_MetalKoyu", f, far=0)
    light(66, 37.70, 4.10, 9, 11, "FF5A38", "Lokanta neonu", (1000, 1410), "SM_LokantaNeon", "M_Neon", "NEON", yaw=90, beam=2.0)
    light(66, 37.72, 4.08, 0, 1, "F2B65A", "Neon cercevesi", (1000, 1410), "SM_LokantaNeonCerceve", "M_AmpulSicak", yaw=90)
    plate(58.4, 73.6, 37.0, 38, 3.02, 3.10, "M_MetalKirmizi", f, "Lokanta sundurmasi", True)

    # --- Rihtim, deniz ve karsi mendirek
    f = "Rihtim"
    for i, x in enumerate(range(6, 142, 4)):
        dec("SM_RihtimDuvari", x, -5, 0, 90, "M_AhsapGri", f, scale=(1, 1, 1))
        if i % 2 == 0:
            dec("SM_Lastik", x + 2, -5.12, -0.75, 0, "M_Lastik", f, rot=unreal.Rotator(roll=90, pitch=0, yaw=0))
    for x in range(18, 140, 14):
        dec("SM_Baba", x, -4.3, 0, 0, "M_MetalKoyu", f, solid=True)
    for x in (19.2, 47.2, 88.9, 117.5):
        dec("SM_Halat", x, -4.0, 0, 0, "M_AhsapGri", f)
    for i in range(4):
        dec("SM_Cit", 119.5 + i * 2.5, -4.35, 0, 90, "M_MetalGalvaniz", f, solid=True)
    dec("SM_Bank", 96, -3.6, 0, -90, "M_Ahsap", f, solid=True)
    dec("SM_Bank", 70, -3.6, 0, -90, "M_Ahsap", f, solid=True)
    for x, y, yaw, mat in ((38, -7.2, 8, "M_MetalMavi"), (76, -6.9, 184, "M_Siva"), (139.6, -9.5, 95, "M_MetalYesil"), (64, -14, 40, "M_MetalKirmizi")):
        dec("SM_Sandal", x, y, -1.45, yaw, mat, f, far=0)
    s = dec("SM_DenizYuzeyi", 0, 0, -1.6, 0, "M_Deniz", "Deniz", far=0)
    s.static_mesh_component.set_cast_shadow(False)
    s.static_mesh_component.set_editor_property("bounds_scale", 1.05)
    for x0, x1, y0, y1 in ((-1500, 1700, -2000, -125), (-1500, -60, -125, -5), (240, 1700, -125, -5)):
        a = plate(x0, x1, y0, y1, -3, -1.6, "M_DenizUzak", "Deniz", "Uzak deniz")
        a.static_mesh_component.set_cast_shadow(False)
    f = "Mendirek"
    plate(10, 178, -96, -70, -4, 0.6, "M_Beton", f, "Mendirek")
    for x, yaw in ((52, -90), (104, -90)):
        dec("SM_Vinc", x, -80, 0.6, yaw, "M_VincBoya", f, far=0, scale=(0.8, 0.8, 0.8))
        light(x, -76, 25, 260, 60, "F0A23A", f"Vinc isigi {x}", yaw=90, pitch=-80, cone=62, beam=1.5)
        light(x, -80, 38.5, 1, 8, "FF1E12", f"Vinc uyarisi {x}", (420, 1740), "SM_Ampul", "M_Uyari", "UYARI", scale=(5, 5, 5))
    cols = ("M_Pas", "M_Arduvaz", "M_MetalYesil", "M_MetalKirmizi", "M_MetalMavi", "M_MetalSari")
    for i, x in enumerate((20, 27, 34, 70, 77, 84, 122, 129, 136, 143)):
        for k in range(1 + (i * 7) % 3):
            dec("SM_Konteyner", x, -84 + (i % 2) * 3, 0.6 + 2.6 * k, 0, cols[(i + k * 2) % 6], f, far=0)
    for x in (30, 80, 132, 165):
        light(x, -74, 9, 90, 40, "F0A23A", f"Mendirek lambasi {x}", model="SM_LambaCami", mat="M_AmpulSicak", scale=(2, 2, 2))
        plate(x - .08, x + .08, -74.08, -73.92, 0.6, 9, "M_MetalKoyu", f, "Direk")
    plate(150, 215, -330, -318, -1.6, 4, "M_MetalKoyu", f, "Uzak gemi")
    plate(196, 209, -329, -319, 4, 13, "M_Siva", f, "Uzak gemi kopru")
    light(203, -324, 15, 1, 5, "D5E0D2", "Gemi feneri", model="SM_Ampul", mat="M_AmpulSoguk", scale=(9, 9, 9))
    light(152, -324, 7, 1, 5, "FF1E12", "Gemi iskele feneri", model="SM_Ampul", mat="M_Uyari", scale=(6, 6, 6))

    # --- Sokak esyasi
    f = "Sokak"
    for x, y, yaw in ((66.75, 29.5, 0), (34.6, 33.55, 90)):
        dec("SM_CopKonteyneri", x, y, 0, yaw, "M_MetalYesil", f, solid=True)
    for x, y in ((25.2, 3.45), (25.85, 3.3), (25.5, 2.8), (41.6, 3.5), (82.9, 3.4)):
        dec("SM_Varil", x, y, 0, R.uniform(0, 360), R.choice(("M_MetalMavi", "M_AnaPas", "M_MetalKirmizi")), f, solid=True)
    for k in range(4):
        dec("SM_Lastik", 42.6, 3.45, 0.22 * k, k * 30, "M_Lastik", f, solid=True)
    for x, y, n in ((121, 3.2, 3), (123, 3.2, 1), (86, 3.3, 2)):
        for k in range(n):
            dec("SM_Palet", x, y, 0.144 * k, 0, "M_AhsapGri", f, solid=True)
    for x, y, z in ((122.8, 3.05, .144), (123.2, 3.4, .144), (122.95, 3.2, .44), (18.8, 37.2, 0.05), (19.3, 37.35, 0.05), (106.2, 32.6, 0.05)):
        dec("SM_KartonKutu", x, y, z, R.uniform(-15, 15), "M_Karton", f, solid=True)
    for x, y in ((14.2, 37.55), (27.6, 37.55), (57.0, 37.5), (75.6, 37.55), (89.6, 32.4), (63.4, 37.4)):
        dec("SM_Saksi", x, y, 0.05, 0, "M_MetalKirmizi", f, solid=True)
        dec("SM_Bitki", x, y, 0.05, R.uniform(0, 360), "M_MetalYesil", f)
    for part, mat in (("Govde", "M_MetalMavi"), ("Kara", "M_Lastik")):
        dec("SM_Triportor" + part, 29.4, 2.2, 0, 0, mat, f, solid=True)
        dec("SM_Triportor" + part, 34.3, 10, 0.6, 90, "M_MetalYesil" if part == "Govde" else mat, "Tamirhane")
    dec("SM_TriportorCam", 29.4, 2.2, 0, 0, "M_Cam", f)
    dec("SM_TriportorCam", 34.3, 10, 0.6, 90, "M_Cam", "Tamirhane")
    light(29.4, 2.2, 0, 0, 1, "F2B65A", "Triportor far cami", (1040, 1290), "SM_TriportorFar", "M_AmpulSicak", "MOTOR")
    light(30.65, 2.2, 0.70, 60, 18, "F6D9A0", "Triportor fari", (1040, 1290), flicker="MOTOR", pitch=-5, cone=26, beam=3, shadow=True)

    # --- Tamirhane, depo, lokanta ici
    f = "Tamirhane"
    dec("SM_Kaldirac", 34.3, 10, 0.02, 90, "M_MetalSari", f)
    dec("SM_AletPanosu", 24.27, 13, 1.15, 0, "M_AhsapGri", f)
    dec("SM_AletDolabi", 25.2, 16.6, 0.02, 0, "M_MetalKirmizi", f, solid=True)
    for k in range(5):
        dec("SM_Lastik", 43.0, 6.2, 0.02 + 0.22 * k, k * 40, "M_Lastik", f, solid=True)
    dec("SM_Varil", 42.9, 8.0, 0.02, 0, "M_MetalMavi", f, solid=True)
    for x, y, z in ((29, 12, 4.3), (39, 11, 4.3)):
        dec("SM_SarkitLamba", x, y, z - 0.12, 0, "M_MetalKoyu", f)
        light(x, y, z + 0.06, 0, 1, "F2B65A", "Tamirhane ampulu", (420, 1740), "SM_LambaCami", "M_AmpulSicak")
    light(35, 4.6, 3.3, 40, 12, "F2C070", "Tamirhane kapi isigi", (1000, 1380), yaw=90, pitch=-38, cone=58, beam=1.6, flicker="FLORESAN", shadow=True)
    f = "Depo"
    for x in (104, 115, 126):
        for y in (11, 24):
            dec("SM_SarkitLamba", x, y, 6.2, 0, "M_MetalKoyu", f, scale=(1.8, 1.8, 1.2))
            light(x, y, 6.42, 0, 1, "D5E0D2", "Depo ampulu", (420, 1740), "SM_LambaCami", "M_AmpulSoguk", scale=(1.5, 1.5, 1.2))
    for x, y, n in ((101, 29.5, 6), (103, 29.6, 2), (130.4, 8, 4)):
        for k in range(n):
            dec("SM_Palet", x, y, 0.02 + 0.144 * k, 0, "M_AhsapGri", f, solid=True)
    light(115, 3.7, 4.7, 45, 13, "D5E0D2", "Depo kapi lambasi", model="SM_LambaCami", mat="M_AmpulSoguk", yaw=90, pitch=-68, cone=66, beam=1.6, shadow=True)
    light(77, 3.7, 4.6, 16, 9, "F2C88A", "Depo 7 kapi lambasi", model="SM_LambaCami", mat="M_AmpulSicak", yaw=90, pitch=-68, cone=64)
    f = "Lokanta"
    for x, y in ((60.5, 41), (69, 41), (62, 44.2), (66, 44.2), (72.05, 44.6)):
        dec("SM_SarkitLamba", x, y, 2.1, 0, "M_MetalKirmizi", f, scale=(1, 1, 1.4))
        light(x, y, 2.28, 0, 1, "F2B65A", "Lokanta ampulu", (420, 1410), "SM_LambaCami", "M_AmpulSicak")

    # --- Sokak lambasi ampulleri: isik KDLamp'te, bu yalnizca isiyan cam
    for x in range(12, 142, 20):
        light(x + 0.62, -4.2, 3.66, 0, 1, "F0A23A", "Lamba cami", model="SM_LambaCami", mat="M_AmpulSicak")
    for x in (24, 63, 100, 138):
        light(x + 0.62, 32.5, 3.66, 0, 1, "F0A23A", "Lamba cami", model="SM_LambaCami", mat="M_AmpulSicak")
    for x in (9, 141):
        light(x + 0.62, 71.1, ARKA + 3.66, 0, 1, "F0A23A", "Lamba cami", model="SM_LambaCami", mat="M_AmpulSicak")

    # --- Sesler, sacak sulari, buhar
    sound(66, 43, 1.8, "S_Lokanta", 13, 0.7, (480, 1380), indoor=True)
    sound(34, 11, 2, "S_Tamirhane", 20, 0.7, (540, 1140), indoor=True)
    sound(115, 18, 4, "S_Depo", 24, 0.6, (480, 1110), indoor=True)
    sound(78, -72, 6, "S_LimanMakine", 110, 0.55, (420, 1380))
    sound(180, -250, 5, "S_Vapur", 380, 0.7, every=150)
    sound(60, -18, 9, "S_Marti", 70, 0.45, (420, 1150), every=22)
    sound(110, -20, 9, "S_Marti", 70, 0.40, (420, 1150), every=31)
    for x in (13, 29, 50, 78, 90, 104, 122, 136):
        north = (x // 2) % 2
        sound(x + 1.2, 36.9 - 0.93 if north else 33.1 + 0.93, 2.3, None, 1, 0, fx="NS_SacakDamla", rain=0.12)
    for x in (60.4, 64, 68, 71.6):
        sound(x, 36.96, 3.0, None, 1, 0, fx="NS_SacakDamla", rain=0.12)
    for x, y in ((31, 3.9), (39, 3.9), (110, 3.9), (120, 3.9)):
        sound(x, y - 0.18, 4.0, None, 1, 0, fx="NS_SacakDamla", rain=0.25)
    sound(59.2, 37.6, 2.6, None, 1, 0, (480, 1380), fx="NS_Buhar")
    sound(54, 0.6, 0.05, None, 1, 0, (420, 1740), fx="NS_Buhar")


def bake_roofs():
    n = malzeme_kur.MAP_N
    v = unreal.KDEditorTools.bake_heights(unreal.Vector2D(malzeme_kur.MAP_X * 100, malzeme_kur.MAP_Y * 100), malzeme_kur.MAP_M * 100 / n, n, n)
    v = list(v)
    at = lambda x, y: v[int((-y - malzeme_kur.MAP_Y) / malzeme_kur.MAP_M * n) * n + int((x - malzeme_kur.MAP_X) / malzeme_kur.MAP_M * n)] / 1000
    got = {"sokak": at(30, 0), "depo": at(115, 18), "gecit": at(20, 70), "tente": at(14, 33.1), "deniz": at(60, -30)}
    unreal.log(f"CATI {got}")
    if not (abs(got["sokak"]) < 0.1 and got["depo"] > 10 and abs(got["gecit"] - ARKA) < 0.2 and got["deniz"] < -1):
        raise RuntimeError("Cati yuksekligi yanlis cikti")
    malzeme_kur.roof_texture(v)
