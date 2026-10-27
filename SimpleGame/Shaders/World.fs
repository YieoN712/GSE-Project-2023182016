#version 330 core
in vec3 v_Position;
in vec3 v_Normal;
in vec4 v_Color;
in float v_Glow;
flat in float v_Surface;
uniform vec3 u_Target;
uniform float u_TownBoundary;
uniform vec4 u_Lamps[3];
uniform vec3 u_LampColors[3];
uniform bool u_Interior;
uniform sampler2D u_Shadow;
uniform vec3 u_Eye;
uniform float u_Time;
in vec4 v_ShadowPosition;
out vec4 FragColor;

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x),
        mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x),
        f.y);
}

float shadowVisibility(vec3 n)
{
    vec3 q = v_ShadowPosition.xyz / v_ShadowPosition.w * 0.5 + 0.5;
    if (q.z >= 1.0 || q.z <= 0.0 || any(lessThan(q.xy, vec2(0))) || any(greaterThan(q.xy, vec2(1))))
        return 1.0;
    float bias = max(0.0008 * (1.0 - dot(n, normalize(vec3(-0.6, 1, -0.44)))), 0.00018), lit = 0;
    vec2 texel = 1.0 / vec2(textureSize(u_Shadow, 0));
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            lit += q.z - bias <= texture(u_Shadow, q.xy + vec2(x, y) * texel * 1.25).r ? 1.0 : 0.0;
    return lit / 9.0;
}

void main()
{
    // Screen-door transparency preserves depth testing on foreground roofs and trees.
    const int bayer[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    ivec2 pixel = ivec2(gl_FragCoord.xy) % 4;
    if (v_Color.a < (float(bayer[pixel.y * 4 + pixel.x]) + 0.5) / 16.0)
        discard;
    vec3 n = normalize(v_Normal);
    if (v_Surface == 12.0 && !gl_FrontFacing)
        n = -n;
    vec3 sunDirection = normalize(vec3(-0.6, 1, -0.44));
    float visibility = shadowVisibility(n);
    float sun = max(dot(n, sunDirection), 0.0) * visibility;
    vec3 lighting = u_Interior ? vec3(0.24, 0.25, 0.27) + vec3(0.23, 0.23, 0.21) * sun
                               : vec3(0.38, 0.48, 0.54) + vec3(0.75, 0.65, 0.48) * sun * 0.68;
    for (int i = 0; i < 3; ++i)
    {
        vec3 delta = u_Lamps[i].xyz - v_Position;
        float distanceSquared = dot(delta, delta);
        float diffuse = max(dot(n, normalize(delta + vec3(0.001))), 0.0);
        lighting +=
            u_LampColors[i] * u_Lamps[i].w * (0.35 + diffuse) * 2.8 / (1.0 + distanceSquared * 0.3);
    }
    vec2 uv = abs(n.y) > 0.6 ? v_Position.xz : abs(n.x) > 0.6 ? v_Position.zy : v_Position.xy;
    float surface = 1.0;
    vec3 albedo = v_Color.rgb;
    if (v_Surface > 0.5 && v_Surface < 1.5)
        surface = 0.80 + 0.25 * noise(uv * 5.0) + 0.08 * noise(uv * 31.0);
    else if (v_Surface < 2.5 && v_Surface > 1.5)
    {
        float grain = sin(uv.x * 56.0 + noise(uv * 2.0) * 5.0);
        surface = 0.80 + 0.15 * noise(uv * vec2(3, 22)) + 0.09 * grain;
    }
    else if (v_Surface < 3.5 && v_Surface > 2.5)
        surface = 0.83 + 0.20 * noise(uv * 8.0) + 0.06 * noise(uv * 43.0);
    else if (v_Surface < 4.5 && v_Surface > 3.5)
        surface = 0.91 + 0.06 * sin(uv.x * 95.0) * sin(uv.y * 95.0);
    else if (v_Surface > 4.5 && v_Surface < 5.5)
        surface = 0.85 + 0.14 * noise(uv * 19.0);
    else if (v_Surface == 6.0)
    {
        // Low-contrast soil/grass variation with derivative-filtered blades, avoiding coarse square noise.
        float broad = noise(v_Position.xz * .42), fine = noise(v_Position.xz * 8.0);
        float blade = sin(uv.x * 39.0 + noise(uv * 2.0) * 5.0) * sin(uv.y * 27.0);
        float filtering = 1.0 - smoothstep(.35, 1.2, length(fwidth(uv * 39.0)));
        surface = .91 + .09 * broad + .035 * fine + .022 * blade * filtering;
        if (!u_Interior &&
            (abs(v_Position.x) > u_TownBoundary || abs(v_Position.z) > u_TownBoundary))
        {
            float north =
                abs(v_Position.x - sin((v_Position.z + u_TownBoundary + 1.0) * .035) * 7.0);
            float west = abs(v_Position.x + u_TownBoundary + 12.0 - sin(v_Position.z * .03) * 7.0);
            float crossing =
                abs(v_Position.z + u_TownBoundary + 20.0 - sin(v_Position.x * .045) * 9.0);
            float deep = abs(v_Position.z + u_TownBoundary + 38.0 - sin(v_Position.x * .02) * 13.0);
            float trail = min(min(north, west), min(crossing, deep));
            float dirt = 1.0 - smoothstep(2.15, 2.6, trail);
            surface = mix(surface, .94 + .06 * broad, dirt);
            albedo = mix(albedo, vec3(.33, .28, .20), dirt);
        }
    }
    else if (v_Surface == 9.0)
    {
        float clusters = noise(v_Position.xz * 2.4 + v_Position.y * .7);
        vec2 leafUv = uv * vec2(12.0, 19.0);
        float filtering = 1.0 - smoothstep(.35, 1.2, length(fwidth(leafUv)));
        float leaves = noise(leafUv);
        surface = .91 + .10 * clusters + .055 * (leaves - .5) * filtering;
    }
    else if (v_Surface == 12.0)
        surface = .94 + .05 * noise(uv * 7.0);
    else if (v_Surface == 13.0)
    {
        vec2 bark = vec2(v_Position.x + v_Position.z * .7, v_Position.y);
        float filtering = 1.0 - smoothstep(.4, 1.4, length(fwidth(bark * 28.0)));
        float grain = sin(bark.x * 28.0 + noise(bark * vec2(2.0, .8)) * 3.0);
        surface = .91 + .07 * noise(bark * vec2(3.0, 1.0)) + .035 * grain * filtering;
    }
    else if (v_Surface == 7.0)
    {
        surface = 0.75 + 0.30 * noise(uv * 6.0) + 0.08 * noise(uv * 40.0);
        // Gate aprons lose their paving gradually within ONE earth mesh, with no overlay.
        float join = 0.0;
        if (!u_Interior && abs(v_Position.x) < 7.1)
        {
            if (v_Position.z >= u_TownBoundary + 6.0)
                join = 1.0 - smoothstep(0.0, 6.0, v_Position.z - u_TownBoundary - 6.0);
            if (v_Position.z <= -u_TownBoundary)
                join = 1.0 - smoothstep(0.0, 6.0, -v_Position.z - u_TownBoundary);
        }
        if (!u_Interior && abs(v_Position.z) < 7.1 && abs(v_Position.x) >= u_TownBoundary)
            join = max(join, 1.0 - smoothstep(0.0, 6.0, abs(v_Position.x) - u_TownBoundary));
        float paving = clamp(join * 2.0 + noise(uv * 3.0) * .5 - 1.0, 0.0, 1.0);
        albedo = mix(albedo, vec3(.57, .54, .46), paving);
        vec2 cobble = uv * 2.3;
        cobble.x += mod(floor(cobble.y), 2.0) * .45;
        vec2 f = fract(cobble);
        float edge = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y));
        float stone =
            (.72 + .28 * hash(floor(cobble))) * mix(.40, 1.0, smoothstep(.015, .085, edge));
        surface = mix(surface, stone, paving);
    }
    else if (v_Surface == 15.0)
    {
        float flow = .5 + .5 * sin(v_Position.y * 19.0 + u_Time * 8.0 + v_Position.x * 4.0);
        surface = .85 + .25 * flow;
        albedo = mix(albedo, vec3(.8, .92, .94), flow * .35);
    }
    else if (v_Surface == 8.0)
    {
        vec2 flow = vec2(uv.x + 0.24 * sin(uv.y * 0.12), uv.y - u_Time * 1.25);
        float broad = noise(flow * vec2(1.8, 0.8));
        float ripple = noise(flow * vec2(5.0, 2.6) + vec2(broad * 2.0, u_Time * 0.15));
        float foam = smoothstep(0.76, 0.94, ripple) * 0.17;
        surface = 0.76 + broad * 0.28 + ripple * 0.16 + foam;
        n = normalize(n + vec3((noise(flow + vec2(.1, 0)) - broad) * .08,
                              0,
                              (noise(flow + vec2(0, .1)) - broad) * .08));
    }
    else if (v_Surface == 10.0)
    {
        vec2 tiles = uv * vec2(3, 5);
        tiles.x += mod(floor(tiles.y), 2.0) * 0.5;
        vec2 edge = min(fract(tiles), 1.0 - fract(tiles));
        surface = (0.72 + 0.25 * hash(floor(tiles))) * smoothstep(0.0, 0.035, min(edge.x, edge.y));
    }
    else if (v_Surface == 16.0)
    {
        vec2 bricks = uv * vec2(2.4, 5.5);
        bricks.x += mod(floor(bricks.y), 2.0) * .5;
        vec2 edge = min(fract(bricks), 1.0 - fract(bricks));
        vec2 aa = max(fwidth(bricks), vec2(.012));
        float joint = smoothstep(.025, .025 + aa.x, edge.x) * smoothstep(.045, .045 + aa.y, edge.y);
        float detail = mix(.96, .87 + .15 * hash(floor(bricks)), joint);
        albedo = mix(vec3(.48, .45, .37), albedo, joint);
        surface = detail;
    }
    else if (v_Surface == 17.0)
        surface = 1.0;
    else if (v_Surface == 18.0)
        surface = .75 + .25 * noise(uv * 3.0 + vec2(0.0, u_Time * .4));
    else if (v_Surface == 11.0)
    {
        vec2 cobble = uv * 2.3;
        cobble.x += mod(floor(cobble.y), 2.0) * 0.45;
        vec2 f = fract(cobble);
        float edge = min(min(f.x, 1 - f.x), min(f.y, 1 - f.y));
        surface =
            (0.72 + 0.28 * hash(floor(cobble))) * mix(0.40, 1.0, smoothstep(0.015, 0.085, edge));
    }
    vec3 color = albedo * surface * mix(lighting, vec3(1.6), clamp(v_Glow, 0.0, 1.0));
    float roughness = v_Surface == 5.0                          ? 0.30
                      : (v_Surface == 8.0 || v_Surface == 15.0) ? 0.14
                      : v_Surface == 11.0                       ? 0.48
                                                                : 0.90;
    vec3 halfVector = normalize(normalize(u_Eye - v_Position) + sunDirection);
    color += vec3(0.70, 0.66, 0.53) * pow(max(dot(n, halfVector), 0.0), mix(96.0, 8.0, roughness)) *
             (1.0 - roughness) * visibility * 0.6;
    float fog = smoothstep(45.0, 80.0, length(v_Position.xz - u_Target.xz)) * 0.22;
    if (u_Interior)
        fog = 0.0;
    FragColor = vec4(mix(color, vec3(0.12, 0.18, 0.21), fog), 1.0);
}
