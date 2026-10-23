#include "stdafx.h"
#include "SceneGraph.h"
#include <algorithm>
#include <stdexcept>

namespace
{
    std::string Key(ActorId parent, const std::string& name)
    {
        return std::to_string(parent) + ":" + name;
    }
}

SceneGraph::SceneGraph()
{
    auto root = std::make_unique<Actor>();
    root->id = nextId++;
    root->name = "scene";
    root->transformChanged = [this]()
    {
        transformOverrides = true;
    };
    actors.emplace(root->id, std::move(root));
}

Actor& SceneGraph::Root()
{
    return *actors.at(1);
}

Actor* SceneGraph::Find(ActorId id)
{
    auto it = actors.find(id);
    return it == actors.end() ? nullptr : it->second.get();
}

const Actor* SceneGraph::Find(ActorId id) const
{
    auto it = actors.find(id);
    return it == actors.end() ? nullptr : it->second.get();
}

Actor* SceneGraph::Find(ActorId parent, const std::string& name)
{
    auto it = names.find(Key(parent, name));
    return it == names.end() ? nullptr : Find(it->second);
}

const Actor* SceneGraph::Find(ActorId parent, const std::string& name) const
{
    auto it = names.find(Key(parent, name));
    return it == names.end() ? nullptr : Find(it->second);
}

Actor& SceneGraph::Place(ActorId parent,
    const std::string& name,
    const ActorTransform& source,
    bool transient)
{
    auto* owner = Find(parent);
    if (!owner || updating)
        throw std::logic_error("Place actors outside scene update traversal");
    if (!std::isfinite(source.position.x) || !std::isfinite(source.position.y) ||
        !std::isfinite(source.position.z) || !std::isfinite(source.yaw) ||
        !std::isfinite(source.scale) || source.scale <= .00001f)
        throw std::invalid_argument("Invalid source actor placement");
    if (IsDestroyed(parent, name))
        throw std::logic_error("Explicitly allow respawn before recreating a destroyed actor");
    auto* actor = Find(parent, name);
    auto binding = placements.find(Key(parent, name));
    if (!actor && binding != placements.end())
        actor = Find(binding->second);
    if (!actor)
    {
        auto created = std::make_unique<Actor>();
        actor = created.get();
        actor->id = nextId++;
        actor->parent = parent;
        actor->name = name;
        actor->placementKey = Key(parent, name);
        actor->transient = transient;
        actor->transformChanged = [this]()
        {
            transformOverrides = true;
        };
        owner->children.push_back(actor->id);
        names.emplace(Key(parent, name), actor->id);
        placements.emplace(actor->placementKey, actor->id);
        actors.emplace(actor->id, std::move(created));
    }
    actor->source = source;
    if (!actor->overridden)
        actor->local = Find(actor->parent)->source.Inverse() * source;
    actor->touched = frame;
    return *actor;
}

ActorTransform SceneGraph::WorldTransform(ActorId id) const
{
    auto* actor = Find(id);
    if (!actor)
        return {};
    return actor->parent ? WorldTransform(actor->parent) * actor->local : actor->local;
}

Vec3 SceneGraph::ToSource(ActorId id, Vec3 point) const
{
    auto* actor = Find(id);
    return actor ? (actor->source * WorldTransform(id).Inverse()).Point(point) : point;
}

ActorTransform SceneGraph::GeometryTransform(ActorId id) const
{
    auto* actor = Find(id);
    return actor ? WorldTransform(id) * actor->source.Inverse() : ActorTransform{};
}

bool SceneGraph::IsVisible(ActorId id) const
{
    auto* actor = Find(id);
    return actor && actor->enabled && actor->visible &&
           (!actor->parent || IsVisible(actor->parent));
}

bool SceneGraph::IsEnabled(ActorId id) const
{
    auto* actor = Find(id);
    return actor && actor->enabled && (!actor->parent || IsEnabled(actor->parent));
}

bool SceneGraph::Reparent(ActorId child, ActorId parent)
{
    Actor* actor = Find(child);
    Actor* owner = Find(parent);
    if (updating || !actor || !owner || child == 1 || Find(parent, actor->name))
        return false;
    for (auto* p = owner; p; p = Find(p->parent))
        if (p->id == child)
            return false;
    ActorTransform world = WorldTransform(child);
    auto& siblings = Find(actor->parent)->children;
    siblings.erase(std::remove(siblings.begin(), siblings.end(), child), siblings.end());
    names.erase(Key(actor->parent, actor->name));
    actor->parent = parent;
    actor->local = WorldTransform(parent).Inverse() * world;
    actor->overridden = true;
    transformOverrides = true;
    owner->children.push_back(child);
    names.emplace(Key(parent, actor->name), child);
    return true;
}

void SceneGraph::Erase(ActorId id)
{
    Actor* actor = Find(id);
    if (!actor || id == 1)
        return;
    auto children = actor->children;
    for (ActorId child : children)
        Erase(child);
    auto& siblings = Find(actor->parent)->children;
    siblings.erase(std::remove(siblings.begin(), siblings.end(), id), siblings.end());
    names.erase(Key(actor->parent, actor->name));
    placements.erase(actor->placementKey);
    actors.erase(id);
}

void SceneGraph::Destroy(ActorId id)
{
    auto* actor = Find(id);
    if (!actor || id == 1)
        return;
    destroyed.insert(Key(actor->parent, actor->name));
    destroyed.insert(actor->placementKey);
    transformOverrides = true;
    actor->enabled = false;
    if (updating)
        pendingRemoval.push_back(id);
    else
        Erase(id);
}

bool SceneGraph::IsDestroyed(ActorId parent, const std::string& name) const
{
    return destroyed.count(Key(parent, name)) != 0;
}

void SceneGraph::AllowRespawn(ActorId parent, const std::string& name)
{
    destroyed.erase(Key(parent, name));
}

void SceneGraph::Tick(ActorId id, float dt)
{
    auto* actor = Find(id);
    if (!actor || !actor->enabled)
        return;
    actor->Update(dt);
    if (!actor->enabled)
        return;
    for (ActorId child : actor->children)
        Tick(child, dt);
}

void SceneGraph::Update(float dt)
{
    updating = true;
    try
    {
        Tick(1, dt);
    }
    catch (...)
    {
        updating = false;
        throw;
    }
    updating = false;
    for (ActorId id : pendingRemoval)
        Erase(id);
    pendingRemoval.clear();
}

void SceneGraph::Reset()
{
    if (updating)
        throw std::logic_error("Reset the scene outside update traversal");
    auto root = std::move(actors.at(1));
    actors.clear();
    root->children.clear();
    root->geometry.clear();
    root->local = {};
    root->source = {};
    root->enabled = root->visible = true;
    root->overridden = false;
    root->update = {};
    names.clear();
    placements.clear();
    destroyed.clear();
    pendingRemoval.clear();
    transformOverrides = false;
    actors.emplace(1, std::move(root));
}

void SceneGraph::BeginFrame()
{
    ++frame;
    for (auto& entry : actors)
        entry.second->geometry.clear();
}

void SceneGraph::Touch(ActorId id)
{
    if (auto* actor = Find(id))
        actor->touched = frame;
}

void SceneGraph::Record(ActorId id, size_t begin, size_t end)
{
    if (id != 0 && begin != end)
        actors.at(id)->geometry.push_back({begin, end});
}

void SceneGraph::GatherNode(ActorId id,
    const ActorTransform& parent,
    const std::vector<ModelVertex>& source)
{
    auto& actor = *actors.at(id);
    if (!actor.enabled || !actor.visible)
        return;
    ActorTransform world = parent * actor.local;
    ActorTransform delta = world * actor.source.Inverse();
    bool identity = Length(delta.position) < .000001f && std::abs(delta.yaw) < .000001f &&
                    std::abs(delta.scale - 1) < .000001f;
    for (auto range : actor.geometry)
    {
        if (range.end > source.size())
            throw std::logic_error("Invalid actor frame geometry range");
        if (identity)
            gathered.insert(gathered.end(),
                source.begin() + range.begin,
                source.begin() + range.end);
        else
            for (size_t i = range.begin; i < range.end; ++i)
            {
                auto vertex = source[i];
                vertex.position = delta.Point(vertex.position);
                vertex.normal = delta.Direction(vertex.normal);
                gathered.push_back(vertex);
            }
    }
    for (ActorId child : actor.children)
        GatherNode(child, world, source);
}

void SceneGraph::Gather(std::vector<ModelVertex>& vertices)
{
    // With default placements every actor's world/source transform is identical.
    // All visibility/activation edits invalidate this path, so no filtering is bypassed.
    if (!transformOverrides)
        return;
    gathered.clear();
    if (gathered.capacity() < vertices.size())
        gathered.reserve(vertices.capacity());
    GatherNode(1, {}, vertices);
    vertices.swap(gathered);
}

void SceneGraph::EndFrame()
{
    std::vector<ActorId> stale;
    for (const auto& entry : actors)
        if (entry.second->transient && entry.second->touched != frame &&
            Find(entry.second->parent)->touched == frame)
            stale.push_back(entry.first);
    for (ActorId id : stale)
        Erase(id);
}
