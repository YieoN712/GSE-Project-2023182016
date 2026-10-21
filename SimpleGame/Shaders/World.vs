#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec4 a_Color;
layout(location = 3) in float a_Glow;
layout(location = 4) in float a_Surface;

uniform mat4 u_ViewProjection;
uniform mat4 u_LightViewProjection;
uniform float u_Time;

out vec3 v_Position;
out vec3 v_Normal;
out vec4 v_Color;
out float v_Glow;
flat out float v_Surface;
out vec4 v_ShadowPosition;

void main()
{
    vec3 p = a_Position;
    if (a_Surface == 6.0 || a_Surface == 9.0 || a_Surface == 12.0)
        p.x += sin(u_Time * 1.3 + p.z * 0.7 + p.x * 0.4) * clamp(p.y * 0.025, 0.0, 0.12);

    v_Position = p;
    v_Normal = a_Normal;
    v_Color = a_Color;
    v_Glow = a_Glow;
    v_Surface = a_Surface;

    gl_Position = u_ViewProjection * vec4(p, 1.0);
    v_ShadowPosition = u_LightViewProjection * vec4(p, 1);
}
