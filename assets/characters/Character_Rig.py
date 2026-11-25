"""Shared Blender/packer joint contract; game equivalents live in CharacterKit.cpp."""

from math import cos, pi, sin


def height(z):
    stops = ((.245, .245), (.88, .925), (1.25, 1.28), (1.395, 1.43), (1.5, 1.5))
    if z <= .245 or z >= 1.5:
        return z
    for (a, b), (c, d) in zip(stops, stops[1:]):
        if z <= c:
            return b + (z - a) / (c - a) * (d - b)


PIVOTS = [(0, height(.88), 0)]
PIVOTS += [(s * .172, height(1.302), -.007) for s in (-1, 1)]
PIVOTS += [(s * .073, height(.879), -.008) for s in (-1, 1)]
PIVOTS += [(s * .220, height(1.095), -.014) for s in (-1, 1)]
PIVOTS += [(s * .087, height(.489), .001) for s in (-1, 1)]
NAMES = ("body", "upper_arm.L", "upper_arm.R", "thigh.L", "thigh.R",
         "forearm.L", "forearm.R", "shin.L", "shin.R")
PARENTS = (-1, 0, 0, 0, 0, 1, 2, 3, 4)


def smooth(t):
    t = min(1., max(0., t))
    return t * t * (3 - 2 * t)


def weights(slot, p):
    x, y, _ = p  # game / GLB axes
    side = int(x > 0)
    if slot in {"sleeves", "hands"}:
        active = 1. if slot == "hands" else smooth((height(1.34) - y) / .095)
        bend = 1. if slot == "hands" else smooth((height(1.095) + .045 - y) / .09)
        return 1 + side, round(active * 255), round(bend * 255)
    if slot in {"lower", "feet"}:
        active = 1. if slot == "feet" else smooth((height(.855) - y) / .10)
        bend = 1. if slot == "feet" else smooth((height(.489) + .055 - y) / .11)
        return 3 + side, round(active * 255), round(bend * 255)
    return 0, 0, 0


def swing(angle, pivot):
    _, y, z = pivot
    s, c = sin(angle), cos(angle)
    return angle, y * (1 - c) + z * s, z * (1 - c) - y * s


def compose(a, b):
    angle, y, z = a
    return angle + b[0], cos(angle) * b[1] - sin(angle) * b[2] + y, sin(angle) * b[1] + cos(angle) * b[2] + z


def transform(t, p):
    x, y, z = p
    a, dy, dz = t
    return x, cos(a) * y - sin(a) * z + dy, sin(a) * y + cos(a) * z + dz


def pose(phase, motion, time, task="Wait", loop=False):
    def wave(frequency, offset=0):
        return sin((phase if loop else time * frequency) + offset)
    move = min(1., max(0., motion))
    run = min(1., max(0., motion - 1.))
    bob = move * (.014 + run * .018) * (1 - cos(2 * phase))
    angles = [0.] * 9
    angles[0] = move * (.025 + .10 * run) + (1 - move) * .008 * wave(1.7)
    shifts = [(0., 0.)] * 9
    for side in range(2):
        cycle = phase + side * pi
        stride = sin(cycle) * move
        recovery = max(0., cos(cycle)) ** 2 * move
        angles[1 + side] = stride * (.32 + run * .30)
        angles[5 + side] = -.12 - run * .85 - max(0., -stride) * .22
        angles[3 + side] = -stride * (.36 + run * .38)
        angles[7 + side] = recovery * (.72 + run * .65)
        rest = 1 - move
        oscillation = wave(3, side * .9)
        reach, elbow = 0., -.12
        if task == "Repair":
            reach, elbow = -.62 + .09 * oscillation, -.72 + .19 * oscillation
        elif task == "Ledger":
            reach, elbow = -.35, -1.02 + (.10 * oscillation if side else 0)
        elif task == "Gather":
            reach, elbow = -.48 + .12 * oscillation, -.42 + .12 * oscillation
        elif task in {"Teach", "Sell"}:
            reach, elbow = (-.32, -.58 + .20 * wave(1.8)) if side else (0, -.12)
        elif task == "Rest":
            reach, elbow = .05, -.22
        angles[1 + side] = angles[1 + side] * move + reach * rest
        angles[5 + side] = angles[5 + side] * move + elbow * rest
        if task == "Gather":
            angles[0] += .08 * rest
    body = swing(angles[0], PIVOTS[0])
    body = body[0], body[1] + bob, body[2]
    transforms = [body]
    for i in range(1, 9):
        transforms.append(compose(transforms[PARENTS[i]], swing(angles[i], PIVOTS[i])))
    for side in range(2):
        # Three sole samples keep the support foot on the ground after knee/hip rotation.
        index = 7 + side
        minimum = min(transform(transforms[index], (0, 0, z))[1] for z in (-.09, .036, .156))
        lift = max(0., cos(phase + side * pi)) ** 2 * move * (.055 + run * .10)
        offset = lift - minimum
        for index in (3 + side, 7 + side):
            a, y, z = transforms[index]
            transforms[index] = a, y + offset, z
        shifts[3 + side] = shifts[7 + side] = (offset, 0)
    return angles, bob, shifts, transforms
