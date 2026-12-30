"""Niagara sistemleri: /Game/FX/NS_*. Motorun hafif (lightweight) cesme sablonu kopyalanir, alanlari yazilir."""
import unreal

SRC = "/Niagara/DefaultAssets/Templates/Systems/FountainLightweight"
assets = unreal.EditorAssetLibrary
T = unreal.KDEditorTools
V = unreal.Vector


def system(name, rate, life, size, mat, vel, box, center=(0, 0, 0), gravity=0, align="Unaligned", grow=None, bounds=1500):
    path = f"/Game/FX/{name}"
    # Varsa yerinde duzenlenir: ayni oturumda silip kopyalamak eski adi bos birakmiyor.
    s = unreal.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(SRC, path)
    root = f"{path}.{name}:Fountain_1"
    em = unreal.find_object(None, root)
    if not em:
        em = next((o for o in unreal.ObjectIterator(unreal.load_class(None, "/Script/Niagara.NiagaraStatelessEmitter")) if name in o.get_path_name()), None)
        root = em.get_path_name()
    mods = {}
    for o in unreal.ObjectIterator(unreal.load_class(None, "/Script/Niagara.NiagaraStatelessModule")):
        try:
            p = o.get_path_name()
        except Exception:
            continue
        if f"/{name}." in p:
            mods[p.split("NiagaraStatelessModule_")[1].rsplit("_", 1)[0]] = o
    keep = {"InitializeParticle", "ShapeLocation", "AddVelocity", "SolveVelocitiesAndForces"} | ({"GravityForce"} if gravity else set()) | ({"ScaleSpriteSize"} if grow else set())
    ok = True
    for n, o in mods.items():
        ok &= T.set_prop(o, "bModuleEnabled", "True" if n in keep else "False")
    I = mods["InitializeParticle"]
    ok &= T.set_range(I, "LifetimeDistribution", V(life[0], 0, 0), V(life[1], 0, 0))
    ok &= T.set_range(I, "SpriteSizeDistribution", V(*size[0], 0), V(*size[1], 0))
    ok &= T.set_prop(I, "ColorDistribution", "(Mode=NonUniformConstant,ChannelConstantsAndRanges=(1,1,1,1),Min=(R=1,G=1,B=1,A=1),Max=(R=1,G=1,B=1,A=1))")
    S = mods["ShapeLocation"]
    ok &= T.set_prop(S, "ShapePrimitive", "Box")
    ok &= T.set_range(S, "BoxSize", V(*box), V(*box))
    A = mods["AddVelocity"]
    ok &= T.set_prop(A, "VelocityType", "Linear")
    ok &= T.set_range(A, "LinearVelocityDistribution", V(*vel[0]), V(*vel[1]))
    if gravity:
        ok &= T.set_range(mods["GravityForce"], "GravityDistribution", V(0, 0, gravity), V(0, 0, gravity))
    ok &= T.set_spawn_rate(em, rate)
    ok &= T.set_prop(em, "FixedBounds", f"(Min=(X=-{bounds},Y=-{bounds},Z=-{bounds}),Max=(X={bounds},Y={bounds},Z={bounds}),IsValid=True)")
    for o in unreal.ObjectIterator(unreal.NiagaraSpriteRendererProperties):
        try:
            p = o.get_path_name()
        except Exception:
            continue
        if f"/{name}." in p:
            o.set_editor_property("material", unreal.load_asset(f"/Game/Materials/{mat}"))
            o.set_editor_property("alignment", getattr(unreal.NiagaraSpriteAlignment, "VELOCITY_ALIGNED" if align == "Hiz" else "UNALIGNED"))
    for n in ("InitializeParticle", "ShapeLocation", "AddVelocity"):
        for f in ("LifetimeDistribution", "SpriteSizeDistribution", "BoxSize", "ShapePrimitive", "VelocityType", "LinearVelocityDistribution", "CoordinateSpace", "SphereRadius"):
            v = T.get_prop(mods[n], f)
            if v:
                unreal.log(f"EFEKT {name} {n}.{f} = {v[:200]}")
    unreal.log(f"EFEKT {name} spawn = {T.get_prop(em, 'SpawnInfos')[:300]}")
    assets.save_asset(path)
    unreal.log(f"EFEKT {name}: {'tamam' if ok else 'HATA'}")


if assets.does_asset_exist("/Game/FX/NS_Deneme"):
    assets.delete_asset("/Game/FX/NS_Deneme")
# Dort katman birden calisirsa yaklasik 2600 damla ve 1100 sicrama yasar.
system("NS_YagmurDamla", 620, (1.0, 1.1), ((0.55, 26), (0.9, 44)), "M_YagmurDamla", ((40, 20, -960), (80, 40, -880)), (1800, 1800, 1300), align="Hiz")
system("NS_Sicrama", 1100, (0.2, 0.3), ((4, 4), (8, 8)), "M_YagmurSicrama", ((0, 0, 0), (0, 0, 0)), (1800, 1800, 1))
system("NS_SacakDamla", 26, (0.62, 0.7), ((0.7, 7), (1.1, 13)), "M_SacakDamla", ((-4, -4, -30), (4, 4, -10)), (400, 4, 1), gravity=-980, align="Hiz", bounds=600)
system("NS_Buhar", 7, (2.6, 3.8), ((35, 35), (75, 75)), "M_Buhar", ((-8, 4, 35), (14, 16, 60)), (30, 30, 5), bounds=400)
unreal.log("EFEKT BITTI")
