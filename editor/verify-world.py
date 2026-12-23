"""Check the exported Valdora mesh, including edges shared across blocks."""
import collections
import math
import json
import pathlib
import sys

folder = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'pack/terrain/valdora')
count, *names = (folder / 'landscape.txt').read_text().splitlines()
assert len(names) == int(count)
order = ['deck', 'terrain', 'objects']
layers = [order.index(name.split('_')[0]) for name in names]
assert sorted(layers) == layers and set(layers) == set(range(3))
edges = collections.Counter()
bend, paint_ends, apron = [], [], []
# Valdora's east-west deck spans x=-60..60, centred on y=110.
seams = collections.defaultdict(float)
stations = collections.defaultdict(list)


def check_bridge(layer, triangle):
    for x, y, z, u, v in triangle:
        if layer == 'terrain' and 53 < abs(x) < 59.999 and abs(y-110) <= 5:
            deck_z = 9 - .03*max(0, abs(y-110)-4)
            assert z < deck_z-.0001, ('terrain meets deck inside span', x, y, z)
    for a, b in zip(triangle, triangle[1:]+triangle[:1]):
        if abs(abs(a[0])-60) > .0001 or abs(a[0]-b[0]) > .0001:
            continue
        if not 105 < (a[1]+b[1])/2 < 115:
            continue
        side = round(a[0])
        material = int(a[3]*32)
        if material not in (5, 8):
            continue
        seams[side, layer, material] += abs(a[1]-b[1])
        if material == 8:
            for _, y, z, u, v in (a, b):
                assert abs(z-9) < .001
                assert abs(32*u-(8.02+.96*(114-y)/8)) < .001
                stations[side].append(v)


area = 0.0
faces = 0
for name in names:
    with (folder / name).open() as fp:
        n, t = map(int, fp.readline().split())
        points = [tuple(map(float, fp.readline().split())) for _ in range(n)]
        assert all(len(p) == 5 and all(map(math.isfinite, p)) for p in points)
        for _ in range(t):
            i, j, k, surface = map(int, fp.readline().split())
            assert min(i, j, k) >= 0 and max(i, j, k) < n and surface == 1
            if name.startswith('deck') or (name.startswith('terrain') and
                                           44 < abs(points[i][0]) < 72 and 98 < points[i][1] < 122):
                check_bridge(name.split('_')[0], [points[i], points[j], points[k]])
            if not name.startswith('terrain'):
                continue
            p, q, r = (points[idx][:3] for idx in (i, j, k))
            cross = (r[0]-p[0])*(q[1]-p[1]) - (q[0]-p[0])*(r[1]-p[1])
            assert cross > 0, (name, p, q, r)
            area += cross * .5
            faces += 1
            material = int(points[i][3]*32)
            for a, b in ((p, q), (q, r), (r, p)):
                if edges[b, a]:
                    other = edges.pop((b, a)) - 1
                    if other != material:
                        pair = {other, material}
                        if pair == {3, 8} and -901 < a[0] < -826 and 50 < a[1] < 137:
                            bend.append((complex(*a[:2]), complex(*b[:2])))
                        if pair == {7, 8} and abs(a[0]) < 4.2 and 54 < a[1] < 70:
                            paint_ends.extend([a[1], b[1]])
                        if pair == {6, 7} and -26 < a[0] < -15 and -6 < a[1] < -2:
                            apron.append(a[0])
                else:
                    assert not edges[a, b], (name, a, b)
                    edges[a, b] = material + 1
        assert list(map(float, fp.read().split())) == [0,0,0,0,1,0,0,0,1]
errors = [(a, b) for a, b in edges
          if not any(abs(a[k]) == 1000 and a[k] == b[k] for k in (0, 1))]
print(f'{count} blocks, {faces} ground triangles, {area:.4f} m², {len(errors)} unmatched interior edges')
assert abs(area - 4_000_000) < .01
assert not errors, errors[:4]

# Compare the actual asphalt/earth boundary against the centreline in the
# project. Sampling the middle of every edge catches shortcuts on bends.
project = json.loads((pathlib.Path(__file__).parent.parent / 'pack/Valdora.cwmap').read_text())
road = next(r for r in project['roads'] if r['name'] == 'Col des Pins')
nodes = [complex(*n[0]) for n in road['nodes']]
segments = []
for i in range(2, 5):
    a, b = nodes[i:i+2]
    u, v = (b-nodes[i-1])/2, (nodes[i+2]-a)/2
    count = math.ceil(abs(b-a)/5)
    previous = a
    for j in range(1, count+1):
        t = j/count
        current = a+(b-a)*t*t*(3-2*t)+t*(1-t)*((1-t)*u-t*v)
        segments.append((previous, current-previous))
        previous = current


def distance(p):
    return min(abs(p-a-d*max(0, min(((p-a)/d).real, 1))) for a, d in segments)


assert len(bend) > 50 and paint_ends and apron
deviation = max(abs(distance(p)-3) for a, b in bend for p in (a, b, (a+b)/2))
stagger = max(paint_ends)-min(paint_ends)
print(f'Pass edge error {deviation:.3f} m, junction paint stagger {stagger:.3f} m, '
      f'apron joint from {min(apron):.3f} to {max(apron):.3f} m')
assert deviation < .15 and stagger < .15
assert max(abs(x+20) for x in apron) < .5

for side in (-60, 60):
    for layer in ('terrain', 'deck'):
        assert abs(seams[side, layer, 8]-8) < .001, (side, layer, seams)
        assert abs(seams[side, layer, 5]-2) < .001, (side, layer, seams)
    assert max(stations[side])-min(stations[side]) < .0001
print('Bridge pavement, shoulders, texture coordinates and clearance passed at both ends')
