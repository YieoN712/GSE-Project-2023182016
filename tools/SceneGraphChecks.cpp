// CPU-only checks; deliberately not part of the game executable project.
#include "../SimpleGame/stdafx.h"
#include "../SimpleGame/SceneGraph.h"
#include <stdexcept>
#include <iostream>

namespace
{
    void Check(bool value, const char* message)
    {
        if (!value)
            throw std::runtime_error(message);
    }

    bool Near(Vec3 a, Vec3 b)
    {
        return Length(a - b) < .0001f;
    }

    void HierarchyAndGeometry()
    {
        SceneGraph graph;
        auto& district = graph.Place(1, "district", {}, false);
        auto& house = graph.Place(district.Id(), "house", {Vec3(5, 0, 0), 0, 1}, false);
        district.SetLocalTransform({Vec3(10, 0, 0), 1.570796327f, 2});
        Check(Near(graph.WorldTransform(house.Id()).position, Vec3(10, 0, -10)),
            "Inherited transform");
        graph.BeginFrame();
        graph.Record(house.Id(), 0, 1);
        std::vector<ModelVertex> vertices = {{Vec3(5, 0, 0), Vec3(1, 0, 0), Color()}};
        graph.Gather(vertices);
        Check(vertices.size() == 1 && Near(vertices[0].position, Vec3(10, 0, -10)),
            "Geometry submitted once");
        Check(Near(vertices[0].normal, Vec3(0, 0, -1)), "Normal rotation");
        Check(Near(graph.ToSource(house.Id(), vertices[0].position), Vec3(5, 0, 0)),
            "Collision inverse mapping");
        Check(!graph.Reparent(district.Id(), house.Id()), "Reject graph cycles");
        Vec3 before = graph.WorldTransform(house.Id()).position;
        Check(graph.Reparent(house.Id(), 1), "Reparent valid subtree");
        Check(Near(before, graph.WorldTransform(house.Id()).position),
            "Reparent preserves world pose");
        auto id = house.Id();
        Check(graph.Place(district.Id(), "house").Id() == id,
            "Placement binding survives reparent");
        graph.Find(id)->SetVisible(false);
        vertices = {{Vec3(5, 0, 0), Vec3(0, 1, 0), Color()}};
        graph.Gather(vertices);
        Check(vertices.empty(), "Invisible actor omitted");
    }

    void UpdateAndDeletion()
    {
        SceneGraph graph;
        auto& group = graph.Place(1, "group", {}, false);
        auto& actor = graph.Place(group.Id(), "resident", {}, false);
        int ticks = 0;
        actor.SetUpdate(
            [&](float)
            {
                ++ticks;
            });
        group.SetVisible(false);
        graph.Update(.016f);
        Check(ticks == 1, "Visibility does not stop simulation");
        group.SetEnabled(false);
        graph.Update(.016f);
        Check(ticks == 1, "Disabled parent stops descendants");
        group.SetEnabled(true);
        ActorId id = actor.Id();
        actor.SetUpdate(
            [&](float)
            {
                graph.Destroy(id);
            });
        graph.Update(.016f);
        Check(!graph.Find(id), "Deferred removal completed");
        Check(graph.IsDestroyed(group.Id(), "resident"),
            "Draw capture cannot resurrect deleted actor");
        graph.AllowRespawn(group.Id(), "resident");
        Check(graph.Place(group.Id(), "resident").Id() != id, "IDs are not reused");
    }

    void StreamingAndReset()
    {
        SceneGraph graph;
        auto& forest = graph.Place(1, "forest", {}, false);
        graph.BeginFrame();
        graph.Touch(forest.Id());
        auto chunk = graph.Place(forest.Id(), "chunk").Id();
        auto tree = graph.Place(chunk, "tree").Id();
        graph.EndFrame();
        graph.BeginFrame();
        // An unvisited scene remains dormant, rather than destroying its children.
        graph.EndFrame();
        Check(graph.Find(tree) != nullptr, "Dormant scene retained");
        graph.BeginFrame();
        graph.Touch(forest.Id());
        graph.EndFrame();
        Check(!graph.Find(chunk) && !graph.Find(tree), "Unloaded chunk destroys its subtree");
        auto replacement = graph.Place(forest.Id(), "chunk").Id();
        Check(replacement > tree, "Returning chunk gets a fresh runtime ID");
        graph.Reset();
        Check(graph.Size() == 1 && graph.Root().Children().empty(),
            "Reset removes all actor state");
        Check(graph.Place(1, "replacement").Id() > replacement, "Reset never reuses stale IDs");
    }
}

int main()
{
    HierarchyAndGeometry();
    UpdateAndDeletion();
    StreamingAndReset();
    std::cout << "Scene graph CPU checks passed.\n";
}
