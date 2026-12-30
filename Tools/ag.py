"""Model betiklerinin ortak ag (mesh) sinifi. Olcu santimetre. Unreal varligi ve ayni agin .glb dosyasini yazar."""
import json
import math
import os
import struct
import unreal

DEST = "/Game/Models"
SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "BlenderSources")


class Mesh:
    def __init__(self):
        self.v, self.n, self.t = [], [], []

    def tri(self, a, b, c, na, nb, nc):
        cross = lambda p, q: (p[1]*q[2]-p[2]*q[1], p[2]*q[0]-p[0]*q[2], p[0]*q[1]-p[1]*q[0])
        sub = lambda p, q: (p[0]-q[0], p[1]-q[1], p[2]-q[2])
        g = cross(sub(c, a), sub(b, a))
        m = [na[i] + nb[i] + nc[i] for i in range(3)]
        if sum(x*x for x in g) < 1e-9:
            return
        if sum(g[i] * m[i] for i in range(3)) < 0:
            b, c, nb, nc = c, b, nc, nb
        i = len(self.v)
        self.v += [a, b, c]
        self.n += [na, nb, nc]
        self.t.append((i, i + 1, i + 2))

    def box(self, x0, x1, y0, y1, z0, z1, rot=0.0, at=(0, 0, 0)):
        """rot: X ekseninde derece, at: kaydirma."""
        c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
        R = lambda p: (p[0], p[1]*c - p[2]*s, p[1]*s + p[2]*c)
        T = lambda p: tuple(R(p)[i] + at[i] for i in range(3))
        for ax in range(3):
            lo, hi = ((x0, x1), (y0, y1), (z0, z1))[ax]
            u, w = [((x0, x1), (y0, y1), (z0, z1))[k] for k in range(3) if k != ax]
            for val, sg in ((lo, -1), (hi, 1)):
                q = []
                for a, b in ((u[0], w[0]), (u[1], w[0]), (u[1], w[1]), (u[0], w[1])):
                    p = [a, b]
                    p.insert(ax, val)
                    q.append(T(tuple(p)))
                nn = [0, 0, 0]
                nn[ax] = sg
                nn = R(tuple(nn))
                self.tri(q[0], q[1], q[2], nn, nn, nn)
                self.tri(q[0], q[2], q[3], nn, nn, nn)
        return self

    def lathe(self, profile, center=(0, 0), sx=1.0, sy=1.0, seg=28, tilt=0.0, a0=0.0, a1=360.0):
        """profile: (yaricap, z) listesi. sx, sy elips; tilt one dogru egim (cm/cm)."""
        def P(r, z, a):
            y = math.sin(a) * r * sy
            return (center[0] + math.cos(a) * r * sx, center[1] + y, z - y * tilt)
        def N(k, a):
            r0, z0 = profile[max(k - 1, 0)]
            r1, z1 = profile[min(k + 1, len(profile) - 1)]
            dr, dz = r1 - r0, z1 - z0
            L = math.hypot(dr, dz) or 1
            nr, nz = dz / L, -dr / L
            return (math.cos(a) * nr / sx, math.sin(a) * nr / sy, nz)
        for j in range(seg):
            a, b = (math.radians(a0 + (a1 - a0) * k / seg) for k in (j, j + 1))
            for k in range(len(profile) - 1):
                (r0, z0), (r1, z1) = profile[k], profile[k + 1]
                p = [P(r0, z0, a), P(r0, z0, b), P(r1, z1, b), P(r1, z1, a)]
                n = [N(k, a), N(k, b), N(k + 1, b), N(k + 1, a)]
                self.tri(p[0], p[1], p[2], n[0], n[1], n[2])
                self.tri(p[0], p[2], p[3], n[0], n[2], n[3])
        return self

    def up(self, dz):
        self.v = [(x, y, z + dz) for x, y, z in self.v]
        return self

    def save(self, name):
        S = unreal.GeometryScriptSimpleMeshBuffers()
        S.set_editor_property("vertices", [unreal.Vector(*p) for p in self.v])
        S.set_editor_property("normals", [unreal.Vector(*p) for p in self.n])
        S.set_editor_property("uv0", [unreal.Vector2D((p[0] + p[1]) / 100, p[2] / 100) for p in self.v])
        S.set_editor_property("triangles", [unreal.IntVector(*t) for t in self.t])
        dm = unreal.DynamicMesh()
        unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dm, S, 0)
        path = f"{DEST}/{name}"
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)
        o = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        o.set_editor_property("enable_recompute_normals", False)
        o.set_editor_property("enable_recompute_tangents", True)
        o.set_editor_property("enable_collision", True)
        o.set_editor_property("collision_mode", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dm, path, o)
        unreal.EditorAssetLibrary.save_asset(path)
        self.glb(name)
        b = unreal.load_asset(path).get_bounds()
        unreal.log(f"MODEL {name}: {len(self.t)} ucgen, yari boy {b.box_extent.x:.0f} x {b.box_extent.y:.0f} x {b.box_extent.z:.0f}")

    def glb(self, name):
        """glTF: metre, Y yukari. Eksen degisimi (x, z, y) el yonunu de cevirir, ucgen sirasi ayni kalir."""
        pos = [(p[0]/100, p[2]/100, p[1]/100) for p in self.v]
        def unit(n):
            L = math.sqrt(sum(c*c for c in n)) or 1
            return (n[0]/L, n[2]/L, n[1]/L)
        a = b"".join(struct.pack("<3f", *p) for p in pos)
        b = b"".join(struct.pack("<3f", *unit(n)) for n in self.n)
        c = b"".join(struct.pack("<3I", *t) for t in self.t)
        lo = [min(p[i] for p in pos) for i in range(3)]
        hi = [max(p[i] for p in pos) for i in range(3)]
        doc = {"asset": {"version": "2.0", "generator": "KiyiDefteri model_uret"}, "scene": 0, "scenes": [{"nodes": [0]}],
               "nodes": [{"mesh": 0, "name": name}],
               "meshes": [{"name": name, "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1}, "indices": 2}]}],
               "buffers": [{"byteLength": len(a) + len(b) + len(c)}],
               "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": len(a), "target": 34962},
                               {"buffer": 0, "byteOffset": len(a), "byteLength": len(b), "target": 34962},
                               {"buffer": 0, "byteOffset": len(a) + len(b), "byteLength": len(c), "target": 34963}],
               "accessors": [{"bufferView": 0, "componentType": 5126, "count": len(pos), "type": "VEC3", "min": lo, "max": hi},
                             {"bufferView": 1, "componentType": 5126, "count": len(pos), "type": "VEC3"},
                             {"bufferView": 2, "componentType": 5125, "count": len(self.t) * 3, "type": "SCALAR"}]}
        j = json.dumps(doc).encode()
        j += b" " * (-len(j) % 4)
        body = a + b + c
        with open(os.path.join(SRC, name + ".glb"), "wb") as f:
            f.write(struct.pack("<4sII", b"glTF", 2, 28 + len(j) + len(body)))
            f.write(struct.pack("<I4s", len(j), b"JSON") + j + struct.pack("<I4s", len(body), b"BIN\0") + body)
