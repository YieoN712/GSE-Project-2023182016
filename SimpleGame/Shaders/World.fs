#version 330 core
in vec3 v_Position;
in vec3 v_Normal;
in vec4 v_Color;
in float v_Glow;
uniform vec3 u_Target;
uniform vec4 u_Lamps[3];
out vec4 FragColor;
void main()
{
    // Screen-door transparency preserves depth testing on foreground roofs and trees.
    const int bayer[16] = int[16](0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5);
    ivec2 pixel = ivec2(gl_FragCoord.xy) % 4;
    if (v_Color.a < (float(bayer[pixel.y*4+pixel.x])+0.5)/16.0) discard;
    vec3 n = normalize(v_Normal);
    float sun = max(dot(n, normalize(vec3(-0.6,1.0,-0.35))),0.0);
    vec3 lighting = vec3(0.38,0.48,0.54) + vec3(0.75,0.65,0.48)*sun*0.68;
    for(int i=0;i<3;++i)
    {
        vec3 delta = u_Lamps[i].xyz-v_Position;
        float distanceSquared = dot(delta,delta);
        float diffuse = max(dot(n,normalize(delta+vec3(0.001))),0.0);
        lighting += vec3(1.0,0.58,0.21)*u_Lamps[i].w*(0.35+diffuse)*2.8/(1.0+distanceSquared*0.3);
    }
    vec3 color = v_Color.rgb*mix(lighting,vec3(1.6),clamp(v_Glow,0.0,1.0));
    float fog = smoothstep(13.0,37.0,length(v_Position.xz-u_Target.xz))*0.82;
    fog = clamp(fog + max(0.0,0.8-v_Position.y)*0.035,0.0,0.92);
    FragColor = vec4(mix(color,vec3(0.12,0.18,0.21),fog),1.0);
}
