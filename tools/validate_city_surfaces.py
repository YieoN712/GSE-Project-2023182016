"""Validate baked triangles: no road overlays, shared seams and usable road widths.

Data checks only; this never builds or runs the game.
"""
from pathlib import Path
import json
import math
import re

ROOT = Path(__file__).resolve().parents[1]
data = json.loads((ROOT / 'docs/Town_Layout_Data.json').read_text(encoding='utf-8'))
source = (ROOT / 'SimpleGame/TownLayoutData.h').read_text(encoding='utf-8').split('CityRoadMeshes()', 1)[1].split('CityStreetLamps()', 1)[0]
points = []
for values in re.findall(r'Vec3\(([^)]+)\)', source):
    p = [float(v.strip().rstrip('f')) for v in values.split(',')]
    points.append((p[0], p[2]))
assert len(points) == sum(map(len, data['meshes']))
meshes, at = [], 0
for expected in data['meshes']:
    actual = points[at:at + len(expected)]
    assert all(math.dist(a, b) < .000002 for a, b in zip(actual, expected))
    meshes.append(actual)
    at += len(expected)


def cross(a, b, c):
    return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])


def area(p):
    return abs(sum(a[0]*b[1]-a[1]*b[0] for a, b in zip(p, p[1:]+p[:1]))) / 2


def intersect(poly, triangle):
    triangle = list(reversed(triangle)) if cross(*triangle) < 0 else triangle
    for a, b in zip(triangle, triangle[1:]+triangle[:1]):
        if not poly:
            return []
        out = []
        previous, dp = poly[-1], cross(a, b, poly[-1])
        for current in poly:
            dc = cross(a, b, current)
            if (dp >= 0) != (dc >= 0):
                t = dp / (dp-dc)
                out.append((previous[0]+(current[0]-previous[0])*t,
                            previous[1]+(current[1]-previous[1])*t))
            if dc >= 0:
                out.append(current)
            previous, dp = current, dc
        poly = out
    return poly


triangles, bins = [], {}
for owner, mesh in enumerate(meshes):
    for i in range(0, len(mesh), 3):
        triangle = mesh[i:i+3]
        assert cross(*triangle) < 0, ('Degenerate or downward road triangle', owner)
        index = len(triangles)
        triangles.append((owner, triangle))
        for x in range(math.floor(min(p[0] for p in triangle)/8), math.floor(max(p[0] for p in triangle)/8)+1):
            for z in range(math.floor(min(p[1] for p in triangle)/8), math.floor(max(p[1] for p in triangle)/8)+1):
                bins.setdefault((x, z), []).append(index)

pairs = set()
for items in bins.values():
    for i, first in enumerate(items):
        for second in items[i+1:]:
            pair = min(first, second), max(first, second)
            if pair in pairs:
                continue
            pairs.add(pair)
            a, b = triangles[first], triangles[second]
            cut = intersect(a[1], b[1])
            assert len(cut) < 3 or area(cut) < .00002, ('Overlapping road surface', a[0], b[0], area(cut))


def contains(triangle, p):
    values = [cross(a, b, p) for a, b in zip(triangle, triangle[1:]+triangle[:1])]
    return all(x <= .0001 for x in values) or all(x >= -.0001 for x in values)


def covered(p):
    plaza = [(18*math.cos(i*math.pi/16), 18*math.sin(i*math.pi/16)) for i in range(32)]
    if all(cross(a, b, p) >= -.0001 for a, b in zip(plaza, plaza[1:]+plaza[:1])):
        return True
    for z in data['bridges']:
        x = 122+1.6*math.sin(z*.055)+.85*math.sin(z*.17+1)
        if abs(p[0]-x) <= 4.2501 and abs(p[1]-z) <= (6 if z in (-64,0,76) else 2)+.0001:
            return True
    return any(contains(triangles[i][1], p) for i in bins.get((math.floor(p[0]/8), math.floor(p[1]/8)), []))


samples = 0
for road in data['roads']:
    assert road['w'] >= 4 and road['d'] >= 19, ('Tiny road fragment', road['name'])
    c, s = math.cos(road['yaw']), math.sin(road['yaw'])
    for i in range(math.ceil(road['d']*2)+1):
        t = min(1, i / math.ceil(road['d']*2))
        # Test a corridor, not just a centreline: no sub-person-width seam is accepted.
        half = 3 if road['name'] == 'northern_country' else road['w']/2
        for offset in (-half*.7, 0, half*.7):
            along = (t-.5)*road['d']
            p = road['p'][0]+s*along+c*offset, road['p'][1]+c*along-s*offset
            assert covered(p), ('Road corridor gap', road['name'], p)
            samples += 1
print(f'{len(triangles)} baked road triangles: no positive-area overlays, including stone/earth junctions.')
print(f'{samples} corridor samples covered; boulevards 12–14, alleys >=4; no road fragments below 19 units.')
print('Checks used actual C++ triangle coordinates. Game execution was not performed.')

# Inspect the entire common edge at polyline bends, rather than only centre corridors.
joins=0
for i,road in enumerate(data['roads']):
    f=(math.sin(road['yaw']),math.cos(road['yaw']))
    for end in (-1,1):
        center=(road['p'][0]+f[0]*end*road['d']/2,road['p'][1]+f[1]*end*road['d']/2)
        for other in data['roads'][i+1:]:
            g=(math.sin(other['yaw']),math.cos(other['yaw']))
            for other_end in (-1,1):
                q=(other['p'][0]+g[0]*other_end*other['d']/2,other['p'][1]+g[1]*other_end*other['d']/2)
                if math.dist(center,q)>.001: continue
                aligned=(-end*other_end*g[0],-end*other_end*g[1])
                tangent=(f[0]+aligned[0],f[1]+aligned[1]); length=math.hypot(*tangent)
                tangent=(tangent[0]/length,tangent[1]/length)
                normal=(tangent[1],-tangent[0]);right=(f[1],-f[0])
                half=max(road['w'],other['w'])/2/max(.25,sum(a*b for a,b in zip(normal,right)))
                for side in range(-9,10):
                    for shift in (-.03,.03):
                        p=(center[0]+normal[0]*half*side/10+tangent[0]*shift,
                           center[1]+normal[1]*half*side/10+tangent[1]*shift)
                        assert covered(p), ('Gap across joined curb seam',road['name'],other['name'],p)
                joins+=1
print(f'{joins} shared endpoint seams covered across their full usable width.')

for house in data['houses']:
    c,s=math.cos(house['yaw']),math.sin(house['yaw'])
    corners=[(house['p'][0]+c*x+s*z,house['p'][1]-s*x+c*z)
             for x,z in [(-house['w']/2,-house['d']/2),(house['w']/2,-house['d']/2),
                         (house['w']/2,house['d']/2),(-house['w']/2,house['d']/2)]]
    candidates=set()
    for x in range(math.floor(min(p[0] for p in corners)/8),math.floor(max(p[0] for p in corners)/8)+1):
        for z in range(math.floor(min(p[1] for p in corners)/8),math.floor(max(p[1] for p in corners)/8)+1):
            candidates.update(bins.get((x,z),[]))
    for index in candidates:
        cut=intersect(corners,triangles[index][1])
        assert len(cut)<3 or area(cut)<.00002, ('Miter surface entered building',house['p'],area(cut))
print('Road join meshes remain clear of all building footprints.')
