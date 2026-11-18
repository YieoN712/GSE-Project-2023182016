#include "stdafx.h"
#include "Characters.h"
#include "CharacterKit.h"
#include "Renderer.h"
#include "NpcBehavior.h"

void Characters::Draw(Renderer& r,
    Vec3 p,
    Color coat,
    float phase,
    float motion,
    float time,
    CharacterRole role,
    Vec3 facing,
    int activity,
    std::size_t variant)
{
    if (r.IsPreparing())
        return;

    ActorScope actor(r,
        role == CharacterRole::Player ? "entity/player"
        : role == CharacterRole::Ria  ? "entity/npc_0"
                                      : "",
        p);
    if (!r.Visible(p + Vec3(0, 1, 0), 2))
        return;

    facing = Normalize(Vec3(facing.x, 0, facing.z));
    if (Length(facing) < 0.5f)
        facing = Vec3(0, 0, 1);

    if (CharacterKit::Draw(r, role, variant, p, facing, phase, motion, time, activity))
    {
        r.SetSurface(Surface::Plain);
        return;
    }

    if (role == CharacterRole::RelayClient)
        role = CharacterRole::Keeper;
    bool ria = role == CharacterRole::Ria, player = role == CharacterRole::Player;
    Vec3 side = Normalize(Cross(facing, Vec3(0, 1, 0)));
    Color skin(0.74f, 0.57f, 0.44f), leather(0.21f, 0.16f, 0.12f),
        hair = ria ? Color(0.30f, 0.19f, 0.12f) : Color(0.16f, 0.14f, 0.12f);
    Color scarf = ria      ? Color(0.44f, 0.20f, 0.19f)
                  : player ? Color(0.65f, 0.48f, 0.25f)
                           : Color(0.35f, 0.32f, 0.25f);
    Vec3 base =
        p +
        Vec3(0, std::sin(phase * 2) * 0.022f * motion + std::sin(time * 1.7f + p.x) * 0.009f, 0);
    r.SetSurface(Surface::Cloth);
    for (int i = 0; i < 2; ++i)
    {
        float sign = i ? 1.0f : -1.0f, swing = std::sin(phase) * sign * motion;
        Vec3 hip = base + side * (sign * 0.13f) + Vec3(0, 0.68f, 0);
        Vec3 knee =
            base + side * (sign * 0.14f) + facing * (swing * 0.12f + 0.03f) + Vec3(0, 0.40f, 0);
        Vec3 ankle = p + side * (sign * 0.14f) + facing * (swing * 0.22f) +
                     Vec3(0, 0.13f + (std::max)(0.0f, swing) * 0.11f, 0);
        r.Cylinder(hip, knee, 0.105f, coat);
        r.Ellipsoid(knee, Vec3(0.11f, 0.12f, 0.11f), coat);
        r.Cylinder(knee, ankle, 0.085f, leather);
        r.Ellipsoid(ankle + facing * 0.045f, Vec3(0.115f, 0.115f, 0.18f), leather);
        Vec3 shoulder = base + side * (sign * (ria ? 0.245f : 0.29f)) + Vec3(0, 1.10f, 0);
        Vec3 elbow = base + side * (sign * 0.33f) + facing * (-swing * 0.11f) + Vec3(0, 0.87f, 0);
        Vec3 hand =
            base + side * (sign * 0.34f) + facing * (-swing * 0.19f + 0.03f) + Vec3(0, 0.67f, 0);
        bool gather = activity == int(NpcBehavior::Activity::Gather);
        if (motion < .1f && (gather || activity == int(NpcBehavior::Activity::Repair) ||
                                activity == int(NpcBehavior::Activity::Ledger)))
            hand = hand + facing * (.18f + .08f * std::sin(time * 2.1f + sign)) +
                   Vec3(0, gather ? -.12f : .22f, 0);
        r.Ellipsoid(shoulder, Vec3(0.13f, 0.16f, 0.13f), coat);
        r.Cylinder(shoulder, elbow, 0.095f, coat);
        r.Ellipsoid(elbow, Vec3(0.10f, 0.10f, 0.10f), coat);
        r.Cylinder(elbow, hand, 0.075f, coat);
        r.Ellipsoid(hand, Vec3(0.082f, 0.11f, 0.075f), skin);
    }
    r.Ellipsoid(base + Vec3(0, 0.72f, 0), Vec3(ria ? 0.28f : 0.31f, 0.22f, 0.23f), coat);
    r.Ellipsoid(base + Vec3(0, 0.99f, 0), Vec3(ria ? 0.245f : 0.28f, 0.33f, 0.22f), coat);
    if (ria)
        r.Cone(base + Vec3(0, 0.48f, 0), 0.34f, 0.65f, coat, 16);
    r.Torus(base + Vec3(0, 0.78f, 0), Vec3(0, 1, 0), ria ? 0.24f : 0.27f, 0.035f, leather);
    r.Cylinder(base + Vec3(0, 1.19f, 0), base + Vec3(0, 1.37f, 0), 0.09f, skin);
    r.SetSurface(Surface::Plain);
    r.Ellipsoid(base + Vec3(0, 1.50f, 0), Vec3(0.215f, 0.265f, 0.205f), skin);
    r.Ellipsoid(base - facing * 0.035f + Vec3(0, 1.67f, 0), Vec3(0.23f, 0.14f, 0.22f), hair);
    for (int sign = -1; sign <= 1; sign += 2)
    {
        r.Ellipsoid(base + side * (sign * 0.21f) + Vec3(0, 1.50f, 0),
            Vec3(0.045f, 0.075f, 0.05f),
            skin);
        r.Ellipsoid(base + facing * 0.193f + side * (sign * 0.075f) + Vec3(0, 1.54f, 0),
            Vec3(0.026f, 0.032f, 0.025f),
            Color(0.10f, 0.13f, 0.13f));
        if (ria)
            r.Cylinder(base - facing * 0.10f + side * (sign * 0.15f) + Vec3(0, 1.63f, 0),
                base - facing * 0.15f + side * (sign * 0.18f) + Vec3(0, 1.22f, 0),
                0.075f,
                hair);
    }
    r.Ellipsoid(base + facing * 0.22f + Vec3(0, 1.46f, 0), Vec3(0.042f, 0.056f, 0.045f), skin);
    r.SetSurface(Surface::Cloth);
    r.Torus(base + Vec3(0, 1.27f, 0), Vec3(0, 1, 0), 0.16f, 0.055f, scarf);
    for (int i = 0; i < 3; ++i)
        r.Ellipsoid(base + facing * 0.22f + Vec3(0, 1.09f - i * 0.12f, 0),
            Vec3(0.022f, 0.022f, 0.025f),
            Color(0.55f, 0.42f, 0.24f));
    if (ria)
    {
        r.Ellipsoid(base - facing * 0.12f + Vec3(0, 1.18f, 0),
            Vec3(0.30f, 0.15f, 0.25f),
            Color(0.24f, 0.33f, 0.31f));
        r.Cylinder(base + side * 0.18f + facing * 0.21f + Vec3(0, 1.19f, 0),
            base - side * 0.22f + facing * 0.22f + Vec3(0, 0.77f, 0),
            0.032f,
            leather);
        r.Ellipsoid(base - side * 0.30f + Vec3(0, 0.75f, 0), Vec3(0.16f, 0.20f, 0.12f), leather);
        r.Cylinder(base - facing * 0.20f + Vec3(0, 1.56f, 0),
            base - facing * 0.23f + Vec3(0, 1.12f, 0),
            0.055f,
            hair);
    }
    if (role == CharacterRole::Keeper)
        r.Ellipsoid(base + facing * 0.19f + Vec3(0, 0.84f, 0),
            Vec3(0.24f, 0.34f, 0.08f),
            Color(0.38f, 0.25f, 0.15f));
    if (role == CharacterRole::Herbalist)
    {
        r.Ellipsoid(base - facing * 0.10f + Vec3(0, 1.36f, 0),
            Vec3(0.31f, 0.17f, 0.26f),
            Color(0.29f, 0.36f, 0.20f));
        r.Ellipsoid(base + side * 0.31f + Vec3(0, 0.82f, 0),
            Vec3(0.09f, 0.14f, 0.09f),
            Color(0.26f, 0.44f, 0.32f));
    }
    if (role == CharacterRole::Guard)
    {
        r.SetSurface(Surface::Metal);
        r.Ellipsoid(base + Vec3(0, 1.69f, 0),
            Vec3(0.25f, 0.17f, 0.24f),
            Color(0.30f, 0.34f, 0.34f));
        r.Cylinder(base + side * 0.52f, base + side * 0.52f + Vec3(0, 2.1f, 0), 0.035f, leather);
        r.Cone(base + side * 0.52f + Vec3(0, 2.0f, 0), 0.075f, 0.28f, Color(0.46f, 0.49f, 0.46f));
    }
    if (player)
    {
        r.Ellipsoid(base - facing * 0.23f + Vec3(0, 1.02f, 0), Vec3(0.24f, 0.29f, 0.14f), leather);
        r.Cylinder(base + side * 0.22f + facing * 0.19f + Vec3(0, 1.21f, 0),
            base - side * 0.20f + facing * 0.23f + Vec3(0, 0.79f, 0),
            0.035f,
            leather);
        r.Ellipsoid(base + side * 0.30f + Vec3(0, 0.78f, 0), Vec3(0.13f, 0.19f, 0.12f), leather);
    }
    if (role == CharacterRole::Merchant)
    {
        r.SetSurface(Surface::Cloth);
        r.Ellipsoid(base + facing * .20f + Vec3(0, .86f, 0),
            Vec3(.24f, .33f, .06f),
            Color(.65f, .55f, .39f));
        r.Ellipsoid(base + Vec3(0, 1.74f, 0), Vec3(.25f, .10f, .23f), Color(.65f, .55f, .39f));
    }
    if (role == CharacterRole::Banker)
    {
        r.SetSurface(Surface::Cloth);
        Color felt(.17f, .20f, .22f);
        r.Cylinder(base + Vec3(0, 1.74f, 0), base + Vec3(0, 2.02f, 0), .22f, felt);
        r.Ellipsoid(base + Vec3(0, 1.73f, 0), Vec3(.31f, .035f, .29f), felt);
        r.SetSurface(Surface::Plain);
        r.Box(base + facing * .36f + Vec3(0, .97f, 0),
            Vec3(.30f, .08f, .23f),
            Color(.29f, .18f, .12f));
        for (int sign : {-1, 1})
            r.Torus(base + facing * .21f + side * (sign * .07f) + Vec3(0, 1.54f, 0),
                facing,
                .052f,
                .009f,
                Color(.65f, .52f, .28f));
    }
    if (role == CharacterRole::Resident || player || role == CharacterRole::Keeper)
    {
        r.SetSurface(Surface::Cloth);
        r.Ellipsoid(base + Vec3(0, 1.77f, 0), Vec3(.25f, .10f, .24f), coat);
        r.Ellipsoid(base + facing * .17f + Vec3(0, 1.73f, 0), Vec3(.22f, .025f, .18f), leather);
        if (player || role == CharacterRole::Keeper)
        {
            r.SetSurface(Surface::Metal);
            for (int sign : {-1, 1})
                r.Torus(base + facing * .20f + side * (sign * .085f) + Vec3(0, 1.77f, 0),
                    facing,
                    .060f,
                    .018f,
                    Color(.61f, .43f, .21f));
        }
    }
    r.SetSurface(Surface::Plain);
}
