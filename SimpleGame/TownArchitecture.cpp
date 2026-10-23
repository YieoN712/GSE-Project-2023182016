#include "stdafx.h"
#include "Town.h"
#include "Renderer.h"
#include <algorithm>

namespace
{
    const Color Iron(.17f, .20f, .21f), Brass(.62f, .44f, .21f), Copper(.51f, .30f, .19f),
        Limestone(.68f, .63f, .51f), Glass(.63f, .72f, .68f);

    void Clock(Renderer& r, Vec3 p, float radius)
    {
        r.SetSurface(Surface::Plain);
        r.SetSurface(Surface::Metal);
        // Clock faces are vertical; a shallow sphere fills the iron bezel.
        r.Ellipsoid(p, Vec3(radius, radius, .045f), Limestone);
        r.Torus(p + Vec3(0, 0, .06f), Vec3(0, 0, 1), radius, .055f, Brass);
        r.Box(p + Vec3(0, radius * .22f, .12f), Vec3(.065f, radius * .60f, .05f), Iron);
        r.Box(p + Vec3(radius * .20f, 0, .12f), Vec3(radius * .55f, .065f, .05f), Iron);
        for (int i = 0; i < 12; ++i)
        {
            float a = i * .523598776f;
            r.Box(p + Vec3(std::sin(a) * radius * .80f, std::cos(a) * radius * .80f, .09f),
                Vec3(.06f, .06f, .04f),
                Iron);
        }
    }

    void Vent(Renderer& r, Vec3 p, float height)
    {
        r.SetSurface(Surface::Metal);
        r.Cylinder(p, p + Vec3(0, height, 0), .17f, Copper);
        r.Torus(p + Vec3(0, height * .7f, 0), Vec3(0, 1, 0), .19f, .04f, Brass);
        r.Cone(p + Vec3(0, height, 0), .32f, .20f, Iron, 10);
        r.SetSurface(Surface::Steam);
        // Fixed low-count geometry; the shader moves/fades every puff together.
        for (int i = 0; i < 3; ++i)
            r.Ellipsoid(p + Vec3(0, height + .35f, 0),
                Vec3(.27f, .22f, .25f),
                Color(.73f, .75f, .72f, .28f),
                float(i) * 1.2f + p.x * .13f);
    }

    Vec3 StallCenter(int side, int row)
    {
        return Vec3(side * (20.0f + (row % 2) * 8), 0, 160.0f + (row / 2) * 9);
    }
}

Town::District Town::DistrictAt(Vec3 p)
{
    if ((std::max)(std::abs(p.x), std::abs(p.z)) > 112)
        return District::Rural;
    if (p.x > 16 && p.z < -28)
        return District::Affluent;
    if (p.x < -20 && p.z > 30)
        return District::Working;
    if (Length(p) < 36)
        return District::Civic;
    return District::Commercial;
}

void Town::DrawArchitecture(Renderer& r, const House& source, size_t index)
{
    District district = DistrictAt(source.center);
    bool noble = district == District::Affluent, rural = district == District::Rural;
    bool working = district == District::Working;
    bool shop = std::wstring(source.name) == L"상점가" || index == 3 || index == 4;
    float w = source.size.x, d = source.size.z, h = source.size.y, front = d * .5f + .04f;
    float variation = float(index % 4) * .035f;
    Color brick = working ? Color(.43f + variation, .30f, .23f)
                  : rural ? Color(.56f, .49f + variation, .36f)
                  : noble ? Color(.72f, .67f, .55f)
                          : Color(.55f + variation, .35f + variation, .26f);
    Color roof = index % 3 == 0 ? Color(.43f, .25f, .18f) : Color(.22f, .28f, .30f);
    if (noble || index == 0 || index == 2)
        roof = Color(.23f, .38f, .37f);
    float roofHeight = rural ? 1.7f : 1.35f;
    r.SetSurface(noble || index == 1 || index == 2 ? Surface::Stone
                 : rural                           ? Surface::Plaster
                                                   : Surface::Brick);
    r.Box(Vec3(0, h * .5f, 0), source.size, brick);
    r.SetSurface(Surface::Stone);
    r.Box(Vec3(0, .22f, 0), Vec3(w + .25f, .44f, d + .25f), Limestone);
    // Cornices and dressed corners replace the medieval diagonal timber frame.
    for (float y : {h * .49f, h - .10f})
    {
        r.Box(Vec3(0, y, 0), Vec3(w + .22f, .18f, d + .22f), Limestone);
    }
    for (int side : {-1, 1})
        r.Box(Vec3(side * (w * .5f - .10f), h * .5f, front), Vec3(.22f, h, .12f), Limestone);
    r.SetSurface(Surface::Slate);
    r.Roof(Vec3(0, h, 0), w + .65f, d + .65f, roofHeight, roof);
    r.SetSurface(Surface::Metal);
    r.Cylinder(Vec3(-w * .5f, h + roofHeight, 0), Vec3(w * .5f, h + roofHeight, 0), .045f, Iron);
    int floors = h > 7.4f ? 3 : h > 4.5f ? 2 : 1;
    int windows = (std::max)(2, int(w / 2.4f));
    for (int floor = 0; floor < floors; ++floor)
        for (int window = 0; window < windows; ++window)
        {
            float x = (window + .5f) * w / windows - w * .5f;
            if (floor == 0 && std::abs(x) < 1)
                continue;
            float y = 1.55f + floor * ((h - 2.75f) / (std::max)(1, floors - 1));
            Vec3 p(x, y, front);
            r.SetSurface(Surface::Plain);
            r.Box(p, Vec3(.85f, 1.22f, .07f), Glass, .12f);
            r.SetSurface(Surface::Stone);
            for (int side : {-1, 1})
                r.Box(p + Vec3(side * .49f, 0, .04f), Vec3(.12f, 1.45f, .16f), Limestone);
            r.Box(p + Vec3(0, .69f, .04f), Vec3(1.1f, .14f, .18f), Limestone);
            r.Box(p + Vec3(0, -.69f, .10f), Vec3(1.16f, .13f, .26f), Limestone);
            r.SetSurface(Surface::Metal);
            r.Box(p + Vec3(0, 0, .09f), Vec3(.045f, 1.22f, .04f), Iron);
            r.Box(p + Vec3(0, .12f, .09f), Vec3(.85f, .045f, .04f), Iron);
            if (noble && floor > 0)
            {
                r.Box(p + Vec3(0, -.37f, .25f), Vec3(1.05f, .045f, .045f), Iron);
                for (int bar = -2; bar <= 2; ++bar)
                    r.Box(p + Vec3(bar * .20f, -.49f, .25f), Vec3(.035f, .29f, .035f), Iron);
            }
        }
    r.SetSurface(Surface::Wood);
    r.Box(Vec3(0, .98f, front), Vec3(1.02f, 1.96f, .12f), Color(.20f, .25f, .24f));
    r.SetSurface(Surface::Stone);
    r.Box(Vec3(0, .15f, front + .40f), Vec3(1.4f, .30f, .80f), Limestone);
    r.SetSurface(Surface::Metal);
    r.Box(Vec3(.30f, .94f, front + .09f), Vec3(.05f, .23f, .05f), Brass);
    // Lantern and downpipe stay on the facade, clear of the public right of way.
    Vec3 lamp(.80f, 2.3f, front + .18f);
    r.Box(lamp, Vec3(.25f, .42f, .25f), Iron);
    r.SetSurface(Surface::Plain);
    r.Box(lamp + Vec3(0, 0, .13f), Vec3(.17f, .28f, .025f), Color(.90f, .65f, .31f), .6f);
    r.SetSurface(Surface::Metal);
    float pipeX = -w * .5f + .35f;
    r.Cylinder(Vec3(pipeX, .3f, front), Vec3(pipeX, h, front), .045f, Copper);
    r.SetSurface(Surface::Brick);
    Vec3 chimney(-w * .25f, h + .75f, -d * .16f);
    r.Box(chimney, Vec3(.65f, 1.5f, .65f), brick);
    r.SetSurface(Surface::Metal);
    r.Box(chimney + Vec3(0, .78f, 0), Vec3(.78f, .12f, .78f), Iron);
    if (shop)
    {
        Color awning = index == 3  ? Color(.24f, .40f, .27f)
                       : index % 2 ? Color(.24f, .38f, .43f)
                                   : Color(.57f, .29f, .18f);
        r.SetSurface(Surface::Cloth);
        r.Box(Vec3(0, 2.30f, front + .34f), Vec3(w * .78f, .12f, .65f), awning);
        r.SetSurface(Surface::Metal);
        r.Box(Vec3(0, 2.7f, front + .08f), Vec3(w * .64f, .35f, .12f), Iron);
        r.Box(Vec3(0, 2.7f, front + .15f), Vec3(w * .50f, .05f, .025f), Brass);
        if (index == 3 || index == 4)
            for (int side : {-1, 1})
            {
                r.SetSurface(index == 3 ? Surface::Foliage : Surface::Cloth);
                r.Ellipsoid(Vec3(side * w * .30f, .70f, front + .18f),
                    index == 3 ? Vec3(.18f, .40f, .18f) : Vec3(.25f, .12f, .17f),
                    index == 3 ? Color(.27f, .43f, .23f) : Color(.70f, .49f, .25f));
            }
    }
    if (noble)
    {
        for (int side : {-1, 1})
        {
            Vec3 planter(side * w * .32f, .30f, front + .15f);
            r.SetSurface(Surface::Stone);
            r.Box(planter, Vec3(.80f, .30f, .36f), Limestone);
            r.SetSurface(Surface::Foliage);
            r.Crown(planter + Vec3(0, .22f, 0), Vec3(.34f, .18f, .18f), Color(.27f, .38f, .23f));
        }
    }
    if (index == 0)
    {
        // Workshop boiler, pressure gauge and gear sign: within the original footprint.
        Vec3 boiler(-w * .32f, 1.1f, front + .12f);
        r.SetSurface(Surface::Metal);
        r.Cylinder(boiler - Vec3(0, .7f, 0), boiler + Vec3(0, .7f, 0), .38f, Copper);
        Clock(r, boiler + Vec3(0, .20f, .37f), .18f);
        Clock(r, Vec3(0, h - .5f, front + .12f), .43f);
        Vent(r, Vec3(-w * .30f, h + .1f, 0), 2.0f);
        r.SetSurface(Surface::Metal);
        Vec3 sign(0, 2.8f, front + .20f);
        r.Torus(sign, Vec3(0, 0, 1), .40f, .09f, Brass);
        for (int i = 0; i < 8; ++i)
        {
            float a = i * .785398163f;
            r.Box(sign + Vec3(std::sin(a) * .48f, std::cos(a) * .48f, 0),
                Vec3(.13f, .13f, .12f),
                Brass);
        }
    }
    else if (index == 1)
    {
        House local = source;
        local.center = Vec3();
        Town::DrawHall(r, local, 1);
    }
    else if (index == 2)
    {
        r.SetSurface(Surface::Metal);
        r.Ellipsoid(Vec3(0, h + .65f, 0), Vec3(w * .32f, 1.8f, d * .32f), Color(.23f, .42f, .40f));
        r.Cylinder(Vec3(0, h + 2.2f, 0), Vec3(0, h + 3.2f, 0), .07f, Brass);
        Clock(r, Vec3(0, h * .70f, front + .08f), .6f);
    }
    else if (index == 5)
    {
        r.SetSurface(Surface::Metal);
        Vec3 wheel(-w * .5f - .15f, 1.8f, 0);
        r.Torus(wheel, Vec3(1, 0, 0), 1.5f, .13f, Copper);
        for (int i = 0; i < 10; ++i)
        {
            float a = i * .628318531f;
            r.Cylinder(wheel,
                wheel + Vec3(0, std::sin(a) * 1.45f, std::cos(a) * 1.45f),
                .055f,
                Iron);
        }
        Vent(r, Vec3(w * .25f, h + .4f, 0), 1.3f);
    }
    else if (!noble && !rural && index % 9 == 0)
        Vent(r, Vec3(0, h + roofHeight, 0), .7f);
}

bool Town::ReservedScenery(Vec3 p)
{
    return (p.z > 151 && p.z < 188 && std::abs(p.x) > 10 && std::abs(p.x) < 42) ||
           (p.x > 60 && p.x < 184 && p.z > 150 && p.z < 211);
}

bool Town::SceneryBlocked(Vec3 p)
{
    for (int side : {-1, 1})
        for (int row = 0; row < 6; ++row)
        {
            Vec3 d = p - StallCenter(side, row);
            if (std::abs(d.x) < 1.82f && std::abs(d.z) < 1.02f)
                return true;
        }
    return false;
}

void Town::DrawVehicle(Renderer& r, Vec3 p, float yaw)
{
    if (!r.Visible(p, 4) || !r.BeginModel("steam_car", p, 1, 1, yaw))
        return;
    r.SetSurface(Surface::Metal);
    r.Box(Vec3(0, .68f, 0), Vec3(1.9f, .52f, 3.9f), Color(.20f, .32f, .30f));
    r.Box(Vec3(0, 1.15f, .30f), Vec3(1.65f, .65f, 1.9f), Color(.24f, .34f, .31f));
    r.Box(Vec3(0, 1.64f, .30f), Vec3(1.85f, .16f, 2.10f), Iron);
    r.Box(Vec3(0, 1.28f, 1.28f), Vec3(1.40f, .40f, .04f), Glass);
    r.Box(Vec3(0, 1.28f, -.68f), Vec3(1.40f, .40f, .04f), Glass);
    for (int side : {-1, 1})
    {
        r.Box(Vec3(side * .84f, 1.28f, .3f), Vec3(.04f, .40f, 1.5f), Glass);
        for (float z : {-1.25f, 1.25f})
        {
            r.Cylinder(Vec3(side * .80f, .42f, z), Vec3(side * 1.05f, .42f, z), .42f, Iron);
            r.Torus(Vec3(side * 1.07f, .42f, z), Vec3(1, 0, 0), .26f, .035f, Brass);
        }
        r.Ellipsoid(Vec3(side * .65f, .83f, 1.98f),
            Vec3(.16f, .16f, .09f),
            Color(.85f, .69f, .40f),
            .3f);
    }
    Vent(r, Vec3(0, .80f, -1.42f), .9f);
    r.EndModel();
}

void Town::DrawOutskirts(Renderer& r)
{
    for (int side : {-1, 1})
        for (int row = 0; row < 6; ++row)
        {
            Vec3 p = StallCenter(side, row);
            ActorScope stall(r, "stall_" + std::to_string(side) + "_" + std::to_string(row), p);
            if (!r.Visible(p, 4) || !r.BeginModel("outer_stall_" + std::to_string(row % 3), p))
                continue;
            r.SetSurface(Surface::Dirt);
            r.Box(Vec3(0, -.015f, 0), Vec3(6, .04f, 7), Color(.42f, .35f, .24f));
            r.SetSurface(Surface::Wood);
            r.Box(Vec3(0, .8f, 0), Vec3(3, .18f, 1.3f), Color(.34f, .27f, .19f));
            for (float x : {-1.4f, 1.4f})
                r.Box(Vec3(x, 1.2f, 0), Vec3(.10f, 2.4f, .10f), Color(.31f, .25f, .18f));
            r.SetSurface(Surface::Cloth);
            r.Roof(Vec3(0, 2.4f, 0),
                3.5f,
                2,
                .5f,
                row % 3 == 0   ? Color(.53f, .29f, .18f)
                : row % 3 == 1 ? Color(.24f, .36f, .39f)
                               : Color(.65f, .58f, .40f));
            r.SetSurface(Surface::Wood);
            r.Box(Vec3(.8f, .22f, 0), Vec3(.7f, .4f, .8f), Color(.48f, .36f, .23f));
            r.EndModel();
        }
    for (int z = 0; z < 2; ++z)
        for (int x = 0; x < 3; ++x)
        {
            const float fieldX[] = {74, 94, 172};
            Vec3 p(fieldX[x], 0, 166.0f + z * 28);
            ActorScope field(r, "field_" + std::to_string(x) + "_" + std::to_string(z), p);
            if (!r.Visible(p, 12) || !r.BeginModel(z == 0 ? "rice_plot" : "dry_plot", p))
                continue;
            r.SetSurface(Surface::Dirt);
            r.Box(Vec3(0, .02f, 0), Vec3(18, .12f, 16), Color(.37f, .31f, .21f));
            r.SetSurface(z == 0 ? Surface::Water : Surface::Dirt);
            r.Box(Vec3(0, .09f, 0),
                Vec3(16.5f, .025f, 14.5f),
                z == 0 ? Color(.24f, .39f, .37f) : Color(.34f, .26f, .17f));
            r.SetSurface(Surface::GrassBlade);
            for (int row = -3; row <= 3; ++row)
                for (int col = -3; col <= 3; ++col)
                    r.GrassTuft(Vec3(col * 2.0f, .12f, row * 1.8f),
                        .30f,
                        z == 0 ? Color(.38f, .48f, .23f) : Color(.58f, .51f, .26f),
                        float(col));
            r.EndModel();
        }
}
