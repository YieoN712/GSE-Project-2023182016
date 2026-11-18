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
        std::uint8_t surface, joint, weight, padding;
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
        if (!input || std::string(magic, sizeof(magic)) != "GDCHAR01" || count != result.size())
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

    const float stride = std::sin(phase) * motion;
    const float bob = std::sin(phase * 2) * .016f * motion +
                      std::sin(time * 1.7f + position.x) * .006f * (1 - motion);
    const auto task = static_cast<NpcBehavior::Activity>(activity);
    const bool working = task == NpcBehavior::Activity::Repair ||
                         task == NpcBehavior::Activity::Ledger ||
                         task == NpcBehavior::Activity::Gather;
    std::array<JointPose, 5> joints;
    for (std::size_t side = 0; side < 2; ++side)
    {
        const float swing = side == 0 ? stride : -stride;
        float arm = swing * .30f;
        if (motion < .1f && working)
        {
            const float reach = task == NpcBehavior::Activity::Gather ? .45f : .72f;
            arm = -reach + std::sin(time * 3 + float(side)) * .12f;
        }
        joints[1 + side] = Swing(arm, 1.32f, -.008f);

        const float angle = -swing * .36f;
        const float toe = angle >= 0 ? .16f : -.09f;
        const float stanceRise = .87f * (1 - std::cos(angle)) - (toe + .008f) * std::sin(angle);
        const float lift = .07f * (std::max)(0.0f, swing) - stanceRise - bob;
        joints[3 + side] = Swing(angle, .87f, -.008f, lift);
    }

    position.y += bob;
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
        if (vertex.weight != 0)
        {
            const auto& joint = joints[vertex.joint];
            const float weight = vertex.weight / 255.0f;
            const Vec3 posedPoint(point.x,
                point.y * joint.cosAngle - point.z * joint.sinAngle + joint.y,
                point.y * joint.sinAngle + point.z * joint.cosAngle + joint.z);
            const Vec3 posedNormal(normal.x,
                normal.y * joint.cosAngle - normal.z * joint.sinAngle,
                normal.y * joint.sinAngle + normal.z * joint.cosAngle);
            point = point + (posedPoint - point) * weight;
            normal = normal + (posedNormal - normal) * weight;
        }
        poseVertices[i] = {position + rotate(point),
            rotate(normal),
            Color(vertex.albedo[0], vertex.albedo[1], vertex.albedo[2]),
            0,
            float(vertex.surface)};
    }
    renderer.SubmitIndexedMesh(poseVertices, mesh.indices);
    return true;
}
