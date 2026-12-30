"""Gri Eski Rihtim haritasini kurar: /Game/Maps/EskiRihtim

Metre kullanir: x dogu, y kuzey, z yukari. Unreal'da kuzey -Y'dir.
Yeniden calistirmak haritayi SIFIRDAN kurar, elle yapilan degisiklikler silinir.
"""
import json
import math
import os
import sys
import unreal
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

MAP = "/Game/Maps/EskiRihtim"
MATS = "/Game/Materials"
ARKA = 4.6          # Arka Gecit'in yuksekligi
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assets = unreal.EditorAssetLibrary
CUBE = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")


def mat(name):
    return unreal.load_asset(f"{MATS}/{name}")


def expr(mat, cls, x, y, **props):
    e = unreal.MaterialEditingLibrary.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def fresh(name, cls=unreal.Material, factory=None):
    """Varlik varsa yerinde bosaltilir. Silip kurmak, ornekleri veya haritasi olan malzemede calismaz."""
    path = f"{MATS}/{name}"
    old = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if old and isinstance(old, unreal.Material):
        unreal.MaterialEditingLibrary.delete_all_material_expressions(old)
        return old
    if old:
        unreal.MaterialEditingLibrary.clear_all_material_instance_parameters(old)
        return old
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MATS, cls, factory or unreal.MaterialFactoryNew())


def custom(mat, code, inputs, x=-500, y=0):
    """HLSL dugumu. inputs: ad -> dugum. Cikis: rgb renk, a puruzluluk."""
    lib = unreal.MaterialEditingLibrary
    c = expr(mat, unreal.MaterialExpressionCustom, x, y, code=code, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    ins = []
    for n in inputs:
        i = unreal.CustomInput()
        i.set_editor_property("input_name", n)
        ins.append(i)
    c.set_editor_property("inputs", ins)
    for n, e in inputs.items():
        if not lib.connect_material_expressions(e, "", c, n):
            unreal.log_error(f"{mat.get_name()}: {n} baglanamadi")
    rgb = expr(mat, unreal.MaterialExpressionComponentMask, x + 250, y, r=True, g=True, b=True, a=False)
    al = expr(mat, unreal.MaterialExpressionComponentMask, x + 250, y + 120, r=False, g=False, b=False, a=True)
    lib.connect_material_expressions(c, "", rgb, "")
    lib.connect_material_expressions(c, "", al, "")
    lib.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(al, "", unreal.MaterialProperty.MP_ROUGHNESS)
    return c


def finish(mat):
    unreal.MaterialEditingLibrary.recompile_material(mat)
    assets.save_asset(mat.get_path_name().split(".")[0])
    return mat


def vec(mat, name, y, col=(0.5, 0.5, 0.5)):
    return expr(mat, unreal.MaterialExpressionVectorParameter, -900, y, parameter_name=name, default_value=unreal.LinearColor(*col, 1))


def num(mat, name, y, v=0.0):
    return expr(mat, unreal.MaterialExpressionScalarParameter, -900, y, parameter_name=name, default_value=v)


BODY = """
float x=abs(P.x), y=P.y, z=P.z;
float n=frac(sin(dot(floor(P*2.5),float3(12.99,78.23,37.72)))*43758.55);
bool arm=x>21&&z>70&&z<150;
float al=(x-17)*0.605+(145-z)*0.796;
bool face=z>152.5&&!arm&&x<12;
bool hand=arm&&al>49;
float3 c; float r=0.88;
if(face||hand){
  c=Ten; r=0.55;
  if(face){
    bool fr=y>4;
    float jaw=saturate((166-z)/3)*saturate((y-1)/4);
    if(SakalBicimi>1.5) c=lerp(c,Sac,jaw*(SakalBicimi>2.5?0.92:0.32));
    if(SakalBicimi>0.5&&fr&&z>162.4&&z<164.2&&x<3.6) c=Sac;
    float ex=(x-3.7)/2.0, ez=(z-170)/1.15;
    if(fr&&ex*ex+ez*ez<1){
      float lid=1-2*Kapak;
      if(ez<lid){ float d=length(float2(x-3.6,z-170)); c=d<0.45?0.01:d<1.0?Goz:float3(0.72,0.68,0.62); r=0.15; }
      else c*=0.72;
      if(abs(ez-lid)<0.25) c*=0.35;
    }
    if(fr&&x>1.5&&x<6.2&&abs(z-172.6+0.10*(x-3.6)*(x-3.6))<0.55) c=Sac;
    if(fr&&x<2.9&&abs(z-161.4)<0.38+1.5*Agiz*(1-x*x/9)) c=lerp(float3(0.16,0.05,0.04),c,0.15);
    float hl=lerp(160,175.5,smoothstep(-1,9,y));
    if(SacBicimi>1.5&&SacBicimi<2.5) hl-=3*(1-smoothstep(4,9,y));
    if(SacBicimi>2.5&&SacBicimi<3.5) hl=lerp(152,174.5,smoothstep(3,9.5,y));
    if(z>hl) { c=lerp(c,Sac*(0.8+0.4*n),SacBicimi<0.5?0.45:1); r=0.7; }
  }
}
else{
  bool top=arm||z>UstBoyu;
  c=top?Ust:(z<AyakBoyu?Ayak:Alt);
  c*=0.93+0.12*n;
  if(!arm&&abs(z-UstBoyu)<0.8) c*=0.55;
  if(!arm&&abs(z-AyakBoyu)<0.6) c*=0.6;
  if(top&&!arm&&y>3&&x<0.5) c*=0.45;
  if(top&&!arm&&y>3&&x<1.6&&frac(z/9)<0.14) c=float3(0.10,0.08,0.06);
  if(arm&&al>21&&al<31&&y<-1.5) c=lerp(Ust,float3(0.12,0.07,0.04),0.6);
  if(arm&&al>46.5) c*=0.65;
  if(!top&&z>92&&z<95) c=float3(0.05,0.035,0.025);
  if(!top&&z<4) c*=0.35;
  if(!top&&z<AyakBoyu) r=0.6;
  if(Kiyafet>0.5&&Kiyafet<1.5&&!arm&&z>86&&z<151&&!(y>0&&x<2+max(0,z-118)*0.16)){
    c=Is*(0.94+0.1*n); if(z<87.5||(y>0&&x<3.4+max(0,z-118)*0.16)) c*=0.6;
    if(y<0&&x<9&&z>118&&z<132&&(z>130.5||z<119.5||x>7.8||x<0.8)) c*=0.45; }
  if(Kiyafet>1.5&&!arm&&z>50&&z<137&&y>1&&x<15){ c=Is*(0.95+0.08*n); if(x>14||z<51.2||z>135.5) c*=0.6; }
  c*=0.62*lerp(1,0.5,Islak); r=lerp(r,0.28,Islak);
}
return float4(c,r);
"""

def special_materials():
    lib = unreal.MaterialEditingLibrary

    mat = fresh("M_Karakter")
    mat.set_editor_property("used_with_skeletal_mesh", True)
    pre = expr(mat, unreal.MaterialExpressionPreSkinnedPosition, -1300, -200)
    vi = expr(mat, unreal.MaterialExpressionVertexInterpolator, -1100, -200)
    lib.connect_material_expressions(pre, "", vi, "")
    ins = {"P": vi}
    for i, n in enumerate(("Ten", "Goz", "Sac", "Ust", "Alt", "Ayak", "Is")):
        ins[n] = vec(mat, n, i * 160)
    for i, (n, v) in enumerate({"SacBicimi": 1, "SakalBicimi": 0, "UstBoyu": 88, "AyakBoyu": 15, "Kiyafet": 0, "Islak": 0, "Kapak": 0, "Agiz": 0}.items()):
        ins[n] = num(mat, n, 1200 + i * 90, v)
    custom(mat, BODY, ins)
    finish(mat)

    mat = fresh("M_Parca")
    custom(mat, "float n=frac(sin(dot(floor(W/0.8),float3(12.99,78.23,37.72)))*43758.55); return float4(Renk*0.62*(0.9+0.16*n)*lerp(1,0.5,Islak),lerp(0.9,0.3,Islak));",
           {"W": expr(mat, unreal.MaterialExpressionVertexNormalWS, -900, -200), "Renk": vec(mat, "Renk", 0), "Islak": num(mat, "Islak", 200)})
    finish(mat)


def lin(hex_color):
    rgb = [int(hex_color[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in rgb]


def place(cls, x, y, z, folder, label, rot=None):
    a = actors.spawn_actor_from_class(cls, unreal.Vector(x * 100, -y * 100, z * 100), rot or unreal.Rotator())
    a.set_folder_path(folder)
    a.set_actor_label(label)
    return a


def cube(x, y, z, sx, sy, sz, mat, folder, label, tag=None, rot=None, hidden=False, solid=True):
    a = actors.spawn_actor_from_object(CUBE, unreal.Vector(x * 100, -y * 100, z * 100), rot or unreal.Rotator())
    a.set_actor_scale3d(unreal.Vector(sx, sy, sz))
    c = a.static_mesh_component
    c.set_material(0, mat)
    c.set_collision_profile_name("BlockAll" if solid else "NoCollision")
    a.set_folder_path(folder)
    a.set_actor_label(label)
    if tag:
        a.tags = [tag]
    if hidden:
        a.set_actor_hidden_in_game(True)
        c.set_cast_shadow(False)
    return a


def box(x0, x1, y0, y1, z0, z1, mat, folder, label, **kw):
    return cube((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2, x1 - x0, y1 - y0, z1 - z0, mat, folder, label, **kw)


def ramp_north(x0, x1, y0, y1, z1, mat, folder, label):
    """Kuzeye dogru 0'dan z1'e cikan yokus. Kutunun ust yuzu yokusun kendisidir."""
    run, thick = y1 - y0, 1.0
    ang = math.atan2(z1, run)
    length = math.hypot(run, z1)
    cy = (y0 + y1) / 2 + math.sin(ang) * thick / 2
    cz = z1 / 2 - math.cos(ang) * thick / 2
    cube((x0 + x1) / 2, cy, cz, length, x1 - x0, thick, mat, folder, label,
         rot=unreal.Rotator(roll=0, pitch=math.degrees(ang), yaw=-90))


def hollow(x0, x1, y0, y1, z0, z1, mat, folder, name, door=None, top=None):
    """Ici bos bina: dort duvar ve tavan. door: guney duvarinda (x0, x1, yukseklik)."""
    w = 0.25
    box(x0, x0 + w, y0, y1, z0, z1, mat, folder, name + " bati")
    box(x1 - w, x1, y0, y1, z0, z1, mat, folder, name + " dogu")
    box(x0 + w, x1 - w, y1 - w, y1, z0, z1, mat, folder, name + " kuzey")
    wall(x0 + w, x1 - w, y0, y0 + w, z0, z1, mat, folder, name + " guney", door)
    box(x0, x1, y0, y1, z1, top or z1 + 0.3, mat, folder, name + " tavan")


def seat(x, y, yaw, m, folder):
    a = prop("SM_Iskemle", x, y, 0.02, yaw, m["ahsap"], folder, "Iskemle")
    # Oturan NPC iskemlenin ustune yurur: govdeyi ve yol agini engellemez.
    a.static_mesh_component.set_collision_profile_name("NoCollision")


def life(m):
    """NPC'lerin calistigi, yemek yedigi yerler. Noktalar Content/Data/NPC/Kurallar.json ile ayni."""
    f = "Lokanta ici"
    box(58, 74, 48, 68.5, 0, 10, m["siva"], f, "Lokanta arka")
    box(58, 58.25, 38, 48, 0, 3.4, m["siva"], f, "Lokanta bati")
    box(73.75, 74, 38, 48, 0, 3.4, m["siva"], f, "Lokanta dogu")
    box(58, 74, 38, 48, 3.4, 10, m["siva"], f, "Lokanta ust")
    wall(58.25, 66.6, 38, 38.25, 0, 3.4, m["siva"], f, "Lokanta on", door=(64, 65.1, 2.2))
    box(66.6, 73.2, 38, 38.25, 0, 0.9, m["siva"], f, "Vitrin alti")
    box(66.6, 73.2, 38, 38.25, 2.6, 3.4, m["siva"], f, "Vitrin ustu")
    box(73.2, 73.75, 38, 38.25, 0, 3.4, m["siva"], f, "Vitrin yani")
    box(58.25, 73.75, 38, 48, 0, 0.02, m["ahsap"], f, "Lokanta zemini")
    box(60, 67.4, 44, 44.55, 0, 1.02, m["ahsap"], f, "Lokanta tezgahi")
    box(59, 63, 47.2, 48, 0, 0.95, m["arduvaz"], f, "Ocak")
    box(64.4, 67, 47.5, 48, 1.3, 1.36, m["ahsap"], f, "Tabak rafi")
    for x, y in ((60.5, 41), (69, 41), (72.05, 44.6)):
        prop("SM_LokantaMasasi", x, y, 0.02, 0, m["ahsap"], f, "Lokanta masasi")
        for dx, yaw in ((-0.85, 0), (0.85, 180)):
            seat(x + dx, y, yaw, m, f)
    for x in (62, 70):
        lamp_in(x, 42.5, 2.9, 9, 9, f"Lokanta lambasi {x}", "F0A95A")
    f = "Tamirhane ici"
    box(24, 44, 18, 32, 0, 7, m["pas"], f, "Tamirhane arka")
    hollow(24, 44, 4, 18, 0, 5, m["pas"], f, "Tamirhane", door=(33, 37, 3.4), top=7)
    box(24.25, 43.75, 4, 17.75, 0, 0.02, m["beton"], f, "Tamirhane zemini")
    prop("SM_Masa", 26.2, 13, 0.02, 0, m["ahsap"], f, "Tamir tezgahi")
    prop("SM_Raf", 41.5, 17.3, 0.02, 90, m["arduvaz"], f, "Parca rafi")
    box(33.2, 35.4, 9, 11, 0.45, 0.6, m["arduvaz"], f, "Lift")
    lamp_in(29, 12, 4.2, 14, 11, "Tamirhane lambasi", "F2B65A")
    lamp_in(39, 11, 4.2, 14, 11, "Tamirhane lambasi 2", "F2B65A")
    f = "Depo ici"
    prop("SM_LokantaMasasi", 128.5, 27, 0.02, 0, m["ahsap"], f, "Mola masasi")
    seat(127.65, 27, 0, m, f)
    seat(129.35, 27, 180, m, f)
    box(98.6, 99.6, 19.4, 20.6, 0, 1.2, m["arduvaz"], f, "Kantar")
    f = "Depo 7 ici"
    thing("KDShelf", 78, 26.2, 0.02, 90, f, "Paket rafi", letter=4)
    f = "NPC evleri"
    for x, y, z, name in ((34.5, 71.42, ARKA, "Murat"), (49.5, 71.42, ARKA, "Deniz"), (129.5, 71.42, ARKA, "Cem"), (60.1, 37.92, 0, "Selin")):
        box(x, x + 1, y, y + 0.1, z, z + 2.1, m["kapi"], f, name + " ev kapisi")
    box(147.42, 147.52, 19.5, 20.5, 0, 2.1, m["kapi"], f, "Eren ev kapisi")
    nav = place(unreal.NavMeshBoundsVolume, 75, 40, 3.5, "Yol agi", "Yol agi siniri")
    nav.set_actor_scale3d(unreal.Vector(96, 64, 6))


def wall(x0, x1, y0, y1, z0, z1, mat, folder, name, door=None):
    if not door:
        return box(x0, x1, y0, y1, z0, z1, mat, folder, name)
    a, b, h = door
    box(x0, a, y0, y1, z0, z1, mat, folder, name + " sol")
    box(b, x1, y0, y1, z0, z1, mat, folder, name + " sag")
    box(a, b, y0, y1, z0 + h, z1, mat, folder, name + " ust")


def thing(cls, x, y, z, yaw, folder, label, **props):
    a = place(unreal.load_class(None, f"/Script/KiyiDefteri.{cls}"), x, y, z, folder, label, unreal.Rotator(yaw=yaw))
    for k, v in props.items():
        a.set_editor_property(k, v)
    return a


def lamp_in(x, y, z, candela, radius, label, color="F2C88A", shadow=True):
    a = place(unreal.PointLight, x, y, z, "Ic isik", label)
    c = a.point_light_component
    c.set_mobility(unreal.ComponentMobility.MOVABLE)
    c.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    c.set_intensity(candela)
    c.set_attenuation_radius(radius * 100)
    c.set_light_color(unreal.LinearColor(*lin(color), 1))
    c.set_editor_property("source_radius", 8.0)
    c.set_cast_shadows(shadow)


def interiors(m):
    f = "Depo ici"
    hollow(98, 132, 4, 32, 0, 11, m["arduvaz"], f, "Depo", door=(112, 118, 4))
    box(98.25, 131.75, 4, 31.75, 0, 0.02, m["beton"], f, "Depo zemini")
    for x in (104, 115, 126):
        for y in (11, 24):
            lamp_in(x, y, 6.2, 26, 14, f"Depo lambasi {x} {y}", "F1E8D6", shadow=(x == 115))
    for i, x in enumerate((104, 109, 114, 119)):
        thing("KDShelf", x, 26, 0.02, 90, f, f"Raf {'ABCD'[i]}", letter=i)
    for i in range(12):
        col = i % 2
        thing("KDCrate", 121 + 4 * col, 6.5 + 1.2 * i, 0.18, 0, f, f"Koli {i + 1:02d} {'ABCD'[i // 2 % 4]}", letter=i // 2 % 4)
    thing("KDBench", 106.8, 10, 0.02, 180, f, "Irsaliye tezgahi")

    f = "Pansiyon ici"
    top = ARKA + 2.9
    box(12, 30, 71.5, 86, 0, ARKA, m["siva2"], f, "Pansiyon alt kat")
    box(12, 30, 79.2, 86, ARKA, top, m["siva2"], f, "Pansiyon arka")
    hollow(12, 30, 71.5, 79.2, ARKA, top, m["siva2"], f, "Pansiyon", door=(19.5, 20.5, 2.1), top=15)
    box(12, 30, 79.2, 86, top, 15, m["siva2"], f, "Pansiyon arka ust")
    box(12.25, 29.75, 71.6, 78.95, ARKA, ARKA + 0.02, m["ahsap"], f, "Pansiyon zemini")
    thing("KDDoor", 19.5, 71.62, ARKA + 0.02, -90, f, "Pansiyon kapisi", width=1.0, height=2.05)
    w = 17.5 / 4
    for i in range(4):
        x0 = 12.25 + w * i
        wall(x0, x0 + w, 73.7, 73.85, ARKA, top, m["siva"], f, f"Oda {i + 1} duvari", door=(x0 + 1.7, x0 + 2.7, 2.1))
        if i:
            box(x0 - 0.07, x0 + 0.07, 73.85, 78.95, ARKA, top, m["siva"], f, f"Oda arasi {i}")
        thing("KDDoor", x0 + 1.7, 73.78, ARKA + 0.02, -90, f, f"Oda {i + 1} kapisi", width=1.0, height=2.05)
        thing("KDBed", x0 + 1.35, 77.9, ARKA + 0.02, 0, f, f"Yatak {i + 1}", room=i)
        thing("KDWardrobe", x0 + w - 0.16, 75.6, ARKA + 0.02, 180, f, f"Aski {i + 1}")
        prop("SM_Masa", x0 + 3.55, 78.1, ARKA + 0.02, 0, m["ahsap"], f, f"Masa {i + 1}")
        lamp_in(x0 + 2.4, 76.4, ARKA + 2.5, 5, 5, f"Oda lambasi {i + 1}")
    lamp_in(21, 72.7, ARKA + 2.5, 4, 7, "Koridor lambasi")

    f = "Depo 7 ici"
    hollow(70, 84, 4, 27, 0, 6.5, m["pas"], f, "Depo 7", door=(71, 75, 3.2))
    box(70.25, 83.75, 4, 26.75, 0, 0.02, m["beton"], f, "Depo 7 zemini")
    thing("KDDoor", 71, 4.12, 0.02, -90, f, "Depo 7 kepengi", width=4.0, height=3.2, shutter=True)
    thing("KDLease", 77.5, 3.9, 0, 90, f, "Kira levhasi")
    thing("KDBench", 80.5, 13, 0.02, 180, f, "Isletme tezgahi", business=True)
    lamp_in(77, 14, 4.8, 20, 15, "Depo 7 lambasi")

    for x, yaw in ((101, 0), (108, 0)):
        prop("SM_Konteyner", x, -3.2, 0, yaw, m["pas"] if x == 101 else m["arduvaz"], "Esya", "Konteyner")


def prop(model, x, y, z, yaw, mat, folder, label):
    a = actors.spawn_actor_from_object(unreal.load_asset(f"/Game/Models/{model}"), unreal.Vector(x * 100, -y * 100, z * 100), unreal.Rotator(yaw=yaw))
    a.static_mesh_component.set_material(0, mat)
    a.set_folder_path(folder)
    a.set_actor_label(label)
    return a


def build():
    # new_level var olan haritanin uzerine yazmaz: once eskisini acip bosalt, yoksa binalar ust uste biner.
    if assets.does_asset_exist(MAP):
        levels.load_level(MAP)
        actors.destroy_actors(actors.get_all_level_actors())
    else:
        levels.new_level(MAP)
    special_materials()
    tas, tas2, beton, siva, siva2, arduvaz, pas, ahsap, kapi, pencere = (mat(n) for n in (
        "M_Tas", "M_TasAcik", "M_Beton", "M_Siva", "M_SivaKoyu", "M_Arduvaz", "M_Pas", "M_Ahsap", "M_Kapi", "M_Pencere"))
    if not tas:
        raise RuntimeError("Malzemeler yok: once Tools/harita.ps1 -Malzeme")

    # --- Zemin ve yollar
    z = "Zemin"
    box(-20, 170, -5, 100, -1, 0, tas, z, "Zemin")
    box(2.5, 142.5, -5, -4.6, 0, 0.25, tas2, z, "Rihtim kenari bati")
    ramp_north(2.5, 7.5, 38, 68.5, ARKA, tas2, z, "Bati Yokusu")
    ramp_north(38, 42, 38, 68.5, ARKA, tas2, z, "Avlu gecidi")
    box(2.5, 147.5, 68.5, 71.5, 0, ARKA, tas2, z, "Arka Gecit")

    s = "Merdivenler"
    for i in range(23):     # Dogu Merdiveni, 23 m
        box(142.5, 147.5, 45.5 + i, 46.5 + i, 0, 0.2 * (i + 1), tas2, s, f"Dogu {i + 1:02d}", tag="Stairs")
    for i in range(18):     # Arka Gecit'in ortasindaki tumsek, iki yonde 18'er m
        top = ARKA + 0.15 * (i + 1)
        box(72 + i, 73 + i, 68.5, 71.5, ARKA, top, tas2, s, f"Gecit cikis {i + 1:02d}", tag="Stairs")
        box(117 - i, 118 - i, 68.5, 71.5, ARKA, top, tas2, s, f"Gecit inis {i + 1:02d}", tag="Stairs")
    box(90, 100, 68.5, 71.5, ARKA, ARKA + 2.7, tas2, s, "Gecit duzlugu")

    # --- Binalar: x0, x1, y0, y1, yukseklik, malzeme, ad
    b = "Binalar"
    for x0, x1, y0, y1, h, m, name in [
        (-14, 2.5, -5, 9, 7, arduvaz, "Balikhane"),
        (7.5, 24, 4, 32, 9, siva, "Rihtim evi 1"), 
        (44, 66, 4, 27, 10, siva2, "Rihtim evi 2"), 
        (84, 98, 4, 32, 9, siva, "Rihtim evi 3"),
        (132, 142.5, 4, 32, 8, pas, "Antrepo 2"),
        (7.5, 22, 38, 68.5, 11, siva2, "Carsi evi 1"), (22, 38, 38, 68.5, 10, siva, "Carsi evi 2"),
        (42, 58, 38, 68.5, 11, siva2, "Carsi evi 3"), 
        (74, 92, 38, 68.5, 12, arduvaz, "Carsi evi 4"), (92, 112, 38, 68.5, 12.5, siva2, "Carsi evi 5"),
        (112, 132, 38, 68.5, 11.5, siva, "Carsi evi 6"), (132, 142.5, 38, 68.5, 10, siva2, "Fenerci"),
        (2.5, 12, 71.5, 86, 11, siva, "Gecit evi 1"),
        (30, 58, 71.5, 86, 12, arduvaz, "Gecit evi 2"), (58, 90, 71.5, 86, 14, siva, "Gecit evi 3"),
        (90, 120, 71.5, 86, 15, siva2, "Gecit evi 4"), (120, 160, 71.5, 86, 12, arduvaz, "Gecit evi 5"),
        (-14, 2.5, 9, 86, 11, siva2, "Bati sirasi"), (147.5, 162, -5, 71.5, 10, siva, "Dogu sirasi"),
    ]:
        box(x0, x1, y0, y1, 0, h, m, b, name)

    # --- Kapilar ve pencereler. Bolgesel yukseklik kapi esigidir.
    k = "Kapilar"
    box(2.4, 2.7, -1.5, 1.5, 0, 3, kapi, k, "Balikhane kapisi")
    box(142.4, 142.6, 43.3, 44.7, 0, 2.3, kapi, k, "Fenerci kapisi")
    p = "Pencereler"

    m = {"arduvaz": arduvaz, "siva": siva, "siva2": siva2, "beton": beton, "ahsap": ahsap, "pas": pas, "kapi": kapi}
    interiors(m)
    life(m)

    # --- Kirik Iskele
    i = "Kirik Iskele"
    box(143, 147, -17, -5, -0.4, 0, ahsap, i, "Iskele")
    box(143, 144.6, -21, -17, -0.4, 0, ahsap, i, "Iskele kirik ucu")
    for y in (-9, -13, -17):
        for x in (143.1, 146.9):
            box(x - .15, x + .15, y - .15, y + .15, -3, 1, ahsap, i, "Kazik")

    # --- Siper olacak esya. Yolun ortasi bos kalir.
    e = "Esya"
    for x, y in ((22, -3.4), (23.4, -3.4), (58, -3.3), (92, -3.4), (128, -3.4), (129.3, -3.4)):
        box(x, x + 1.2, y - .6, y + .6, 0, 1.2, ahsap, e, "Rihtim sandigi")
    for x in (13, 29, 50, 78, 90, 104, 122, 136):
        side = 36.9 if (x // 2) % 2 else 33.1
        box(x, x + 2.4, side - .7, side + .7, 0, 1.0, ahsap, e, "Tezgah")
        box(x - .2, x + 2.6, side - .9, side + .9, 2.3, 2.45, pas, e, "Tente")

    # Mahallenin giydirilmesi ayri dosyada. Cati yuksekligi, gorunmez sinirlardan once cikarilir.
    import cevre_kur
    cevre_kur.dress()
    cevre_kur.bake_roofs()

    # --- Gorunmez sinirlar: denize dusmeyi onler
    g = "Sinirlar"
    box(-5, 143, -5.3, -5, 0, 4, tas, g, "Rihtim siniri", hidden=True)
    box(147, 160, -5.3, -5, 0, 4, tas, g, "Rihtim siniri dogu", hidden=True)
    box(142.8, 143, -21, -5, 0, 4, tas, g, "Iskele siniri bati", hidden=True)
    box(147, 147.2, -17, -5, 0, 4, tas, g, "Iskele siniri dogu", hidden=True)
    box(144.6, 147.2, -17.2, -17, 0, 4, tas, g, "Iskele siniri guney", hidden=True)
    box(144.6, 144.8, -21, -17, 0, 4, tas, g, "Kirik uc siniri dogu", hidden=True)
    box(142.8, 144.8, -21.2, -21, 0, 4, tas, g, "Kirik uc siniri guney", hidden=True)

    # --- Isik kimligi (03): rihtimda duzenli, carsida seyrek, gecitte yalnizca iki ucta
    lamp = unreal.load_class(None, "/Script/KiyiDefteri.KDLamp")
    for x in range(12, 142, 20):
        place(lamp, x, -4.2, 0, "Lambalar", f"Rihtim lambasi {x}")
    for x in (24, 63, 100, 138):
        place(lamp, x, 32.5, 0, "Lambalar", f"Carsi lambasi {x}")
    place(lamp, 9, 71.1, ARKA, "Lambalar", "Gecit lambasi bati")
    place(lamp, 141, 71.1, ARKA, "Lambalar", "Gecit lambasi dogu")

    place(unreal.load_class(None, "/Script/KiyiDefteri.KDSky"), 0, 0, 0, "Isik", "Gokyuzu")

    # --- Yerler ve baslangic
    data = os.path.join(unreal.Paths.project_content_dir(), "Data", "EskiRihtim.json")
    with open(data, encoding="utf-8") as f:
        plan = json.load(f)
    cls = unreal.load_class(None, "/Script/KiyiDefteri.KDPlace")
    for q in plan["places"]:
        a = place(cls, q["x"], q["y"], ARKA if q["y"] > 68 else 0, "Yerler", q["id"])
        a.set_editor_property("place_id", q["id"])
        a.set_editor_property("label", unreal.Text(q["label"]))
    place(unreal.PlayerStart, 20, 70, ARKA + 1, "Yerler", "Baslangic", unreal.Rotator(yaw=0))
    ps2 = place(unreal.PlayerStart, 18, 70, ARKA + 1, "Yerler", "Baslangic 2", unreal.Rotator(yaw=0))

    n = [a.get_actor_label() for a in actors.get_all_level_actors()].count("Gokyuzu")
    if n != 1:
        raise RuntimeError(f"Harita temiz kurulmadi: {n} gokyuzu")
    levels.save_current_level()
    unreal.log(f"HARITA KURULDU: {len(actors.get_all_level_actors())} aktor")


if __name__ == "__main__":
    build()
