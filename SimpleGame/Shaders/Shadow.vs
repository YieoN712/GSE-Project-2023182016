#version 330 core
layout(location = 0) in vec3 a_Position;
layout(location = 3) in float a_Glow;
layout(location = 4) in float a_Surface;
uniform mat4 u_LightViewProjection;
uniform float u_Time;
out float v_Glow;

void main()
{
    vec3 p = a_Position;
    if (a_Surface == 6.0 || a_Surface == 9.0 || a_Surface == 12.0)
        p.x += sin(u_Time * 1.3 + p.z * 0.7 + p.x * 0.4) * clamp(p.y * 0.025, 0.0, 0.12);
    v_Glow = a_Glow;
    gl_Position = u_LightViewProjection * vec4(p, 1);
}
