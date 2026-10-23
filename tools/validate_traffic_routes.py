"""Audit the actual C++ vehicle loops against streets, buildings and street furniture.

Static geometry checks only. This does not execute or build the game.
"""
from pathlib import Path
import json
import math
import re

ROOT = Path(__file__).resolve().parents[1]
data = json.loads((ROOT/'docs/Town_Layout_Data.json').read_text(encoding='utf-8'))
source = (ROOT/'SimpleGame/GameTraffic.cpp').read_text(encoding='utf-8')
text = source.split('const std::vector<Vec3> routes[] = {', 1)[1].split('for (size_t i', 1)[0]
groups = re.findall(r'\{\s*Vec3.*?\}', text, re.S)
routes = []
for group in groups:
    route = []
    for value in re.findall(r'Vec3\(([^)]+)\)', group):
        xyz = [float(v.strip().rstrip('f')) for v in value.split(',')]
        route.append((xyz[0], xyz[2]))
    routes.append(route)
assert len(routes) == 3


def add(a, b):
    return a[0]+b[0], a[1]+b[1]


def mul(a, k):
    return a[0]*k, a[1]*k


def unit(a):
    return mul(a, 1/math.hypot(*a))


def surface(p):
    radius = math.hypot(*p)
    if 5.65 < radius < 18.001:
        return True
    for road,mesh in zip(data['roads'][:12],data['meshes'][:12]):
        if road['w']<8 or road['dirt']: continue
        for j in range(0,len(mesh),3):
            tri=mesh[j:j+3]
            cross=[(b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0]) for a,b in zip(tri,tri[1:]+tri[:1])]
            if min(cross)>=-.0001 or max(cross)<=.0001: return True
    return False


def blocked(p):
    if math.hypot(*p) < 5.52:
        return 'fountain'
    for house in data['houses']:
        c, s = math.cos(house['yaw']), math.sin(house['yaw'])
        x, z = p[0]-house['p'][0], p[1]-house['p'][1]
        if abs(x*c-z*s) < house['w']/2+.32 and abs(x*s+z*c) < house['d']/2+.32:
            return 'building'
    if any(math.dist(p, lamp['p']) < .5 for lamp in data['lamps']):
        return 'lamp'
    for target,radius in [((-13,-10),.75),((-14,9.5),.6)]:
        if math.dist(p,target)<radius: return 'clue/board'
    for x, z in [(-7,6),(7,6)]:
        if abs(p[0]-x)<1.22 and abs(p[1]-z)<.62:
            return 'bench'
    for i in range(6):
        if abs(p[0]-(-20-i%2*5))<1.42 and abs(p[1]-(-24-i//2*5))<.87:
            return 'stall'
    return None


samples = 0
errors = []
for index, corners in enumerate(routes):
    points = []
    for i,p in enumerate(corners):
        before, after = corners[i-1], corners[(i+1)%len(corners)]
        radius = min(3, min(math.dist(p,before),math.dist(after,p))*.22)
        a = add(p,mul(unit(add(before,mul(p,-1))),radius))
        b = add(p,mul(unit(add(after,mul(p,-1))),radius))
        for j in range(11):
            t=j/10
            points.append(add(add(mul(a,(1-t)**2),mul(p,2*t*(1-t))),mul(b,t*t)))
    for i,a in enumerate(points):
        b = points[(i+1)%len(points)]
        direction=unit(add(b,mul(a,-1)))
        side=(direction[1],-direction[0])
        for j in range(math.ceil(math.dist(a,b)/.2)+1):
            t=j/max(1,math.ceil(math.dist(a,b)/.2))
            center=add(mul(a,1-t),mul(b,t))
            for target,radius in [((-13,-10),1.15),((-14,9.5),.8),((-7,6),1.3),((7,6),1.3)]:
                delta=add(target,mul(center,-1))
                lateral=max(0,abs(sum(a*b for a,b in zip(delta,side)))-1.05)
                along=max(0,abs(sum(a*b for a,b in zip(delta,direction)))-2.05)
                if math.hypot(lateral,along)<radius:
                    errors.append((index,center,target,'whole vehicle body overlaps plaza furniture'))
            for x in (-1.05,0,1.05):
                for z in (-2.05,0,2.05):
                    p=add(center,add(mul(side,x),mul(direction,z)))
                    reason=blocked(p)
                    if not surface(p) or reason:
                        errors.append((index,center,p,reason or 'outside vehicle street'))
                    samples+=1
assert not errors, errors[:8]
print(f'{len(routes)} closed vehicle loops, {samples} body footprint samples on wide streets/plaza and clear of fixed obstacles.')
print('No game execution or live pedestrian-yield test was performed.')
