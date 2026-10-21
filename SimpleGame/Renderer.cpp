#include "stdafx.h"
#include "Renderer.h"
#include <Windows.h>
#include <fstream>
#include <sstream>
#include <iostream>
#include <cstddef>
#include <cstring>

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
            if (file) { std::ostringstream stream; stream << file.rdbuf(); return stream.str(); }
        }
        std::ifstream file(name, std::ios::binary);
        if (!file) { std::cerr << "Cannot load shader: " << name << '\n'; return {}; }
        std::ostringstream stream; stream << file.rdbuf(); return stream.str();
    }
}

GLuint Renderer::Program(const char* vertexFile, const char* fragmentFile)
{
    GLuint shaders[2] = {};
    const char* files[2] = { vertexFile, fragmentFile };
    const GLenum types[2] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };
    bool okay = true;
    for (int i = 0; i < 2; ++i)
    {
        std::string source = ReadShader(files[i]);
        if (source.empty()) { okay = false; break; }
        shaders[i] = glCreateShader(types[i]);
        if (!shaders[i]) { okay = false; break; }
        const char* ptr = source.c_str();
        glShaderSource(shaders[i], 1, &ptr, nullptr); glCompileShader(shaders[i]);
        GLint success = 0; glGetShaderiv(shaders[i], GL_COMPILE_STATUS, &success);
        if (!success)
        {
            char log[4096] = {}; glGetShaderInfoLog(shaders[i], sizeof(log), nullptr, log);
            std::cerr << files[i] << ": " << log << '\n'; okay = false; break;
        }
    }
    GLuint program = 0;
    if (okay)
    {
        program = glCreateProgram();
        if (program)
        {
            for (GLuint shader : shaders) glAttachShader(program, shader);
            glLinkProgram(program);
            GLint linked = 0; glGetProgramiv(program, GL_LINK_STATUS, &linked);
            if (!linked)
            {
                char log[4096] = {}; glGetProgramInfoLog(program, sizeof(log), nullptr, log);
                std::cerr << "Shader link failed: " << log << '\n'; glDeleteProgram(program); program = 0;
            }
        }
    }
    for (GLuint shader : shaders) if (shader) glDeleteShader(shader);
    return program;
}
Renderer::Renderer(int w, int h)
{
    Resize(w, h);
    worldProgram = Program("Shaders/World.vs", "Shaders/World.fs");
    uiProgram = Program("Shaders/SolidRect.vs", "Shaders/SolidRect.fs");
    if (!worldProgram || !uiProgram) return;
    viewLocation = glGetUniformLocation(worldProgram, "u_ViewProjection");
    targetLocation = glGetUniformLocation(worldProgram, "u_Target");
    lightLocation = glGetUniformLocation(worldProgram, "u_Lamps[0]");
    lightColorLocation = glGetUniformLocation(worldProgram, "u_LampColors[0]");
    interiorLocation = glGetUniformLocation(worldProgram, "u_Interior");
    uiColorLocation = glGetUniformLocation(uiProgram, "u_Color");
    uiTexturedLocation = glGetUniformLocation(uiProgram, "u_Textured");
    glGenVertexArrays(1, &worldVao); glGenBuffers(1, &worldVbo);
    glBindVertexArray(worldVao); glBindBuffer(GL_ARRAY_BUFFER, worldVbo);
    const int sizes[] = { 3, 3, 4, 1, 1 };
    const size_t offsets[] = { offsetof(Vertex, position), offsetof(Vertex, normal), offsetof(Vertex, color), offsetof(Vertex, glow), offsetof(Vertex, surface) };
    for (GLuint i = 0; i < 5; ++i)
    {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsets[i]));
    }
    glGenVertexArrays(1, &uiVao); glGenBuffers(1, &uiVbo);
    glBindVertexArray(uiVao); glBindBuffer(GL_ARRAY_BUFFER, uiVbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UiVertex), nullptr);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UiVertex), reinterpret_cast<void*>(sizeof(float)*2));
    glBindVertexArray(0); glUseProgram(uiProgram);
    glUniform1i(glGetUniformLocation(uiProgram, "u_Texture"), 0);
    vertices.reserve(100000);
    initialized = worldVao && worldVbo && uiVao && uiVbo;
}
Renderer::~Renderer()
{
    for (const auto& pair : textCache) glDeleteTextures(1, &pair.second.texture);
    if (worldVbo) glDeleteBuffers(1, &worldVbo);
    if (uiVbo) glDeleteBuffers(1, &uiVbo);
    if (worldVao) glDeleteVertexArrays(1, &worldVao);
    if (uiVao) glDeleteVertexArrays(1, &uiVao);
    if (worldProgram) glDeleteProgram(worldProgram);
    if (uiProgram) glDeleteProgram(uiProgram);
}
void Renderer::Resize(int w, int h) { width = (std::max)(1,w); height = (std::max)(1,h); }
void Renderer::BeginWorld(const Vec3& target, float halfHeight, const Vec3* lamps, const bool* lit, const Color* lightColors, bool interior)
{
    vertices.clear(); currentSurface=0; glViewport(0,0,width,height);
    if(interior) glClearColor(0.065f,0.075f,0.085f,1);
    else glClearColor(0.12f,0.18f,0.21f,1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    float aspect = float(width)/float(height);
    Mat4 projection = Mat4::Ortho(-halfHeight*aspect,halfHeight*aspect,-halfHeight,halfHeight,0.1f,130);
    Mat4 vp = projection*Mat4::LookAt(target + Vec3(24,28,24), target);
    glUseProgram(worldProgram); glUniformMatrix4fv(viewLocation,1,GL_FALSE,vp.m);
    glUniform1i(interiorLocation,interior ? 1 : 0);
    glUniform3f(targetLocation,target.x,target.y,target.z);
    float lights[12] = {};
    for (int i=0;i<3;++i)
    {
        lights[i*4]=lamps[i].x; lights[i*4+1]=lamps[i].y; lights[i*4+2]=lamps[i].z;
        lights[i*4+3]=lit[i] ? 1.0f : 0.0f;
    }
    glUniform4fv(lightLocation,3,lights);
    float colors[9]={};
    for(int i=0;i<3;++i)
    {
        Color color=lightColors ? lightColors[i] : Color(1.0f,0.58f,0.21f);
        colors[i*3]=color.r; colors[i*3+1]=color.g; colors[i*3+2]=color.b;
    }
    glUniform3fv(lightColorLocation,3,colors);
}
void Renderer::Triangle(Vec3 a, Vec3 b, Vec3 c, Color color, float glow)
{
    Vec3 normal = Normalize(Cross(b-a,c-a));
    vertices.push_back({a,normal,color,glow,currentSurface}); vertices.push_back({b,normal,color,glow,currentSurface}); vertices.push_back({c,normal,color,glow,currentSurface});
}
void Renderer::Quad(Vec3 a, Vec3 b, Vec3 c, Vec3 d, Color color, float glow)
{ Triangle(a,b,c,color,glow); Triangle(a,c,d,color,glow); }
void Renderer::Box(const Vec3& c, const Vec3& size, Color color, float glow)
{
    Vec3 h = size*0.5f;
    Vec3 p[8] = { c+Vec3(-h.x,-h.y,-h.z),c+Vec3(h.x,-h.y,-h.z),c+Vec3(h.x,-h.y,h.z),c+Vec3(-h.x,-h.y,h.z),
        c+Vec3(-h.x,h.y,-h.z),c+Vec3(h.x,h.y,-h.z),c+Vec3(h.x,h.y,h.z),c+Vec3(-h.x,h.y,h.z) };
    Quad(p[4],p[7],p[6],p[5],color,glow); Quad(p[0],p[1],p[2],p[3],color,glow);
    Quad(p[3],p[2],p[6],p[7],color,glow); Quad(p[1],p[0],p[4],p[5],color,glow);
    Quad(p[2],p[1],p[5],p[6],color,glow); Quad(p[0],p[3],p[7],p[4],color,glow);
}
void Renderer::Roof(const Vec3& c, float w, float d, float h, Color color)
{
    Vec3 a=c+Vec3(-w/2,0,-d/2), b=c+Vec3(w/2,0,-d/2), e=c+Vec3(-w/2,0,d/2), f=c+Vec3(w/2,0,d/2);
    Vec3 l=c+Vec3(-w/2,h,0), r=c+Vec3(w/2,h,0);
    Quad(a,l,r,b,color); Quad(e,f,r,l,color); Triangle(a,e,l,color); Triangle(b,r,f,color);
}
void Renderer::Cone(const Vec3& base, float radius, float h, Color color, int sides, float glow)
{
    for (int i=0;i<sides;++i)
    {
        float a=2*Pi*i/sides, b=2*Pi*(i+1)/sides;
        Vec3 p=base+Vec3(std::cos(a)*radius,0,std::sin(a)*radius), q=base+Vec3(std::cos(b)*radius,0,std::sin(b)*radius);
        Triangle(p,base+Vec3(0,h,0),q,color,glow);
    }
}
void Renderer::Ellipsoid(const Vec3& center, const Vec3& radii, Color color, float glow)
{
    if(radii.x<=0 || radii.y<=0 || radii.z<=0) return;
    const int segments=16, rings=10;
    auto point=[&](int ring,int segment)
    {
        float latitude=-Pi/2+Pi*ring/rings, longitude=2*Pi*segment/segments;
        Vec3 unit(std::cos(latitude)*std::cos(longitude),std::sin(latitude),std::cos(latitude)*std::sin(longitude));
        Vec3 position=center+Vec3(unit.x*radii.x,unit.y*radii.y,unit.z*radii.z);
        Vec3 normal=Normalize(Vec3(unit.x/radii.x,unit.y/radii.y,unit.z/radii.z));
        return Vertex{position,normal,color,glow,currentSurface};
    };
    for(int row=0;row<rings;++row)
        for(int column=0;column<segments;++column)
        {
            Vertex a=point(row,column),b=point(row,column+1),c=point(row+1,column+1),d=point(row+1,column);
            if(row>0) { vertices.push_back(a); vertices.push_back(b); vertices.push_back(c); }
            if(row<rings-1) { vertices.push_back(a); vertices.push_back(c); vertices.push_back(d); }
        }
}
void Renderer::Cylinder(const Vec3& start,const Vec3& end,float radius,Color color,float glow)
{
    Vec3 axis=Normalize(end-start);
    if(Length(axis)<0.5f || radius<=0) return;
    Vec3 tangent=Normalize(Cross(axis,std::abs(axis.y)<0.9f ? Vec3(0,1,0) : Vec3(1,0,0)));
    Vec3 bitangent=Cross(axis,tangent);
    for(int i=0;i<12;++i)
    {
        float a=2*Pi*i/12,b=2*Pi*(i+1)/12;
        Vec3 n1=tangent*std::cos(a)+bitangent*std::sin(a),n2=tangent*std::cos(b)+bitangent*std::sin(b);
        Vertex p{start+n1*radius,n1,color,glow,currentSurface},q{start+n2*radius,n2,color,glow,currentSurface};
        Vertex r{end+n2*radius,n2,color,glow,currentSurface},s{end+n1*radius,n1,color,glow,currentSurface};
        vertices.push_back(p); vertices.push_back(q); vertices.push_back(r);
        vertices.push_back(p); vertices.push_back(r); vertices.push_back(s);
        Triangle(start,start+n2*radius,start+n1*radius,color,glow);
        Triangle(end,end+n1*radius,end+n2*radius,color,glow);
    }
}
void Renderer::Torus(const Vec3& center,const Vec3& normal,float radius,float tubeRadius,Color color,float glow)
{
    Vec3 axis=Normalize(normal);
    if(Length(axis)<0.5f || radius<=0 || tubeRadius<=0) return;
    Vec3 u=Normalize(Cross(axis,std::abs(axis.y)<0.9f ? Vec3(0,1,0) : Vec3(1,0,0))),v=Cross(axis,u);
    auto point=[&](int major,int minor)
    {
        float a=2*Pi*major/24,b=2*Pi*minor/8;
        Vec3 radial=u*std::cos(a)+v*std::sin(a),n=radial*std::cos(b)+axis*std::sin(b);
        return Vertex{center+radial*radius+n*tubeRadius,n,color,glow,currentSurface};
    };
    for(int i=0;i<24;++i)
        for(int j=0;j<8;++j)
        {
            Vertex a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
            vertices.push_back(a); vertices.push_back(b); vertices.push_back(c);
            vertices.push_back(a); vertices.push_back(c); vertices.push_back(d);
        }
}
void Renderer::Disc(const Vec3& c, float radius, Color color, float glow)
{
    for(int i=0;i<32;++i)
    {
        float a=2*Pi*i/32, b=2*Pi*(i+1)/32;
        Triangle(c,c+Vec3(std::cos(b)*radius,0,std::sin(b)*radius),c+Vec3(std::cos(a)*radius,0,std::sin(a)*radius),color,glow);
    }
}
void Renderer::Ring(const Vec3& c, float r, float thickness, Color color, float glow)
{
    for(int i=0;i<40;++i)
    {
        float a=2*Pi*i/40, b=2*Pi*(i+1)/40;
        Vec3 p(std::cos(a),0,std::sin(a)), q(std::cos(b),0,std::sin(b));
        Quad(c+p*r,c+q*r,c+q*(r-thickness),c+p*(r-thickness),color,glow);
    }
}
void Renderer::EndWorld()
{
    glBindVertexArray(worldVao); glBindBuffer(GL_ARRAY_BUFFER,worldVbo);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES,0,static_cast<GLsizei>(vertices.size())); glBindVertexArray(0);
}
void Renderer::BeginHud()
{
    float scale = (std::min)(width/1600.0f,height/900.0f);
    int w=static_cast<int>(1600*scale), h=static_cast<int>(900*scale);
    glViewport((width-w)/2,(height-h)/2,w,h);
    glDisable(GL_DEPTH_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(uiProgram); glBindVertexArray(uiVao); glActiveTexture(GL_TEXTURE0);
}
void Renderer::UiQuad(float x,float y,float w,float h,GLuint texture,Color color)
{
    UiVertex v[] = {{x,y,0,0},{x,y+h,0,1},{x+w,y+h,1,1},{x,y,0,0},{x+w,y+h,1,1},{x+w,y,1,0}};
    glUniform4f(uiColorLocation,color.r,color.g,color.b,color.a);
    glUniform1i(uiTexturedLocation,texture ? 1 : 0); glBindTexture(GL_TEXTURE_2D,texture);
    glBindBuffer(GL_ARRAY_BUFFER,uiVbo); glBufferData(GL_ARRAY_BUFFER,sizeof(v),v,GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES,0,6);
}
void Renderer::Panel(float x,float y,float w,float h,Color color) { UiQuad(x,y,w,h,0,color); }
Renderer::TextTexture Renderer::Rasterize(const std::wstring& text,int size,int wrapWidth)
{
    TextTexture result;
    HDC dc=CreateCompatibleDC(nullptr);
    if (!dc) return result;
    HFONT font=CreateFontW(-size,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Malgun Gothic");
    if (!font) { DeleteDC(dc); return result; }
    HGDIOBJ oldFont=SelectObject(dc,font);
    RECT bounds={0,0,wrapWidth,0}; const UINT flags=DT_LEFT|DT_TOP|DT_WORDBREAK|DT_NOPREFIX;
    DrawTextW(dc,text.c_str(),static_cast<int>(text.size()),&bounds,flags|DT_CALCRECT);
    result.width=(std::max)(1,static_cast<int>(bounds.right)+4); result.height=(std::max)(1,static_cast<int>(bounds.bottom)+4);
    BITMAPINFO info={}; info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth=result.width; info.bmiHeader.biHeight=-result.height;
    info.bmiHeader.biPlanes=1; info.bmiHeader.biBitCount=32; info.bmiHeader.biCompression=BI_RGB;
    void* bits=nullptr; HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
    if (bitmap && bits)
    {
        HGDIOBJ oldBitmap=SelectObject(dc,bitmap);
        size_t pixels=static_cast<size_t>(result.width)*result.height;
        memset(bits,0,pixels*4); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,RGB(255,255,255));
        RECT rect={0,0,result.width,result.height}; DrawTextW(dc,text.c_str(),static_cast<int>(text.size()),&rect,flags); GdiFlush();
        auto* data=static_cast<unsigned char*>(bits);
        for(size_t i=0;i<pixels;++i)
        {
            unsigned char alpha=(std::max)(data[i*4],(std::max)(data[i*4+1],data[i*4+2]));
            data[i*4]=data[i*4+1]=data[i*4+2]=255; data[i*4+3]=alpha;
        }
        glGenTextures(1,&result.texture); glBindTexture(GL_TEXTURE_2D,result.texture);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,result.width,result.height,0,GL_RGBA,GL_UNSIGNED_BYTE,bits);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        SelectObject(dc,oldBitmap);
    }
    if(bitmap) DeleteObject(bitmap);
    SelectObject(dc,oldFont); DeleteObject(font); DeleteDC(dc); return result;
}
void Renderer::Text(float x,float y,const std::wstring& text,int size,Color color,int wrapWidth)
{
    if(text.empty()) return;
    std::wstring key=std::to_wstring(size)+L":"+std::to_wstring(wrapWidth)+L":"+text;
    auto it=textCache.find(key);
    if(it==textCache.end())
    {
        if(textCache.size()>192)
        {
            for(const auto& entry:textCache) glDeleteTextures(1,&entry.second.texture);
            textCache.clear();
        }
        TextTexture texture=Rasterize(text,size,wrapWidth);
        if(!texture.texture) return;
        it=textCache.emplace(key,texture).first;
    }
    UiQuad(x,y,float(it->second.width),float(it->second.height),it->second.texture,color);
}
void Renderer::EndHud() { glBindVertexArray(0); glDisable(GL_BLEND); }
