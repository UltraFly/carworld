"""Check every exported file, closed road seam and drivable strip winding."""
import math
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

pack = Path(__file__).resolve().parents[1] / 'pack'


def mesh(file, road=False):
    with file.open() as stream:
        if not road:
            assert next(stream).strip() == "OFF2"
            assert (file.parent / next(stream).strip()).exists()
        points, faces, *_ = map(int, next(stream).split())
        vertices = [tuple(map(float, next(stream).split())) for _ in range(points)]
        assert all(len(p) == 5 and all(map(math.isfinite, p)) for p in vertices)
        for _ in range(faces):
            fields = next(stream).split()
            if not road:
                assert fields.pop(0) == '3'
            indices = list(map(int, fields[:3]))
            assert min(indices) >= 0 and max(indices) < points
            a, b, c = [vertices[j] for j in indices]
            ba = [x - y for x, y in zip(b, a)]
            ca = [x - y for x, y in zip(c, a)]
            normal = [ca[i] * ba[j] - ca[j] * ba[i] for i, j in [(1, 2), (2, 0), (0, 1)]]
            assert math.hypot(*normal) > 1e-8, (file, indices)
            if road and max(a[3], b[3], c[3]) < (1 / 4 if file.parent.name == "1" else 1 / 16):
                assert normal[2] > 0, (file, indices)
                yield a[:3], b[:3], c[:3]


vehicles = Path(sys.argv[1]) if len(sys.argv) > 1 else pack.parent / 'data' / 'Vehicles'
for name in ('kafka', 'murasama', 'rangerover', 'bmw', 'ferrari'):
    car = ET.parse(vehicles / (name + '.vhc')).getroot()
    wheels = car.findall('CWWheel')
    assert len(wheels) == 4
    expected = [name] + [name + '-wheel'] * 4
    for wheel in wheels:
        x, y, z = map(float, wheel.attrib['ModelScale'].split())
        rear = float(wheel.attrib['RelPos'].split()[1]) < 0
        width = 141 / 128 if name == 'ferrari' and rear else 1
        assert math.isclose(x, width, rel_tol=1e-6) and y == z == 1
    assert not list(vehicles.glob(name + '-wheel-*'))
    assert [part.attrib['ModelFile'] for part in [car, *wheels]] == [
        'data/Vehicles/' + stem + '.off' for stem in expected]
    for stem in set(expected):
        path = vehicles / (stem + '.off')
        with path.open() as stream:
            assert next(stream).strip() == 'OFF2' and next(stream).strip() == stem + '.png'
        list(mesh(path))
    print(f'{name} • body and shared wheel verified')

for i in range(1, 5):
    terrain = pack / 'terrain' / str(i)
    list(mesh(terrain / 'Background.off'))
    strip = list(mesh(terrain / 'course.txt', road=True))
    assert strip and len(strip) % 2 == 0
    length = 0
    for j in range(0, len(strip), 2):
        a, b, c = strip[j]
        d, e, f = strip[j + 1]
        assert a == d and c == e
        assert strip[j - 2][1:] == (a, f), (terrain, j)
        length += math.dist([(x+y)/2 for x, y in zip(a, f)], [(x+y)/2 for x, y in zip(b, c)])
    print(f'Route {i} • {length:.0f} m • {len(strip)} road triangles')
