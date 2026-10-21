#version 330 core
in vec2 v_Uv;
uniform sampler2D u_Scene;
uniform sampler2D u_Bloom;
out vec4 FragColor;

void main()
{
    // Preserve the scene's edges. Only the brightest lamps contribute a restrained glow.
    vec3 c = texture(u_Scene, v_Uv).rgb + texture(u_Bloom, v_Uv).rgb * 0.035;
    c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    c = clamp((c - 0.5) * 1.06 + 0.5, 0.0, 1.0);
    FragColor = vec4(pow(c, vec3(1.0 / 2.2)), 1);
}