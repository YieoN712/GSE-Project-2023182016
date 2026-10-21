#version 330 core
in vec2 v_Uv;
uniform sampler2D u_Image;
uniform bool u_Extract;
uniform bool u_Horizontal;
out vec4 FragColor;

vec3 sampleColor(vec2 uv)
{
    vec3 c = texture(u_Image, uv).rgb;
    return u_Extract
               ? c * max(0.0, max(c.r, max(c.g, c.b)) - 0.95) / max(1.0, max(c.r, max(c.g, c.b)))
               : c;
}

void main()
{
    vec2 texel = 1.0 / vec2(textureSize(u_Image, 0));
    vec2 axis = u_Horizontal ? vec2(texel.x, 0) : vec2(0, texel.y);
    vec3 c = sampleColor(v_Uv) * 0.227027;
    c += (sampleColor(v_Uv + axis * 1.384615) + sampleColor(v_Uv - axis * 1.384615)) * 0.316216;
    c += (sampleColor(v_Uv + axis * 3.230769) + sampleColor(v_Uv - axis * 3.230769)) * 0.070270;
    FragColor = vec4(c, 1);
}
