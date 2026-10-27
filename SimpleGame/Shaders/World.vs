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
    if (a_Surface == 14.0)
    {
        float seed = a_Glow;
        float phase = u_Time * .65 + seed;
        p.y -= mod(phase, 4.0);
        p.x += sin(phase * 1.7 + seed) * .65 + sin(u_Time * .4) * .4;
        p.z += cos(phase * 1.3 + seed) * .5;
    }
    if (a_Surface == 17.0)
    {
        float phase = mod(u_Time * .55 + a_Glow, 3.6);
        p.y += phase;
        p.x += sin(phase * 1.3 + a_Glow) * phase * .18;
        p.z += cos(phase + a_Glow) * phase * .12;
    }
    if (a_Surface == 18.0)
    {
        float cycle = fract(u_Time * .28 + a_Glow);
        p.z -= cycle * 1.5;
        p.x += sin(u_Time * .8 + a_Glow) * .18;
        p.y += sin(cycle * 3.14159265) * .22;
    }
    if (a_Surface == 15.0)
    {
        p.x += sin(u_Time * 3.0 + p.y * 5.0) * .018;
        p.z += cos(u_Time * 2.7 + p.y * 4.0) * .018;
    }
    if (a_Surface == 8.0)
        p.y += .025 * sin(p.x * 2.1 + p.z * .8 - u_Time * 2.2) +
               .012 * sin(p.z * 3.3 + p.x * .6 + u_Time * 1.6);

    if (a_Surface == 6.0 || a_Surface == 9.0 || a_Surface == 12.0)
        p.x += sin(u_Time * 1.3 + p.z * 0.7 + p.x * 0.4) * clamp(p.y * 0.025, 0.0, 0.12);

    v_Position = p;
    v_Normal = a_Normal;
    v_Color = a_Color;
    if (a_Surface == 14.0)
    {
        float cycle = mod(u_Time * .65 + a_Glow, 4.0);
        v_Color.a *= smoothstep(0.0, .25, cycle) * (1.0 - smoothstep(3.5, 4.0, cycle));
    }
    if (a_Surface == 17.0)
    {
        float cycle = mod(u_Time * .55 + a_Glow, 3.6);
        v_Color.a *= smoothstep(0.0, .3, cycle) * (1.0 - smoothstep(1.1, 3.6, cycle));
    }
    if (a_Surface == 18.0)
    {
        float cycle = fract(u_Time * .28 + a_Glow);
        v_Color.a *= smoothstep(0.0, .15, cycle) * (1.0 - smoothstep(.7, 1.0, cycle));
    }
    v_Glow = (a_Surface == 14.0 || a_Surface == 17.0 || a_Surface == 18.0) ? 0.0 : a_Glow;
    v_Surface = a_Surface;

    gl_Position = u_ViewProjection * vec4(p, 1.0);
    v_ShadowPosition = u_LightViewProjection * vec4(p, 1);
}
