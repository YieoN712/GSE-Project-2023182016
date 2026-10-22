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
    return 48 + 1.6 * math.sin(z * .055) + .85 * math.sin(z * .17 + 1)


def stall(i):
    return add(polar(23.5 + (i // 2) * 3, 75), polar((i % 2 * 2 - 1) * 1.5, 165))


def street(name, a, b, width, dirt=False):
    delta = add(b, mul(a, -1))
    streets[name] = len(roads)
    roads.append(dict(p=mul(add(a, b), .5), w=width, d=math.hypot(*delta),
                      yaw=math.atan2(delta[0], delta[1]), dirt=dirt, name=name))


# 1. Public circulation is complete before any building is considered.
street('central_east_west', (-148, 0), (148, 0), 8)
street('central_north_south', (0, -148), (0, 148), 8)
street('west_avenue', (-72, -120), (-72, 120), 7)
street('east_avenue', (88, -120), (88, 120), 7)
street('north_avenue', (-124, -60), (124, -60), 7)
street('south_avenue', (-124, 60), (124, 60), 7)
street('west_core', (-36, -90), (-36, 90), 5)
street('east_core', (36, -90), (36, 90), 5)
street('core_north', (-100, -30), (104, -30), 5)
street('core_south', (-100, 30), (104, 30), 5)
for name, a, b in [
    ('outer_north', (-116, -120), (124, -120)),
    ('outer_south', (-116, 120), (124, 120)),
    ('outer_west', (-116, -120), (-116, 120)),
    ('outer_east', (124, -120), (124, 120)),
]:
    street(name, a, b, 3.6, True)

# 2. Narrow, unequal block lanes join existing streets, rather than individual doors.
for name, a, b in [
    ('northwest_lane', (-116, -90), (-36, -90)),
    ('northeast_lane', (0, -90), (124, -90)),
    ('south_lane', (-116, 90), (124, 90)),
    ('west_lane_north', (-72, -15), (-10, -15)),
    ('west_lane_south', (-72, 15), (-10, 15)),
    ('east_lane_north', (10, -15), (88, -15)),
    ('east_lane_south', (36, 15), (88, 15)),
    ('north_inner_west', (-18, -90), (-18, -30)),
    ('north_inner_east', (18, -90), (18, -30)),
    ('south_inner_west', (-18, 30), (-18, 90)),
    ('south_inner_east', (18, 30), (18, 90)),
    ('workshop_lane', (-54, -30), (-48, 0)),
    ('southwest_short_lane', (-72, 45), (-18, 45)),
    ('northeast_short_lane', (68, -60), (68, -30)),
    ('northwest_diagonal', (-112, -90), (-84, -30)),
    ('southwest_diagonal', (-108, 60), (-84, 120)),
    ('northeast_diagonal', (100, -60), (116, -120)),
    ('southeast_diagonal', (100, 60), (116, 120)),
]:
    street(name, a, b, 3.2)
for x in (40, 56):
    street('canal_' + str(x), (x, -120), (x, 120), 2.4)
for z in range(-120, 121, 30):
    street('bridge_' + str(z), (40, z), (56, z), 3)
road_count = len(roads)
lamps = [add(polar(46, a), polar(4, a + side)) for a, side in [(-120, 90), (120, -90)]]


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


# Stable landmark IDs, each selected from a pre-existing street frontage.
landmark('정비소', 'west_lane_south', 14, 1, (6, 6.3, 5), 0)
landmark('시청', 'core_south', 18, 1, (16, 10, 12), 1)
landmark('은행', 'core_south', -57, 1, (10, 6.8, 8), 2)
landmark('약초 상점', 'west_lane_north', 15, -1, (6, 4.8, 5), 3)
landmark('제과점', 'east_lane_north', -23, 1, (6, 5.5, 5), 4)
landmark('물레방앗간', 'canal_56', 42, 1, (6, 4.2, 5), 5)
landmark('경비 초소', 'outer_north', -34, 1, (7, 4, 6), 6)
landmark('주택', 'outer_west', 30, 1, (7, 5, 6), 7)
landmark('주택', 'outer_east', -35, -1, (7, 5, 6), 8)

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
    if road['name'].startswith('bridge_'):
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


def number(n):
    return f'{n:.6f}f'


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
lines += ['        };', '        return value;', '    }', '}']
(ROOT / 'SimpleGame/TownLayoutData.h').write_bytes(('\r\n'.join(lines) + '\r\n').encode('utf-8'))

svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="-158 -158 316 316">',
       '<rect x="-158" y="-158" width="316" height="316" fill="#506048"/>',
       '<rect x="-148" y="-148" width="296" height="296" fill="#606d4f" stroke="#b8b0a0" stroke-width="2"/>',
       '<circle r="18" fill="#b7ac92"/>']
for r in roads:
    svg.append(f'<rect x="{-r["w"]/2}" y="{-r["d"]/2}" width="{r["w"]}" height="{r["d"]}" transform="translate({r["p"][0]} {r["p"][1]}) rotate({-math.degrees(r["yaw"])})" fill="{"#96866b" if r["dirt"] else "#aba48e"}"/>')
points = ' '.join(f'{stream(z)},{z}' for z in range(-158, 159, 2))
svg.append(f'<polyline points="{points}" fill="none" stroke="#588b99" stroke-width="5"/>')
for z in range(-120, 121, 30):
    svg.append(f'<path d="M {stream(z)-4.25},{z} h 8.5" stroke="#c5ac7c" stroke-width="3"/>')
for x, z, width, height in [(-7,-150,14,4),(-7,146,14,4),(-150,-7,4,14),(146,-7,4,14)]:
    svg.append(f'<rect x="{x}" y="{z}" width="{width}" height="{height}" fill="#aba48e"/>')
for i, h in enumerate(houses):
    door = add(h['p'], mul(axes(h)[1], h['d'] / 2 + .1))
    svg.append(f'<rect x="{-h["w"]/2}" y="{-h["d"]/2}" width="{h["w"]}" height="{h["d"]}" transform="translate({h["p"][0]} {h["p"][1]}) rotate({-math.degrees(h["yaw"])})" fill="{"#caac70" if i < 6 else "#5a4840"}" stroke="#dac6a1" stroke-width=".3"/>')
    svg.append(f'<circle cx="{door[0]}" cy="{door[1]}" r=".65" fill="#f4d66b"/>')
svg += ['<circle r="3.3" fill="#68a6ae" stroke="#d5ccae"/>', '</svg>']
(ROOT / 'docs/Town_Layout.svg').write_text('\n'.join(svg) + '\n', encoding='utf-8')
formatter = shutil.which('clang-format')
if not formatter:
    candidate = Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/Llvm/bin/clang-format.exe')
    formatter = str(candidate) if candidate.exists() else None
if formatter:
    subprocess.run([formatter, '-i', str(ROOT / 'SimpleGame/TownLayoutData.h')], check=True)
print(f'Back-to-back pairs: {sum(h["peer"] >= 0 for h in houses)//2}; rear gap 0.9.')
print(f'Baked {len(houses)} buildings, {len(roads)} pre-authored street segments, zero door spurs. No footprint overlaps.')
