#include "stdafx.h"
#include "ModelCache.h"
#include <Windows.h>
#include <fstream>
#include <cstdint>

namespace
{
    constexpr uint32_t CacheVersion = 7, MaximumVertices = 250000;

    uint32_t Hash(const void* bytes, size_t size)
    {
        uint32_t hash = 2166136261u;
        const auto* data = static_cast<const unsigned char*>(bytes);
        for (size_t i = 0; i < size; ++i)
            hash = (hash ^ data[i]) * 16777619u;
        return hash;
    }

    struct Header
    {
        uint32_t magic, version, count, checksum;
    };
}

std::wstring ModelCache::Path(const std::string& key)
{
    if (key.empty() ||
        key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos)
        return {};
    wchar_t folder[32768] = {};
    DWORD count = GetEnvironmentVariableW(L"LOCALAPPDATA", folder, 32768);
    if (count == 0 || count >= 32768)
        return {};
    std::wstring path = std::wstring(folder) + L"\\GrayDawn";
    if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return {};
    path += L"\\Models_v7";
    if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
        return {};
    return path + L"\\" + std::wstring(key.begin(), key.end()) + L".mesh";
}

bool ModelCache::Read(const std::string& key, std::vector<ModelVertex>& mesh)
{
    std::wstring path = Path(key);
    if (path.empty())
        return false;
    std::ifstream file(path.c_str(), std::ios::binary);
    Header h = {};
    if (!file.read(reinterpret_cast<char*>(&h), sizeof(h)) || h.magic != 0x47444d43u ||
        h.version != CacheVersion || h.count == 0 || h.count > MaximumVertices)
        return false;
    mesh.resize(h.count);
    if (!file.read(reinterpret_cast<char*>(mesh.data()), mesh.size() * sizeof(ModelVertex)) ||
        file.peek() != std::char_traits<char>::eof() ||
        Hash(mesh.data(), mesh.size() * sizeof(ModelVertex)) != h.checksum)
        return false;
    for (const auto& v : mesh)
    {
        const float values[] = {v.position.x,
            v.position.y,
            v.position.z,
            v.normal.x,
            v.normal.y,
            v.normal.z,
            v.color.r,
            v.color.g,
            v.color.b,
            v.color.a,
            v.glow,
            v.surface};
        for (float value : values)
            if (!std::isfinite(value) || std::abs(value) > 1000000)
                return false;
        if (v.surface < 0 || v.surface > 20 || v.color.a < 0 || v.color.a > 1)
            return false;
    }
    ++loaded;
    return true;
}

void ModelCache::Write(const std::string& key, const std::vector<ModelVertex>& mesh)
{
    std::wstring path = Path(key);
    if (path.empty() || mesh.empty() || mesh.size() > MaximumVertices)
        return;
    std::wstring temporary = path + L".tmp";
    HANDLE file = CreateFileW(temporary.c_str(),
        GENERIC_WRITE,
        0,
        nullptr,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return;
    Header h = {0x47444d43u,
        CacheVersion,
        uint32_t(mesh.size()),
        Hash(mesh.data(), mesh.size() * sizeof(ModelVertex))};
    DWORD written = 0, size = DWORD(mesh.size() * sizeof(ModelVertex));
    bool okay = WriteFile(file, &h, sizeof(h), &written, nullptr) && written == sizeof(h);
    if (okay)
        okay = WriteFile(file, mesh.data(), size, &written, nullptr) && written == size;
    if (okay)
        okay = FlushFileBuffers(file) != FALSE;
    CloseHandle(file);
    if (okay)
        okay = MoveFileExW(temporary.c_str(),
                   path.c_str(),
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    if (!okay)
        DeleteFileW(temporary.c_str());
}

const std::vector<ModelVertex>* ModelCache::Find(const std::string& key)
{
    auto found = meshes.find(key);
    if (found != meshes.end())
        return &found->second;
    std::vector<ModelVertex> mesh;
    if (!Read(key, mesh))
        return nullptr;
    return &meshes.emplace(key, std::move(mesh)).first->second;
}

void ModelCache::Store(const std::string& key, std::vector<ModelVertex> mesh)
{
    ++generated;
    Write(key, mesh);
    meshes[key] = std::move(mesh);
}

const std::vector<ModelVertex>& ModelCache::Get(const std::string& key,
    const std::function<std::vector<ModelVertex>()>& build)
{
    if (const auto* mesh = Find(key))
        return *mesh;
    Store(key, build());
    return meshes.find(key)->second;
}
