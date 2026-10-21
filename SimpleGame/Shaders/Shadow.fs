#version 330 core
in float v_Glow;

void main()
{
    if (v_Glow > 0.8)
        discard;
}
