#version 330 core
in vec2 v_Uv;
uniform vec4 u_Color;
uniform sampler2D u_Texture;
uniform bool u_Textured;
out vec4 FragColor;

void main()
{
    FragColor = u_Color * (u_Textured ? texture(u_Texture, v_Uv) : vec4(1.0));
}
