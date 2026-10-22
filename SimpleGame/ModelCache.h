#pragma once
#include "Math3D.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

struct ModelVertex
{
    Vec3 position, normal;
    Color color;
    float glow = 0, surface = 0;
};

class ModelCache
{
public:
    const std::vector<ModelVertex>& Get(const std::string& key,
        const std::function<std::vector<ModelVertex>()>& build);
    const std::vector<ModelVertex>* Find(const std::string& key);
    void Store(const std::string& key, std::vector<ModelVertex> mesh);
    int loaded = 0, generated = 0;

private:
    bool Read(const std::string& key, std::vector<ModelVertex>& mesh);
    void Write(const std::string& key, const std::vector<ModelVertex>& mesh);
    std::wstring Path(const std::string& key);
    std::map<std::string, std::vector<ModelVertex>> meshes;
};
