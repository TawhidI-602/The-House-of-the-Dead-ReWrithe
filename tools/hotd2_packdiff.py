"""Compares two built HOTD2 add-on packs member by member: the reference one and the importer's (hotd2_check pack).

    python -I tools/hotd2_packdiff.py <reference pack root> <built pack root> [--allow FILE] [--report FILE]
    python -I tools/hotd2_packdiff.py --selftest

Exit 1 on any difference that no line of the allow list covers. A line is "KIND<tab>PATH-GLOB<tab>DETAIL-GLOB<tab>why";
the reason is required. Files that are byte equal are equal; others are compared by what the game reads: ini sections and
keys (comments and the order of a section's keys left out), decoded picture pixels, WAV samples, and GLB nodes, triangles (in any order), materials,
pictures and clips (a clip by its family and place, not the writer's motion number). Numbers within 1e-4 are equal (float rounding between writers). Needs numpy and Pillow. No game data
is in this file.
"""
import argparse
import collections
import fnmatch
import hashlib
import io
import json
import re
import struct
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np
from PIL import Image

TOL = 1e-4
SKIP = {"build.log"}


# ---------------------------------------------------------------- ini
def ini_sections(text):
    """[(id, [(key, value)])]: a repeated header ([character], ...) is told apart by its "; HOTD2 x" line or name."""
    sections, head, keys, note = [], "", [], ""

    def close():
        if head or keys:
            get = dict(keys)
            name = note or next((get[k] for k in ("id", "replaces", "name", "file") if k in get), "")
            if "models" in get:
                name += " " + get["models"]
            sections.append((f"[{head}] {name}".strip(), keys))

    for line in text.replace("\r", "").split("\n"):
        line = line.strip()
        if line.startswith("[") and line.endswith("]"):
            close()
            head, keys, note = line[1:-1], [], ""
        elif line.startswith(";"):
            if not keys and line.startswith("; HOTD2 ") and len(line.split()) == 3:
                note = line.split()[2]
        elif "=" in line:
            k, v = line.split("=", 1)
            keys.append((k.strip(), re.sub(r"(?<![\w.])-0(?![\w.])", "0", v.strip())))
    close()
    return sections


def cmp_ini(a, b):
    A, B = ini_sections(a.decode("utf-8", "replace")), ini_sections(b.decode("utf-8", "replace"))

    def numbered(s):
        seen, out = collections.Counter(), []
        for name, keys in s:
            seen[name] += 1
            out.append((name if seen[name] == 1 else f"{name} #{seen[name]}", keys))
        return out

    A, B = numbered(A), numbered(B)
    da, db = dict(A), dict(B)
    for name in da:
        if name not in db:
            yield "ini-section-missing", name
    for name in db:
        if name not in da:
            yield "ini-section-extra", name
    both = [n for n in da if n in db]
    if both != [n for n in db if n in da]:
        yield "ini-section-order", "sections in another order"
    for name in both:
        ka, kb = collections.defaultdict(list), collections.defaultdict(list)
        for k, v in da[name]:
            ka[k].append(v)
        for k, v in db[name]:
            kb[k].append(v)
        for k in sorted(set(ka) | set(kb)):
            if ka.get(k) != kb.get(k):
                show = lambda v: "(none)" if v is None else " | ".join(v)
                yield "ini-key", f"{name} {k}: {show(ka.get(k))} -> {show(kb.get(k))}"


# ---------------------------------------------------------------- pictures and sounds
def pixels(data):
    return np.asarray(Image.open(io.BytesIO(data)).convert("RGBA"))


def cmp_png(a, b):
    A, B = pixels(a), pixels(b)
    if A.shape != B.shape:
        yield "png-size", f"{A.shape[1]}x{A.shape[0]} -> {B.shape[1]}x{B.shape[0]}"
        return
    d = np.abs(A.astype(int) - B.astype(int)).max(axis=2)
    # a clear pixel's color is never seen
    d[(A[..., 3] == 0) & (B[..., 3] == 0)] = 0
    if d.any():
        yield "png-pixels", f"{int((d > 0).sum())} of {d.size} pixels differ, largest step {int(d.max())}"


def cmp_wav(a, b):
    def read(data):
        with wave.open(io.BytesIO(data)) as w:
            return (w.getnchannels(), w.getsampwidth(), w.getframerate()), w.getnframes(), w.readframes(w.getnframes())

    A, B = read(a), read(b)
    if A[0] != B[0]:
        yield "wav-format", f"{A[0]} -> {B[0]}"
    elif A[1] != B[1]:
        yield "wav-length", f"{A[1]} -> {B[1]} frames"
    elif A[2] != B[2]:
        yield "wav-samples", "same length, other samples"


# ---------------------------------------------------------------- GLB
# the writer's own numbering of models and motions in "extras": the game reads none of it (src/assets/model_import.cpp)
NOTES = {"hotd2_model", "hotd2_slot", "hotd2_motion_id"}


def plain(v):
    """the same JSON value written by either writer: 1 and 1.0 alike"""
    if isinstance(v, dict):
        return {k: plain(x) for k, x in v.items() if k not in NOTES}
    if isinstance(v, list):
        return [plain(x) for x in v]
    return round(float(v), 3) if isinstance(v, (int, float)) and not isinstance(v, bool) else v


class Glb:
    KINDS = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
    WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}

    def __init__(self, data):
        n = struct.unpack_from("<I", data, 12)[0]
        self.j = json.loads(data[20:20 + n])
        self.bin = data[28 + n:]

    def view(self, v):
        bv = self.j["bufferViews"][v]
        return self.bin[bv.get("byteOffset", 0):bv.get("byteOffset", 0) + bv["byteLength"]]

    def array(self, i):
        a = self.j["accessors"][i]
        bv = self.j["bufferViews"][a["bufferView"]]
        t, w = np.dtype(self.KINDS[a["componentType"]]), self.WIDTH[a["type"]]
        step = bv.get("byteStride", t.itemsize * w)
        start = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        raw = np.frombuffer(self.bin, np.uint8, step * (a["count"] - 1) + t.itemsize * w, start)
        rows = np.stack([raw[k * step:k * step + t.itemsize * w] for k in range(a["count"])]) if step != t.itemsize * w \
            else raw.reshape(a["count"], -1)
        out = np.frombuffer(rows.tobytes(), t).reshape(a["count"], w).astype(float)
        if a.get("normalized"):
            out /= float(np.iinfo(t).max)
        return out

    def picture(self, texture, texels=True):
        img = self.j["images"][self.j["textures"][texture]["source"]]
        data = self.view(img["bufferView"])
        p = pixels(data).copy()
        p[p[..., 3] == 0] = 0
        # the classes in the alpha (252..254) count only for a material tagged "texels" (renderer.cpp charPackAt); other
        # tagged materials never read them
        if not texels:
            p[..., 3] = np.where(p[..., 3] >= 250, 255, p[..., 3])
        return hashlib.sha1(repr(p.shape).encode() + p.tobytes()).hexdigest()[:12]

    def pictures(self):
        return [pixels(self.view(img["bufferView"])) for img in self.j.get("images", [])]

    def material(self, i):
        if i is None:
            return "none"
        m = dict(self.j["materials"][i])
        m.pop("name", None)
        # never read: every triangle of a mod is drawn two-sided (src/assets/mods.cpp, kDoubleSided on each vertex)
        m.pop("doubleSided", None)
        pbr = dict(m.get("pbrMetallicRoughness", {}))
        if "baseColorTexture" in pbr:
            tag = m.get("extras", {}).get("creator")
            pbr["baseColorTexture"] = self.picture(pbr["baseColorTexture"]["index"], tag in (None, "texels"))
        if "baseColorFactor" in pbr:
            pbr["baseColorFactor"] = [round(x, 3) for x in pbr["baseColorFactor"]]
        m["pbrMetallicRoughness"] = pbr
        return json.dumps(plain(m), sort_keys=True)

    def drawn(self):
        """the node numbers the game walks (model_import.cpp): the default scene's roots and all below them, without a
        scene every node no other node holds; a skin's joints too. Any other node is never read."""
        nodes, scenes = self.j.get("nodes", []), self.j.get("scenes")
        if scenes:
            todo = list(scenes[max(0, self.j.get("scene", 0))].get("nodes", []))
        else:
            held = {c for n in nodes for c in n.get("children", [])}
            todo = [i for i in range(len(nodes)) if i not in held]
        todo += [k for s in self.j.get("skins", []) for k in s.get("joints", [])]
        seen = set()
        while todo:
            i = todo.pop()
            if i not in seen:
                seen.add(i)
                todo += nodes[i].get("children", [])
        return sorted(seen)

    def node_name(self, i):
        return self.j["nodes"][i].get("name", str(i))

    def nodes(self):
        parent = {c: i for i, n in enumerate(self.j.get("nodes", [])) for c in n.get("children", [])}
        out = {}
        for i in self.drawn():
            n = self.j["nodes"][i]
            t = n.get("translation", [0, 0, 0]) + n.get("rotation", [0, 0, 0, 1]) + n.get("scale", [1, 1, 1])
            out[n.get("name", str(i))] = (self.node_name(parent[i]) if i in parent else "", "mesh" in n, np.array(t, float),
                                          json.dumps(plain(n.get("extras")) or None, sort_keys=True))
        return out

    def triangles(self):
        """{(mesh name, material): sorted rows of 3 corners (position, normal, uv, joint by node name, weight)}"""
        out = collections.defaultdict(list)
        for ni in self.drawn():
            node = self.j["nodes"][ni]
            if "mesh" not in node:
                continue
            joints = self.j["skins"][node["skin"]]["joints"] if "skin" in node else []
            order = sorted(self.node_name(k) for k in joints)
            remap = np.array([order.index(self.node_name(k)) for k in joints] or [0], float)
            for prim in self.j["meshes"][node["mesh"]]["primitives"]:
                at = prim["attributes"]
                cols = [self.array(at["POSITION"])]
                n = len(cols[0])
                cols.append(self.array(at["NORMAL"]) if "NORMAL" in at else np.zeros((n, 3)))
                cols.append(self.array(at["TEXCOORD_0"]) if "TEXCOORD_0" in at else np.zeros((n, 2)))
                if "JOINTS_0" in at:
                    j, w = self.array(at["JOINTS_0"]).astype(int), self.array(at["WEIGHTS_0"])
                    j = np.where(w > 0, remap[j], 0)
                    cols += [j * 1.0, w]
                else:
                    cols += [np.zeros((n, 4)), np.zeros((n, 4))]
                verts = np.hstack(cols)
                idx = self.array(prim["indices"]).astype(int).ravel() if "indices" in prim else np.arange(n)
                tri = verts[idx].reshape(-1, 3, verts.shape[1])
                out[(node.get("name", ""), self.material(prim.get("material")))].append(tri)
        return {k: np.concatenate(v) for k, v in out.items()}

    def clips(self):
        out = {}
        for k, a in enumerate(self.j.get("animations", [])):
            ch = {}
            for c in a["channels"]:
                s = a["samplers"][c["sampler"]]
                ch[(self.node_name(c["target"]["node"]), c["target"]["path"])] = (self.array(s["input"]),
                                                                                 self.array(s["output"]))
            # the "_m123" after a clip's family and place is the writer's own motion number: the game goes by the rest
            out[re.sub(r"_m\d+$", "", a.get("name", str(k)))] = (ch, json.dumps(plain(a.get("extras")), sort_keys=True))
        return out


def same_triangles(a, b):
    """True when every triangle of a has its own equal (within TOL, corners turned) in b."""
    if len(a) != len(b):
        return False

    def key(t):
        # corners start at the smallest one; then the triangles in order of their rounded numbers
        r = np.round(t, 2)
        rows = []
        for i in range(len(t)):
            s = min(range(3), key=lambda s: tuple(r[i, s]))
            rows.append(np.roll(t[i], -s, axis=0))
        rows = np.array(rows)
        q = np.round(rows, 2).reshape(len(t), -1)
        return rows[np.lexsort(q.T[::-1])]

    A, B = key(a), key(b)
    if np.abs(A - B).max(initial=0) <= TOL:
        return True
    # rounding can sort two near-equal ones differently: match them one by one, looking only near each one's middle
    mid_a, mid_b = A[..., 0].sum(axis=1), B[..., 0].sum(axis=1)
    order = np.argsort(mid_b)
    mid_b, B = mid_b[order], B[order]
    turned = np.stack([np.roll(B, s, axis=1) for s in range(3)], axis=1)   # (n, 3 turns, 3 corners, numbers)
    free = np.ones(len(B), bool)
    for t, m in zip(A, mid_a):
        lo, hi = np.searchsorted(mid_b, [m - 4 * TOL, m + 4 * TOL])
        near = lo + np.nonzero(free[lo:hi])[0]
        if not len(near):
            return False
        d = np.abs(turned[near] - t).max(axis=(2, 3)).min(axis=1)
        if d.min() > TOL:
            return False
        free[near[np.argmin(d)]] = False
    return True


def farthest(a, b, reach=0.05):
    """how far the worst triangle of a is from its nearest one of b (all numbers, corners turned); inf: none within reach"""
    if len(a) != len(b):
        return float("inf")
    mid_b = b[..., 0].sum(axis=1)
    order = np.argsort(mid_b)
    mid_b, b = mid_b[order], b[order]
    turned = np.stack([np.roll(b, s, axis=1) for s in range(3)], axis=1)
    worst = 0.0
    for t in a:
        m = t[:, 0].sum()
        lo, hi = np.searchsorted(mid_b, [m - 3 * reach, m + 3 * reach])
        d = np.abs(turned[lo:hi] - t).max(axis=(2, 3)).min(axis=1) if hi > lo else np.array([np.inf])
        worst = max(worst, float(d.min()))
    return worst if worst <= reach else float("inf")


def nearest(A, B):
    """how far the reference's pictures are from the built ones: for each, the closest of its size"""
    pb = B.pictures()
    worst_mean, worst_max, none = 0.0, 0, 0
    for p in A.pictures():
        best = None
        for q in pb:
            if q.shape == p.shape:
                d = np.abs(p.astype(int) - q.astype(int))
                d[(p[..., 3] == 0) & (q[..., 3] == 0)] = 0
                if best is None or d.mean() < best[0]:
                    best = (float(d.mean()), int(d.max()))
        if best is None:
            none += 1
        else:
            worst_mean, worst_max = max(worst_mean, best[0]), max(worst_max, best[1])
    return f"pictures: worst mean {worst_mean:.2f}, step {worst_max}, {none} of another size"


def cmp_glb(a, b):
    A, B = Glb(a), Glb(b)
    na, nb = A.nodes(), B.nodes()
    if set(na) != set(nb):
        yield "glb-nodes", f"only reference: {sorted(set(na) - set(nb))[:8]}; only built: {sorted(set(nb) - set(na))[:8]}"
    moved = []
    for name in sorted(set(na) & set(nb)):
        x, y = na[name], nb[name]
        if x[0] != y[0] or x[1] != y[1] or x[3] != y[3] or np.abs(x[2] - y[2]).max() > TOL:
            moved.append((name, float(np.abs(x[2] - y[2]).max())))
    if moved:
        yield "glb-node-place", f"{len(moved)} nodes, e.g. {moved[0][0]} by {moved[0][1]:.4g}"
    ta, tb = A.triangles(), B.triangles()
    one_a, one_b = {k[0] for k in ta}, {k[0] for k in tb}
    if len(one_a) == 1 and len(one_b) == 1 and one_a != one_b:
        ta = {("", k[1]): v for k, v in ta.items()}
        tb = {("", k[1]): v for k, v in tb.items()}
    meshes = sorted({k[0] for k in ta} | {k[0] for k in tb})
    for mesh in meshes:
        ma = {k[1]: v for k, v in ta.items() if k[0] == mesh}
        mb = {k[1]: v for k, v in tb.items() if k[0] == mesh}
        ca, cb = sum(map(len, ma.values())), sum(map(len, mb.values()))
        if ca != cb:
            yield "glb-triangle-count", f"mesh {mesh}: {ca} -> {cb}"
            continue
        xa = np.concatenate(list(ma.values()))
        xb = np.concatenate(list(mb.values()))
        for what, cols in (("position", slice(0, 3)), ("normal", slice(3, 6)), ("uv", slice(6, 8)), ("skin", slice(8, 16))):
            pa, pb = xa[..., cols], xb[..., cols]
            if what != "position":   # (told apart by position, so the other attribute is matched with its corner)
                pa, pb = xa[..., np.r_[0:3, cols]], xb[..., np.r_[0:3, cols]]
            if not same_triangles(pa, pb):
                both = np.sort(xa[..., cols].reshape(-1, xa[..., cols].shape[-1]), axis=0) - \
                    np.sort(xb[..., cols].reshape(-1, xb[..., cols].shape[-1]), axis=0)
                yield f"glb-{what}", f"mesh {mesh}: differs (sorted columns, largest step {np.abs(both).max():.4g})"
                if what == "position":
                    break
        if set(ma) != set(mb):
            yield "glb-material", f"mesh {mesh}: {len(set(ma) - set(mb))} materials or pictures of the reference not built; {nearest(A, B)}"
        elif any(not same_triangles(ma[k], mb[k]) for k in ma):
            far = max(farthest(ma[k], mb[k]) for k in ma)
            yield "glb-material-use", f"mesh {mesh}: triangles under other materials (farthest {far:.4f})"
    ca, cb = A.clips(), B.clips()
    if set(ca) != set(cb):
        yield "glb-clips", f"only reference: {sorted(set(ca) - set(cb))[:6]}; only built: {sorted(set(cb) - set(ca))[:6]}"
    bad = []
    for name in sorted(set(ca) & set(cb)):
        (x, ex), (y, ey) = ca[name], cb[name]
        ok = ex == ey and set(x) == set(y)
        for key in x if ok else []:
            for i in range(2):
                u, v = x[key][i], y[key][i]
                if u.shape != v.shape:
                    ok = False
                    break
                d = np.abs(u - v).max(axis=1)
                if i == 1 and key[1] == "rotation":
                    d = np.minimum(d, np.abs(u + v).max(axis=1))
                ok = ok and d.max(initial=0) <= 2e-3 if key[1] == "rotation" else ok and d.max(initial=0) <= TOL
        if not ok:
            bad.append(name)
    if bad:
        yield "glb-clip-data", f"{len(bad)} clips, e.g. {bad[0]}"
    if plain(A.j.get("extras")) != plain(B.j.get("extras")):   # (asset.extras: the writer's own notes, never read)
        yield "glb-extras", "other file extras"


# ---------------------------------------------------------------- the packs
def compare(ref, built):
    ref, built = Path(ref), Path(built)
    a = {p.relative_to(ref).as_posix(): p for p in ref.rglob("*") if p.is_file() and p.name not in SKIP}
    b = {p.relative_to(built).as_posix(): p for p in built.rglob("*") if p.is_file() and p.name not in SKIP}
    if not a or not b:
        raise SystemExit("an empty pack folder")
    found, equal = [], 0
    for name in sorted(set(a) | set(b)):
        if name not in b:
            found.append(("missing", name, "only in the reference pack"))
        elif name not in a:
            found.append(("extra", name, "only in the built pack"))
        else:
            x, y = a[name].read_bytes(), b[name].read_bytes()
            if x == y:
                equal += 1
                continue
            how = {".ini": cmp_ini, ".png": cmp_png, ".wav": cmp_wav, ".glb": cmp_glb}.get(Path(name).suffix.lower())
            if how:
                diffs = list(how(x, y))
                found += [(k, name, d) for k, d in diffs]
                equal += not diffs
            else:
                found.append(("bytes", name, f"{len(x)} -> {len(y)} bytes"))
    return found, equal, len(set(a) | set(b))


def read_allow(path):
    rules = []
    for n, line in enumerate(Path(path).read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        cells = line.split("\t")
        if len(cells) != 4 or not cells[3].strip():
            raise SystemExit(f"{path}:{n}: needs KIND, PATH, DETAIL and a reason, tab separated")
        rules.append(cells)
    return rules


def check(ref, built, allow=None, report=None, quiet=False):
    found, equal, total = compare(ref, built)
    rules = read_allow(allow) if allow else []
    used = [0] * len(rules)
    lines, open_ = [], 0
    for kind, path, detail in found:
        why = None
        for i, (k, p, d, reason) in enumerate(rules):
            if fnmatch.fnmatchcase(kind, k) and fnmatch.fnmatchcase(path, p) and fnmatch.fnmatchcase(detail, d):
                used[i] += 1
                why = reason
                break
        open_ += why is None
        lines.append(f"{'allowed' if why else 'DIFF'}\t{kind}\t{path}\t{detail}" + (f"\t{why}" if why else ""))
    lines.append(f"# {total} files, {equal} equal; {len(found)} differences, {open_} not allowed")
    lines += [f"# unused allow line: {rules[i][0]} {rules[i][1]} {rules[i][2]}" for i in range(len(rules)) if not used[i]]
    if report:
        Path(report).write_text("\n".join(lines) + "\n", encoding="utf-8")
    if not quiet:
        kinds = collections.Counter((line.split("\t")[0], line.split("\t")[1]) for line in lines if not line.startswith("#"))
        for (state, kind), n in sorted(kinds.items()):
            print(f"{state:7} {kind:22} {n}")
        print("\n".join(line for line in lines if line.startswith("#")))
    return 1 if open_ else 0


# ---------------------------------------------------------------- self test (made-up files)
def tiny_glb(x=0.0, color=(255, 0, 0, 255), tag=None, more=None, other=None, extras=None):
    png = io.BytesIO()
    Image.new("RGBA", (2, 2), color).save(png, "PNG")
    png = png.getvalue()
    pos = struct.pack("<9f", x, 0, 0, 1, 0, 0, 0, 1, 0)
    blob = pos + png
    j = {"asset": {"version": "2.0"}, "nodes": [{"name": "n", "mesh": 0}],
         "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "material": 0}]}],
         "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3"}],
         "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": len(pos)},
                         {"buffer": 0, "byteOffset": len(pos), "byteLength": len(png)}],
         "materials": [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}},
                        **({"extras": {"creator": tag}} if tag else {}), **(more or {})}],
         "textures": [{"source": 0}], "images": [{"bufferView": 1, "mimeType": "image/png"}],
         "buffers": [{"byteLength": len(blob)}]}
    if other:   # a second node, in the scene ("drawn") or left out of it ("orphan")
        j["nodes"].append({"name": "o", "mesh": 0})
        j["scenes"], j["scene"] = [{"nodes": [0, 1] if other == "drawn" else [0]}], 0
    if extras is not None:
        j["nodes"][0]["extras"] = extras
    text = json.dumps(j).encode()
    text += b" " * (-len(text) % 4)
    blob += b"\0" * (-len(blob) % 4)
    return struct.pack("<III", 0x46546C67, 2, 28 + len(text) + len(blob)) + struct.pack("<II", len(text), 0x4E4F534A) + \
        text + struct.pack("<II", len(blob), 0x004E4942) + blob


def selftest():
    ini = "[pack]\nname = a\n[character]\n; HOTD2 x\nname = X\nrig = r\n"
    base = {"m/mod.ini": ini.encode(), "m/a.glb": tiny_glb(), "m/b.bin": b"1"}
    cases = [("same", {}, 0),
             ("comment only", {"m/mod.ini": ("; hello\n" + ini).encode()}, 0),
             ("changed key", {"m/mod.ini": ini.replace("rig = r", "rig = s").encode()}, 1),
             ("lost section", {"m/mod.ini": b"[pack]\nname = a\n"}, 1),
             ("moved corner", {"m/a.glb": tiny_glb(x=0.5)}, 1),
             ("other picture", {"m/a.glb": tiny_glb(color=(0, 255, 0, 255))}, 1),
             ("unread class", {"m/a.glb": tiny_glb(tag="cloth", color=(255, 0, 0, 252))}, 0, tiny_glb(tag="cloth")),
             ("class per texel", {"m/a.glb": tiny_glb(tag="texels", color=(255, 0, 0, 252))}, 1, tiny_glb(tag="texels")),
             ("node outside the scene unread", {"m/a.glb": tiny_glb()}, 0, tiny_glb(other="orphan")),
             ("node in the scene lost", {"m/a.glb": tiny_glb()}, 1, tiny_glb(other="drawn")),
             ("empty node extras", {"m/a.glb": tiny_glb(extras={})}, 0),
             ("node extras", {"m/a.glb": tiny_glb(extras={"team": 1})}, 1),
             ("writer's notes alone", {"m/a.glb": tiny_glb(extras={"hotd2_model": 1})}, 0),
             ("sidedness unread", {"m/a.glb": tiny_glb(more={"doubleSided": True})}, 0),
             ("other alpha mode", {"m/a.glb": tiny_glb(more={"alphaMode": "BLEND"})}, 1),
             ("other bytes", {"m/b.bin": b"2"}, 1),
             ("missing file", {"m/b.bin": None}, 1),
             ("extra file", {"m/c.bin": b"3"}, 1)]
    failed = 0
    with tempfile.TemporaryDirectory() as tmp:
        for i, (name, changes, want, *model) in enumerate(cases):
            own = {**base, "m/a.glb": model[0]} if model else base
            for side, files in (("a", own), ("b", {**base, **changes})):
                for path, data in files.items():
                    if data is not None:
                        out = Path(tmp) / str(i) / side / path
                        out.parent.mkdir(parents=True, exist_ok=True)
                        out.write_bytes(data)
            got = check(Path(tmp) / str(i) / "a", Path(tmp) / str(i) / "b", quiet=True)
            failed += got != want
            print(f"{'ok  ' if got == want else 'FAIL'} {name}: exit {got}, want {want}")
    t = np.arange(2 * 3 * 4, dtype=float).reshape(2, 3, 4)
    for name, got, want in (("farthest, a little off", round(farthest(t, t + 0.001), 4), 0.001),
                            ("farthest, turned corners", farthest(t, np.roll(t, 1, axis=1)), 0.0),
                            ("farthest, elsewhere", farthest(t, t + 1.0), float("inf"))):
        failed += got != want
        print(f"{'ok  ' if got == want else 'FAIL'} {name}: {got}, want {want}")
    return 1 if failed else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ref", nargs="?")
    ap.add_argument("built", nargs="?")
    ap.add_argument("--allow")
    ap.add_argument("--report")
    ap.add_argument("--selftest", action="store_true")
    args = ap.parse_args()
    if args.selftest:
        return selftest()
    if not args.built:
        ap.error("two pack folders")
    return check(args.ref, args.built, args.allow, args.report)


if __name__ == "__main__":
    sys.exit(main())
