#include "stdafx.h"
#include "CharacterKit.h"
#include "Characters.h"
#include "NpcBehavior.h"
#include "Renderer.h"
#include <Windows.h>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>

namespace
{
    enum class Outfit
    {
        Player,
        Worker,
        Field,
        Banker,
        Market,
        Ria,
        Guard,
        RelayClient,
        Count
    };

    struct PackedVertex
    {
        float position[3], normal[3], albedo[3];
        std::uint8_t surface, joint, weight, bendWeight;
    };

    static_assert(sizeof(PackedVertex) == 40,
        "Character kit vertex layout differs from its packer");

    struct Mesh
    {
        std::vector<PackedVertex> vertices;
        std::vector<std::uint16_t> indices;
    };

    using Wardrobe = std::array<Mesh, static_cast<std::size_t>(Outfit::Count)>;
    Wardrobe meshes;
    std::vector<ModelVertex> poseVertices;

    std::wstring KitPath()
    {
        wchar_t executable[32768] = {};
        DWORD size = GetModuleFileNameW(nullptr, executable, 32768);
        if (size == 0 || size >= 32768)
            return {};

        std::wstring folder(executable, size);
        folder.resize(folder.find_last_of(L"\\/") + 1);
        return folder + L"Assets\\Characters\\Ernheim.charmesh";
    }

    bool ValidVertex(const PackedVertex& vertex)
    {
        const auto finiteInRange = [](float value, float min, float max)
        {
            return std::isfinite(value) && value >= min && value <= max;
        };
        return vertex.joint < 5 &&
               (vertex.joint != 0 || (vertex.weight == 0 && vertex.bendWeight == 0)) &&
               (vertex.surface == 0 || vertex.surface == 4 || vertex.surface == 5) &&
               std::all_of(
                   std::begin(vertex.position),
                   std::end(vertex.position),
                   [&](float value)
                   {
                       return finiteInRange(value, -3, 3);
                   }) &&
               std::all_of(
                   std::begin(vertex.normal),
                   std::end(vertex.normal),
                   [&](float value)
                   {
                       return finiteInRange(value, -1.01f, 1.01f);
                   }) &&
               std::all_of(
                   std::begin(vertex.albedo),
                   std::end(vertex.albedo),
                   [&](float value)
                   {
                       return finiteInRange(value, 0, 1);
                   });
    }

    bool ReadKit(std::istream& input, Wardrobe& result)
    {
        char magic[8] = {};
        std::uint32_t count = 0;
        input.read(magic, sizeof(magic));
        input.read(reinterpret_cast<char*>(&count), sizeof(count));
        if (!input || std::string(magic, sizeof(magic)) != "GDCHAR02" || count != result.size())
            return false;

        for (auto& mesh : result)
        {
            std::uint32_t sizes[2] = {};
            input.read(reinterpret_cast<char*>(sizes), sizeof(sizes));
            if (!input || sizes[0] == 0 || sizes[0] > 65535 || sizes[1] == 0 || sizes[1] > 100000 ||
                sizes[1] % 3 != 0)
                return false;

            mesh.vertices.resize(sizes[0]);
            mesh.indices.resize(sizes[1]);
            input.read(reinterpret_cast<char*>(mesh.vertices.data()),
                sizes[0] * sizeof(PackedVertex));
            input.read(reinterpret_cast<char*>(mesh.indices.data()),
                sizes[1] * sizeof(std::uint16_t));
            if (!input || !std::all_of(mesh.vertices.begin(), mesh.vertices.end(), ValidVertex) ||
                std::any_of(mesh.indices.begin(),
                    mesh.indices.end(),
                    [&](std::uint16_t index)
                    {
                        return index >= sizes[0];
                    }))
                return false;
        }
        return input.peek() == std::char_traits<char>::eof();
    }

    Outfit SelectOutfit(CharacterRole role, std::size_t variant)
    {
        switch (role)
        {
        case CharacterRole::Player:
            return Outfit::Player;
        case CharacterRole::Ria:
            return Outfit::Ria;
        case CharacterRole::Keeper:
            return Outfit::Worker;
        case CharacterRole::Herbalist:
            return Outfit::Field;
        case CharacterRole::Guard:
            return Outfit::Guard;
        case CharacterRole::Merchant:
            return Outfit::Market;
        case CharacterRole::Banker:
            return Outfit::Banker;
        case CharacterRole::RelayClient:
            return Outfit::RelayClient;
        default:
            constexpr std::array<Outfit, 3> residentOutfits = {Outfit::Worker,
                Outfit::Field,
                Outfit::Market};
            return residentOutfits[variant % residentOutfits.size()];
        }
    }

    struct JointPose
    {
        float sinAngle = 0, cosAngle = 1, y = 0, z = 0;
    };

    JointPose Swing(float angle, float pivotY, float pivotZ, float lift = 0)
    {
        const float s = std::sin(angle), c = std::cos(angle);
        return {s, c, pivotY * (1 - c) + pivotZ * s + lift, pivotZ * (1 - c) - pivotY * s};
    }

    JointPose Combine(const JointPose& parent, const JointPose& child)
    {
        return {parent.sinAngle * child.cosAngle + parent.cosAngle * child.sinAngle,
            parent.cosAngle * child.cosAngle - parent.sinAngle * child.sinAngle,
            parent.cosAngle * child.y - parent.sinAngle * child.z + parent.y,
            parent.sinAngle * child.y + parent.cosAngle * child.z + parent.z};
    }

    Vec3 Apply(const JointPose& pose, Vec3 point, bool normal = false)
    {
        return Vec3(point.x,
            point.y * pose.cosAngle - point.z * pose.sinAngle + (normal ? 0 : pose.y),
            point.y * pose.sinAngle + point.z * pose.cosAngle + (normal ? 0 : pose.z));
    }

    // Matches assets/characters/Character_Rig.py; exported weights share this bind pose.
    float RigHeight(float z)
    {
        constexpr float oldHeight[] = {.245f, .88f, 1.25f, 1.395f, 1.50f};
        constexpr float newHeight[] = {.245f, .925f, 1.28f, 1.43f, 1.50f};
        if (z <= oldHeight[0] || z >= oldHeight[4])
            return z;
        for (int i = 1; i < 5; ++i)
        {
            if (z <= oldHeight[i])
            {
                const float t = (z - oldHeight[i - 1]) / (oldHeight[i] - oldHeight[i - 1]);
                return newHeight[i - 1] + t * (newHeight[i] - newHeight[i - 1]);
            }
        }
        return z;
    }
}

void CharacterKit::Load()
{
    std::ifstream file(KitPath().c_str(), std::ios::binary);
    Wardrobe loaded;
    if (!file || !ReadKit(file, loaded))
    {
        std::cerr << "Character kit unavailable: Assets/Characters/Ernheim.charmesh\n";
        return;
    }

    std::size_t largest = 0;
    for (const auto& mesh : loaded)
        largest = (std::max)(largest, mesh.vertices.size());
    poseVertices.reserve(largest);
    meshes = std::move(loaded);
}

bool CharacterKit::Draw(Renderer& renderer,
    CharacterRole role,
    std::size_t variant,
    Vec3 position,
    Vec3 facing,
    float phase,
    float motion,
    float time,
    int activity)
{
    const auto& mesh = meshes[static_cast<std::size_t>(SelectOutfit(role, variant))];
    if (mesh.vertices.empty())
        return false;

    const float move = Clamp(motion, 0, 1), run = Clamp(motion - 1, 0, 1);
    const float bob = move * (.014f + run * .018f) * (1 - std::cos(2 * phase));
    const auto task = static_cast<NpcBehavior::Activity>(activity);
    float lean = move * (.025f + .10f * run) + (1 - move) * .008f * std::sin(time * 1.7f);
    if (task == NpcBehavior::Activity::Gather)
        lean += .16f * (1 - move);
    std::array<JointPose, 9> joints;
    joints[0] = Swing(lean, RigHeight(.88f), 0, bob);
    for (std::size_t side = 0; side < 2; ++side)
    {
        const float cycle = phase + float(side) * 3.14159265f;
        const float stride = std::sin(cycle) * move;
        const float recoveryPhase = (std::max)(0.0f, std::cos(cycle));
        const float recovery = recoveryPhase * recoveryPhase * move;
        const float oscillation = std::sin(time * 3 + float(side) * .9f);
        float reach = 0, elbow = -.12f;
        switch (task)
        {
        case NpcBehavior::Activity::Repair:
            reach = -.62f + .09f * oscillation;
            elbow = -.72f + .19f * oscillation;
            break;
        case NpcBehavior::Activity::Ledger:
            reach = -.35f;
            elbow = -1.02f + (side ? .10f * oscillation : 0);
            break;
        case NpcBehavior::Activity::Gather:
            reach = -.48f + .12f * oscillation;
            elbow = -.42f + .12f * oscillation;
            break;
        case NpcBehavior::Activity::Teach:
        case NpcBehavior::Activity::Sell:
            reach = side ? -.32f : 0;
            elbow = side ? -.58f + .20f * std::sin(time * 1.8f) : -.12f;
            break;
        case NpcBehavior::Activity::Rest:
            reach = .05f;
            elbow = -.22f;
            break;
        default:
            break;
        }
        const float arm = stride * (.32f + run * .30f) * move + reach * (1 - move);
        const float forearm =
            (-.12f - run * .85f - (std::max)(0.0f, -stride) * .22f) * move + elbow * (1 - move);
        joints[1 + side] = Combine(joints[0], Swing(arm, RigHeight(1.302f), -.007f));
        joints[5 + side] = Combine(joints[1 + side], Swing(forearm, RigHeight(1.095f), -.014f));
        joints[3 + side] =
            Combine(joints[0], Swing(-stride * (.36f + run * .38f), RigHeight(.879f), -.008f));
        joints[7 + side] = Combine(joints[3 + side],
            Swing(recovery * (.72f + run * .65f), RigHeight(.489f), .001f));
        float sole = 100;
        for (float z : {-.09f, .036f, .156f})
            sole = (std::min)(sole, Apply(joints[7 + side], Vec3(0, 0, z)).y);
        const float offset = recovery * (.055f + run * .10f) - sole;
        joints[3 + side].y += offset;
        joints[7 + side].y += offset;
    }

    const Vec3 right(facing.z, 0, -facing.x);
    const auto rotate = [&](Vec3 v)
    {
        return right * v.x + Vec3(0, v.y, 0) + facing * v.z;
    };
    poseVertices.resize(mesh.vertices.size());
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i)
    {
        const auto& vertex = mesh.vertices[i];
        Vec3 point(vertex.position[0], vertex.position[1], vertex.position[2]);
        Vec3 normal(vertex.normal[0], vertex.normal[1], vertex.normal[2]);
        const Vec3 bodyPoint = Apply(joints[0], point);
        const Vec3 bodyNormal = Apply(joints[0], normal, true);
        Vec3 posedPoint = bodyPoint, posedNormal = bodyNormal;
        if (vertex.joint != 0 && vertex.weight != 0)
        {
            const auto& joint = joints[vertex.joint];
            const auto& distal = joints[vertex.joint + 4];
            const float weight = vertex.weight / 255.0f;
            const float bend = vertex.bendWeight / 255.0f;
            const Vec3 upper = Apply(joint, point), lower = Apply(distal, point);
            const Vec3 upperNormal = Apply(joint, normal, true);
            const Vec3 lowerNormal = Apply(distal, normal, true);
            posedPoint = bodyPoint + (upper + (lower - upper) * bend - bodyPoint) * weight;
            posedNormal = bodyNormal +
                          (upperNormal + (lowerNormal - upperNormal) * bend - bodyNormal) * weight;
        }
        poseVertices[i] = {position + rotate(posedPoint),
            rotate(Normalize(posedNormal)),
            Color(vertex.albedo[0], vertex.albedo[1], vertex.albedo[2]),
            0,
            float(vertex.surface)};
    }
    renderer.SubmitIndexedMesh(poseVertices, mesh.indices);
    return true;
}
