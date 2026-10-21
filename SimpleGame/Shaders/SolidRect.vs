#version 330 core
layout(location = 0) in vec2 a_Position;
layout(location = 1) in vec2 a_Uv;
out vec2 v_Uv;

void main()
{
    v_Uv = a_Uv;
    gl_Position = vec4(a_Position.x / 800.0 - 1.0, 1.0 - a_Position.y / 450.0, 0.0, 1.0);
}
