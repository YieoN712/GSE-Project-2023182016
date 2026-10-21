#version 330 core
in vec3 v_Position;
in vec3 v_Normal;
in vec4 v_Color;
in float v_Glow;
flat in float v_Surface;
uniform vec3 u_Target;
uniform vec4 u_Lamps[3];
uniform vec3 u_LampColors[3];
uniform bool u_Interior;
out vec4 FragColor;
float hash(vec2 p) { return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453); }
float noise(vec2 p)
{
    vec2 i=floor(p),f=fract(p); f=f*f*(3.0-2.0*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x),f.y);
}
void main()
{
    // Screen-door transparency preserves depth testing on foreground roofs and trees.
    const int bayer[16] = int[16](0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5);
    ivec2 pixel = ivec2(gl_FragCoord.xy) % 4;
    if (v_Color.a < (float(bayer[pixel.y*4+pixel.x])+0.5)/16.0) discard;
    vec3 n = normalize(v_Normal);
    float sun = max(dot(n, normalize(vec3(-0.6,1.0,-0.35))),0.0);
    vec3 lighting = u_Interior ? vec3(0.24,0.25,0.27)+vec3(0.23,0.23,0.21)*sun
        : vec3(0.38,0.48,0.54)+vec3(0.75,0.65,0.48)*sun*0.68;
    for(int i=0;i<3;++i)
    {
        vec3 delta = u_Lamps[i].xyz-v_Position;
        float distanceSquared = dot(delta,delta);
        float diffuse = max(dot(n,normalize(delta+vec3(0.001))),0.0);
        lighting += u_LampColors[i]*u_Lamps[i].w*(0.35+diffuse)*2.8/(1.0+distanceSquared*0.3);
    }
    vec2 uv=abs(n.y)>0.6 ? v_Position.xz : abs(n.x)>0.6 ? v_Position.zy : v_Position.xy;
    float surface=1.0;
    if(v_Surface>0.5 && v_Surface<1.5) surface=0.80+0.25*noise(uv*5.0)+0.08*noise(uv*31.0);
    else if(v_Surface<2.5 && v_Surface>1.5)
    {
        float grain=sin(uv.x*56.0+noise(uv*2.0)*5.0);
        surface=0.80+0.15*noise(uv*vec2(3,22))+0.09*grain;
    }
    else if(v_Surface<3.5 && v_Surface>2.5) surface=0.83+0.20*noise(uv*8.0)+0.06*noise(uv*43.0);
    else if(v_Surface<4.5 && v_Surface>3.5) surface=0.91+0.06*sin(uv.x*95.0)*sin(uv.y*95.0);
    else if(v_Surface>4.5) surface=0.85+0.14*noise(uv*19.0);
    vec3 color = v_Color.rgb*surface*mix(lighting,vec3(1.6),clamp(v_Glow,0.0,1.0));
    float fog = smoothstep(13.0,37.0,length(v_Position.xz-u_Target.xz))*0.82;
    fog = clamp(fog + max(0.0,0.8-v_Position.y)*0.035,0.0,0.92);
    if(u_Interior) fog=0.0;
    FragColor = vec4(mix(color,vec3(0.12,0.18,0.21),fog),1.0);
}
