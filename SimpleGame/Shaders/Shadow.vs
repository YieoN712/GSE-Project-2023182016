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
    v_Glow = (a_Surface == 17.0 || a_Surface == 18.0) ? 1.0 : a_Surface == 14.0 ? 0.0 : a_Glow;
    gl_Position = u_LightViewProjection * vec4(p, 1);
}
