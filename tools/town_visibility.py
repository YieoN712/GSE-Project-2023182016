"""Conservative building occlusion for the fixed quarter-view camera, in world space."""
import math


def camera_facing(house):
    return min(math.sin(house['yaw']), math.cos(house['yaw'])) >= -.00001


def blocked(origin, house):
    c, s = math.cos(house['yaw']), math.sin(house['yaw'])
    x, y, z = origin[0] - house['p'][0], origin[1], origin[2] - house['p'][1]
    local = (x * c - z * s, y, x * s + z * c)
    direction = (c - s, 1.1664, s + c)
    # Roof boxes are deliberately omitted: a roof alone must not classify a facade as hidden.
    extent = (house['w'] / 2, house['h'], house['d'] / 2)
    lo, hi = .01, 1000
    for axis in range(3):
        a = 0 if axis == 1 else -extent[axis]
        b = extent[axis]
        if abs(direction[axis]) < 1e-8:
            if not a <= local[axis] <= b:
                return False
        else:
            t0, t1 = sorted(((a-local[axis])/direction[axis], (b-local[axis])/direction[axis]))
            lo, hi = max(lo, t0), min(hi, t1)
            if hi < lo:
                return False
    return True


def exposed(house, buildings):
    # Three silhouette probes; all must be blocked before retaining a rear-facing facade.
    for height in (.25, .55, .85):
        point = (house['p'][0], house['h'] * height, house['p'][1])
        if not any(other is not house and blocked(point, other) for other in buildings):
            return True
    return False
