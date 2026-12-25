#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors
"""Survey James Bond 007: Nightfire's BSP version 42 maps.

Reads (never writes) maps from a copy you own, extracted from
bond/assets.007 with nf_archive.py. MAPS is .bsp files, or folders of them.

    python3 -I bsp_survey.py lumps MAPS...        the header, the lumps' order,
                                                  padding and record counts
    python3 -I bsp_survey.py check MAPS...        every record and every index
                                                  between lumps checked
    python3 -I bsp_survey.py lightmaps MAPS...    each lit face's lightmap size
                                                  worked out and compared with
                                                  where the next one starts
    python3 -I bsp_survey.py vis MAPS...          the visibility rows' layout
    python3 -I bsp_survey.py entities MAPS... [--names FILE]
                                                  entity classes and worldspawn
                                                  keys; with --names (one name
                                                  a line: pe_summary.py exports
                                                  of game.dll), the classes not
                                                  in it
    python3 -I bsp_survey.py refs ASSETS_FOLDER   the textures, materials, sky
                                                  models, models and sounds the
                                                  maps name, looked up without
                                                  case; each map's other files

The record layouts are those of docs/engines/nightfire/research/bsp.md,
worked out from engine.dll's loader and checked on all 53 maps. Only
standard-library Python 3.8+ is needed.
"""

import argparse
import collections
import math
import os
import re
import struct
import sys

VERSION = 42
LUMPS = 18
HEADER_SIZE = 4 + 8 * LUMPS
NAMES = ["entities", "planes", "textures", "materials", "vertices", "lump 5", "indices", "visibility",
         "nodes", "faces", "lighting", "leaves", "leaf faces", "leaf brushes", "models", "brushes",
         "brush sides", "projections"]
# Each lump's record, by struct format; text and byte lumps have none.
FORMATS = {1: "<4fi", 2: "64s", 3: "64s", 4: "<3f", 5: "<3f", 6: "<i", 8: "<3i6f", 9: "<10i4Bi",
           11: "<2i6f4i", 12: "<i", 13: "<i", 14: "<9f5i", 15: "<3i", 16: "<2i", 17: "<8f"}
# engine.dll makes no surface for a face with any of these flags (0x4304c0a3).
NOT_DRAWN = 0x137
NO_STYLE = 255


def bsp_files(paths):
    out = []
    for p in paths:
        if os.path.isdir(p):
            out += sorted(os.path.join(p, n) for n in os.listdir(p) if n.lower().endswith(".bsp"))
        else:
            out.append(p)
    return out


class Bsp:
    def __init__(self, path):
        self.path = path
        self.name = os.path.splitext(os.path.basename(path))[0]
        with open(path, "rb") as f:
            self.data = f.read()
        self.version = struct.unpack_from("<I", self.data, 0)[0]
        self.lumps = [struct.unpack_from("<II", self.data, 4 + 8 * i) for i in range(LUMPS)]
        self._records = {}

    def lump(self, i):
        o, n = self.lumps[i]
        return self.data[o:o + n]

    def records(self, i):
        if i not in self._records:
            fmt = FORMATS[i]
            size = struct.calcsize(fmt)
            o, n = self.lumps[i]
            self._records[i] = [struct.unpack_from(fmt, self.data, o + k * size) for k in range(n // size)]
        return self._records[i]

    def names(self, i):
        return [r[0].split(b"\0", 1)[0].decode("latin-1") for r in self.records(i)]

    def column(self, i):
        return [r[0] for r in self.records(i)]

    def entities(self):
        text = self.lump(0).split(b"\0", 1)[0].decode("latin-1")
        out, current = [], None
        for m in re.finditer(r'\{|\}|"([^"]*)"', text):
            t = m.group(0)
            if t == "{":
                current = []
            elif t == "}":
                if current is not None:
                    out.append(list(zip(current[0::2], current[1::2])))
                current = None
            elif current is not None:
                current.append(m.group(1))
        return out


def cmd_lumps(args):
    orders = collections.Counter()
    counts = [[None, None] for _ in range(LUMPS)]
    paddings = collections.Counter()
    for path in bsp_files(args.maps):
        m = Bsp(path)
        order = sorted(range(LUMPS), key=lambda i: m.lumps[i][0])
        orders[tuple(order)] += 1
        at = HEADER_SIZE
        for i in order:
            o, n = m.lumps[i]
            if o != at:
                paddings[(NAMES[order[order.index(i) - 1]] if order.index(i) else "header", o - at)] += 1
            at = o + n
        print("%-16s %9d bytes, version %d, %d bytes after the last lump"
              % (m.name, len(m.data), m.version, len(m.data) - at))
        for i in range(LUMPS):
            o, n = m.lumps[i]
            size = struct.calcsize(FORMATS[i]) if i in FORMATS else 1
            c = n // size
            counts[i][0] = c if counts[i][0] is None else min(counts[i][0], c)
            counts[i][1] = c if counts[i][1] is None else max(counts[i][1], c)
    print("\nlump order by offset (maps):")
    for order, n in orders.items():
        print("  %s (%d)" % (", ".join(str(i) for i in order), n))
    print("gaps before a lump, after the lump named (maps): %s" % dict(paddings))
    print("records per map, fewest to most:")
    for i in range(LUMPS):
        size = struct.calcsize(FORMATS[i]) if i in FORMATS else 1
        print("  %2d %-13s %3d bytes each: %s to %s" % (i, NAMES[i], size, counts[i][0], counts[i][1]))
    return 0


def cmd_check(args):
    totals = collections.Counter()
    face_kinds = collections.Counter()
    brush_contents = collections.Counter()
    leaf_contents = collections.Counter()
    problems = 0
    for path in bsp_files(args.maps):
        m = Bsp(path)
        bad = []
        if m.version != VERSION:
            bad.append("version %d" % m.version)
        for i, (o, n) in enumerate(m.lumps):
            if o + n > len(m.data):
                bad.append("lump %d runs past the end" % i)
            if i in FORMATS and n % struct.calcsize(FORMATS[i]):
                bad.append("lump %d isn't whole records" % i)
        planes = m.records(1)
        ntex, nmat = len(m.records(2)), len(m.records(3))
        verts, indices = m.records(4), m.column(6)
        nodes, faces, leaves = m.records(8), m.records(9), m.records(11)
        leaf_faces, leaf_brushes = m.column(12), m.column(13)
        models, brushes, sides, proj = m.records(14), m.records(15), m.records(16), m.records(17)
        if any(m.lump(5)):
            bad.append("lump 5 isn't all zero")
        if len(m.records(5)) != len(verts):
            bad.append("lump 5 has %d records for %d vertices" % (len(m.records(5)), len(verts)))
        flipped = all(planes[k + 1][4] == planes[k][4] and all(abs(planes[k][j] + planes[k + 1][j]) < 1e-4
                                                                   for j in range(4))
                      for k in range(0, len(planes) - 1, 2))
        if not flipped:
            bad.append("planes aren't in flipped pairs")
        used_v = used_i = 0
        for f in faces:
            plane, fv, nv, fi, ni, flags, tex, mat, tp, lp = f[:10]
            drawn = not flags & NOT_DRAWN
            face_kinds[(flags, drawn, nv > 0, f[14] >= 0)] += 1
            if not (0 <= plane < len(planes) and 0 <= tex < ntex and 0 <= mat < nmat
                    and 0 <= tp < len(proj) and 0 <= lp < len(proj)):
                bad.append("a face's index is out of range")
            if nv:
                rel = indices[fi:fi + ni]
                if fv + nv > len(verts) or fi + ni > len(indices) or ni % 3 or (rel and (min(rel) < 0 or max(rel) >= nv)):
                    bad.append("a face's vertices or indices are out of range")
                used_v += nv
                used_i += ni
            if bool(nv) != drawn or (f[14] >= 0) != drawn:
                bad.append("a face with flags 0x%x has geometry %s, lightmap %s" % (flags, nv > 0, f[14] >= 0))
        totals["maps"] += 1
        totals["maps whose vertices and indices are all used"] += used_v == len(verts) and used_i == len(indices)
        if len(sides) != len(faces):
            bad.append("%d brush sides for %d faces" % (len(sides), len(faces)))
        for face, plane in sides:
            if not (0 <= face < len(faces) and 0 <= plane < len(planes)) or faces[face][0] != plane:
                bad.append("a brush side's face isn't on its plane")
        for b in brushes:
            brush_contents[b[0]] += 1
            if b[1] < 0 or b[1] + b[2] > len(sides):
                bad.append("a brush's sides are out of range")
        world_leaves = models[0][11]
        for c in (c for n in nodes for c in n[1:3]):
            if (c >= 0 and c >= len(nodes)) or (c < 0 and -(c + 1) >= len(leaves)):
                bad.append("a node's child is out of range")
        if len(nodes) != world_leaves - 1:
            bad.append("%d nodes for %d world leaves" % (len(nodes), world_leaves))
        for lf in leaves:
            leaf_contents[lf[0]] += 1
            if lf[8] < 0 or lf[8] + lf[9] > len(leaf_faces) or lf[10] < 0 or lf[10] + lf[11] > len(leaf_brushes):
                bad.append("a leaf's lists are out of range")
        if any(not 0 <= x < len(faces) for x in leaf_faces) or any(not 0 <= x < len(brushes) for x in leaf_brushes):
            bad.append("a leaf list names a face or brush out of range")
        if models[0][10] != 1:
            bad.append("the world's leaves start at %d" % models[0][10])
        for md in models[1:]:
            totals["submodels"] += 1
            totals["submodels with one leaf"] += md[11] == 1
            if md[10] + md[11] > len(leaves) or md[12] + md[13] > len(faces):
                bad.append("a submodel's ranges are out of range")
        totals["models with origin and head node 0"] += sum(1 for md in models if md[6:10] == (0, 0, 0, 0))
        totals["models"] += len(models)
        problems += len(set(bad))
        print("%-16s %s" % (m.name, "; ".join(sorted(set(bad))) if bad else "ok"))
    print("\n%s" % dict(totals))
    print("faces by flags: flags, drawn, has geometry, has a lightmap: count")
    for (flags, drawn, geo, lit), n in sorted(face_kinds.items()):
        print("  0x%06x %-5s %-5s %-5s %8d" % (flags, drawn, geo, lit, n))
    print("brush contents: %s" % ", ".join("0x%x:%d" % kv for kv in sorted(brush_contents.items())))
    print("leaf contents: %s" % dict(sorted(leaf_contents.items())))
    print("%d problems" % problems)
    return 1 if problems else 0


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def extent(values):
    return math.ceil(max(values)) - math.floor(min(values)) + 1


def cmd_lightmaps(args):
    matched = collections.Counter()
    luxels = collections.Counter()
    styles = collections.Counter()
    offsets_used = 0
    for path in bsp_files(args.maps):
        m = Bsp(path)
        verts, faces, proj = m.records(4), m.records(9), m.records(17)
        light = m.lumps[10][1]
        starts = sorted(set(f[14] for f in faces if f[14] >= 0))
        following = {o: (starts[k + 1] if k + 1 < len(starts) else light) for k, o in enumerate(starts)}
        wrong = collections.Counter()
        for f in faces:
            if f[5] & NOT_DRAWN or f[14] < 0:
                continue
            p = proj[f[9]]
            offsets_used += bool(p[3] or p[7])
            luxels[round(1 / math.sqrt(p[0] ** 2 + p[1] ** 2 + p[2] ** 2), 3)] += 1
            used = [s for s in f[10:14] if s != NO_STYLE]
            styles[tuple(used)] += 1
            run = [verts[f[1] + k] for k in range(f[2])]
            # engine.dll 0x4304bce0 sums z, then y, then x, on the x87, and
            # stores the dot as a float; the projection's offset isn't added.
            engine_u = [f32(z * p[2] + y * p[1] + x * p[0]) for x, y, z in run]
            engine_t = [f32(z * p[6] + y * p[5] + x * p[4]) for x, y, z in run]
            single_u = [f32(f32(f32(z * p[2]) + f32(y * p[1])) + f32(x * p[0])) for x, y, z in run]
            single_t = [f32(f32(f32(z * p[6]) + f32(y * p[5])) + f32(x * p[4])) for x, y, z in run]
            stored = following[f[14]] - f[14]
            for kind, us, ts in (("engine order, wide", engine_u, engine_t),
                                 ("float per operation", single_u, single_t)):
                ok = extent(us) * extent(ts) * 3 * len(used) == stored
                matched[(kind, ok)] += 1
                if not ok:
                    wrong[kind] += 1
        print("%-16s %d lit faces; sizes not matching: %s"
              % (m.name, sum(1 for f in faces if not f[5] & NOT_DRAWN and f[14] >= 0), dict(wrong) or "none"))
    print("\nmatches (computed as, matches): %s" % dict(sorted(matched.items())))
    print("lit faces whose lightmap projection has an offset: %d" % offsets_used)
    print("luxel sizes in world units: %s" % dict(luxels.most_common()))
    print("light styles used: %s" % dict(styles.most_common(12)))
    return 0


def cmd_vis(args):
    for path in bsp_files(args.maps):
        m = Bsp(path)
        leaves, models = m.records(11), m.records(14)
        vis_offset, vis_size = m.lumps[7]
        n = models[0][11]
        row = (n + 63) // 64 * 8
        rows = {}
        own_row = own_bit = 0
        for j in range(1, n + 1):
            off = leaves[j][1]
            if off < 0:
                continue
            rows[j] = m.data[vis_offset + off:vis_offset + off + row]
            own_row += off == (j - 1) * row
            own_bit += bool(rows[j][(j - 1) >> 3] & (1 << ((j - 1) & 7)))
        # A fixed, spread-out sample of pairs, so runs repeat.
        keys = sorted(rows)
        asymmetric = 0
        samples = min(2000, len(keys) * len(keys))
        for k in range(samples):
            a, b = keys[(k * 7919) % len(keys)], keys[(k * 104729 + 13) % len(keys)]
            ab = bool(rows[a][(b - 1) >> 3] & (1 << ((b - 1) & 7)))
            ba = bool(rows[b][(a - 1) >> 3] & (1 << ((a - 1) & 7)))
            asymmetric += ab != ba
        print("%-16s %5d world leaves, row %3d bytes, lump %8d bytes = %.3f rows; rows %d, at their own place %d, "
              "own bit set %d; leaf 0 offset %d; asymmetric pairs %d of %d"
              % (m.name, n, row, vis_size, vis_size / row, len(rows), own_row, own_bit, leaves[0][1],
                 asymmetric, samples))
    return 0


def cmd_entities(args):
    classes = collections.Counter()
    maps_of = collections.defaultdict(set)
    world_keys = collections.Counter()
    key_cases = collections.Counter()
    shapes = collections.Counter()
    total = 0
    for path in bsp_files(args.maps):
        m = Bsp(path)
        raw = m.lump(0)
        shapes[("NUL only at the end" if raw.find(b"\0") == len(raw) - 1 else "NUL elsewhere",
                "CR" if b"\r" in raw else "LF only")] += 1
        ents = m.entities()
        total += len(ents)
        for e in ents:
            d = dict(e)
            c = d.get("classname", "(none)")
            classes[c] += 1
            maps_of[c].add(m.name)
            for k, _ in e:
                if k != k.lower():
                    key_cases[k] += 1
            if c == "worldspawn":
                for k, _ in e:
                    world_keys[k] += 1
    print("entities %d, classes %d; entity lumps: %s" % (total, len(classes), dict(shapes)))
    for c, n in sorted(classes.items()):
        print("  %-32s %6d in %2d maps" % (c, n, len(maps_of[c])))
    print("worldspawn keys (maps that set each): %s" % dict(sorted(world_keys.items())))
    print("keys with capitals (times): %s" % dict(key_cases.most_common(12)))
    if args.names:
        with open(args.names, encoding="latin-1") as f:
            names = set(line.strip() for line in f if line.strip())
        print("classes not in %s: %s" % (args.names, sorted(c for c in classes if c not in names)))
        print("names in it no map places: %d" % sum(1 for n in names if not n.startswith("?") and n not in classes))
    return 0


def file_index(root):
    out = {}
    for top, dirs, files in os.walk(root):
        for name in files:
            rel = os.path.relpath(os.path.join(top, name), root).replace(os.sep, "/")
            out[rel.lower()] = rel
    return out


def cmd_refs(args):
    files = file_index(args.assets)
    maps = bsp_files([os.path.join(args.assets, "maps")])
    textures = collections.defaultdict(set)
    materials = collections.defaultdict(set)
    missing = collections.defaultdict(set)
    counts = collections.Counter()
    worlds = {}
    for path in maps:
        ents = Bsp(path).entities()
        worlds[path] = dict(ents[0]) if ents else {}
    # The sky's model keys are found, not listed: the world's keys starting
    # with "sky" whose value names a model in models/sky/ on some map.
    sky_keys = sorted({k for world in worlds.values() for k, v in world.items()
                       if k.lower().startswith("sky") and ("models/sky/%s.mdl" % v).lower() in files})
    for path in maps:
        m = Bsp(path)
        for t in m.names(2):
            textures[t].add(m.name)
        for t in m.names(3):
            materials[t].add(m.name)
        ents = m.entities()
        world = worlds[path]
        for k in sky_keys:
            v = world.get(k)
            if v and v.lower() != "none":
                counts["sky models named"] += 1
                if ("models/sky/%s.mdl" % v).lower() not in files:
                    missing["sky model %s" % v].add(m.name)
        for e in ents:
            d = dict(e)
            for key in ("model", "gibmodel"):
                v = d.get(key, "")
                if v and not v.startswith("*") and v.lower().endswith((".mdl", ".spz")):
                    counts["%s values" % key] += 1
                    if v.replace("\\", "/").lower() not in files:
                        missing["%s %s" % (key, v)].add(m.name)
            if d.get("classname") == "ambient_generic" and d.get("message", "").lower().endswith(".wav"):
                v = d["message"].replace("\\", "/").lower()
                counts["ambient sounds"] += 1
                if v not in files and "sound/" + v not in files:
                    missing["sound %s" % d["message"]].add(m.name)
        nodes = sum(1 for e in ents if dict(e).get("classname") == "info_node")
        graph = files.get(("maps/graphs/%s.nod" % m.name).lower())
        if graph:
            with open(os.path.join(args.assets, graph), "rb") as f:
                head = f.read(32)
            version, count = struct.unpack_from("<I", head, 0)[0], struct.unpack_from("<I", head, 28)[0]
            counts["node graphs"] += 1
            counts["node graphs whose count is the map's info_node count"] += count == nodes
            counts["node graph version %d" % version] += 1
        extras = [ext for ext in ("tit", "wpt", "tex") if ("maps/%s.%s" % (m.name, ext)).lower() in files]
        print("%-16s info_node %5d; graph %-3s; %s" % (m.name, nodes, "yes" if graph else "no", " ".join(extras)))
    found_ext = collections.Counter()
    for t, where in textures.items():
        hit = files.get(("textures/%s.png" % t).lower())
        if hit:
            found_ext[os.path.splitext(hit)[1]] += 1
        else:
            missing["texture %s" % t] |= where
    for t, where in materials.items():
        passes = [k for k in files if k.startswith(("materials/%s_m" % t).lower()) and k.endswith(".rma")]
        if ("materials/%s.rmt" % t).lower() not in files or not passes:
            missing["material %s (rmt %s, %d passes)"
                    % (t, ("materials/%s.rmt" % t).lower() in files, len(passes))] |= where
    print("\ntextures named %d, found %s; materials named %d" % (len(textures), dict(found_ext), len(materials)))
    print("%s" % dict(counts))
    print("not found (in maps):")
    for k, where in sorted(missing.items()):
        print("  %s (%d: %s)" % (k, len(where), ", ".join(sorted(where)[:4])))
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = p.add_subparsers(dest="command", required=True)
    for name in ("lumps", "check", "lightmaps", "vis", "entities"):
        s = sub.add_parser(name)
        s.add_argument("maps", nargs="+")
        if name == "entities":
            s.add_argument("--names", help="a file of names, one a line")
    s = sub.add_parser("refs")
    s.add_argument("assets", help="the folder nf_archive.py extracted the archive into")
    args = p.parse_args()
    return {"lumps": cmd_lumps, "check": cmd_check, "lightmaps": cmd_lightmaps, "vis": cmd_vis,
            "entities": cmd_entities, "refs": cmd_refs}[args.command](args)


if __name__ == "__main__":
    sys.exit(main())
