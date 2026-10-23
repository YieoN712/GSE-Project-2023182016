#pragma once
#include "Math3D.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using ActorId = uint64_t;

// The current game uses Y-axis rotation and uniform positive scale.
struct ActorTransform
{
    Vec3 position;
    float yaw = 0, scale = 1;
    Vec3 Point(Vec3 p) const;
    Vec3 Direction(Vec3 p) const;
    ActorTransform Inverse() const;
    ActorTransform operator*(const ActorTransform& child) const;
};

class SceneGraph;

class Actor
{
public:
    virtual ~Actor() = default;

    ActorId Id() const
    {
        return id;
    }

    ActorId Parent() const
    {
        return parent;
    }

    const std::string& Name() const
    {
        return name;
    }

    const std::vector<ActorId>& Children() const
    {
        return children;
    }

    const ActorTransform& LocalTransform() const
    {
        return local;
    }

    void SetLocalTransform(const ActorTransform& transform);

    void FollowPlacement()
    {
        overridden = false;
    }

    bool Enabled() const
    {
        return enabled;
    }

    bool Visible() const
    {
        return visible;
    }

    void SetEnabled(bool value)
    {
        enabled = value;
        if (transformChanged)
            transformChanged();
    }

    void SetVisible(bool value)
    {
        visible = value;
        if (transformChanged)
            transformChanged();
    }

    void SetUpdate(std::function<void(float)> callback)
    {
        update = std::move(callback);
    }

    virtual void Update(float dt);

private:
    friend class SceneGraph;
    ActorId id = 0, parent = 0;
    std::string name;
    std::string placementKey;
    std::vector<ActorId> children;
    ActorTransform local, source;
    bool enabled = true, visible = true, overridden = false, transient = false;
    uint64_t touched = 0;

    struct Range
    {
        size_t begin, end;
    };

    std::vector<Range> geometry;
    std::function<void(float)> update;
    std::function<void()> transformChanged;
};
