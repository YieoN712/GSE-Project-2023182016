"""Inspect the actual baked C++ layout and flood-fill its ground collision space."""
from collections import defaultdict, deque
import math
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / 'SimpleGame/TownLayoutData.h').read_text(encoding='utf-8')
houses_text, roads_text = source.split('CityStreets()', 1)


def values(text):
    return [float(v.strip().rstrip('f')) for v in text.split(',')]


houses = []
pattern = r'\{Vec3\(([^)]+)\),\s*Vec3\(([^)]+)\),.*?L"([^"]+)",\s*([-\d.]+)f,\s*(\d+),\s*(-?\d+)\}'
for p, size, name, yaw, street_id, peer in re.findall(pattern, houses_text, re.S):
    p, size, yaw = values(p), values(size), float(yaw)
    houses.append(dict(x=p[0], z=p[2], w=size[0], d=size[2], yaw=yaw, name=name, street=int(street_id), peer=int(peer)))
assert len(houses) >= 80, 'Missing baked building data'

roads = []
road_pattern = r'\{Vec3\(([^)]+)\),\s*Vec3\(([^)]+)\),\s*(true|false),\s*([-\d.]+)f\}'
for p, size, dirt, yaw in re.findall(road_pattern, roads_text, re.S):
    p, size, yaw = values(p), values(size), float(yaw)
    roads.append(dict(x=p[0], z=p[2], w=size[0], d=size[2], c=math.cos(yaw), s=math.sin(yaw)))
assert len(roads) == 43, 'Unexpected door spurs or missing authored streets'
for i, h in enumerate(houses):
    road = roads[h['street']]
    fx, fz = math.sin(h['yaw']), math.cos(h['yaw'])
    assert abs(fx * road['s'] + fz * road['c']) < .00001, ('Facade not parallel to street', i)
    door = (h['x'] + fx * (h['d']/2 + .1), h['z'] + fz * (h['d']/2 + .1))
    edge = abs((door[0]-road['x'])*road['c'] - (door[1]-road['z'])*road['s']) - road['w']/2
    assert abs(edge - .85) < .0001, ('Door not directly on source curb', i, edge)


pairs = 0
for i, h in enumerate(houses):
    if h['peer'] < 0:
        continue
    peer = houses[h['peer']]
    assert peer['peer'] == i, ('Invalid paired building', i)
    facing = math.sin(h['yaw']), math.cos(h['yaw'])
    other_facing = math.sin(peer['yaw']), math.cos(peer['yaw'])
    assert sum(a*b for a,b in zip(facing, other_facing)) < -.9999
    rear_gap = abs((peer['x']-h['x'])*facing[0] + (peer['z']-h['z'])*facing[1]) - (h['d']+peer['d'])/2
    assert abs(rear_gap-.9) < .0001, ('Rear rows too far apart', i, rear_gap)
    pairs += i < h['peer']
assert pairs >= 20, ('Not enough two-row blocks', pairs)
print(f'Opposing street frontages: {pairs} building pairs with 0.9 rear gap.')

bins = defaultdict(list)
for h in houses:
    h['c'], h['s'] = math.cos(h['yaw']), math.sin(h['yaw'])
    radius = math.hypot(h['w'], h['d']) / 2 + .4
    for x in range(math.floor((h['x'] - radius) / 8), math.floor((h['x'] + radius) / 8) + 1):
        for z in range(math.floor((h['z'] - radius) / 8), math.floor((h['z'] + radius) / 8) + 1):
            bins[x, z].append(h)


def polar(radius, angle):
    angle = math.radians(angle)
    return math.sin(angle) * radius, math.cos(angle) * radius


def add(a, b):
    return a[0] + b[0], a[1] + b[1]


def blocked(x, z):
    if abs(abs(x) - 148) < 2.5 or abs(abs(z) - 148) < 2.5:
        for side in (-1, 1):
            for offset in (-8.5, 8.5):
                for a, b in ((offset, side * 148), (side * 148, offset)):
                    if math.hypot(x - a, z - b) < 2.32:
                        return True
    if ((abs(abs(x) - 148) < 1 and abs(z) < 149 and abs(z) > 7)
            or (abs(abs(z) - 148) < 1 and abs(x) < 149 and abs(x) > 7)):
        return True
    stream = 48 + 1.6 * math.sin(z * .055) + .85 * math.sin(z * .17 + 1)
    width = 2.3 + .45 * math.sin(z * .11) + .25 * math.sin(z * .037 + 1.3)
    bridge = any(abs(z - b) < 1.35 for b in range(-120, 121, 30))
    if not bridge and abs(x - stream) < width + .32:
        return True
    for h in bins[math.floor(x / 8), math.floor(z / 8)]:
        dx, dz = x - h['x'], z - h['z']
        if (abs(dx * h['c'] - dz * h['s']) < h['w'] / 2 + .32
                and abs(dx * h['s'] + dz * h['c']) < h['d'] / 2 + .32):
            return True
    if math.hypot(x, z) < 3.6:
        return True
    for i in range(6):
        p = add(polar(23.5 + (i // 2) * 3, 75), polar((i % 2 * 2 - 1) * 1.5, 165))
        if abs(x - p[0]) < 1.42 and abs(z - p[1]) < .87:
            return True
    for p in [(-7, 6), (7, 6)]:
        if abs(x - p[0]) < 1.22 and abs(z - p[1]) < .62:
            return True
    for p, radius in [((-6, -12), .75), ((-10, 10), .6)]:
        if math.hypot(x - p[0], z - p[1]) < radius:
            return True
    for angle, side in [(-120, 90), (120, -90)]:
        lamp = add(polar(46, angle), polar(4, angle + side))
        if math.hypot(x - lamp[0], z - lamp[1]) < .5:
            return True
    return False


def passage(a, b):
    count = max(1, math.ceil(math.dist(a, b) * 4))
    return all(not blocked(a[0] + (b[0] - a[0]) * i / count,
                           a[1] + (b[1] - a[1]) * i / count)
               for i in range(count + 1))


origin = (-8, -4)
assert not blocked(*origin), 'Ria stand point blocked'
visited, queue = {origin}, deque([origin])
while queue:
    p = queue.popleft()
    for dx, dz in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        q = p[0] + dx, p[1] + dz
        if max(abs(q[0]), abs(q[1])) > 151 or q in visited or blocked(*q):
            continue
        if not passage(p, q):
            continue
        visited.add(q)
        queue.append(q)


def reachable(p):
    for x in range(round(p[0]) - 2, round(p[0]) + 3):
        for z in range(round(p[1]) - 2, round(p[1]) + 3):
            if (x, z) in visited and passage(p, (x, z)):
                return True
    return False


approaches = []
for i, h in enumerate(houses):
    distance = h['d'] / 2 + 1.4
    p = h['x'] + h['s'] * distance, h['z'] + h['c'] * distance
    assert reachable(p), ('Inaccessible building entrance', i, h['name'], p)
    approaches.append(p)
for angle, side in [(-120, 90), (120, -90)]:
    lamp = add(polar(46, angle), polar(4, angle + side))
    candidates = [add(lamp, polar(1.2, i * 45)) for i in range(8)]
    assert any(reachable(p) for p in candidates), ('Inaccessible tutorial lamp', lamp)
for i in (0, 5):
    stall = add(polar(23.5 + (i // 2) * 3, 75), polar((i % 2 * 2 - 1) * 1.5, 165))
    assert reachable(add(stall, (0, 1.3))), ('Market approach blocked', i)
for p in [(0, -150), (0, 150), (-150, 0), (150, 0), (-6, -10.8), (-112, -95)]:
    assert reachable(p), ('Critical route disconnected', p)
route = [add(approaches[0], (1, 0)), (-10, 15), (-12, 7), (-12, 1), (-8, -4)]
for a, b in zip(route, route[1:]):
    assert passage(a, b), ('Ria route blocked', a, b)

print(f'{len(roads)} authored streets; every facade parallel to its source street; door-to-curb offset 0.85; no per-house road spurs.')
print(f'Actual baked data: {len(houses)} entrances, two tutorial lamps, two shops, Ria route, four gates and herb garden reachable.')
print(f'Flood-filled {len(visited)} ground cells with quarter-unit collision sampling. Game execution was not performed.')
