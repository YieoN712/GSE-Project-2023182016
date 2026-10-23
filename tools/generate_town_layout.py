"""Bake a street-first city: author avenues/alleys, then place lots on their curbs.

This authoring tool validates data only; it does not build or run the game.
"""
from pathlib import Path
import math
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
HALF, WALL, PLAZA = 146, 148, 18
roads, houses = [], []
streets = {}


def add(a, b):
    return a[0] + b[0], a[1] + b[1]


def mul(a, k):
    return a[0] * k, a[1] * k


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1]


def polar(r, angle):
    angle = math.radians(angle)
    return math.sin(angle) * r, math.cos(angle) * r


def axes(rect):
    y = rect['yaw']
    return (math.cos(y), -math.sin(y)), (math.sin(y), math.cos(y))


def overlap(a, b, margin=0):
    ar, af = axes(a)
    br, bf = axes(b)
    delta = add(a['p'], mul(b['p'], -1))
    for axis in (ar, af, br, bf):
        ra = abs(dot(ar, axis)) * (a['w'] / 2 + margin) + abs(dot(af, axis)) * (a['d'] / 2 + margin)
        rb = abs(dot(br, axis)) * b['w'] / 2 + abs(dot(bf, axis)) * b['d'] / 2
        if abs(dot(delta, axis)) >= ra + rb - .00001:
            return False
    return True


def stream(z):
    return 122 + 1.6 * math.sin(z * .055) + .85 * math.sin(z * .17 + 1)


def stall(i):
    return -20.0 - (i % 2) * 5.0, -24.0 - (i // 2) * 5.0


def street(name, a, b, width, dirt=False):
    delta = add(b, mul(a, -1))
    streets[name] = len(roads)
    roads.append(dict(p=mul(add(a, b), .5), w=width, d=math.hypot(*delta),
                      yaw=math.atan2(delta[0], delta[1]), dirt=dirt, name=name))


# Reference-led districts. Vehicle boulevards are 12-14 wide; pedestrian alleys 4.
street('west_gate', (-148, 0), (-116, 8), 14)
street('west_boulevard', (-116, 8), (-36, 8), 14)
street('plaza_west', (-36, 8), (0, 0), 14)
street('east_boulevard', (0, 0), (148, 0), 14)
street('north_boulevard', (0, -148), (0, 0), 12)
street('south_boulevard', (0, 0), (0, 154), 14)
street('north_collector', (-124, -64), (140, -64), 10)
street('south_collector', (-124, 76), (140, 76), 10)
street('western_collector', (-84, -124), (-84, 120), 10)
street('civic_east', (24, -28), (24, 56), 8)
street('civic_south', (-46, 36), (80, 36), 10)
street('civic_southeast', (64, 26), (64, 120), 8)
street('workshop_street', (-126, -8), (-54, -8), 4)
street('workshop_connector', (-62, -8), (-28, 0), 4)
# Compact commercial blocks west/north of the square.
for name,a,b in [
 ('shop_north',(-126,-100),(-8,-100)),
 ('shop_mid',(-126,-38),(-34,-38)),
 ('shop_alley_a',(-126,-82),(-34,-82)),
 ('shop_alley_b',(-126,-22),(-54,-22)),
 ('shop_west',(-108,-124),(-108,-8)),
 ('shop_inner',(-58,-124),(-58,-24)),
 ('shop_east',(-34,-124),(-34,-22)),
 ('market_north',(-58,-48),(0,-48)),
 ('market_west',(-34,-48),(-34,0)),
 ('northern_service',(-124,-124),(98,-124)),
]: street(name,a,b,4)
# Ordered affluent quarter, separated from the commercial fabric by the north boulevard.
for name,a,b in [
 ('noble_west',(30,-124),(30,-32)),
 ('noble_east',(94,-124),(94,-24)),
 ('noble_center',(62,-124),(62,-32)),
 ('noble_north',(0,-96),(110,-96)),
 ('noble_south',(0,-32),(110,-32)),
 ('noble_inner',(30,-48),(94,-48)),
 ('noble_garden',(30,-112),(94,-112)),
]: street(name,a,b,6 if name in ('noble_center','noble_north') else 4)
# Working-class southwest, short diagonals and two earth back alleys.
for name,a,b in [
 ('working_west',(-116,24),(-116,120)),
 ('working_inner',(-60,26),(-60,120)),
 ('working_east',(-30,26),(-30,120)),
 ('working_north',(-124,48),(-36,48)),
 ('working_south',(-124,104),(-6,104)),
 ('working_diagonal',(-116,120),(-84,104)),
 ('southern_lane',(-116,124),(98,124)),
 ('southeast_lane',(32,56),(108,56)),
 ('southeast_south',(0,104),(108,104)),
 ('southeast_inner',(40,56),(40,124)),
 ('southeast_east',(94,26),(94,124)),
]: street(name,a,b,4)
# Earth roads occupy different corridors, rather than overlaying stone alleys.
street('working_earth_a',(-116,90),(-60,90),4,True)
street('working_earth_b',(-102,104),(-102,124),4,True)
# Canal-side paths and deliberate crossings; no tiny road fragments.
street('canal_bank',(110,-124),(110,124),4)
for z in (-110,-24,36,112):
    street('bridge_'+str(z),(94,z),(140,z),4)
# Butt transitions: town paving ends at 154; country earth begins there.
street('southern_country',(0,154),(0,204),14,True)
street('country_market_west',(-42,178),(0,178),6,True)
street('country_market_east',(0,178),(96,178),6,True)
street('northern_country',(0,-148),(7*math.sin((-168+WALL+1)*.035),-168),12,True)
street('market_square',(-19,-40),(-19,-14),26)
street('east_country',(148,0),(172,0),10,True)
street('west_country',(-148,0),(-168,0),10,True)
road_count=len(roads)
lamps=[(-12.4,12.4),(12.4,-12.4)]


def frontage(road_id, station, side, size, name, variant):
    # The street tangent determines the façade rotation. The curb determines position.
    road = roads[road_id]
    width, height, depth = size
    if abs(station) + width / 2 + 1 > road['d'] / 2:
        return False
    right, tangent = axes(road)
    curb = add(add(road['p'], mul(tangent, station)), mul(right, side * road['w'] / 2))
    forward = mul(right, -side)
    p = add(curb, mul(right, side * (.95 + depth / 2)))
    h = dict(p=p, w=width, d=depth, h=height, yaw=math.atan2(*forward),
             name=name, v=variant, street=road_id, peer=-1)
    if math.hypot(*p) - math.hypot(width, depth) / 2 < PLAZA + .4:
        return False
    if any(overlap(h, r, .85) for r in roads):
        return False
    if any(overlap(h, other, .75) for other in houses):
        return False
    if max(abs(p[0]), abs(p[1])) + math.hypot(width, depth) / 2 > WALL - 3:
        return False
    for z in (p[1] - depth, p[1], p[1] + depth):
        if abs(p[0] - stream(z)) < math.hypot(width, depth) / 2 + 4.4:
            return False
    for q in lamps + [stall(i) for i in range(6)]:
        if overlap(h, dict(p=q, w=3.2, d=3.2, yaw=0), 1):
            return False
    houses.append(h)
    # Deliberately never append roads here. The street network is immutable.
    assert len(roads) == road_count
    return True


def landmark(name, road_name, station, side, size, variant):
    for offset in (0, 1, -1, 2, -2, 4, -4, 6, -6):
        if frontage(streets[road_name], station + offset, side, size, name, variant):
            return
    raise AssertionError('No valid street frontage: ' + name)


# Stable role indices, entirely new sites on the reference's district layout.
landmark('정비소','market_west',7,-1,(9,7,7),0)
landmark('시청','civic_south',25,1,(16,10,12),1)
landmark('은행','civic_south',-32,1,(12,8,9),2)
landmark('약초 상점','shop_mid',-15,1,(7,5.5,6),3)
landmark('제과점','market_north',-14,1,(7,6,6),4)
landmark('물레방앗간','canal_bank',96,-1,(7,6,7),5)
landmark('경비 초소','northern_service',82,1,(7,5,6),6)
landmark('주택','working_south',-8,1,(7,5,6),7)
landmark('주택','noble_north',26,1,(8,7,7),8)

# 3. Place opposing rows together. Their backs meet within one metre of each other.
# The road network remains fixed; building depth adapts to the usable block depth.
for first, road in enumerate(roads):
    right, tangent = axes(road)
    if road['dirt'] or road['name'].startswith('bridge_'):
        continue
    for second in range(first + 1, len(roads)):
        other = roads[second]
        other_right, other_tangent = axes(other)
        alignment = dot(tangent, other_tangent)
        if abs(alignment) < .99999 or other['dirt'] or other['name'].startswith('bridge_'):
            continue
        across = dot(add(other['p'], mul(road['p'], -1)), right)
        gap = abs(across) - (road['w'] + other['w']) / 2
        depth = (gap - 1.9 - .9) / 2
        if not 3.2 <= depth <= 12.5:
            continue
        lo = max(dot(road['p'], tangent) - road['d']/2,
                 dot(other['p'], tangent) - other['d']/2) + 4.5
        hi = min(dot(road['p'], tangent) + road['d']/2,
                 dot(other['p'], tangent) + other['d']/2) - 4.5
        side = 1 if across > 0 else -1
        other_side = -side * (1 if dot(right, other_right) > 0 else -1)
        spacing = 7.6
        for slot in range(math.ceil(lo / spacing), math.floor(hi / spacing) + 1):
            station = slot * spacing
            point = add(mul(tangent, station), mul(right, dot(road['p'], right) + across/2))
            if max(abs(point[0]), abs(point[1])) > 105:
                continue
            variant = (first + second + slot) % 4
            width = 6.2 + variant * .15
            height = 7.2 + variant * .6 if max(abs(point[0]), abs(point[1])) < 76 else 5.4 + variant*.4
            name = '상점가' if road['w'] >= 5 and max(abs(point[0]), abs(point[1])) < 76 else '시가지 주택'
            before = len(houses)
            a_station = station - dot(road['p'], tangent)
            b_station = (station - dot(other['p'], tangent)) * alignment
            if frontage(first, a_station, side, (width,height,depth), name, variant):
                if frontage(second, b_station, other_side, (width,height,depth), '시가지 주택', variant):
                    houses[before]['peer'] = before + 1
                    houses[before+1]['peer'] = before
                else:
                    houses.pop()

# 4. Fill remaining frontages; countryside retains its wider spacing.
for road_id, road in enumerate(roads):
    if road['name'].startswith('bridge_') or road['name'].startswith('country_') or road['name']=='southern_country':
        continue
    spacing = 22 if road['dirt'] else 9.5
    for lot in range(int(road['d'] / spacing)):
        station = -road['d'] / 2 + (lot + .5) * spacing
        for side in (-1, 1):
            variant = (road_id * 7 + lot * 3 + side) % 4
            size = (6 + variant * .55, 6.5 + variant * .65, 5.5 + variant * .4)
            point = add(road['p'], mul(axes(road)[1], station))
            outer = max(abs(point[0]), abs(point[1])) > 112
            if outer:
                if not road['dirt'] and lot % 2:
                    continue
                size = (7, 3.5 + variant * .3, 5.5)
            elif max(abs(point[0]), abs(point[1])) > 76:
                size = (7, 5 + variant * .4, 6)
            commercial = not outer and road['w'] >= 5 and max(abs(point[0]), abs(point[1])) < 76
            name = '외곽 주택' if outer else '상점가' if commercial else '시가지 주택'
            frontage(road_id, station, side, size, name, variant)

# Camera rays travel toward +X/+Z. Re-site exposed rear-facing buildings on
# existing camera-facing curbs; never rotate a doorway away from its street.
from town_visibility import exposed, camera_facing
relocated=0
for iteration in range(8):
    changed=0
    for i in range(9,len(houses)):
        old=houses[i]
        if camera_facing(old) or not exposed(old,houses): continue
        candidates=[]
        for road_id,road in enumerate(roads):
            if road['dirt'] or road['name'].startswith(('bridge_','country_')): continue
            right,tangent=axes(road)
            for side in (-1,1):
                forward=mul(right,-side)
                if min(forward)<-.00001: continue
                target=dot(add(old['p'],mul(road['p'],-1)),tangent)
                for offset in range(-156,157,4):
                    station=target+offset
                    pos=add(add(road['p'],mul(tangent,station)),mul(right,side*(road['w']/2+.95+old['d']/2)))
                    candidates.append((math.dist(pos,old['p']),road_id,station,side))
        houses.pop(i)
        replacement=None
        for width,depth in [(old['w'],old['d']), (6,5), (5.4,4.6)]:
            for _,rid,station,side in sorted(candidates):
                if frontage(rid,station,side,(width,old['h'],depth),old['name'],old['v']):
                    replacement=houses.pop(); break
            if replacement: break
        houses.insert(i,replacement or old)
        if replacement:
            if old['peer']>=0: houses[old['peer']]['peer']=-1
            changed+=1
    relocated+=changed
    if not changed: break
# Empty an exposed lot only when no legal camera-facing curb can accommodate it.
# Re-evaluate after every removal, since it may expose another building behind it.
while True:
    remove=next((i for i,h in enumerate(houses) if i>=9 and not camera_facing(h) and exposed(h,houses)),None)
    if remove is None: break
    removed=houses.pop(remove)
    for h in houses:
        if h['peer']==remove: h['peer']=-1
        elif h['peer']>remove: h['peer']-=1
assert all(camera_facing(h) or not exposed(h,houses) for h in houses)
assert all(camera_facing(h) for h in houses[:9])
print(f'Camera-facing landmarks; {relocated} exposed buildings moved to existing front curbs.')

# No per-building spur is allowed, and all doors face their source street directly.
assert len(roads) == road_count
for i, house in enumerate(houses):
    assert not any(overlap(house, road) for road in roads), ('building/road overlap', i)
    assert not any(overlap(house, other, .5) for other in houses[i + 1:]), ('building overlap', i)
    road = roads[house['street']]
    right, tangent = axes(road)
    forward = axes(house)[1]
    assert abs(dot(forward, tangent)) < .00001, ('facade not parallel to street', i)
    door = add(house['p'], mul(forward, house['d'] / 2 + .1))
    edge_distance = abs(dot(add(door, mul(road['p'], -1)), right)) - road['w'] / 2
    assert abs(edge_distance - .85) < .00001, ('door not on curb frontage', i)
assert len(houses) >= 100, len(houses)


# Street furniture occupies the outside curb, never the travel lane or a door approach.
street_lamps=[dict(p=p,ornate=True,repair=i) for i,p in enumerate(lamps)]
def lamp_at(p,ornate):
    if max(abs(v) for v in p)>WALL-5: return
    if math.hypot(*p)<PLAZA-.8: return
    if any(overlap(dict(p=p,w=.7,d=.7,yaw=0),h,.3) for h in houses): return
    if any(math.dist(p,add(h['p'],mul(axes(h)[1],h['d']/2+1.4)))<1.4 for h in houses): return
    if any(math.dist(p,q['p'])<6 for q in street_lamps): return
    if any(math.dist(p,stall(i))<2.5 for i in range(6)): return
    if math.dist(p,(-13,-10))<2 or math.dist(p,(-14,9.5))<2: return
    if abs(p[0]-stream(p[1]))<4.4: return
    street_lamps.append(dict(p=p,ornate=ornate,repair=-1))
for i in range(12):
    a=i*math.pi/6
    p=(math.cos(a)*(PLAZA-.45),math.sin(a)*(PLAZA-.45))
    if any(overlap(dict(p=p,w=1,d=1,yaw=0),r) for r in roads if r['name']!='market_square'): continue
    lamp_at(p,True)
for road in roads:
    if road['dirt'] or road['name'].startswith(('bridge_','country_')) or road['name']=='market_square': continue
    right,tangent=axes(road)
    station=-road['d']/2+5
    while station<road['d']/2-5:
        center=add(road['p'],mul(tangent,station))
        noble=center[0]>16 and center[1]<-28
        distance=math.hypot(*center)
        spacing=12 if noble else 10 if distance<50 else 18 if distance<90 else 30
        for side in (-1,1):
            p=add(center,mul(right,side*(road['w']/2+.42)))
            # Keep other intersecting roads and country/stone transitions clear.
            if any(other is not road and overlap(dict(p=p,w=.7,d=.7,yaw=0),other) for other in roads): continue
            lamp_at(p,noble or distance<50)
        station+=spacing
print(f'{len(street_lamps)} curb lamps, including two plaza repair lamps.')


def number(n):
    return f'{n:.6f}f'


def corners(rect):
    right,forward=axes(rect)
    result=[]
    for side,end in [(-1,-1),(1,-1),(1,1),(-1,1)]:
        center=add(rect['p'],mul(forward,end*rect['d']/2))
        normal=right
        half=3 if rect.get('name')=='northern_country' and end==1 else rect['w']/2
        base_half=half
        for other in roads:
            if other is rect or math.hypot(*center)<PLAZA: continue
            other_right,other_forward=axes(other)
            for other_end in (-1,1):
                endpoint=add(other['p'],mul(other_forward,other_end*other['d']/2))
                if math.dist(center,endpoint)>.001: continue
                aligned=mul(other_forward,-end*other_end)
                tangent=add(forward,aligned)
                tangent=mul(tangent,1/math.hypot(*tangent))
                normal=(tangent[1],-tangent[0])
                # A single shared miter edge joins both surfaces, including stone/earth.
                half=max(base_half,other['w']/2)/max(.25,dot(normal,right))
        result.append(add(center,mul(normal,side*half)))
    return result


def area(poly):
    return abs(sum(a[0]*b[1]-a[1]*b[0] for a,b in zip(poly,poly[1:]+poly[:1]))) / 2


def clip_edge(poly, a, b, inside):
    if not poly: return []
    def distance(p): return (b[0]-a[0])*(p[1]-a[1])-(b[1]-a[1])*(p[0]-a[0])
    out=[]
    prev=poly[-1]; dp=distance(prev)
    for cur in poly:
        dc=distance(cur)
        pin=dp >= -1e-9 if inside else dp <= 1e-9
        cin=dc >= -1e-9 if inside else dc <= 1e-9
        if pin != cin:
            t=dp/(dp-dc)
            out.append(add(prev,mul(add(cur,mul(prev,-1)),t)))
        if cin: out.append(cur)
        prev,dp=cur,dc
    return out


def subtract(poly, cutter):
    pieces=[]; remain=poly
    for a,b in zip(cutter,cutter[1:]+cutter[:1]):
        outside=clip_edge(remain,a,b,False)
        if len(outside)>=3 and area(outside)>1e-7: pieces.append(outside)
        remain=clip_edge(remain,a,b,True)
        if len(remain)<3 or area(remain)<1e-7: break
    return pieces


def intersects(a,b):
    return not (max(p[0] for p in a)<min(p[0] for p in b) or min(p[0] for p in a)>max(p[0] for p in b)
                or max(p[1] for p in a)<min(p[1] for p in b) or min(p[1] for p in a)>max(p[1] for p in b))


BRIDGES=(-110,-64,-24,0,36,76,112,176,200)
def bridge_half(z): return 6.0 if z in (-64,0,76) else 2.0

plaza=[(math.cos(i*2*math.pi/32)*PLAZA,math.sin(i*2*math.pi/32)*PLAZA) for i in range(32)]
cuts=[]
for z in range(-212,212,2):
    x0,x1=stream(z),stream(z+2)
    width=lambda q:2.3+.45*math.sin(q*.11)+.25*math.sin(q*.037+1.3)+.65
    cuts.append([(x0-width(z),z),(x0+width(z),z),(x1+width(z+2),z+2),(x1-width(z+2),z+2)])
for z in BRIDGES:
    x=stream(z); w=bridge_half(z)
    cuts.append([(x-4.25,z-w),(x+4.25,z-w),(x+4.25,z+w),(x-4.25,z+w)])
meshes=[]
for i,road in enumerate(roads):
    base=corners(road); pieces=[base]
    # Stone always owns a stone/earth junction. Equal materials are a disjoint union.
    blockers=[corners(other) for j,other in enumerate(roads)
              if j!=i and ((road['dirt'] and not other['dirt']) or (road['dirt']==other['dirt'] and j<i))]
    blockers=[plaza]+blockers+cuts
    for cutter in blockers:
        if not intersects(base,cutter): continue
        pieces=[q for p in pieces for q in (subtract(p,cutter) if intersects(p,cutter) else [p])]
    mesh=[]
    for poly in pieces:
        for k in range(1,len(poly)-1):
            if area([poly[0],poly[k],poly[k+1]])>1e-7:
                mesh.extend([poly[0],poly[k+1],poly[k]])
    meshes.append(mesh)

lines = ['// Generated by tools/generate_town_layout.py. Fixed layout; angles are radians.', '#pragma once', 'namespace', '{', '    const std::vector<House>& CityBuildings() {', '        static const std::vector<House> value = {']
for h in houses:
    v = h['v'] % 4
    colors = {
        '정비소': ((.49, .42, .32), (.27, .34, .33)),
        '시청': ((.63, .60, .50), (.24, .30, .34)),
        '은행': ((.58, .56, .48), (.30, .29, .28)),
        '약초 상점': ((.51, .53, .40), (.28, .34, .27)),
        '제과점': ((.59, .48, .36), (.42, .28, .23)),
        '물레방앗간': ((.48, .44, .35), (.25, .29, .31)),
    }
    wall, roof = colors.get(h['name'], ((.49 + v * .025, .46, .37 + v * .015), (.27 + v * .025, .30, .30)))
    wall_color, roof_color = ', '.join(map(number, wall)), ', '.join(map(number, roof))
    lines.append('        {Vec3(%s, 0, %s), Vec3(%s, %s, %s), Color(%s), Color(%s), L"%s", %s, %d, %d},' % (
        number(h['p'][0]), number(h['p'][1]), number(h['w']), number(h['h']), number(h['d']),
        wall_color, roof_color, h['name'], number(h['yaw']), h['street'], h['peer']))
lines += ['        };', '        return value;', '    }', '    const std::vector<Town::Road>& CityStreets() {', '        static const std::vector<Town::Road> value = {']
for road in roads:
    lines.append('        {Vec3(%s, .055f, %s), Vec3(%s, .03f, %s), %s, %s},' % (
        number(road['p'][0]), number(road['p'][1]), number(road['w']), number(road['d']),
        'true' if road['dirt'] else 'false', number(road['yaw'])))
lines += ['        };', '        return value;', '    }',
          '    const std::vector<std::vector<Vec3>>& CityRoadMeshes() {',
          '        static const std::vector<std::vector<Vec3>> value = {']
for mesh in meshes:
    lines.append('            {' + ','.join('Vec3(%s,.055f,%s)'%(number(x),number(z)) for x,z in mesh) + '},')
lines += ['        };', '        return value;', '    }',
          '    const std::vector<Town::StreetLamp>& CityStreetLamps() {',
          '        static const std::vector<Town::StreetLamp> value = {']
for lamp in street_lamps:
    lines.append('            {Vec3(%s,0,%s),%s,%d},'%(number(lamp['p'][0]),number(lamp['p'][1]),'true' if lamp['ornate'] else 'false',lamp['repair']))
lines += ['        };', '        return value;', '    }', '}']
(ROOT / 'SimpleGame/TownLayoutData.h').write_bytes(('\r\n'.join(lines) + '\r\n').encode('utf-8'))

import json
(ROOT / 'docs/Town_Layout_Data.json').write_text(json.dumps(dict(roads=roads,houses=houses,meshes=meshes,bridges=BRIDGES,lamps=street_lamps),ensure_ascii=False,separators=(',',':')),encoding='utf-8')

svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="-178 -162 376 378">',
       '<rect x="-178" y="-162" width="376" height="378" fill="#637852"/>',
       '<rect x="-148" y="-148" width="296" height="296" fill="#748064" stroke="#c8b99a" stroke-width="3"/>']
points = ' '.join(f'{stream(z)},{z}' for z in range(-162, 217, 2))
svg.append(f'<polyline points="{points}" fill="none" stroke="#588b99" stroke-width="5"/>')
for r, mesh in zip(roads, meshes):
    for j in range(0,len(mesh),3):
        points=' '.join(f'{x},{z}' for x,z in mesh[j:j+3])
        svg.append(f'<polygon points="{points}" fill="{"#a58c63" if r["dirt"] else "#c0b7a0"}"/>')
svg.append('<circle r="18" fill="#c0b7a0"/>')
for z in BRIDGES:
    svg.append(f'<path d="M {stream(z)-4.25},{z} h 8.5" stroke="#c5ac7c" stroke-width="{bridge_half(z)*2}"/>')
for x,z,w,d in [(-9,-150,18,4),(-9,146,18,4),(-150,-9,4,18),(146,-9,4,18)]:
    svg.append(f'<rect x="{x}" y="{z}" width="{w}" height="{d}" fill="#c0b7a0"/>')
for i,h in enumerate(houses):
    door=add(h['p'],mul(axes(h)[1],h['d']/2+.1))
    color='#caac70' if i<6 else ('#a9a792' if h['p'][0]>16 and h['p'][1]<-28 else '#775b48')
    svg.append(f'<rect x="{-h["w"]/2}" y="{-h["d"]/2}" width="{h["w"]}" height="{h["d"]}" transform="translate({h["p"][0]} {h["p"][1]}) rotate({-math.degrees(h["yaw"])})" fill="{color}" stroke="#dac6a1" stroke-width=".3"/>')
    svg.append(f'<circle cx="{door[0]}" cy="{door[1]}" r=".65" fill="#f4d66b"/>')
for z in (160,169,178):
    for x in (-28,-20,20,28):
        svg.append(f'<rect x="{x-2}" y="{z-1.5}" width="4" height="3" fill="#bd8159"/>')
for z in (166,194):
    for x in (74,94,172):
        svg.append(f'<rect x="{x-8}" y="{z-9}" width="16" height="18" fill="{"#789d91" if z==166 else "#9c8d55"}" stroke="#c0b187"/>')
for lamp in street_lamps:
    svg.append(f'<circle cx="{lamp["p"][0]}" cy="{lamp["p"][1]}" r=".65" fill="#ffe1a0"/>')
svg += ['<circle r="5.2" fill="#68a6ae" stroke="#d5ccae"/>', '</svg>']
(ROOT / 'docs/Town_Layout.svg').write_text('\n'.join(svg)+'\n',encoding='utf-8')
formatter = shutil.which('clang-format')
if not formatter:
    candidate = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/bin/clang-format.exe')
    formatter = str(candidate) if candidate.exists() else None
if formatter:
    subprocess.run([formatter, '-i', str(ROOT / 'SimpleGame/TownLayoutData.h')], check=True)
print(f'Back-to-back pairs: {sum(h["peer"] >= 0 for h in houses)//2}; rear gap 0.9.')
print(f'Baked {len(houses)} buildings, {len(roads)} pre-authored street segments, zero door spurs. No footprint overlaps.')
