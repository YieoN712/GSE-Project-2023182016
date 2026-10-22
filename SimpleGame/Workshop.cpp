#include "stdafx.h"
#include "Workshop.h"
#include "Renderer.h"

Vec3 Workshop::Bed()
{
    return Vec3(-2.5f, UpperHeight, -1.5f);
}

bool Workshop::OnStairs(Vec3 p)
{
    return p.x >= -6.4f && p.x <= -4.9f && p.z >= -3.2f && p.z <= 4.2f;
}

float Workshop::Height(Vec3 p, float previousHeight)
{
    if (OnStairs(p))
        return Clamp((4.2f - p.z) / 7.4f, 0, 1) * UpperHeight;

    return previousHeight > 3 && (p.x > -4.9f || p.z < -3.2f) ? UpperHeight : 0;
}

bool Workshop::UpperBlocked(Vec3 p)
{
    Vec3 bed = Bed();
    return (std::abs(p.x - bed.x) < 1.35f && std::abs(p.z - bed.z) < 1.9f) ||
           (std::abs(p.x - 3) < 1.8f && std::abs(p.z + 3.6f) < .8f) ||
           (std::abs(p.x - 2) < 1.2f && std::abs(p.z - 2) < .75f);
}

void Workshop::DrawStairs(Renderer& r)
{
    r.SetSurface(Surface::Wood);
    for (int i = 0; i < 20; ++i)
    {
        float y = (i + 1) * UpperHeight / 20;
        r.Box(Vec3(-5.65f, y - .08f, 4.2f - (i + .5f) * 7.4f / 20),
            Vec3(1.45f, .16f, 7.4f / 20 + .02f),
            Color(.36f, .27f, .18f));
    }
    for (float x : {-6.35f, -4.95f})
        r.Cylinder(Vec3(x, .85f, 4.2f),
            Vec3(x, UpperHeight + .85f, -3.2f),
            .045f,
            Color(.26f, .20f, .14f));
}

void Workshop::DrawResidence(Renderer& r)
{
    auto fixture = [&](const std::string& name, Vec3 pivot, auto&& draw)
    {
        ActorScope actor(r, name, pivot);
        if (r.BeginModel("workshop_part_" + name, Vec3()))
        {
            draw();
            r.EndModel();
        }
    };
    fixture("upper_floor",
        Vec3(),
        [&]
        {
            r.SetSurface(Surface::Wood);
            r.SetSurface(Surface::Wood);
            r.Box(Vec3(.75f, UpperHeight - .10f, 0),
                Vec3(11.3f, .20f, 10.1f),
                Color(.35f, .27f, .19f));
            r.Box(Vec3(-5.65f, UpperHeight - .10f, -4),
                Vec3(1.5f, .20f, 1.6f),
                Color(.35f, .27f, .19f));
        });
    fixture("bed",
        Bed(),
        [&]
        {
            r.SetSurface(Surface::Wood);
            r.Box(Bed() + Vec3(0, .36f, 0), Vec3(2, .7f, 3.1f), Color(.27f, .20f, .15f));
            r.SetSurface(Surface::Cloth);
            r.Box(Bed() + Vec3(0, .78f, 0), Vec3(1.9f, .18f, 3), Color(.43f, .44f, .39f));
            r.Ellipsoid(Bed() + Vec3(0, .95f, -1), Vec3(.75f, .14f, .35f), Color(.76f, .72f, .60f));
            r.SetSurface(Surface::Wood);
        });
    fixture("desk",
        Vec3(3, UpperHeight, -3.6f),
        [&]
        {
            r.SetSurface(Surface::Wood);
            r.Box(Vec3(3, UpperHeight + .8f, -3.6f), Vec3(3, .16f, 1), Color(.36f, .26f, .17f));
        });
    fixture("chest",
        Vec3(2, UpperHeight, 2),
        [&]
        {
            r.SetSurface(Surface::Wood);
            r.Box(Vec3(2, UpperHeight + .4f, 2), Vec3(1.6f, .8f, .8f), Color(.29f, .22f, .15f));
        });
    fixture("upper_walls",
        Vec3(),
        [&]
        {
            r.SetSurface(Surface::Wood);
            r.SetSurface(Surface::Wood);
            r.Box(Vec3(0, UpperHeight + 1.2f, -5.05f),
                Vec3(12.5f, 2.4f, .16f),
                Color(.34f, .27f, .20f, .65f));
            r.Box(Vec3(-4.85f, UpperHeight + .45f, .7f),
                Vec3(.10f, .9f, 6.8f),
                Color(.32f, .25f, .18f, .45f));
        });
    fixture("upper_window",
        Vec3(2.8f, UpperHeight, -4.94f),
        [&]
        {
            r.SetSurface(Surface::Wood);
            r.SetSurface(Surface::Plain);
            r.Box(Vec3(2.8f, UpperHeight + 1.4f, -4.94f),
                Vec3(2.2f, 1.3f, .05f),
                Color(.66f, .73f, .82f),
                .25f);
        });
    fixture("upper_rug",
        Vec3(.5f, UpperHeight, .7f),
        [&]
        {
            r.SetSurface(Surface::Wood);
            r.SetSurface(Surface::Cloth);
            r.Box(Vec3(.5f, UpperHeight + .015f, .7f),
                Vec3(2.5f, .025f, 2.3f),
                Color(.39f, .29f, .24f));
        });
}
