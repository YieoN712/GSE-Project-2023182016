#pragma once
#include "Actor.h"
#include "ModelCache.h"
#include <memory>
#include <unordered_map>
#include <unordered_set>

// Sole owner of actors. IDs are never reused; saved world facts do not use runtime IDs.
class SceneGraph
{
public:
    SceneGraph();
    SceneGraph(const SceneGraph&) = delete;
    SceneGraph& operator=(const SceneGraph&) = delete;
    Actor& Root();
    Actor* Find(ActorId id);
    const Actor* Find(ActorId id) const;
    Actor* Find(ActorId parent, const std::string& name);
    const Actor* Find(ActorId parent, const std::string& name) const;
    Actor& Place(ActorId parent,
        const std::string& name,
        const ActorTransform& source = {},
        bool transient = true);
    bool Reparent(ActorId child, ActorId parent);
    void Destroy(ActorId id);
    bool IsDestroyed(ActorId parent, const std::string& name) const;
    void AllowRespawn(ActorId parent, const std::string& name);
    void Update(float dt);
    void Reset();
    ActorTransform WorldTransform(ActorId id) const;
    ActorTransform GeometryTransform(ActorId id) const;
    Vec3 ToSource(ActorId id, Vec3 worldPoint) const;
    bool IsVisible(ActorId id) const;
    bool IsEnabled(ActorId id) const;

    bool HasTransformOverrides() const
    {
        return transformOverrides;
    }

    void BeginFrame();
    void Touch(ActorId id);
    void Record(ActorId id, size_t begin, size_t end);
    void Gather(std::vector<ModelVertex>& vertices);
    void EndFrame();

    size_t Size() const
    {
        return actors.size();
    }

private:
    void Erase(ActorId id);
    void Tick(ActorId id, float dt);
    void GatherNode(ActorId id,
        const ActorTransform& parent,
        const std::vector<ModelVertex>& source);
    std::unordered_map<ActorId, std::unique_ptr<Actor>> actors;
    std::unordered_map<std::string, ActorId> names;
    std::unordered_map<std::string, ActorId> placements;
    std::unordered_set<std::string> destroyed;
    std::vector<ActorId> pendingRemoval;
    std::vector<ModelVertex> gathered;
    ActorId nextId = 1;
    uint64_t frame = 0;
    bool updating = false;
    bool transformOverrides = false;
};
