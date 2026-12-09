#include "stdafx.h"
#include "Renderer.h"
#include <Windows.h>
#include <fstream>
#include <sstream>
#include <iostream>
#include <cstddef>
#include <cstring>
#include <iomanip>

namespace
{
    const float Pi = 3.14159265f;

    std::string ReadShader(const char* name)
    {
        wchar_t path[32768] = {};
        DWORD length = GetModuleFileNameW(nullptr, path, 32768);
        if (length > 0 && length < 32768)
        {
            std::wstring full(path);
            full = full.substr(0, full.find_last_of(L"\\/") + 1);
            full += std::wstring(name, name + strlen(name));
            std::ifstream file(full.c_str(), std::ios::binary);
            if (file)
            {
                std::ostringstream stream;
                stream << file.rdbuf();
                return stream.str();
            }
        }
        std::ifstream file(name, std::ios::binary);
        if (!file)
        {
            std::cerr << "Cannot load shader: " << name << '\n';
            return {};
        }
        std::ostringstream stream;
        stream << file.rdbuf();
        return stream.str();
    }
}

GLuint Renderer::Program(const char* vertexFile, const char* fragmentFile)
{
    GLuint shaders[2] = {};
    const char* files[2] = {vertexFile, fragmentFile};
    const GLenum types[2] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER};
    bool okay = true;
    for (int i = 0; i < 2; ++i)
    {
        std::string source = ReadShader(files[i]);
        if (source.empty())
        {
            okay = false;
            break;
        }
        shaders[i] = glCreateShader(types[i]);
        if (!shaders[i])
        {
            okay = false;
            break;
        }
        const char* ptr = source.c_str();
        glShaderSource(shaders[i], 1, &ptr, nullptr);
        glCompileShader(shaders[i]);
        GLint success = 0;
        glGetShaderiv(shaders[i], GL_COMPILE_STATUS, &success);
        if (!success)
        {
            char log[4096] = {};
            glGetShaderInfoLog(shaders[i], sizeof(log), nullptr, log);
            std::cerr << files[i] << ": " << log << '\n';
            okay = false;
            break;
        }
    }
    GLuint program = 0;
    if (okay)
    {
        program = glCreateProgram();
        if (program)
        {
            for (GLuint shader : shaders)
                glAttachShader(program, shader);
            glLinkProgram(program);
            GLint linked = 0;
            glGetProgramiv(program, GL_LINK_STATUS, &linked);
            if (!linked)
            {
                char log[4096] = {};
                glGetProgramInfoLog(program, sizeof(log), nullptr, log);
                std::cerr << "Shader link failed: " << log << '\n';
                glDeleteProgram(program);
                program = 0;
            }
        }
    }
    for (GLuint shader : shaders)
        if (shader)
            glDeleteShader(shader);
    return program;
}

Renderer::Renderer(int w, int h)
{
    Resize(w, h);
    worldProgram = Program("Shaders/World.vs", "Shaders/World.fs");
    uiProgram = Program("Shaders/SolidRect.vs", "Shaders/SolidRect.fs");
    shadowProgram = Program("Shaders/Shadow.vs", "Shaders/Shadow.fs");
    postProgram = Program("Shaders/Fullscreen.vs", "Shaders/Post.fs");
    blurProgram = Program("Shaders/Fullscreen.vs", "Shaders/Blur.fs");
    if (!worldProgram || !uiProgram || !shadowProgram || !postProgram || !blurProgram)
        return;
    viewLocation = glGetUniformLocation(worldProgram, "u_ViewProjection");
    targetLocation = glGetUniformLocation(worldProgram, "u_Target");
    lightLocation = glGetUniformLocation(worldProgram, "u_Lamps[0]");
    lightColorLocation = glGetUniformLocation(worldProgram, "u_LampColors[0]");
    interiorLocation = glGetUniformLocation(worldProgram, "u_Interior");
    uiColorLocation = glGetUniformLocation(uiProgram, "u_Color");
    uiTexturedLocation = glGetUniformLocation(uiProgram, "u_Textured");
    glGenVertexArrays(1, &worldVao);
    glGenBuffers(1, &worldVbo);
    glBindVertexArray(worldVao);
    glBindBuffer(GL_ARRAY_BUFFER, worldVbo);
    const int sizes[] = {3, 3, 4, 1, 1};
    const size_t offsets[] = {offsetof(Vertex, position),
        offsetof(Vertex, normal),
        offsetof(Vertex, color),
        offsetof(Vertex, glow),
        offsetof(Vertex, surface)};
    for (GLuint i = 0; i < 5; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,
            sizes[i],
            GL_FLOAT,
            GL_FALSE,
            sizeof(Vertex),
            reinterpret_cast<void*>(offsets[i]));
    }
    glGenVertexArrays(1, &uiVao);
    glGenBuffers(1, &uiVbo);
    glBindVertexArray(uiVao);
    glBindBuffer(GL_ARRAY_BUFFER, uiVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UiVertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,
        2,
        GL_FLOAT,
        GL_FALSE,
        sizeof(UiVertex),
        reinterpret_cast<void*>(sizeof(float) * 2));
    glBindVertexArray(0);
    glUseProgram(uiProgram);
    glUniform1i(glGetUniformLocation(uiProgram, "u_Texture"), 0);
    glGenVertexArrays(1, &fullscreenVao);
    vertices.reserve(350000);
    glGenQueries(1, &timerQuery);
    initialized = worldVao && worldVbo && uiVao && uiVbo && fullscreenVao && CreateTargets() &&
                  CreateShadowTarget();
}

Renderer::~Renderer()
{
    if (timerQuery)
        glDeleteQueries(1, &timerQuery);
    DeleteTargets();
    glDeleteFramebuffers(1, &shadowFbo);
    glDeleteTextures(1, &shadowDepth);
    glDeleteVertexArrays(1, &fullscreenVao);
    if (shadowProgram)
        glDeleteProgram(shadowProgram);
    if (postProgram)
        glDeleteProgram(postProgram);
    if (blurProgram)
        glDeleteProgram(blurProgram);
    for (const auto& pair : textCache)
        glDeleteTextures(1, &pair.second.texture);
    if (worldVbo)
        glDeleteBuffers(1, &worldVbo);
    if (uiVbo)
        glDeleteBuffers(1, &uiVbo);
    if (worldVao)
        glDeleteVertexArrays(1, &worldVao);
    if (uiVao)
        glDeleteVertexArrays(1, &uiVao);
    if (worldProgram)
        glDeleteProgram(worldProgram);
    if (uiProgram)
        glDeleteProgram(uiProgram);
}

void Renderer::Resize(int w, int h)
{
    int newWidth = (std::max)(1, w), newHeight = (std::max)(1, h);
    if (newWidth == width && newHeight == height)
        return;
    width = newWidth;
    height = newHeight;
    if (initialized)
        CreateTargets();
}

void Renderer::BeginWorld(const Vec3& target,
    float halfHeight,
    const Vec3* lamps,
    const bool* lit,
    const Color* lightColors,
    bool interior)
{
    frameStart = std::chrono::steady_clock::now();
    viewTarget = target;
    viewHalfHeight = halfHeight;
    viewAspect = float(width) / height;
    vertices.clear();
    currentSurface = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, targetsReady ? sceneFbo : 0);
    glViewport(0, 0, width, height);
    if (interior)
        glClearColor(0.065f, 0.075f, 0.085f, 1);
    else
        glClearColor(0.12f, 0.18f, 0.21f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    float aspect = float(width) / float(height);
    Mat4 projection =
        Mat4::Ortho(-halfHeight * aspect, halfHeight * aspect, -halfHeight, halfHeight, 0.1f, 130);
    viewProjection = projection * Mat4::LookAt(target + Vec3(24, 28, 24), target);
    glUseProgram(worldProgram);
    glUniformMatrix4fv(viewLocation, 1, GL_FALSE, viewProjection.m);
    float span = (std::max)(32.0f, halfHeight * aspect * 1.35f);
    lightViewProjection = Mat4::Ortho(-span, span, -span, span, 0.1f, 140) *
                          Mat4::LookAt(target + Vec3(-30, 50, -22), target);
    lightViewProjection.m[12] =
        std::round(lightViewProjection.m[12] * ShadowSize * 0.5f) / (ShadowSize * 0.5f);
    lightViewProjection.m[13] =
        std::round(lightViewProjection.m[13] * ShadowSize * 0.5f) / (ShadowSize * 0.5f);
    glUniformMatrix4fv(glGetUniformLocation(worldProgram, "u_LightViewProjection"),
        1,
        GL_FALSE,
        lightViewProjection.m);
    glUniform1f(glGetUniformLocation(worldProgram, "u_Time"), frameTime);
    glUniform1f(glGetUniformLocation(worldProgram, "u_TownBoundary"), townBoundary);
    glUniform3f(glGetUniformLocation(worldProgram, "u_Eye"),
        target.x + 24,
        target.y + 28,
        target.z + 24);
    glUniform1i(glGetUniformLocation(worldProgram, "u_Shadow"), 3);
    glUniform1i(interiorLocation, interior ? 1 : 0);
    glUniform3f(targetLocation, target.x, target.y, target.z);
    float lights[12] = {};
    for (int i = 0; i < 3; ++i)
    {
        lights[i * 4] = lamps[i].x;
        lights[i * 4 + 1] = lamps[i].y;
        lights[i * 4 + 2] = lamps[i].z;
        lights[i * 4 + 3] = lit[i] ? 1.0f : 0.0f;
    }
    glUniform4fv(lightLocation, 3, lights);
    float colors[9] = {};
    for (int i = 0; i < 3; ++i)
    {
        Color color = lightColors ? lightColors[i] : Color(1.0f, 0.58f, 0.21f);
        colors[i * 3] = color.r;
        colors[i * 3 + 1] = color.g;
        colors[i * 3 + 2] = color.b;
    }
    glUniform3fv(lightColorLocation, 3, colors);
}

void Renderer::Triangle(Vec3 a, Vec3 b, Vec3 c, Color color, float glow)
{
    Vec3 normal = Normalize(Cross(b - a, c - a));
    vertices.push_back({a, normal, color, glow, currentSurface});
    vertices.push_back({b, normal, color, glow, currentSurface});
    vertices.push_back({c, normal, color, glow, currentSurface});
}

void Renderer::Quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color, float glow)
{
    Triangle(a, b, c, color, glow);
    Triangle(a, c, d, color, glow);
}

void Renderer::Box(const Vec3& c, const Vec3& size, Color color, float glow)
{
    ActorScope object(*this, "", c);
    if (!Visible(c, Length(size) * 0.5f))
        return;
    Vec3 h = size * 0.5f;
    Vec3 p[8] = {c + Vec3(-h.x, -h.y, -h.z),
        c + Vec3(h.x, -h.y, -h.z),
        c + Vec3(h.x, -h.y, h.z),
        c + Vec3(-h.x, -h.y, h.z),
        c + Vec3(-h.x, h.y, -h.z),
        c + Vec3(h.x, h.y, -h.z),
        c + Vec3(h.x, h.y, h.z),
        c + Vec3(-h.x, h.y, h.z)};
    Quad(p[4], p[7], p[6], p[5], color, glow);
    Quad(p[0], p[1], p[2], p[3], color, glow);
    Quad(p[3], p[2], p[6], p[7], color, glow);
    Quad(p[1], p[0], p[4], p[5], color, glow);
    Quad(p[2], p[1], p[5], p[6], color, glow);
    Quad(p[0], p[3], p[7], p[4], color, glow);
}

void Renderer::Roof(const Vec3& c, float w, float d, float h, Color color)
{
    ActorScope object(*this, "", c);
    Vec3 a = c + Vec3(-w / 2, 0, -d / 2), b = c + Vec3(w / 2, 0, -d / 2),
         e = c + Vec3(-w / 2, 0, d / 2), f = c + Vec3(w / 2, 0, d / 2);
    Vec3 l = c + Vec3(-w / 2, h, 0), r = c + Vec3(w / 2, h, 0);
    Quad(a, l, r, b, color);
    Quad(e, f, r, l, color);
    Triangle(a, e, l, color);
    Triangle(b, r, f, color);
}

void Renderer::Cone(const Vec3& base, float radius, float h, Color color, int sides, float glow)
{
    ActorScope object(*this, "", base);
    if (!Visible(base + Vec3(0, h * 0.5f, 0), (std::max)(radius, h * 0.5f)))
        return;
    for (int i = 0; i < sides; ++i)
    {
        float a = 2 * Pi * i / sides, b = 2 * Pi * (i + 1) / sides;
        Vec3 p = base + Vec3(std::cos(a) * radius, 0, std::sin(a) * radius),
             q = base + Vec3(std::cos(b) * radius, 0, std::sin(b) * radius);
        Triangle(p, base + Vec3(0, h, 0), q, color, glow);
    }
}

void Renderer::Ellipsoid(const Vec3& center, const Vec3& radii, Color color, float glow)
{
    ActorScope object(*this, "", center);
    if (!Visible(center, (std::max)(radii.x, (std::max)(radii.y, radii.z))))
        return;
    if (radii.x <= 0 || radii.y <= 0 || radii.z <= 0)
        return;
    // Reuse a smooth unit sphere: no trigonometry or topology rebuilding per limb/frame.
    const auto& sphere = modelCache.Get("unit_sphere",
        []
        {
            std::vector<ModelVertex> mesh;
            const int segments = 12, rings = 6;
            auto point = [](int r, int s)
            {
                float a = -Pi / 2 + Pi * r / 6, b = 2 * Pi * s / 12;
                return Vec3(std::cos(a) * std::cos(b), std::sin(a), std::cos(a) * std::sin(b));
            };
            for (int r = 0; r < rings; ++r)
                for (int s = 0; s < segments; ++s)
                {
                    Vec3 a = point(r, s), b = point(r, s + 1), c = point(r + 1, s + 1),
                         d = point(r + 1, s);
                    if (r > 0)
                    {
                        mesh.push_back({a, a, Color(1, 1, 1)});
                        mesh.push_back({b, b, Color(1, 1, 1)});
                        mesh.push_back({c, c, Color(1, 1, 1)});
                    }
                    if (r < rings - 1)
                    {
                        mesh.push_back({a, a, Color(1, 1, 1)});
                        mesh.push_back({c, c, Color(1, 1, 1)});
                        mesh.push_back({d, d, Color(1, 1, 1)});
                    }
                }
            return mesh;
        });
    for (const auto& vertex : sphere)
    {
        const auto& u = vertex.position;
        vertices.push_back({center + Vec3(u.x * radii.x, u.y * radii.y, u.z * radii.z),
            Normalize(Vec3(u.x / radii.x, u.y / radii.y, u.z / radii.z)),
            color,
            glow,
            currentSurface});
    }
}

void Renderer::Cylinder(const Vec3& start, const Vec3& end, float radius, Color color, float glow)
{
    ActorScope object(*this, "", start);
    if (!Visible((start + end) * 0.5f, Length(end - start) * 0.5f + radius))
        return;
    Vec3 axis = Normalize(end - start);
    if (Length(axis) < 0.5f || radius <= 0)
        return;
    Vec3 tangent = Normalize(Cross(axis, std::abs(axis.y) < 0.9f ? Vec3(0, 1, 0) : Vec3(1, 0, 0)));
    Vec3 bitangent = Cross(axis, tangent);
    const auto& circle = modelCache.Get("unit_circle10",
        []
        {
            std::vector<ModelVertex> points;
            for (int i = 0; i <= 10; ++i)
            {
                float a = 2 * Pi * i / 10;
                points.push_back(
                    {Vec3(std::cos(a), std::sin(a), 0), Vec3(0, 0, 1), Color(1, 1, 1)});
            }
            return points;
        });
    for (int i = 0; i < 10; ++i)
    {
        Vec3 n1 = tangent * circle[i].position.x + bitangent * circle[i].position.y,
             n2 = tangent * circle[i + 1].position.x + bitangent * circle[i + 1].position.y;
        Vertex p{start + n1 * radius, n1, color, glow, currentSurface},
            q{start + n2 * radius, n2, color, glow, currentSurface};
        Vertex r{end + n2 * radius, n2, color, glow, currentSurface},
            s{end + n1 * radius, n1, color, glow, currentSurface};
        vertices.push_back(p);
        vertices.push_back(q);
        vertices.push_back(r);
        vertices.push_back(p);
        vertices.push_back(r);
        vertices.push_back(s);
        Triangle(start, start + n2 * radius, start + n1 * radius, color, glow);
        Triangle(end, end + n1 * radius, end + n2 * radius, color, glow);
    }
}

void Renderer::Torus(const Vec3& center,
    const Vec3& normal,
    float radius,
    float tubeRadius,
    Color color,
    float glow)
{
    ActorScope object(*this, "", center);
    if (!Visible(center, radius + tubeRadius))
        return;
    Vec3 axis = Normalize(normal);
    if (Length(axis) < 0.5f || radius <= 0 || tubeRadius <= 0)
        return;
    Vec3 u = Normalize(Cross(axis, std::abs(axis.y) < 0.9f ? Vec3(0, 1, 0) : Vec3(1, 0, 0))),
         v = Cross(axis, u);

    const auto& mesh = modelCache.Get("unit_torus19",
        []
        {
            std::vector<ModelVertex> result;
            auto point = [](int i, int j)
            {
                float a = 2 * Pi * i / 19, b = 2 * Pi * j / 6;
                Vec3 radial(std::cos(a), 0, std::sin(a));
                return ModelVertex{radial,
                    radial * std::cos(b) + Vec3(0, std::sin(b), 0),
                    Color(1, 1, 1)};
            };
            for (int i = 0; i < 19; ++i)
                for (int j = 0; j < 6; ++j)
                {
                    ModelVertex a = point(i, j), b = point(i + 1, j), c = point(i + 1, j + 1),
                                d = point(i, j + 1);
                    result.insert(result.end(), {a, b, c, a, c, d});
                }
            return result;
        });
    for (const auto& p : mesh)
    {
        Vec3 radial = u * p.position.x + v * p.position.z,
             n = u * p.normal.x + axis * p.normal.y + v * p.normal.z;
        vertices.push_back(
            {center + radial * radius + n * tubeRadius, n, color, glow, currentSurface});
    }
}

void Renderer::Disc(const Vec3& c, float radius, Color color, float glow)
{
    ActorScope object(*this, "", c);
    for (int i = 0; i < 32; ++i)
    {
        float a = 2 * Pi * i / 32, b = 2 * Pi * (i + 1) / 32;
        Triangle(c,
            c + Vec3(std::cos(b) * radius, 0, std::sin(b) * radius),
            c + Vec3(std::cos(a) * radius, 0, std::sin(a) * radius),
            color,
            glow);
    }
}

void Renderer::Ring(const Vec3& c, float r, float thickness, Color color, float glow)
{
    ActorScope object(*this, "", c);
    for (int i = 0; i < 40; ++i)
    {
        float a = 2 * Pi * i / 40, b = 2 * Pi * (i + 1) / 40;
        Vec3 p(std::cos(a), 0, std::sin(a)), q(std::cos(b), 0, std::sin(b));
        Quad(c + p * r, c + q * r, c + q * (r - thickness), c + p * (r - thickness), color, glow);
    }
}

void Renderer::EndWorld()
{
    auto submitted = std::chrono::steady_clock::now();
    geometryMs = std::chrono::duration<double, std::milli>(submitted - frameStart).count();
    vertexCount = vertices.size();
    if (timerPending)
    {
        GLint ready = 0;
        glGetQueryObjectiv(timerQuery, GL_QUERY_RESULT_AVAILABLE, &ready);
        if (ready)
        {
            GLuint64 ns = 0;
            glGetQueryObjectui64v(timerQuery, GL_QUERY_RESULT, &ns);
            gpuMs = double(ns) / 1000000;
            timerPending = false;
        }
    }
    timerActive = !timerPending && timerQuery != 0;
    if (timerActive)
        glBeginQuery(GL_TIME_ELAPSED, timerQuery);
    glBindVertexArray(worldVao);
    glBindBuffer(GL_ARRAY_BUFFER, worldVbo);
    glBufferData(GL_ARRAY_BUFFER,
        vertices.size() * sizeof(Vertex),
        vertices.data(),
        GL_STREAM_DRAW);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
    glViewport(0, 0, ShadowSize, ShadowSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(shadowProgram);
    glUniformMatrix4fv(glGetUniformLocation(shadowProgram, "u_LightViewProjection"),
        1,
        GL_FALSE,
        lightViewProjection.m);
    glUniform1f(glGetUniformLocation(shadowProgram, "u_Time"), frameTime);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.0f, 4.0f);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, targetsReady ? sceneFbo : 0);
    glViewport(0, 0, width, height);
    glUseProgram(worldProgram);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, shadowDepth);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(vertices.size()));
    glBindVertexArray(0);
    if (targetsReady)
        Composite();
    if (timerActive)
    {
        glEndQuery(GL_TIME_ELAPSED);
        timerPending = true;
    }
    submitMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - submitted)
            .count();
}

namespace
{
    struct HudViewport
    {
        int x, y, width, height;
    };

    HudViewport FitHud(int width, int height)
    {
        float scale = (std::min)(width / 1600.0f, height / 900.0f);
        int w = (std::max)(1, static_cast<int>(1600 * scale));
        int h = (std::max)(1, static_cast<int>(900 * scale));
        return {(width - w) / 2, (height - h) / 2, w, h};
    }
}

Vec3 Renderer::HudPoint(float x, float y) const
{
    HudViewport viewport = FitHud(width, height);
    int top = height - viewport.y - viewport.height;
    return {(x - viewport.x) * 1600 / viewport.width, (y - top) * 900 / viewport.height, 0};
}

Vec3 Renderer::ProjectToHud(const Vec3& point) const
{
    const float* m = viewProjection.m;
    float x = m[0] * point.x + m[4] * point.y + m[8] * point.z + m[12];
    float y = m[1] * point.x + m[5] * point.y + m[9] * point.z + m[13];
    return HudPoint((x + 1) * width * .5f, (1 - y) * height * .5f);
}

void Renderer::BeginHud()
{
    hudPass = true;
    uiVertices.clear();
    uiCommands.clear();
    HudViewport viewport = FitHud(width, height);
    glViewport(viewport.x, viewport.y, viewport.width, viewport.height);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(uiProgram);
    glBindVertexArray(uiVao);
    glActiveTexture(GL_TEXTURE0);
}

void Renderer::UiQuad(float x, float y, float w, float h, GLuint texture, Color color)
{
    ActorScope object(*this, "", Vec3(x, y, 0));
    if (scene && !actorStack.empty())
    {
        auto id = actorStack.back().id;
        if (!scene->IsVisible(id))
            return;
        auto delta = scene->GeometryTransform(id);
        Vec3 p = delta.Point(Vec3(x, y, 0));
        x = p.x;
        y = p.y;
        float scale = delta.scale;
        w *= scale;
        h *= scale;
    }

    UiVertex v[] = {{x, y, 0, 0},
        {x, y + h, 0, 1},
        {x + w, y + h, 1, 1},
        {x, y, 0, 0},
        {x + w, y + h, 1, 1},
        {x + w, y, 1, 0}};
    AppendUi(v, 6, texture, color);
}

void Renderer::HudDisc(float x, float y, float radius, Color color)
{
    ActorScope object(*this, "", Vec3(x, y, 0));
    if (scene && !actorStack.empty())
    {
        ActorId id = actorStack.back().id;
        if (!scene->IsVisible(id))
        {
            return;
        }
        auto delta = scene->GeometryTransform(id);
        Vec3 center = delta.Point({x, y, 0});
        x = center.x;
        y = center.y;
        radius *= delta.scale;
    }

    constexpr int Sides = 32;
    UiVertex mesh[Sides * 3];
    for (int i = 0; i < Sides; ++i)
    {
        float a = 2 * Pi * i / Sides;
        float b = 2 * Pi * (i + 1) / Sides;
        mesh[i * 3] = {x, y, 0, 0};
        mesh[i * 3 + 1] = {x + radius * std::cos(a), y + radius * std::sin(a), 0, 0};
        mesh[i * 3 + 2] = {x + radius * std::cos(b), y + radius * std::sin(b), 0, 0};
    }
    AppendUi(mesh, Sides * 3, 0, color);
}

void Renderer::AppendUi(const UiVertex* mesh, size_t count, GLuint texture, Color color)
{
    size_t first = uiVertices.size();
    uiVertices.insert(uiVertices.end(), mesh, mesh + count);
    if (!uiCommands.empty())
    {
        auto& last = uiCommands.back();
        if (last.texture == texture && last.color.r == color.r && last.color.g == color.g &&
            last.color.b == color.b && last.color.a == color.a)
        {
            last.count += count;
            return;
        }
    }
    uiCommands.push_back({texture, color, first, count});
}

void Renderer::Panel(float x, float y, float w, float h, Color color)
{
    UiQuad(x, y, w, h, 0, color);
}

Renderer::TextTexture Renderer::Rasterize(const std::wstring& text, int size, int wrapWidth)
{
    TextTexture result;
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc)
        return result;
    HFONT font = CreateFontW(-size,
        0,
        0,
        0,
        FW_NORMAL,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY,
        DEFAULT_PITCH,
        L"Malgun Gothic");
    if (!font)
    {
        DeleteDC(dc);
        return result;
    }
    HGDIOBJ oldFont = SelectObject(dc, font);
    RECT bounds = {0, 0, wrapWidth, 0};
    const UINT flags = DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX;
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &bounds, flags | DT_CALCRECT);
    result.width = (std::max)(1, static_cast<int>(bounds.right) + 4);
    result.height = (std::max)(1, static_cast<int>(bounds.bottom) + 4);
    BITMAPINFO info = {};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = result.width;
    info.bmiHeader.biHeight = -result.height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap && bits)
    {
        HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
        size_t pixels = static_cast<size_t>(result.width) * result.height;
        memset(bits, 0, pixels * 4);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        RECT rect = {0, 0, result.width, result.height};
        DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &rect, flags);
        GdiFlush();
        auto* data = static_cast<unsigned char*>(bits);
        for (size_t i = 0; i < pixels; ++i)
        {
            unsigned char alpha =
                (std::max)(data[i * 4], (std::max)(data[i * 4 + 1], data[i * 4 + 2]));
            data[i * 4] = data[i * 4 + 1] = data[i * 4 + 2] = 255;
            data[i * 4 + 3] = alpha;
        }
        glGenTextures(1, &result.texture);
        glBindTexture(GL_TEXTURE_2D, result.texture);
        glTexImage2D(GL_TEXTURE_2D,
            0,
            GL_RGBA8,
            result.width,
            result.height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            bits);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        SelectObject(dc, oldBitmap);
    }
    if (bitmap)
        DeleteObject(bitmap);
    SelectObject(dc, oldFont);
    DeleteObject(font);
    DeleteDC(dc);
    return result;
}

void Renderer::Text(float x,
    float y,
    const std::wstring& text,
    int size,
    Color color,
    int wrapWidth)
{
    if (text.empty())
        return;
    std::wstring key = std::to_wstring(size) + L":" + std::to_wstring(wrapWidth) + L":" + text;
    auto it = textCache.find(key);
    if (it == textCache.end())
    {
        if (textCache.size() >= 192)
        {
            // Commands are submitted at EndHud; keep their textures alive until then.
            auto oldest = textCache.end();
            for (auto entry = textCache.begin(); entry != textCache.end(); ++entry)
            {
                bool queued = std::any_of(uiCommands.begin(),
                    uiCommands.end(),
                    [&](const UiCommand& command)
                    {
                        return command.texture == entry->second.texture;
                    });
                if (!queued &&
                    (oldest == textCache.end() || entry->second.lastUsed < oldest->second.lastUsed))
                    oldest = entry;
            }
            if (oldest != textCache.end())
            {
                glDeleteTextures(1, &oldest->second.texture);
                textCache.erase(oldest);
            }
        }
        TextTexture texture = Rasterize(text, size, wrapWidth);
        if (!texture.texture)
            return;
        it = textCache.emplace(key, texture).first;
    }
    it->second.lastUsed = ++textUseCounter;
    UiQuad(x, y, float(it->second.width), float(it->second.height), it->second.texture, color);
}

void Renderer::EndHud()
{
    glBindBuffer(GL_ARRAY_BUFFER, uiVbo);
    glBufferData(GL_ARRAY_BUFFER,
        uiVertices.size() * sizeof(UiVertex),
        uiVertices.data(),
        GL_STREAM_DRAW);
    for (const auto& command : uiCommands)
    {
        glUniform4f(uiColorLocation,
            command.color.r,
            command.color.g,
            command.color.b,
            command.color.a);
        glUniform1i(uiTexturedLocation, command.texture ? 1 : 0);
        glBindTexture(GL_TEXTURE_2D, command.texture);
        glDrawArrays(GL_TRIANGLES, GLint(command.first), GLsizei(command.count));
    }
    hudPass = false;
    glBindVertexArray(0);
    glDisable(GL_BLEND);
}

bool Renderer::Visible(const Vec3& p, float radius) const
{
    if (recordingModel || preparingAssets)
        return true;
    Vec3 point = p;
    if (scene && !actorStack.empty())
    {
        ActorId id = actorStack.back().id;
        if (!scene->IsVisible(id))
            return false;
        auto delta = scene->GeometryTransform(id);
        point = delta.Point(p);
        radius *= delta.scale;
    }
    Vec3 d = point - viewTarget;
    float x = (d.x - d.z) * 0.70710678f, y = d.y * 0.771389f - (d.x + d.z) * 0.449977f;
    return std::abs(x) < viewHalfHeight * viewAspect + radius + 3 &&
           std::abs(y) < viewHalfHeight + radius + 3;
}

std::wstring Renderer::Diagnostics() const
{
    auto now = std::chrono::steady_clock::now();
    if (!diagnosticsText.empty() &&
        std::chrono::duration<double>(now - diagnosticsTime).count() < 0.5)
        return diagnosticsText;
    diagnosticsTime = now;
    std::wostringstream out;
    out << std::fixed << std::setprecision(1);
    out << L"업데이트 CPU " << updateMs << L"ms / ";
    out << L"형상 CPU " << geometryMs << L"ms / 제출 CPU " << submitMs << L"ms / 월드 GPU " << gpuMs
        << L"ms\n";
    out << L"정점 " << vertexCount << L" / 월드 패스 2 / 사후처리 3  (HUD 제외)";
    out << L"\n모델 디스크 로드 " << modelCache.loaded << L" / 생성 " << modelCache.generated;
    if (scene)
        out << L" / Actor " << scene->Size();
    diagnosticsText = out.str();
    return diagnosticsText;
}

void Renderer::Crown(Vec3 center, Vec3 radii, Color color, bool conifer)
{
    ActorScope object(*this, "", center);
    if (radii.x <= 0 || radii.y <= 0 || radii.z <= 0)
        return;
    if (!Visible(center, (std::max)(radii.x, (std::max)(radii.y, radii.z))))
        return;

    auto make = [](bool fir)
    {
        std::vector<ModelVertex> mesh;
        auto point = [&](int ring, int segment)
        {
            float y = ring / 8.0f, a = 2 * Pi * segment / 17;
            float lobes = 1 + .045f * std::sin(a * 5) * std::sin(Pi * y) +
                          .025f * std::cos(a * 7) * std::sin(Pi * y);
            float radius = fir ? (1 - y) * (.94f + .18f * std::sin(Pi * y)) : std::sin(Pi * y);
            Vec3 p(std::cos(a) * radius * lobes,
                fir ? 2 * y - 1 : -std::cos(Pi * y),
                std::sin(a) * radius * lobes);
            float slope =
                fir ? (.94f + .18f * std::sin(Pi * y) - (1 - y) * .18f * Pi * std::cos(Pi * y)) *
                          .5f
                    : p.y;
            Vec3 n = fir ? Normalize(Vec3(std::cos(a), slope, std::sin(a))) : Normalize(p);
            return ModelVertex{p, n, Color(1, 1, 1)};
        };
        for (int row = 0; row < 8; ++row)
            for (int col = 0; col < 17; ++col)
            {
                ModelVertex a = point(row, col), b = point(row, col + 1),
                            c = point(row + 1, col + 1), d = point(row + 1, col);
                if (fir || row > 0)
                    mesh.insert(mesh.end(), {a, b, c});
                if (row < 7)
                    mesh.insert(mesh.end(), {a, c, d});
            }
        return mesh;
    };
    const auto& mesh = modelCache.Get(conifer ? "unit_fir" : "unit_crown",
        [&]
        {
            return make(conifer);
        });
    for (const auto& p : mesh)
        vertices.push_back(
            {center + Vec3(p.position.x * radii.x, p.position.y * radii.y, p.position.z * radii.z),
                Normalize(Vec3(p.normal.x / radii.x, p.normal.y / radii.y, p.normal.z / radii.z)),
                color,
                0,
                currentSurface});
}

void Renderer::GrassTuft(Vec3 base, float height, Color color, float angle)
{
    ActorScope object(*this, "", base);
    if (!Visible(base, 1))
        return;
    for (int blade = 0; blade < 3; ++blade)
    {
        float a = angle + blade * 2.399963f;
        Vec3 side(std::cos(a), 0, std::sin(a)), bend(-std::sin(a), 0, std::cos(a));
        Vec3 root = base + side * (blade * .035f),
             middle = root + Vec3(0, height * .58f, 0) + bend * (height * .10f);
        Vec3 tip = root + Vec3(0, height, 0) + bend * (height * .38f);
        float width = height * .12f;
        Quad(root - side * width,
            root + side * width,
            middle + side * width * .55f,
            middle - side * width * .55f,
            color);
        Triangle(middle - side * width * .55f, middle + side * width * .55f, tip, color);
    }
}

void Renderer::SubmitIndexedMesh(const std::vector<ModelVertex>& mesh,
    const std::vector<std::uint16_t>& indices)
{
    for (std::uint16_t index : indices)
        vertices.push_back(mesh[index]);
}

bool Renderer::BeginModel(const std::string& key,
    Vec3 position,
    float scale,
    float alpha,
    float yaw)
{
    bool ownActor = BeginActor("model/" + key + "/" + std::to_string(position.x) + "/" +
                                   std::to_string(position.z),
        position);
    const auto* mesh = modelCache.Find(key);
    if (mesh)
    {
        if (preparingAssets)
        {
            if (preparationRefresh)
                preparationRefresh();
            if (ownActor)
                EndActor();
            return false;
        }
        float c = std::cos(yaw), s = std::sin(yaw);
        auto rotate = [&](Vec3 p)
        {
            return Vec3(p.x * c + p.z * s, p.y, -p.x * s + p.z * c);
        };
        for (auto vertex : *mesh)
        {
            vertex.position = position + rotate(vertex.position) * scale;
            vertex.normal = rotate(vertex.normal);
            vertex.color.a *= alpha;
            vertices.push_back(vertex);
        }
        if (ownActor)
            EndActor();
        return false;
    }
    modelOwnsActor = ownActor;
    modelStart = vertices.size();
    modelKey = key;
    modelPosition = position;
    modelScale = scale;
    modelAlpha = alpha;
    modelYaw = yaw;
    recordingModel = true;
    return true;
}

void Renderer::EndModel()
{
    if (!recordingModel)
        return;
    std::vector<Vertex> mesh(vertices.begin() + modelStart, vertices.end());
    vertices.resize(modelStart);
    recordingModel = false;
    modelCache.Store(modelKey, std::move(mesh));
    BeginModel(modelKey, modelPosition, modelScale, modelAlpha, modelYaw);
    if (modelOwnsActor)
    {
        modelOwnsActor = false;
        EndActor();
    }
}

void Renderer::BeginPreparation(const std::function<void()>& refresh)
{
    vertices.clear();
    preparingAssets = true;
    preparationRefresh = refresh;
}

void Renderer::EndPreparation()
{
    vertices.clear();
    preparationRefresh = {};
    preparingAssets = false;
    currentSurface = 0;
}

ActorScope::ActorScope(Renderer& value, const std::string& name, Vec3 position, bool group)
    : renderer(value), opened(value.BeginActor(name, position, group))
{
}

ActorScope::~ActorScope()
{
    if (opened)
        renderer.EndActor();
}

void Renderer::BeginScene(SceneGraph& graph, ActorId root)
{
    scene = &graph;
    scene->Touch(root);
    actorStack.clear();
    actorStack.push_back({scene->Find(root) ? root : 0, vertices.size(), 0, true});
}

bool Renderer::BeginActor(const std::string& name, Vec3 position, bool group)
{
    if (!scene || recordingModel || actorStack.empty() || actorStack.back().id == 0)
        return false;
    // A model or explicit object owns its component primitives as one mesh.
    if (name.empty() && !actorStack.back().group)
        return false;
    if (name.compare(0, 6, "model/") == 0 && !actorStack.back().group)
        return false;
    auto& parent = actorStack.back();
    if (!hudPass)
        scene->Record(parent.id, parent.start, vertices.size());
    parent.start = vertices.size();
    std::string key = name.empty() ? "part/" + std::to_string(parent.serial++) : name;
    ActorId owner = parent.id;
    bool transient = true;
    if (key.compare(0, 7, "entity/") == 0)
    {
        auto* entities = scene->Find(scene->Root().Id(), "entities");
        if (!entities && scene->IsDestroyed(scene->Root().Id(), "entities"))
        {
            actorStack.push_back({0, vertices.size(), 0, false});
            return true;
        }
        if (!entities)
            entities = &scene->Place(scene->Root().Id(), "entities", {}, false);
        owner = entities->Id();
        key.erase(0, 7);
        transient = false;
        if (auto* existing = scene->Find(owner, key))
            if (existing->Id() == parent.id)
                return false;
    }
    if (scene->IsDestroyed(owner, key))
    {
        actorStack.push_back({0, vertices.size(), 0, false});
        return true;
    }
    Actor& actor = scene->Place(owner, key, {position, 0, 1}, transient);
    actorStack.push_back({actor.Id(), vertices.size(), 0, group});
    return true;
}

void Renderer::EndActor()
{
    if (!scene || actorStack.size() <= 1)
        return;
    auto capture = actorStack.back();
    if (!hudPass)
        scene->Record(capture.id, capture.start, vertices.size());
    actorStack.pop_back();
    actorStack.back().start = vertices.size();
}

void Renderer::EndScene()
{
    if (!scene)
        return;
    while (actorStack.size() > 1)
        EndActor();
    if (!hudPass)
    {
        scene->Record(actorStack.back().id, actorStack.back().start, vertices.size());
        scene->Gather(vertices);
    }
    actorStack.clear();
    scene = nullptr;
}
