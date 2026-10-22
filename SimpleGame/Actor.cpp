#include "stdafx.h"
#include "Actor.h"
#include <stdexcept>

Vec3 ActorTransform::Direction(Vec3 p) const
{
    float c = std::cos(yaw), s = std::sin(yaw);
    return Vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c);
}

Vec3 ActorTransform::Point(Vec3 p) const
{
    return position + Direction(p) * scale;
}

ActorTransform ActorTransform::Inverse() const
{
    ActorTransform inverse{Vec3(), -yaw, 1 / scale};
    inverse.position = inverse.Direction(position * -1) * inverse.scale;
    return inverse;
}

ActorTransform ActorTransform::operator*(const ActorTransform& child) const
{
    return {Point(child.position), yaw + child.yaw, scale * child.scale};
}

void Actor::SetLocalTransform(const ActorTransform& transform)
{
    if (!std::isfinite(transform.position.x) || !std::isfinite(transform.position.y) ||
        !std::isfinite(transform.position.z) || !std::isfinite(transform.yaw) ||
        !std::isfinite(transform.scale) || transform.scale <= .00001f)
        throw std::invalid_argument("Actor transform must be finite with positive scale");
    local = transform;
    overridden = true;
    if (transformChanged)
        transformChanged();
}

void Actor::Update(float dt)
{
    if (update)
        update(dt);
}
