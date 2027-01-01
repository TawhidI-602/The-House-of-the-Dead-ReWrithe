# ReWrithe (MIT): writes mods/maps/example-scene/models/room.gltf, the example scripted scene's scenery (docs/modding/scenes.md):
# a floor and four pillars as plain colored boxes, no pictures, no game data. Run: py -I tools/make_example_scene.py
import base64, json, struct, sys, pathlib

def box(x0, y0, z0, x1, y1, z1):
    c = [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0), (x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]
    faces = [(0, 1, 2, 3), (5, 4, 7, 6), (4, 0, 3, 7), (1, 5, 6, 2), (3, 2, 6, 7), (4, 5, 1, 0)]
    pos, idx = [], []
    for f in faces:
        b = len(pos)
        pos += [c[i] for i in f]
        idx += [b, b + 1, b + 2, b, b + 2, b + 3]
    return pos, idx

parts = [("floor", box(-60, -2, -60, 60, 0, 60), [0.35, 0.33, 0.30, 1])]
for i, (x, z) in enumerate([(-30, -30), (30, -30), (-30, 30), (30, 30)]):
    parts.append(("pillar%d" % i, box(x - 4, 0, z - 4, x + 4, 40, z + 4), [0.55, 0.52, 0.48, 1]))
blob = b""
g = {"asset": {"version": "2.0", "generator": "ReWrithe tools/make_example_scene.py"}, "scene": 0, "scenes": [{"nodes": []}],
     "nodes": [], "meshes": [], "materials": [], "accessors": [], "bufferViews": [], "buffers": []}
for name, (pos, idx), color in parts:
    pb = b"".join(struct.pack("<3f", *p) for p in pos)
    ib = b"".join(struct.pack("<H", i) for i in idx)
    for data, target in ((pb, 34962), (ib, 34963)):
        g["bufferViews"].append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), "target": target})
        blob += data + b"\0" * ((4 - len(data) % 4) % 4)
    n = len(g["bufferViews"])
    g["accessors"].append({"bufferView": n - 2, "componentType": 5126, "count": len(pos), "type": "VEC3",
                           "min": [min(p[k] for p in pos) for k in range(3)], "max": [max(p[k] for p in pos) for k in range(3)]})
    g["accessors"].append({"bufferView": n - 1, "componentType": 5123, "count": len(idx), "type": "SCALAR"})
    g["materials"].append({"name": name, "pbrMetallicRoughness": {"baseColorFactor": color}})
    m = len(g["meshes"])
    g["meshes"].append({"name": name, "primitives": [{"attributes": {"POSITION": len(g["accessors"]) - 2}, "indices": len(g["accessors"]) - 1, "material": m}]})
    g["nodes"].append({"name": name, "mesh": m})
    g["scenes"][0]["nodes"].append(len(g["nodes"]) - 1)
g["buffers"].append({"byteLength": len(blob), "uri": "data:application/octet-stream;base64," + base64.b64encode(blob).decode()})
out = pathlib.Path(__file__).resolve().parent.parent / "mods" / "maps" / "example-scene" / "models" / "room.gltf"
out.write_text(json.dumps(g, indent=1))
print("wrote", out)
