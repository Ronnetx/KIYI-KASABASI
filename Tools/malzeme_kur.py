"""Ana malzemeler (M_Ana*) ve onlardan tureyen ornekler. /Game/Materials

Doku dosyasi yoktur: beton, metal, tas, ahsap deseni HLSL gurultusunden gelir, bu yuzden buyuk yuzeyde tekrar etmez.
Renk, eskime ve pas ornekten (Material Instance) ayarlanir. Islaklik MPC_Dunya'dan gelir ve yalnizca ustu acik yere uygulanir:
T_CatiYukseklik dokusu, haritanin yukaridan bakinca gorunen yuksekligidir (harita_kur.py cikarir).
"""
import os
import struct
import zlib
import unreal

MATS = "/Game/Materials"
E = unreal
lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
MP = unreal.MaterialProperty
MAP_X, MAP_Y, MAP_M, MAP_N = -30.0, -100.0, 204.8, 1024   # metre, Unreal ekseni


def lin(h):
    rgb = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in rgb]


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


def expr(mat, cls, x=-900, y=0, **props):
    e = lib.create_material_expression(mat, getattr(unreal, "MaterialExpression" + cls), x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def save(mat):
    lib.recompile_material(mat)
    assets.save_asset(mat.get_path_name().split(".")[0])
    return mat


def roof_texture(values=None):
    """Yuksekligi R (ust) ve G (alt) baytina bolup PNG yazar ve /Game/Materials/T_CatiYukseklik olarak alir. Deger: mm + 5000."""
    path = f"{MATS}/T_CatiYukseklik"
    if values is None:
        if assets.does_asset_exist(path):
            return unreal.load_asset(path)
        values = [0] * (MAP_N * MAP_N)
    def row(r):
        o = bytearray(b"\0")
        for v in values[r * MAP_N:(r + 1) * MAP_N]:
            k = max(0, min(65535, v + 5000))
            o += bytes((k >> 8, k & 255, 0, 255))
        return bytes(o)
    raw = b"".join(row(r) for r in range(MAP_N))
    ch = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    png = b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", MAP_N, MAP_N, 8, 6, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw, 6)) + ch(b"IEND", b"")
    f = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "T_CatiYukseklik.png")
    with open(f, "wb") as o:
        o.write(png)
    t = unreal.AssetImportTask()
    for k, v in dict(filename=f, destination_path=MATS, destination_name="T_CatiYukseklik", automated=True, replace_existing=True, save=False).items():
        t.set_editor_property(k, v)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    tex = unreal.load_asset(path)
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_VECTOR_DISPLACEMENTMAP)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("never_stream", True)
    assets.save_asset(path)
    return tex


NOISE = """
struct F{ float h(float2 p){p=frac(p*float2(0.1031,0.1130)); p+=dot(p,p.yx+33.33); return frac((p.x+p.y)*p.x*57.31);}
float n(float2 p){float2 i=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(h(i),h(i+float2(1,0)),f.x),lerp(h(i+float2(0,1)),h(i+1),f.x),f.y);}
float fb(float2 p){return n(p)*0.55+n(p*2.13+17)*0.29+n(p*4.7+41)*0.16;}
float ring(float2 p,float t){float s=0;for(int k=0;k<2;k++){float2 g=p*(1+0.7*k)+k*7.3;float2 i=floor(g),f=frac(g)-0.5;float a=h(i+k*31);float b=frac(t*1.3+a);
float2 o=(float2(h(i+3.1+floor(t*1.3+a)),h(i+9.7+floor(t*1.3+a)))-0.5)*0.5;float d=length(f-o)-b*0.32;s+=sin(d*60)*exp(-d*d*600)*(1-b);}return s;} };
F q;
"""
ROOF = f"""
float2 cu=(s.xy/100-float2({MAP_X},{MAP_Y}))/{MAP_M}; float roof=dot(Texture2DSampleLevel(Cati,CatiSampler,cu,0).rg,float2(65.28,0.255))-5;
if(any(cu<0)||any(cu>1)) roof=-5;
"""
HEAD = NOISE + """
float3 P=lerp(W,L,Yerel)/100; float3 A=abs(lerp(N,LN,Yerel)); bool up=A.z>0.6;
float2 u=up?P.xy:(A.x>0.6?P.yz:P.xz);
float kd=distance(W,Kam)/100; float fade=saturate(1-kd/22)*Det;
float3 s=W+float3(N.xy*60,0);
""" + ROOF + """
float above=W.z/100-roof; float open=lerp(saturate((above+0.25)*8),0,step(N.z,-0.5));
float wet=I*open; float3 c=Renk; float r=0.8,m=0,h=0,soak=1; float3 e=0;
"""
TAIL = """
c*=lerp(1,0.52,wet*soak); r=lerp(r,max(0.12,r*0.42),wet*soak);
float3 n=N;
if(fade>0.01){ float3 px=ddx(W),py=ddy(W); float hx=ddx(h)*fade,hy=ddy(h)*fade; float3 a=cross(py,N),b=cross(N,px); float d=dot(px,a);
 float3 g=sign(d)*(hx*a+hy*b); n=normalize(abs(d)*N-g+N*1e-5); if(dot(n,N)<0.3) n=normalize(n+N); }
Metal=m; Norm=n; Emit=e; return float4(saturate(c),saturate(r));
"""

BODY = {
"Beton": """
float big=q.fb(u*0.55), fine=q.n(u*38);
c*=0.74+0.42*big; c*=0.93+0.14*fine;
float crack=1-smoothstep(0,0.012,abs(q.fb(u*0.8+5)-0.5)); crack*=step(0.5,q.n(u*0.35+3))*Eskime;
c*=1-0.45*crack; float pore=smoothstep(0.86,0.95,q.n(u*55)); c*=1-0.25*pore*Eskime;
if(!up){ float st=q.n(float2(u.x*5,u.y*0.4)); c*=1-0.30*Eskime*smoothstep(0.55,0.9,st); c*=1-0.35*Eskime*saturate(1-above/0.9)*open; h-=0.25*step(frac(u.y/1.2),0.012); }
else { float oil=smoothstep(0.66,0.74,q.fb(u*0.7+20)); c*=1-0.4*oil*Eskime; r-=0.25*oil*Eskime; }
h+=0.35*big+0.05*fine-0.4*crack-0.12*pore; r=0.80+0.1*fine-(up?0.18*Eskime:0);
""",
"Boya": """
float big=q.fb(u*0.5), fine=q.n(u*30); float low=open*saturate(1-above/1.4);
c*=0.86+0.24*big; c*=0.96+0.08*fine;
float fl=smoothstep(0.60,0.625,q.fb(u*0.85+11)+0.16*low-0.16*(1-Eskime)-0.10*(1-open)); 
c=lerp(c,Renk2*(0.8+0.3*fine),fl);
float st=q.n(float2(u.x*4.5,u.y*0.25)); c*=1-0.28*Eskime*smoothstep(0.5,0.95,st)*open; c*=1-0.45*Eskime*low*(0.6+0.6*big);
h+=0.22*(1-fl)+0.05*fine+0.2*big; r=0.86;
""",
"Metal": """
float big=q.fb(u*0.9), fine=q.n(u*float2(60,9));
float wv=sin(u.x*31.4); if(!up&&Oluk>0.5){ h+=1.1*wv; c*=0.80+0.2*smoothstep(-1,0.6,wv); }
c*=0.86+0.22*big; float st=q.n(float2(u.x*9,u.y*0.6));
float rust=smoothstep(0.78-0.75*Pas,0.86-0.62*Pas,0.62*q.fb(u*1.6+3)+0.38*(up?big:st));
float3 rc=lerp(float3(0.10,0.030,0.012),float3(0.27,0.095,0.030),q.n(u*14))*(0.7+0.5*big);
c=lerp(c,rc,rust); m=lerp(Metalik,0,rust); r=lerp(0.42+0.18*fine,0.86,rust);
float scr=smoothstep(0.93,0.97,fine)*(1-rust); c=lerp(c,c*1.5+0.03,scr*0.5); h+=0.18*rust*q.n(u*45);
if(!up) c*=1-0.35*saturate(1-above/0.7)*open;
""",
"Zemin": """
float big=q.fb(u*0.28)*0.72+q.n(u*0.9)*0.28, fine=q.n(u*70);
c*=0.80+0.36*big; 
if(Tas>0.5){ float2 g=u*float2(1.6,2.6); g.x+=0.5*fmod(abs(floor(g.y)),2); float2 ed=abs(frac(g)-0.5); float jw=saturate((max(ed.x,ed.y)-0.455)*26);
 float id=q.h(floor(g)); c*=0.86+0.26*id; c*=1-0.42*jw; h+=0.9*(1-jw)+0.25*id; r=0.74+0.14*fine-0.1*id; }
else { c*=0.75+0.45*fine; float pt=step(0.72,q.n(floor(u*0.33)*3.1)); c*=1-0.22*pt; float cr=1-smoothstep(0,0.012,abs(q.fb(u*0.7+9)-0.5)); c*=1-0.4*cr; h+=0.14*fine-0.5*cr; r=0.90-0.08*fine; }
c*=1-0.22*smoothstep(0.62,0.72,q.fb(u*0.6+31));
c=lerp(c,float3(0.05,0.075,0.03),0.55*smoothstep(0.68,0.80,q.fb(u*0.9+50))*Eskime);
float pud=smoothstep(0.535,0.60,big)*smoothstep(0.30,0.85,wet)*(up?1:0); soak=1-0.4*pud;
c*=1-0.35*pud; h=lerp(h,0,pud); r=lerp(r,0.05,pud);
if(Yag*open>0.02&&kd<16) h+=0.10*Yag*q.ring(u*5,T)*lerp(0.35,1,pud);
if(pud>0.5) h+=0.03*Ruz*q.n(u*9+T*1.4);
if(pud>0.01){ r=lerp(r,0.05,pud); wet*=1-pud; }
""",
"Ahsap": """
float2 v=Dik>0.5?u.yx:u; float pl=floor(v.y/0.145), ex=frac(v.y/0.145); float id=q.h(float2(pl,floor(v.x/2.4+q.h(float2(pl,3))*5)));
float gr=q.n(float2(v.x*2.2+id*31,v.y*58)), g2=q.n(float2(v.x*0.8+id*9,v.y*16));
c*=0.66+0.35*id+0.28*g2; c*=0.84+0.3*gr; float gap=1-smoothstep(0,0.05,min(ex,1-ex)); c*=1-0.72*gap;
float gl=dot(c,float3(0.3,0.6,0.1)); c=lerp(c,gl*float3(1.05,1.0,0.92)*1.15,0.55*Eskime*(0.5+0.5*g2)*open);
h+=0.35*(1-gap)+0.10*gr; r=0.72+0.15*gr;
""",
"Karton": """
float fine=q.n(u*float2(9,120)), big=q.fb(u*3); c*=0.86+0.2*big; c*=0.94+0.1*fine;
float tp=step(abs(frac(u.x+0.5)-0.5),0.028); c=lerp(c,c*1.18+float3(0.05,0.035,0.01),tp*0.7); r=lerp(0.88,0.35,tp);
c*=1-0.35*smoothstep(0.6,0.8,q.fb(u*2.2+8))*Eskime; h+=0.04*fine+0.06*big;
""",
}


class Build:
    """Bir ana malzeme: girdiler, HLSL dugumu, cikislar."""
    def __init__(self, name):
        self.mat, self.y, self.ins = fresh(name), -400, {}

    def add(self, name, cls, **p):
        self.y += 90
        e = expr(self.mat, cls, -1000, self.y, **p)
        self.ins[name] = e
        return e

    def mpc(self, name, par):
        c = unreal.load_asset(f"{MATS}/MPC_Dunya")
        self.add(name, "CollectionParameter", collection=c, parameter_name=par)

    def num(self, name, v):
        self.add(name, "ScalarParameter", parameter_name=name, default_value=v)

    def col(self, name, v):
        self.add(name, "VectorParameter", parameter_name=name, default_value=unreal.LinearColor(*v, 1))

    def roof(self):
        self.add("Cati", "TextureObjectParameter", parameter_name="Cati", texture=unreal.load_asset(f"{MATS}/T_CatiYukseklik"),
                 sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)

    def code(self, code, outs=(), kind=unreal.CustomMaterialOutputType.CMOT_FLOAT4, only=None, x=-400, y=0):
        """outs: (ad, bilesen sayisi). Ek cikislar da baglanabilir."""
        T = {1: unreal.CustomMaterialOutputType.CMOT_FLOAT1, 3: unreal.CustomMaterialOutputType.CMOT_FLOAT3, 4: unreal.CustomMaterialOutputType.CMOT_FLOAT4}
        c = expr(self.mat, "Custom", x, y, code=code, output_type=kind)
        ins = {k: v for k, v in self.ins.items() if only is None or k in only}
        L = []
        for n in ins:
            i = unreal.CustomInput()
            i.set_editor_property("input_name", n)
            L.append(i)
        c.set_editor_property("inputs", L)
        O = []
        for n, k in outs:
            o = unreal.CustomOutput()
            o.set_editor_property("output_name", n)
            o.set_editor_property("output_type", T[k])
            O.append(o)
        if O:
            c.set_editor_property("additional_outputs", O)
        for n, e in ins.items():
            if not lib.connect_material_expressions(e, "", c, n):
                unreal.log_error(f"{self.mat.get_name()}: {n} baglanamadi")
        return c

    def out(self, node, pin, prop):
        if not lib.connect_material_property(node, pin, prop):
            unreal.log_error(f"{self.mat.get_name()}: cikis {pin} baglanamadi")

    def split(self, node, rgb=MP.MP_BASE_COLOR, a=MP.MP_ROUGHNESS, y=0):
        for mask, prop in ((dict(r=True, g=True, b=True, a=False), rgb), (dict(r=False, g=False, b=False, a=True), a)):
            k = expr(self.mat, "ComponentMask", -120, y, **mask)
            y += 90
            lib.connect_material_expressions(node, "", k, "")
            self.out(k, "", prop)


def master(kind, **nums):
    b = Build("M_Ana" + kind)
    b.mat.set_editor_property("tangent_space_normal", False)
    b.add("W", "WorldPosition")
    b.add("N", "VertexNormalWS")
    b.add("L", "LocalPosition")
    t = expr(b.mat, "Transform", -1000, -700, transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
             transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    lib.connect_material_expressions(b.ins["N"], "", t, "")
    b.ins["LN"] = t
    b.add("Kam", "CameraPositionWS")
    b.add("T", "Time")
    b.roof()
    b.mpc("I", "Islaklik"); b.mpc("Yag", "Yagmur"); b.mpc("Ruz", "Ruzgar")
    b.col("Renk", (0.4, 0.4, 0.4))
    for k, v in {"Yerel": 0, "Eskime": 0.6, "Det": 1, **nums}.items():
        if k == "Renk2":
            b.col("Renk2", v)
        else:
            b.num(k, v)
    c = b.code(HEAD + BODY[kind] + TAIL, [("Metal", 1), ("Norm", 3), ("Emit", 3)])
    b.split(c)
    b.out(c, "Metal", MP.MP_METALLIC)
    b.out(c, "Norm", MP.MP_NORMAL)
    return save(b.mat)


def instance(name, parent, **p):
    mi = fresh(name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(mi, parent if not isinstance(parent, str) else unreal.load_asset(f"{MATS}/{parent}"))
    for k, v in p.items():
        if isinstance(v, str):
            lib.set_material_instance_vector_parameter_value(mi, k, unreal.LinearColor(*lin(v), 1))
        else:
            lib.set_material_instance_scalar_parameter_value(mi, k, float(v))
    lib.update_material_instance(mi)
    assets.save_asset(f"{MATS}/{name}")
    return mi


def collection():
    path = f"{MATS}/MPC_Dunya"
    mpc = unreal.load_asset(path) if assets.does_asset_exist(path) else fresh("MPC_Dunya", unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    S = []
    for n, v in {"Islaklik": 0, "Yagmur": 0, "Ruzgar": 0.2, "RuzgarFaz": 0, "Gece": 0}.items():
        s = unreal.CollectionScalarParameter()
        s.set_editor_property("parameter_name", n)
        s.set_editor_property("default_value", v)
        S.append(s)
    mpc.set_editor_property("scalar_parameters", S)
    v = unreal.CollectionVectorParameter()
    v.set_editor_property("parameter_name", "Goz")
    mpc.set_editor_property("vector_parameters", [v])
    assets.save_asset(path)


# --- Su. Tek yonlu bakista ucuz: opak, dusuk puruzluluk, Lumen yansimasi. Dalga ruzgara baglidir.
WAVES = """
struct D{ float4 w(float2 p,float2 d,float len,float amp,float t){d=normalize(d);float k=6.2832/len;float a=dot(p,d)*k+t*sqrt(9.8*k)*0.9;return float4(-d*k*amp*cos(a),amp*sin(a),0);} };
D o; float2 p=W.xy/100; float A=0.035+0.20*Ruz*Ruz; 
float4 k=o.w(p,float2(0.3,1),11,A,Faz)+o.w(p,float2(-0.5,1),6.3,A*0.55,Faz)+o.w(p,float2(1,0.6),3.7,A*0.34,Faz)+o.w(p,float2(0.8,-1),2.1,A*0.18,Faz);
"""


def water():
    b = Build("M_AnaSu")
    b.mat.set_editor_property("tangent_space_normal", False)
    b.add("W", "WorldPosition")
    b.add("Kam", "CameraPositionWS")
    b.add("T", "Time")
    b.mpc("Yag", "Yagmur"); b.mpc("Ruz", "Ruzgar"); b.mpc("Faz", "RuzgarFaz")
    b.col("Renk", lin("1C3A42")); b.col("Kopuk", (0.55, 0.60, 0.60)); b.num("Dalga", 1)
    c = b.code(NOISE + WAVES + """
float kd=distance(W,Kam)/100; float fd=saturate(1-kd/70);
float2 g=k.xy*lerp(0.25,1,saturate(1-kd/160));
float2 e=float2(0.06,0); float2 v=p*1.7+Faz*float2(0.35,0.22), v2=p*4.1-Faz*float2(0.4,0.6);
float s=(0.05+0.13*Ruz)*fd; 
g+=s*float2(q.n(v+e.xy)-q.n(v-e.xy),q.n(v+e.yx)-q.n(v-e.yx))/0.12*0.9+s*0.6*float2(q.n(v2+e.xy)-q.n(v2-e.xy),q.n(v2+e.yx)-q.n(v2-e.yx))/0.12*0.5;
if(Yag>0.02&&kd<30){ float d=0.02; g+=Yag*0.10*float2(q.ring(p*3+float2(d,0),T)-q.ring(p*3-float2(d,0),T),q.ring(p*3+float2(0,d),T)-q.ring(p*3-float2(0,d),T))*saturate(1-kd/30); }
Norm=normalize(float3(-g,1));
float shore=saturate(1-abs(p.y-5.0)/ (0.7+0.9*Ruz)); float fm=q.fb(p*2.4+Faz*0.25);
float foam=saturate(shore*3)*smoothstep(0.62,0.80,fm+0.42*shore*(0.6+0.4*sin(Faz*1.6+p.x*0.8)))+smoothstep(0.72,0.95,fm)*smoothstep(0.45,1,Ruz)*saturate(k.z*6);
foam=saturate(foam)*0.8*saturate(1-kd/90);
float3 c=Renk*(0.8+0.4*q.n(p*0.08)); c=lerp(c,Kopuk,foam);
return float4(c,lerp(0.05+0.05*Ruz+0.10*Yag+0.12*saturate(kd/250),0.7,foam));""", [("Norm", 3)], only=("W", "Kam", "T", "Yag", "Ruz", "Faz", "Renk", "Kopuk"))
    b.split(c)
    b.out(c, "Norm", MP.MP_NORMAL)
    sp = expr(b.mat, "Constant", -400, 500, r=0.35)
    b.out(sp, "", MP.MP_SPECULAR)
    w = b.code(WAVES + "return float3(0,0,k.z*100*Dalga);", kind=unreal.CustomMaterialOutputType.CMOT_FLOAT3, only=("W", "Ruz", "Faz", "Dalga"), y=700)
    b.out(w, "", MP.MP_WORLD_POSITION_OFFSET)
    save(b.mat)
    instance("M_Deniz", b.mat, Dalga=1)
    instance("M_DenizUzak", b.mat, Dalga=0)


def glass():
    b = Build("M_AnaCam")
    b.mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    b.mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    b.mat.set_editor_property("tangent_space_normal", False)
    b.mat.set_editor_property("two_sided", True)
    b.add("W", "WorldPosition"); b.add("N", "VertexNormalWS"); b.add("T", "Time"); b.add("Kam", "CameraPositionWS")
    b.mpc("I", "Islaklik"); b.mpc("Yag", "Yagmur")
    b.col("Renk", (0.05, 0.07, 0.07)); b.num("Saydam", 0.16); b.num("Damla", 1)
    c = b.code(NOISE + """
float2 u=(abs(N.x)>0.6?W.yz:W.xz)/100; float dr=0; float2 dn=0; float kd=distance(W,Kam)/100;
if(kd<14){ for(int k=0;k<2;k++){ float2 g=u*(26+22*k)+k*13; float2 i=floor(g),f=frac(g)-0.5; float a=q.h(i+k*5); float2 o=(float2(q.h(i+1.7),q.h(i+4.3))-0.5)*0.5; float R=0.08+0.26*a; float2 d=f-o; float v=saturate(1-length(d)/R)*step(1-0.75*I*Damla,a); if(v>dr){dr=v;dn=d/R;} }
 float col=floor(u.x*9); float hh=q.h(float2(col,2)); float yy=frac(u.y*0.45+T*(0.05+0.12*hh)+hh); float xx=abs(frac(u.x*9)-0.5+0.12*sin(u.y*9+hh*20)); float tr=smoothstep(0.06,0.02,xx)*smoothstep(0.55,0.0,yy)*step(0.45,hh)*Yag*Damla; dr=max(dr,tr*0.8); }
float dirt=q.fb(u*2.3); float3 t=abs(N.x)>0.6?float3(0,dn.x,dn.y):float3(dn.x,0,dn.y);
Norm=normalize(N+t*1.2*step(0.01,dr)); Op=saturate(Saydam+0.10*dirt+0.30*dr);
return float4(Renk+0.05*dirt+0.10*dr,0.04+0.10*dirt);""", [("Norm", 3), ("Op", 1)])
    b.split(c)
    b.out(c, "Norm", MP.MP_NORMAL)
    b.out(c, "Op", MP.MP_OPACITY)
    save(b.mat)
    instance("M_Cam", b.mat)


def glow():
    """Neon, ampul, far. Guc'u AKDLight yazar."""
    b = Build("M_AnaIsik")
    b.col("Renk", (1, 0.4, 0.2)); b.num("Guc", 0); b.num("Parlak", 14)
    c = b.code("float3 off=Renk*0.25+0.04; return float4(lerp(off,Renk,Guc)*0.6,0.35);", only=("Renk", "Guc"))
    b.split(c)
    e = b.code("return Renk*Guc*Parlak;", kind=unreal.CustomMaterialOutputType.CMOT_FLOAT3, only=("Renk", "Guc", "Parlak"), y=400)
    b.out(e, "", MP.MP_EMISSIVE_COLOR)
    save(b.mat)
    instance("M_Neon", b.mat, Renk="FF4A2E", Parlak=16)
    instance("M_AmpulSicak", b.mat, Renk="F2B65A", Parlak=10)
    instance("M_AmpulSoguk", b.mat, Renk="D5E0D2", Parlak=10)
    instance("M_Uyari", b.mat, Renk="FF1E12", Parlak=30)
    # Pencere: gunduz koyu cam, gece kimi evlerde isik.
    b = Build("M_AnaPencere")
    b.add("W", "WorldPosition"); b.add("O", "ObjectPositionWS"); b.mpc("G", "Gece"); b.mpc("I", "Islaklik")
    b.col("Renk", lin("F2B65A")); b.num("Yanan", 0.55); b.num("Parlak", 1.6)
    c = b.code(NOISE + "float d=q.fb(W.xz/45+W.yy/45); return float4(float3(0.020,0.026,0.030)+0.02*d,0.06+0.10*d);", only=("W",))
    b.split(c)
    e = b.code(NOISE + """float a=q.h(floor(O.xy/40)+floor(O.z/40)*3.7); float on=step(1-Yanan,a)*smoothstep(0.15+0.7*q.h(floor(O.xy/30)),1,G+0.02);
float per=0.55+0.45*sin((W.x+W.y)*0.55)*step(0.5,frac(a*7)); return Renk*lerp(0.7,1.2,frac(a*13))*per*on*Parlak;""", kind=unreal.CustomMaterialOutputType.CMOT_FLOAT3, only=("W", "O", "G", "Renk", "Yanan", "Parlak"), y=400)
    b.out(e, "", MP.MP_EMISSIVE_COLOR)
    save(b.mat)
    instance("M_Pencere", b.mat)
    instance("M_PencereSonuk", b.mat, Yanan=0.0)


# --- Yagmur parcaciklari. Damlalar kamerayla yurumez: konum, L metrelik kafeste sarilir ve dunyada sabit kalir.
WRAP = """
float3 C=Goz.xyz; float3 l=PP-C; float L=1800; float2 w=l.xy-C.xy; w=w-L*floor(w/L+0.5); float3 t=float3(C.xy+w,PP.z);
float3 s=t;
""" + ROOF


def rain():
    def base(name, code_wpo, code_op, **num):
        b = Build(name)
        m = b.mat
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
        m.set_editor_property("used_with_niagara_sprites", True)
        m.set_editor_property("two_sided", True)
        b.add("PP", "ParticlePositionWS"); b.add("Rel", "ParticleRelativeTime"); b.add("UV", "TextureCoordinate")
        col = unreal.load_asset(f"{MATS}/MPC_Dunya")
        b.add("Goz", "CollectionParameter", collection=col, parameter_name="Goz")
        b.mpc("Yag", "Yagmur"); b.mpc("G", "Gece")
        b.roof()
        for k, v in num.items():
            b.num(k, v)
        w = b.code(WRAP + code_wpo, kind=unreal.CustomMaterialOutputType.CMOT_FLOAT3, only=("PP", "Goz", "Cati"), y=300)
        b.out(w, "", MP.MP_WORLD_POSITION_OFFSET)
        o = b.code(code_op, kind=unreal.CustomMaterialOutputType.CMOT_FLOAT1, only=("UV", "Rel", "Saydam", "Yag"), y=600)
        b.out(o, "", MP.MP_OPACITY)
        c = b.code("return float4(0.72,0.78,0.82,0.3);", only=())
        b.split(c)
        e = b.code("return float3(0.20,0.24,0.27)*lerp(1,0.05,G);", kind=unreal.CustomMaterialOutputType.CMOT_FLOAT3, only=("G",), y=800)
        b.out(e, "", MP.MP_EMISSIVE_COLOR)
        save(m)
    # Cati altinda kalan damla kameranin arkasina atilir.
    base("M_YagmurDamla", "float d=distance(t,C); if(t.z/100<roof||d<45) return float3(0,0,-100000); return t-PP;",
         "float a=1-abs(UV.x*2-1); float b=sin(UV.y*3.1416); return Saydam*a*b;", Saydam=0.42)
    base("M_YagmurSicrama", "if(abs(roof*100-C.z)>900) return float3(0,0,-100000); t.z=roof*100+3; return t-PP;",
         """float2 p=UV*2-1; float r=Rel; float d=length(p*float2(1,1.6)-float2(0,0.5)); float ring=smoothstep(0.12,0.0,abs(d-0.25-0.6*r));
float s=0; for(int i=0;i<5;i++){ float a=0.5+i*0.53; float2 o=float2(cos(a),-sin(a))*(0.2+0.75*r)+float2(0,0.5+0.7*r*r); s=max(s,smoothstep(0.11,0.02,length(p-o))); }
return Saydam*saturate(ring*0.5+s)*(1-r);""", Saydam=0.55)
    # Sacaktan akan su ve buhar: haritaya konur, sarilmaz.
    for name, op, sah in (("M_SacakDamla", "float a=1-abs(UV.x*2-1); return Saydam*a*sin(UV.y*3.1416);", 0.5),
                          ("M_Buhar", "float2 p=UV*2-1; float a=saturate(1-dot(p,p)); return Saydam*a*a*sin(saturate(Rel)*3.1416);", 0.10)):
        b = Build(name)
        b.mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        b.mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
        b.mat.set_editor_property("used_with_niagara_sprites", True)
        b.add("Rel", "ParticleRelativeTime"); b.add("UV", "TextureCoordinate"); b.num("Saydam", sah)
        b.out(b.code(op, kind=unreal.CustomMaterialOutputType.CMOT_FLOAT1), "", MP.MP_OPACITY)
        b.split(b.code("return float4(0.7,0.75,0.78,0.4);", only=(), y=300))
        save(b.mat)


def lens():
    b = Build("M_MercekDamla")
    b.mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
    b.add("UV", "ScreenPosition"); b.add("T", "Time"); b.num("Guc", 0)
    uv = b.code(NOISE + """
float2 o=0; for(int k=0;k<2;k++){ float2 g=UV.xy*float2(16,9)*(0.55+0.5*k)+k*3.3; float2 i=floor(g),f=frac(g)-0.5; float a=q.h(i+k*7); float life=frac(T*0.11+a); float2 c=(float2(q.h(i+1.3+floor(T*0.11+a)),q.h(i+6.1+floor(T*0.11+a)))-0.5)*0.55; c.y+=0.25*life*life;
float R=0.05+0.13*q.h(i+2.9); float2 d=f-c; float v=saturate(1-length(d)/R)*step(1-0.55*Guc,a)*smoothstep(0,0.05,life)*smoothstep(1,0.7,life); o-=d*v*0.35; }
return UV.xy+o;""", kind=unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    s = expr(b.mat, "SceneTexture", -100, 0, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    if not lib.connect_material_expressions(uv, "", s, "UVs"):
        unreal.log_error("M_MercekDamla: UVs baglanamadi")
    k = expr(b.mat, "ComponentMask", 150, 0, r=True, g=True, b=True, a=False)
    lib.connect_material_expressions(s, "Color", k, "")
    b.out(k, "", MP.MP_EMISSIVE_COLOR)
    save(b.mat)


def main():
    collection()
    roof_texture()
    beton, boya = master("Beton"), master("Boya", Renk2=lin("9A9284"))
    metal = master("Metal", Pas=0.25, Metalik=0.0, Oluk=0)
    zemin, ahsap, karton = master("Zemin", Tas=1), master("Ahsap", Dik=0), master("Karton")
    instance("M_AnaPas", metal, Renk="6B3A26", Pas=0.95)
    instance("M_AnaAsfalt", zemin, Renk="3E4042", Tas=0)
    instance("M_Tas", zemin, Renk="6E7476"); instance("M_TasAcik", zemin, Renk="8A8F8C"); instance("M_Asfalt", zemin, Renk="45484A", Tas=0)
    instance("M_Beton", beton, Renk="7C7B76"); instance("M_BetonIslak", beton, Renk="5E6260", Eskime=1); instance("M_Kaldirim", beton, Renk="8F9290", Eskime=0.8)
    instance("M_Siva", boya, Renk="B9AE98"); instance("M_SivaKoyu", boya, Renk="8C8474"); instance("M_SivaYesil", boya, Renk="7F9184", Eskime=0.8); instance("M_SivaKirmizi", boya, Renk="9A5F4C", Eskime=0.8)
    instance("M_IcDuvar", boya, Renk="B4AA94", Eskime=0.25)
    instance("M_Arduvaz", metal, Renk="56656E", Oluk=1, Pas=0.22); instance("M_Pas", metal, Renk="6E4A38", Oluk=1, Pas=0.38)
    instance("M_MetalKoyu", metal, Renk="3A4246", Pas=0.2); instance("M_MetalGalvaniz", metal, Renk="8E979A", Metalik=0.9, Pas=0.12)
    instance("M_MetalSari", metal, Renk="B8862E", Pas=0.3); instance("M_MetalYesil", metal, Renk="2F5A4C", Pas=0.3); instance("M_MetalKirmizi", metal, Renk="8E3A2C", Pas=0.35); instance("M_MetalMavi", metal, Renk="2E5570", Pas=0.35)
    instance("M_VincBoya", metal, Renk="A8522E", Pas=0.3)
    instance("M_Lastik", beton, Renk="1C1D1E", Eskime=0.2)
    instance("M_Ahsap", ahsap, Renk="6B5238"); instance("M_AhsapGri", ahsap, Renk="6E6658", Eskime=1); instance("M_Kapi", ahsap, Renk="4A3426", Dik=1, Yerel=1, Eskime=0.3)
    instance("M_Koli", ahsap, Renk="8F6E45", Yerel=1, Eskime=0.4); instance("M_Karton", karton, Renk="9A7650", Yerel=1)
    instance("M_Petrol", boya, Renk="1E6F6A", Eskime=0.3)
    water(); glass(); glow(); rain(); lens()
    m = unreal.load_asset("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst")
    unreal.log(f"BULUT {[str(n) for n in lib.get_scalar_parameter_names(m)]}")
    unreal.log("MALZEME BITTI")


if __name__ == "__main__":
    main()
