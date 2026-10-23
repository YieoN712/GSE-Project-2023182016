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
    houses.append(dict(x=p[0], z=p[2], p=(p[0],p[2]), h=size[1], w=size[0], d=size[2], yaw=yaw, name=name, street=int(street_id), peer=int(peer)))
assert len(houses) >= 80, 'Missing baked building data'

roads = []
road_pattern = r'\{Vec3\(([^)]+)\),\s*Vec3\(([^)]+)\),\s*(true|false),\s*([-\d.]+)f\}'
for p, size, dirt, yaw in re.findall(road_pattern, roads_text, re.S):
    p, size, yaw = values(p), values(size), float(yaw)
    roads.append(dict(x=p[0], z=p[2], w=size[0], d=size[2], c=math.cos(yaw), s=math.sin(yaw)))
assert len(roads) == 56, 'Unexpected door spurs or missing authored streets'
assert min(r['w'] for r in roads) >= 4, 'Undersized alley'
assert sum(r['w'] >= 12 for r in roads) >= 6, 'Missing vehicle boulevards'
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
# Camera-facing facades now take priority over the former opposing-row target.
from town_visibility import camera_facing, exposed
assert all(camera_facing(h) for h in houses[:9])
assert all(camera_facing(h) or not exposed(h,houses) for h in houses)
assert all(camera_facing(h) for h in houses), 'Current complete layout must retain lower-diagonal fronts'
assert math.hypot(houses[0]['x'],houses[0]['z'])<50
print('All landmarks and exposed building probes face screen-lower diagonals.')
print(f'Opposing street frontages: {pairs} building pairs with 0.9 rear gap.')

bins = defaultdict(list)
for h in houses:
    h['c'], h['s'] = math.cos(h['yaw']), math.sin(h['yaw'])
    radius = math.hypot(h['w'], h['d']) / 2 + .4
    for x in range(math.floor((h['x'] - radius) / 8), math.floor((h['x'] + radius) / 8) + 1):
        for z in range(math.floor((h['z'] - radius) / 8), math.floor((h['z'] + radius) / 8) + 1):
            bins[x, z].append(h)


import json
lamp_data=json.loads((ROOT/'docs/Town_Layout_Data.json').read_text(encoding='utf-8'))['lamps']
lamp_source=source.split('CityStreetLamps()',1)[1]
actual_lamps=re.findall(r'\{Vec3\(([^)]+)\),\s*(true|false),\s*(-?\d+)\}',lamp_source,re.S)
assert len(actual_lamps)==len(lamp_data)
lamp_bins=defaultdict(list)
for lamp,(position,ornate,repair) in zip(lamp_data,actual_lamps):
    position=values(position)
    assert math.dist((position[0],position[2]),lamp['p'])<.000002
    assert (ornate=='true')==lamp['ornate'] and int(repair)==lamp['repair']
    x,z=lamp['p']
    if x>16 and z<-28: assert lamp['ornate'], 'Unornamented lamp in affluent quarter'
    if lamp['repair']>=0: assert math.hypot(x,z)<18, 'Tutorial lamp outside plaza'
    edge=min(abs(math.hypot(x,z)-18),*(abs(abs((x-r['x'])*r['c']-(z-r['z'])*r['s'])-r['w']/2) for r in roads))
    assert edge<.5, ('Lamp away from curb',lamp)
    for bx in range(math.floor((x-.5)/4),math.floor((x+.5)/4)+1):
        for bz in range(math.floor((z-.5)/4),math.floor((z+.5)/4)+1):
            lamp_bins[bx,bz].append((x,z))
print(f'{len(lamp_data)} lamps checked against generated C++ data and street/plaza edges.')


def polar(radius, angle):
    angle = math.radians(angle)
    return math.sin(angle) * radius, math.cos(angle) * radius


def add(a, b):
    return a[0] + b[0], a[1] + b[1]


def blocked(x, z):
    if abs(abs(x) - 148) < 2.5 or abs(abs(z) - 148) < 2.5:
        for side in (-1, 1):
            for offset in (-10.5, 10.5):
                for a, b in ((offset, side * 148), (side * 148, offset)):
                    if math.hypot(x - a, z - b) < 2.32:
                        return True
    if ((abs(abs(x) - 148) < 1 and abs(z) < 149 and abs(z) > 9)
            or (abs(abs(z) - 148) < 1 and abs(x) < 149 and abs(x) > 9)):
        return True
    stream = 122 + 1.6 * math.sin(z * .055) + .85 * math.sin(z * .17 + 1)
    width = 2.3 + .45 * math.sin(z * .11) + .25 * math.sin(z * .037 + 1.3)
    bridge = any(abs(z - b) < (6 if b in (-64,0,76) else 2)-.32 for b in (-110,-64,-24,0,36,76,112,176,200))
    if not bridge and abs(x - stream) < width + .32:
        return True
    for h in bins[math.floor(x / 8), math.floor(z / 8)]:
        dx, dz = x - h['x'], z - h['z']
        if (abs(dx * h['c'] - dz * h['s']) < h['w'] / 2 + .32
                and abs(dx * h['s'] + dz * h['c']) < h['d'] / 2 + .32):
            return True
    if math.hypot(x, z) < 5.52:
        return True
    for i in range(6):
        p = -20-(i%2)*5, -24-(i//2)*5
        if abs(x - p[0]) < 1.42 and abs(z - p[1]) < .87:
            return True
    for p in [(-7, 6), (7, 6)]:
        if abs(x - p[0]) < 1.22 and abs(z - p[1]) < .62:
            return True
    for p, radius in [((-13, -10), .75), ((-14, 9.5), .6)]:
        if math.hypot(x - p[0], z - p[1]) < radius:
            return True
    for lamp in lamp_bins[math.floor(x/4),math.floor(z/4)]:
        if math.hypot(x-lamp[0],z-lamp[1])<.5:
            return True
    for side in (-1,1):
        for row in range(6):
            if abs(x-side*(20+(row%2)*8))<1.82 and abs(z-(160+(row//2)*9))<1.02:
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
        if not (-194 <= q[0] <= 194 and -204 <= q[1] <= 210) or q in visited or blocked(*q):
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
for lamp in [(-12.4,12.4),(12.4,-12.4)]:
    candidates = [add(lamp, polar(1.2, i*45)) for i in range(8)]
    assert any(reachable(p) for p in candidates), ('Inaccessible tutorial lamp',lamp)
for i in (0,5):
    stall=(-20-(i%2)*5,-24-(i//2)*5)
    assert reachable(add(stall,(0,1.3))), ('Market approach blocked',i)
for side in (-1,1):
    for row in range(6):
        assert reachable((side*(20+(row%2)*8),162+(row//2)*9)), 'Outer market blocked'
for p in [(74,158),(94,158),(172,158),(0,-162),(-8,-190)]:
    assert reachable(p), ('Field or quest access disconnected',p)
for p in [(0, -150), (0, 150), (-150, 0), (150, 0), (-13, -8.8), (-112, -95)]:
    assert reachable(p), ('Critical route disconnected', p)
route = [add(approaches[0], (1, 0)), (-34, 0), (-22, 6), (-8, -4)]
for a, b in zip(route, route[1:]):
    assert passage(a, b), ('Ria route blocked', a, b)

print(f'{len(roads)} authored streets; every facade parallel to its source street; door-to-curb offset 0.85; no per-house road spurs.')
print(f'Actual baked data: {len(houses)} entrances, two tutorial lamps, two shops, Ria route, four gates and herb garden reachable.')
print(f'Flood-filled {len(visited)} ground cells with quarter-unit collision sampling. Game execution was not performed.')

# Residents may cross paving diagonally, but never use lawns as a global shortcut.
from functools import lru_cache
@lru_cache(None)
def street(x,z):
    if math.hypot(x,z)<18 or (abs(x+112)<4.5 and abs(z+95)<3.5): return True
    for r in roads:
        dx,dz=x-r['x'],z-r['z']
        a,b=abs(dx*r['c']-dz*r['s'])-r['w']/2,abs(dx*r['s']+dz*r['c'])-r['d']/2
        distance=math.hypot(max(0,a),max(0,b))+min(max(a,b),0)
        if distance<=.15: return True
    return False
@lru_cache(None)
def street_passage(a,b):
    count=max(1,math.ceil(math.dist(a,b)*4))
    return all(street(a[0]+(b[0]-a[0])*i/count,a[1]+(b[1]-a[1])*i/count) for i in range(count+1)) and passage(a,b)
road_visited,road_queue={origin},deque([origin])
while road_queue:
    p=road_queue.popleft()
    for dx,dz in ((1,0),(-1,0),(0,1),(0,-1)):
        q=(p[0]+dx,p[1]+dz)
        if q in road_visited or not (-150<=q[0]<=150 and -150<=q[1]<=150): continue
        if not street(*q) or blocked(*q) or not street_passage(p,q): continue
        road_visited.add(q);road_queue.append(q)
for i,p in enumerate(approaches):
    assert any((x,z) in road_visited and street_passage((x,z),p)
               for x in range(round(p[0])-2,round(p[0])+3)
               for z in range(round(p[1])-2,round(p[1])+3)), ('Entrance disconnected from pedestrian street network',i)
for a,b in zip(route,route[1:]):
    assert street_passage(a,b),('Ria left public paving',a,b)
assert any((x,z) in road_visited for x in range(-113,-110) for z in range(-96,-93)), 'Herbalist work plot disconnected'
print(f'{len(road_visited)} pedestrian street cells connect all {len(houses)} entrances, Ria route and herb plot without lawn shortcuts.')
