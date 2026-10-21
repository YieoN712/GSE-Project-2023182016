#version 330 core
layout(location=0) in vec3 a_Position;
layout(location=1) in vec3 a_Normal;
layout(location=2) in vec4 a_Color;
layout(location=3) in float a_Glow;
layout(location=4) in float a_Surface;
uniform mat4 u_ViewProjection;
out vec3 v_Position;
out vec3 v_Normal;
out vec4 v_Color;
out float v_Glow;
flat out float v_Surface;
void main()
{
    v_Position = a_Position; v_Normal = a_Normal; v_Color = a_Color; v_Glow = a_Glow;
    v_Surface = a_Surface;
    gl_Position = u_ViewProjection * vec4(a_Position, 1.0);
}
