"""BU BETİK HENÜZ ÇALIŞTIRILMADI: bu bilgisayarda Blender yok. İlk kullanımda tek bir modelle dene.

Blender 4.x, Scripting sekmesi. İki iş yapar:
  al("SM_Koli")      BlenderSources/SM_Koli.glb dosyasını sahneye alır.
  ver("SM_Koli")     Seçili modeli denetler ve aynı adla FBX olarak yazar.
"""
import os
import bpy

KLASOR = os.path.dirname(bpy.data.filepath) or r"D:\KiyiDefteri\BlenderSources"


def al(ad):
    bpy.ops.import_scene.gltf(filepath=os.path.join(KLASOR, ad + ".glb"))


def ver(ad):
    o = bpy.context.active_object
    if o is None or o.type != "MESH":
        raise RuntimeError("Önce modeli seç")
    if any(abs(s - 1) > 1e-4 for s in o.scale):
        raise RuntimeError("Ölçek uygulanmamış: Ctrl+A, Scale")
    if not o.data.uv_layers:
        raise RuntimeError("UV açılımı yok")
    o.name = o.data.name = ad
    bpy.ops.export_scene.fbx(filepath=os.path.join(KLASOR, ad + ".fbx"), use_selection=True, object_types={"MESH", "ARMATURE"},
                             mesh_smooth_type="FACE", add_leaf_bones=False, bake_anim=False, axis_forward="-Y", axis_up="Z")
