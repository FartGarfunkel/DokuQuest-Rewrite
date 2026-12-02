#!/usr/bin/env python3
# tools/port/creature_joins.py — every creature's parts joined to what they hang from (data/models.json). A look made by
# resizing a part (a scrawny chicken's body, a pug's legs), a body boxed anew (a gasbag drifter's) or a smaller head
# under the same snout and ears (a lioness, a panther, a snow leopard) had left what hung from it where it was: wings
# and legs a little off a thinner body, a snout a pixel in front of the face, ears over the head, a tail behind the rump,
# tentacles under the bell, drawn floating loose in both looks. Here, at rest:
#   - a part not touching the part it hangs from is moved in until it does (its box face to face with its parent's);
#   - a leg standing loose under the body (a root leg touching nothing) reaches up to the body's underside;
#   - a creature that stands as it rests and stood a little over the ground (a turtle on its flippers) is set down on it.
# Parts loose by design are left: a wisp's orbiting rods, a whirlwind's debris, an end crystal over its base, a part
# only shown in a state of its own (a frog's tongue). Idempotent: run alone after the scripts that make models
# (hooked in at the end of data_patches.py).
#   python3 tools/port/creature_joins.py data
import json, math, pathlib, sys

GAP = 0.12           # model pixels: closer than this is touching (a glowing eye laid just over the face)
LOOSE_BY_DESIGN = {'rod', 'cube'}   # roles: a wisp's rods (orbiting), a slime's layers
LEG_ROLES = {'qleg', 'bleg', 'legR', 'legL'}
GROUND_RIGS = {'turtle'}   # rigs posed as they rest (sim/creature_rig.cpp lifts and sinks nothing of theirs)


def mat_rot(r):
    rx, ry, rz = (r + [0, 0, 0])[:3]
    def Rx(a): c, s = math.cos(a), math.sin(a); return [[1, 0, 0], [0, c, -s], [0, s, c]]
    def Ry(a): c, s = math.cos(a), math.sin(a); return [[c, 0, s], [0, 1, 0], [-s, 0, c]]
    def Rz(a): c, s = math.cos(a), math.sin(a); return [[c, -s, 0], [s, c, 0], [0, 0, 1]]
    def mul(A, B): return [[sum(A[i][k] * B[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    return mul(mul(Ry(ry), Rx(rx)), Rz(rz))


def apply(R, v): return [sum(R[i][k] * v[k] for k in range(3)) for i in range(3)]


def box_of(p):
    return p['box'] if 'box' in p else [v * 16 for v in p['min'] + p['max']]


def at_of(p):
    return p['at'] if 'at' in p else [v * 16 for v in p['pivot']]


def set_at(p, at):
    p['at'] = [round(v, 4) for v in at]
    p['pivot'] = [round(v / 16, 6) for v in p['at']]


def set_box(p, b):
    p['box'] = [round(v, 4) for v in b]
    p['min'] = [round(v / 16, 6) for v in p['box'][:3]]
    p['max'] = [round(v / 16, 6) for v in p['box'][3:]]


def corners(b):
    return [[b[0] if not k & 1 else b[3], b[1] if not k & 2 else b[4], b[2] if not k & 4 else b[5]] for k in range(8)]


def aabb(pts):
    return [min(p[0] for p in pts), min(p[1] for p in pts), min(p[2] for p in pts), max(p[0] for p in pts), max(p[1] for p in pts), max(p[2] for p in pts)]


def gap_vec(a, b):
    """how far box a must move (per axis) to touch box b; zero where they already overlap that way"""
    d = [0.0, 0.0, 0.0]
    for k in range(3):
        if a[k] > b[k + 3]: d[k] = b[k + 3] - a[k]
        elif a[k + 3] < b[k]: d[k] = b[k] - a[k + 3]
    return d


def is_empty(p):
    v = p.get('vox')
    return isinstance(v, dict) and isinstance(v.get('c'), list) and not v['c']


def join_model(m):
    parts = m.get('parts') or []
    if not parts or m.get('rig') in ('crystal', 'wither_storm'): return 0   # (an end crystal floats over its base)
    idx = {p['name']: i for i, p in enumerate(parts)}
    n = len(parts)
    def own(p):   # the part's box in its parent's frame (its pivot and its turn)
        at = at_of(p)
        return aabb([[at[k] + v[k] for k in range(3)] for v in (apply(mat_rot(p.get('rest', [0, 0, 0])), c) for c in corners(box_of(p)))])
    def worlds():   # every part's box at rest in the model's frame (turned boxes as their bounds)
        X = []; W = []
        for p in parts:
            R = mat_rot(p.get('rest', [0, 0, 0])); t = at_of(p); par = p.get('parent')
            if par is not None and par in idx and idx[par] < len(X):
                PR, Pt = X[idx[par]]
                R = [[sum(PR[i][k] * R[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
                t = [Pt[k] + v for k, v in enumerate(apply(PR, t))]
            X.append((R, t))
            W.append(aabb([[t[k] + v[k] for k in range(3)] for v in (apply(R, c) for c in corners(box_of(p)))]))
        return W
    def skip(p): return bool(p.get('only')) or p.get('role') in LOOSE_BY_DESIGN or is_empty(p)
    changed = 0
    for _ in range(4):
        W = worlds()
        g = list(range(n))
        def f(i):
            while g[i] != i:
                g[i] = g[g[i]]; i = g[i]
            return i
        for i in range(n):
            if skip(parts[i]): continue
            for j in range(i + 1, n):
                if not skip(parts[j]) and math.sqrt(sum(x * x for x in gap_vec(W[i], W[j]))) <= GAP: g[f(i)] = f(j)
        vol = [0 if skip(parts[i]) else (W[i][3] - W[i][0]) * (W[i][4] - W[i][1]) * (W[i][5] - W[i][2]) for i in range(n)]
        big = max(range(n), key=lambda i: vol[i])
        moved = False
        for i, p in enumerate(parts):
            if skip(p) or f(i) == f(big): continue
            par = p.get('parent')
            if par is not None and par in idx and f(idx[par]) == f(big) and not is_empty(parts[idx[par]]):
                # a child loose of the creature, its parent not: moved in to touch it (what hangs from it comes along)
                d = gap_vec(own(p), box_of(parts[idx[par]]))
                if math.sqrt(sum(x * x for x in d)) > GAP:
                    at = at_of(p); set_at(p, [at[k] + d[k] for k in range(3)]); changed += 1; moved = True
            elif par is None and p.get('role') in LEG_ROLES and not p.get('rest'):
                # a root leg touching nothing: it reaches up to the underside of the body over it
                w = W[i]
                over = [W[j] for j in range(n) if f(j) == f(big) and parts[j].get('parent') is None and W[j][1] >= w[4] - 1e-6
                        and W[j][0] < w[3] and W[j][3] > w[0] and W[j][2] < w[5] and W[j][5] > w[2]]
                if not over: continue
                rise = min(o[1] for o in over) - w[4]
                if GAP < rise < 3:
                    b = list(box_of(p)); b[4] += rise + min(1.0, 0.2 * (b[4] - b[1])); set_box(p, b); changed += 1; moved = True   # (a little way up into the body: its rounded underside)
        if not moved: break
    # a part off its parent that only seems joined because legs pass by it (a pincer's arm a body boxed anew left in front
    # of the smaller head, the spider's legs crossing under it): moved in to touch its parent too
    legs = {i for i, p in enumerate(parts) if p.get('role') in ('sleg', 'sshin', 'qleg', 'qshin', 'bleg', 'legR', 'legL', 'shinR', 'shinL')}
    def kin(i, j):   # j hangs from i (or is i)
        while j is not None:
            if j == i: return True
            par = parts[j].get('parent'); j = idx.get(par) if par is not None else None
        return False
    if m.get('rig') not in ('wither',):
        W = worlds()
        far = {}   # parts off their parents by more than a pixel (and what to move them by)
        for i, p in enumerate(parts):
            par = p.get('parent')
            if par is None or par not in idx or skip(p) or is_empty(parts[idx[par]]) or i in legs: continue
            d = gap_vec(own(p), box_of(parts[idx[par]]))
            if math.sqrt(sum(x * x for x in d)) > 0.9: far[i] = d
        def mirror(a, b):   # (armR and armL: a pair off their parent together, each crossing the other's bounds)
            return any(a == b.replace(x, y) for x, y in (('R', 'L'), ('L', 'R')))
        pair = lambda i, j: any(kin(f, j) for f in far if mirror(parts[f]['name'], parts[i]['name']))
        for i, d in far.items():   # (one touching nothing but legs, its own pieces and its mirror pair)
            if any(not skip(parts[j]) and j not in legs and not kin(i, j) and not pair(i, j)
                   and math.sqrt(sum(x * x for x in gap_vec(W[i], W[j]))) <= GAP for j in range(n) if j != i): continue
            p = parts[i]; at = at_of(p); set_at(p, [at[k] + d[k] for k in range(3)]); changed += 1
    # a creature that stands as it rests (its walk lifts nothing: a turtle) set down on the ground: its flippers had
    # stood half a pixel over it
    if m.get('rig') in GROUND_RIGS:
        W = worlds()
        low = min(W[i][1] for i in range(n) if not skip(parts[i]))
        if 0.05 < low < 1.5:
            for p in parts:
                if p.get('parent') is None:
                    at = at_of(p); set_at(p, [at[0], at[1] - low, at[2]])
            changed += 1
    return changed


def main(d):
    d = pathlib.Path(d)
    path = d / 'models.json'
    models = json.loads(path.read_text())
    n = 0; who = []
    for key, m in models.items():
        c = join_model(m)
        if c: n += c; who.append(key)
    if n:
        path.write_text(json.dumps(models, separators=(',', ':'), ensure_ascii=False))
    print('creature_joins: %d parts joined in %d models%s' % (n, len(who), (': ' + ', '.join(who)) if who else ''))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
