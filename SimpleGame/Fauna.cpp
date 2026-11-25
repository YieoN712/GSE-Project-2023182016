#include "stdafx.h"
#include "Fauna.h"
#include "Renderer.h"
#include "Town.h"
#include <Windows.h>
#include <array>
#include <fstream>

namespace
{
    constexpr unsigned Samples = 24, Clips = 3, MaxJoints = 20;

    struct Vertex
    {
        float position[3], normal[3], color[3];
        std::uint32_t joint;
    };

    struct Pose
    {
        float row[3][4];
    };

    static_assert(sizeof(Vertex) == 40 && sizeof(Pose) == 48);

    struct Mesh
    {
        unsigned jointCount = 0;
        std::vector<Vertex> vertices;
        std::vector<std::uint16_t> indices;
        std::vector<Pose> poses;
    };

    using Models = std::array<Mesh, static_cast<unsigned>(Fauna::Species::Count)>;
    Models models;
    std::vector<ModelVertex> posed;

    template <class T> bool Read(std::istream& stream, T* data, std::size_t count)
    {
        return bool(stream.read(reinterpret_cast<char*>(data), count * sizeof(T)));
    }

    bool ReadModels(std::istream& stream, Models& output)
    {
        char magic[8] = {};
        std::uint32_t header[2] = {};
        if (!Read(stream, magic, 8) || std::string(magic, 8) != "GDFAUNA1" ||
            !Read(stream, header, 2) || header[0] != output.size() || header[1] != Samples)
            return false;

        for (auto& mesh : output)
        {
            std::uint32_t counts[3] = {};
            if (!Read(stream, counts, 3) || counts[0] == 0 || counts[0] > 65535 || counts[1] == 0 ||
                counts[1] > 100000 || counts[1] % 3 || counts[2] == 0 || counts[2] > MaxJoints)
                return false;
            mesh.jointCount = counts[2];
            mesh.vertices.resize(counts[0]);
            mesh.indices.resize(counts[1]);
            mesh.poses.resize(Clips * Samples * mesh.jointCount);
            if (!Read(stream, mesh.vertices.data(), mesh.vertices.size()) ||
                !Read(stream, mesh.indices.data(), mesh.indices.size()) ||
                !Read(stream, mesh.poses.data(), mesh.poses.size()))
                return false;

            for (auto index : mesh.indices)
                if (index >= counts[0])
                    return false;
            for (const auto& vertex : mesh.vertices)
            {
                if (vertex.joint >= mesh.jointCount)
                    return false;
                for (unsigned i = 0; i < 3; ++i)
                {
                    if (!(std::abs(vertex.position[i]) <= 4 &&
                            std::abs(vertex.normal[i]) <= 1.01f && vertex.color[i] >= 0 &&
                            vertex.color[i] <= 1))
                        return false;
                }
            }
            for (const auto& pose : mesh.poses)
                for (const auto& row : pose.row)
                    for (float value : row)
                        if (!(std::abs(value) <= 4))
                            return false;
        }
        return stream.peek() == std::char_traits<char>::eof();
    }

    Vec3 Transform(const Pose& pose, const float v[3], bool point)
    {
        const auto apply = [&](unsigned axis)
        {
            const auto& r = pose.row[axis];
            return r[0] * v[0] + r[1] * v[1] + r[2] * v[2] + (point ? r[3] : 0);
        };
        return Vec3(apply(0), apply(1), apply(2));
    }
}

void Fauna::Load()
{
    if (!models[0].vertices.empty())
        return;
    wchar_t executable[32768] = {};
    DWORD size = GetModuleFileNameW(nullptr, executable, 32768);
    if (size == 0 || size >= 32768)
        return;
    std::wstring folder(executable, size);
    folder.resize(folder.find_last_of(L"\\/") + 1);
    std::ifstream file((folder + L"Assets\\Characters\\Ernheim.faunamesh").c_str(),
        std::ios::binary);
    Models loaded;
    if (file && ReadModels(file, loaded))
        models = std::move(loaded);
}

bool Fauna::Draw(Renderer& renderer,
    Species species,
    Vec3 position,
    float yaw,
    float phase,
    float time,
    bool moving,
    bool running,
    float windup,
    bool hit)
{
    const auto& mesh = models[static_cast<unsigned>(species)];
    if (mesh.vertices.empty())
        return false;
    if (renderer.IsPreparing())
        return true;

    constexpr float Turn = 6.28318531f;
    const unsigned clip = moving ? (running ? 2 : 1) : 0;
    const float cycle = std::fmod(moving ? phase : time * 2, Turn) * (Samples / Turn);
    const unsigned frame = static_cast<unsigned>(cycle);
    const float blend = cycle - frame;
    const auto* first = &mesh.poses[(clip * Samples + frame % Samples) * mesh.jointCount];
    const auto* second = &mesh.poses[(clip * Samples + (frame + 1) % Samples) * mesh.jointCount];
    Pose joints[MaxJoints];
    for (unsigned joint = 0; joint < mesh.jointCount; ++joint)
        for (unsigned axis = 0; axis < 3; ++axis)
            for (unsigned column = 0; column < 4; ++column)
            {
                const float start = first[joint].row[axis][column];
                joints[joint].row[axis][column] =
                    start + (second[joint].row[axis][column] - start) * blend;
            }

    const float crouch = windup > 0 ? std::sin(Clamp(windup / .65f, 0, 1) * 3.14159265f) : 0;
    posed.resize(mesh.vertices.size());
    for (std::size_t i = 0; i < mesh.vertices.size(); ++i)
    {
        const auto& vertex = mesh.vertices[i];
        const auto& joint = joints[vertex.joint];
        Vec3 local = Transform(joint, vertex.position, true);
        local.y *= 1 - crouch * .16f;
        Vec3 normal = Transform(joint, vertex.normal, false);
        normal.y /= 1 - crouch * .16f;
        Color color(vertex.color[0], vertex.color[1], vertex.color[2]);
        if (hit)
            color = Color(color.r * .62f + .32f, color.g * .62f + .14f, color.b * .62f + .07f);
        posed[i] = {position + Town::Rotate(local, yaw),
            Town::Rotate(Normalize(normal), yaw),
            color,
            0,
            0};
    }
    renderer.SubmitIndexedMesh(posed, mesh.indices);
    return true;
}
