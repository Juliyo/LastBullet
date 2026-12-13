#pragma once
// GLSL 3.30 programs. Scene shading is HDR; the composite pass tone maps.
namespace lb::gl
{
inline constexpr int kMaxLights = 40;

constexpr auto litVertex = R"GLSL(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec3 vertexNormal;
in vec4 vertexTangent;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 lightVP;
out vec3 fragPosition;
out vec2 fragTexCoord;
out vec3 fragNormal;
out vec4 fragTangent;
out vec4 fragShadow;
void main() {
    vec4 world = matModel * vec4(vertexPosition, 1.0);
    fragPosition = world.xyz;
    fragTexCoord = vertexTexCoord;
    // Some soldier vertices have no normal: never normalize a zero vector.
    vec3 normal = (matNormal * vec4(vertexNormal, 0.0)).xyz;
    fragNormal = dot(normal, normal) > 1e-8 ? normalize(normal) : vec3(0.0, 1.0, 0.0);
    fragTangent = vec4((matModel * vec4(vertexTangent.xyz, 0.0)).xyz, vertexTangent.w);
    fragShadow = lightVP * world;
    gl_Position = mvp * vec4(vertexPosition, 1.0);
}
)GLSL";

constexpr auto litFragment = R"GLSL(#version 330
#define MAX_LIGHTS 40
in vec3 fragPosition;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragTangent;
in vec4 fragShadow;
uniform sampler2D texture0;     // albedo
uniform sampler2D texture1;     // specular intensity
uniform sampler2D texture2;     // tangent space normal
uniform sampler2D emissionMap;
uniform sampler2D shadowMap;
uniform vec4 colDiffuse;
uniform vec3 viewPos;
uniform vec3 sunDir;            // towards the light
uniform vec3 sunColor;
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float emissiveGain;
uniform float shadowTexel;
uniform int lightCount;
uniform vec4 lightPos[MAX_LIGHTS];   // xyz, range
uniform vec4 lightColor[MAX_LIGHTS]; // rgb * intensity
uniform vec4 lightDir[MAX_LIGHTS];   // xyz, cos(outer cone) or -2 for point lights
uniform vec4 tint;                   // overlay colour (rgb) and strength (a)
uniform float teamHue;               // < 0: keep the original blue soldier
uniform vec4 rim;                    // fresnel rim colour (rgb) and strength (a): soldiers read from afar
out vec4 finalColor;

const float PI = 3.14159265;

vec3 rgb2hsv(vec3 c) {
    vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 p = mix(vec4(c.bg, K.wz), vec4(c.gb, K.xy), step(c.b, c.g));
    vec4 q = mix(vec4(p.xyw, c.r), vec4(c.r, p.yzx), step(p.x, c.r));
    float d = q.x - min(q.w, q.y);
    return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + 1e-10)), d / (q.x + 1e-10), q.x);
}
vec3 hsv2rgb(vec3 c) {
    vec3 p = abs(fract(c.xxx + vec3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

float shadowFactor(vec3 n) {
    vec3 p = fragShadow.xyz / fragShadow.w * 0.5 + 0.5;
    if (p.x <= 0.0 || p.x >= 1.0 || p.y <= 0.0 || p.y >= 1.0 || p.z >= 1.0) return 1.0;
    float bias = max(0.0009 * (1.0 - dot(n, sunDir)), 0.00025);
    float lit = 0.0;
    for (int x = -2; x <= 2; x++)
        for (int y = -2; y <= 2; y++) {
            float d = texture(shadowMap, p.xy + vec2(x, y) * shadowTexel).r;
            lit += p.z - bias > d ? 0.0 : 1.0;
        }
    return lit / 25.0;
}

float distributionGGX(float nh, float r) {
    float a = r * r, a2 = a * a;
    float d = nh * nh * (a2 - 1.0) + 1.0;
    return a2 / (PI * d * d);
}
float geometry(float nv, float nl, float r) {
    float k = (r + 1.0) * (r + 1.0) / 8.0;
    return nv / (nv * (1.0 - k) + k) * nl / (nl * (1.0 - k) + k);
}

vec3 shade(vec3 albedo, vec3 n, vec3 v, vec3 l, vec3 radiance, float rough, vec3 f0) {
    vec3 h = normalize(v + l);
    float nl = max(dot(n, l), 0.0), nv = max(dot(n, v), 1e-4), nh = max(dot(n, h), 0.0);
    vec3 f = f0 + (1.0 - f0) * pow(1.0 - max(dot(h, v), 0.0), 5.0);
    vec3 spec = distributionGGX(nh, rough) * geometry(nv, nl, rough) * f / (4.0 * nv * nl + 1e-4);
    vec3 kd = (1.0 - f);
    return (kd * albedo / PI + spec) * radiance * nl;
}

void main() {
    vec4 base = texture(texture0, fragTexCoord) * colDiffuse;
    if (base.a < 0.4) discard;
    if (teamHue >= 0.0) {
        // The soldier only ships blue textures: recolour the blue parts.
        vec3 hsv = rgb2hsv(base.rgb);
        float blue = smoothstep(0.52, 0.58, hsv.x) * (1.0 - smoothstep(0.78, 0.84, hsv.x)) * smoothstep(0.12, 0.3, hsv.y);
        vec3 recoloured = hsv2rgb(vec3(teamHue, hsv.y, min(1.0, hsv.z * 1.15)));
        base.rgb = mix(base.rgb, recoloured, blue);
        // Pure white cloth glows under the strong map lights: tone it down.
        float white = (1.0 - hsv.y) * smoothstep(0.6, 0.95, hsv.z);
        base.rgb *= 1.0 - 0.32 * white;
    }
    vec3 albedo = pow(base.rgb, vec3(2.2));
    albedo = mix(albedo, albedo * tint.rgb * 1.6, tint.a);
    float specMask = texture(texture1, fragTexCoord).r;
    float rough = mix(0.88, 0.32, specMask);
    vec3 f0 = vec3(mix(0.03, 0.22, specMask));

    vec3 n = dot(fragNormal, fragNormal) > 1e-8 ? normalize(fragNormal) : vec3(0.0, 1.0, 0.0);
    if (!gl_FrontFacing) n = -n;
    if (dot(fragTangent.xyz, fragTangent.xyz) > 0.01) {
        vec3 t = normalize(fragTangent.xyz - n * dot(n, fragTangent.xyz));
        vec3 b = cross(n, t) * (fragTangent.w < 0.0 ? -1.0 : 1.0);
        vec3 tn = texture(texture2, fragTexCoord).xyz * 2.0 - 1.0;
        vec3 mapped = mat3(t, b, n) * tn;
        if (dot(mapped, mapped) > 1e-8) n = normalize(mapped);
    }
    vec3 v = normalize(viewPos - fragPosition);

    // Hemispheric ambient with a cheap cavity term from the normal map.
    float hemi = n.y * 0.5 + 0.5;
    vec3 color = albedo * mix(groundAmbient, skyAmbient, hemi);

    // Specular ambient: a rough reflection of the sky and ground colours.
    vec3 r = reflect(-v, n);
    float nv = max(dot(n, v), 0.0);
    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - nv, 5.0);
    vec3 env = mix(groundAmbient, skyAmbient * 1.8, smoothstep(-0.25, 0.6, r.y));
    color += env * fresnel * (1.0 - rough) * 1.6;

    color += shade(albedo, n, v, sunDir, sunColor * shadowFactor(n), rough, f0);

    for (int i = 0; i < lightCount; i++) {
        vec3 d = lightPos[i].xyz - fragPosition;
        float dist = length(d);
        float range = lightPos[i].w;
        if (dist > range) continue;
        vec3 l = d / dist;
        float falloff = pow(clamp(1.0 - pow(dist / range, 4.0), 0.0, 1.0), 2.0) / (dist * dist * 0.02 + 1.0);
        if (lightDir[i].w > -1.5) {
            float c = dot(-l, lightDir[i].xyz);
            falloff *= smoothstep(lightDir[i].w, mix(lightDir[i].w, 1.0, 0.45), c);
        }
        if (falloff <= 0.0) continue;
        color += shade(albedo, n, v, l, lightColor[i].rgb * falloff, rough, f0);
    }

    vec3 emission = texture(emissionMap, fragTexCoord).rgb;
    if (teamHue >= 0.0) {
        vec3 e = rgb2hsv(emission);
        emission = mix(emission, hsv2rgb(vec3(teamHue, e.y, e.z)), smoothstep(0.1, 0.3, e.y));
    }
    color +=pow(emission, vec3(2.2)) * emissiveGain;

    color += rim.rgb * rim.a * pow(1.0 - nv, 3.0);

    // Fog thickens near the ground and glows towards the moon light.
    float dist = length(viewPos - fragPosition);
    float height = exp(-max(fragPosition.y + 2.0, 0.0) * 0.06);
    float fog = 1.0 - exp(-pow(dist * fogDensity * (0.75 + 0.6 * height), 1.6));
    float scatter = pow(max(dot(-v, sunDir), 0.0), 6.0);
    vec3 fogTint = fogColor + sunColor * scatter * 0.06;
    color = mix(color, fogTint, clamp(fog, 0.0, 0.85));
    if (any(isnan(color)) || any(isinf(color))) color = vec3(0.0); // never let a NaN reach the bloom
    finalColor = vec4(color, 1.0);
}
)GLSL";

constexpr auto depthVertex = R"GLSL(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
uniform mat4 mvp;
out vec2 fragTexCoord;
void main() { fragTexCoord = vertexTexCoord; gl_Position = mvp * vec4(vertexPosition, 1.0); }
)GLSL";
constexpr auto depthFragment = R"GLSL(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
out vec4 finalColor;
void main() {
    if (texture(texture0, fragTexCoord).a < 0.4) discard;
    finalColor = vec4(1.0);
}
)GLSL";

// Unlit additive/alpha sprites in HDR (particles, tracers, flashes).
constexpr auto spriteFragment = R"GLSL(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform float intensity;
out vec4 finalColor;
void main() {
    vec4 t = texture(texture0, fragTexCoord) * fragColor;
    finalColor = vec4(pow(t.rgb, vec3(2.2)) * intensity, t.a);
}
)GLSL";

constexpr auto sky = R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec3 forwardDir;
uniform vec3 side;
uniform vec3 vertical;
uniform float time;
float hash(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * .1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
float noise(vec2 p) {
    vec2 a = floor(p), f = fract(p);
    f = f * f * (3. - 2. * f);
    return mix(mix(hash(a), hash(a + vec2(1, 0)), f.x), mix(hash(a + vec2(0, 1)), hash(a + 1.), f.x), f.y);
}
void main() {
    vec2 uv = 2. * fragTexCoord - 1.;
    vec3 d = normalize(forwardDir + uv.x * side - uv.y * vertical);
    vec2 p = d.xz / (1. + max(0., d.y));
    vec3 neb = texture(texture0, p * .48 + .5).rgb;
    float n = noise(p * 8.) * .55 + noise(p * 14.) * .28 + noise(p * 30.) * .17;
    vec3 c = vec3(.012, .019, .068) + neb * neb * (.12 + 1.6 * n * n);
    c += vec3(.46, .22, .52) * pow(max(0., 1. - abs(d.y)), 5.);
    // Stars live on a 3D grid around the viewer, so they stay round in every
    // direction (a planar projection stretched them into streaks overhead).
    for (int layer = 0; layer < 2; layer++) {
        vec3 s = d * (150. + 110. * float(layer));
        vec3 cell = floor(s);
        float star = hash(cell.xy + cell.z * 17.13 + float(layer) * 41.7);
        vec3 f = fract(s) - .5;
        float off = length(f - dot(f, d) * d);
        c += smoothstep(.965, 1., star) * (1. - smoothstep(.0, .2, off)) *
             (.9 + .3 * sin(time * 1.6 + star * 984.)) * (2.2 - float(layer));
    }
    vec3 moon = normalize(vec3(.33, .51, -1.));
    vec3 right = normalize(cross(moon, vec3(0, 1, 0)));
    vec2 q = vec2(dot(d, right), dot(d, cross(right, moon))) / .318;
    float r = length(q);
    if (dot(moon, d) > 0.) {
        c += vec3(.37, .5, 1.) * exp(-abs(r - 1.) * 12.) * .55;
        if (r < 1.) {
            vec3 normal = vec3(q, sqrt(1. - r * r));
            float sun = max(0., dot(normal, normalize(vec3(.85, .46, -.26))));
            float bands = noise(vec2(q.x * 4., (q.y - q.x * .35 + normal.z * .1) * 30.));
            vec3 ocean = mix(vec3(.18, .35, .73), vec3(.66, .86, 1.), bands);
            c = vec3(.064, .062, .17) + ocean * sun + vec3(.4, .7, 1.) * pow(r, 12.) * (.25 + sun);
        }
        float ring = length(vec2(q.x, q.y * 6. - q.x * 2.));
        if ((r > 1. || q.x * 2. > q.y * 6.) && ring > 1.19 && ring < 1.76)
            c += vec3(.6, .65, 1.) * (.3 + .16 * sin(ring * 91.) + .12 * cos(ring * 33.));
    }
    finalColor = vec4(pow(c, vec3(2.2)) * 1.4, 1.);
}
)GLSL";

// Bloom: 13 tap downsample (with a soft threshold on the first level) and a
// tent filter upsample, after Jimenez 2014.
constexpr auto downsample = R"GLSL(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 texel;
uniform float threshold;
out vec4 finalColor;
vec3 tap(vec2 o) { return texture(texture0, fragTexCoord + o * texel).rgb; }
void main() {
    vec3 a = tap(vec2(-2, 2)), b = tap(vec2(0, 2)), c = tap(vec2(2, 2));
    vec3 d = tap(vec2(-2, 0)), e = tap(vec2(0, 0)), f = tap(vec2(2, 0));
    vec3 g = tap(vec2(-2, -2)), h = tap(vec2(0, -2)), i = tap(vec2(2, -2));
    vec3 j = tap(vec2(-1, 1)), k = tap(vec2(1, 1)), l = tap(vec2(-1, -1)), m = tap(vec2(1, -1));
    vec3 color = e * .125 + (a + c + g + i) * .03125 + (b + d + f + h) * .0625 + (j + k + l + m) * .125;
    if (threshold > 0.0) {
        float bright = max(color.r, max(color.g, color.b));
        float soft = clamp(bright - threshold + 0.5, 0.0, 1.0);
        soft = soft * soft * 0.5;
        color *= max(soft, bright - threshold) / max(bright, 1e-4);
        color = min(color, vec3(60.0));
    }
    finalColor = vec4(color, 1.0);
}
)GLSL";
constexpr auto upsample = R"GLSL(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec2 texel;
out vec4 finalColor;
void main() {
    vec3 s = vec3(0);
    s += texture(texture0, fragTexCoord + vec2(-1, 1) * texel).rgb;
    s += texture(texture0, fragTexCoord + vec2(0, 1) * texel).rgb * 2.;
    s += texture(texture0, fragTexCoord + vec2(1, 1) * texel).rgb;
    s += texture(texture0, fragTexCoord + vec2(-1, 0) * texel).rgb * 2.;
    s += texture(texture0, fragTexCoord).rgb * 4.;
    s += texture(texture0, fragTexCoord + vec2(1, 0) * texel).rgb * 2.;
    s += texture(texture0, fragTexCoord + vec2(-1, -1) * texel).rgb;
    s += texture(texture0, fragTexCoord + vec2(0, -1) * texel).rgb * 2.;
    s += texture(texture0, fragTexCoord + vec2(1, -1) * texel).rgb;
    finalColor = vec4(s / 16., 1.);
}
)GLSL";

constexpr auto composite = R"GLSL(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;  // HDR scene
uniform sampler2D bloomMap;
uniform vec2 texel;
uniform float exposure;
uniform float bloomStrength;
uniform float damage;        // red vignette when hurt
uniform float time;
uniform sampler2D aoMap;     // half resolution ambient occlusion
uniform sampler2D lumMap;    // 1x1 adapted scene luminance
uniform float aoStrength;
uniform float adaptKey;      // luminance that keeps the base exposure
out vec4 finalColor;
float adapted;
vec3 aces(vec3 x) {
    const mat3 i = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777);
    const mat3 o = mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602);
    vec3 v = i * x;
    vec3 a = v * (v + 0.0245786) - 0.000090537;
    vec3 b = v * (0.983729 * v + 0.4329510) + 0.238081;
    return clamp(o * (a / b), 0.0, 1.0);
}
vec3 graded(vec2 uv) {
    float ao = mix(1.0, texture(aoMap, uv).r, aoStrength);
    vec3 hdr = texture(texture0, uv).rgb * ao + texture(bloomMap, uv).rgb * bloomStrength;
    return pow(aces(hdr * adapted), vec3(1.0 / 2.2));
}
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    if (aoStrength < 0.0) { finalColor = vec4(texture(aoMap, fragTexCoord).rrr, 1.0); return; } // debug view
    // Eye adaptation: brighten dark corridors, calm bright open areas.
    float lum = max(texture(lumMap, vec2(0.5)).r, 1e-4);
    adapted = exposure * clamp(pow(adaptKey / lum, 0.45), 0.8, 1.7);
    // FXAA (simplified, luma based edge blend).
    vec2 uv = fragTexCoord;
    vec3 m = graded(uv);
    vec3 nw = graded(uv + vec2(-1, -1) * texel), ne = graded(uv + vec2(1, -1) * texel);
    vec3 sw = graded(uv + vec2(-1, 1) * texel), se = graded(uv + vec2(1, 1) * texel);
    float lm = luma(m), lnw = luma(nw), lne = luma(ne), lsw = luma(sw), lse = luma(se);
    float lo = min(lm, min(min(lnw, lne), min(lsw, lse))), hi = max(lm, max(max(lnw, lne), max(lsw, lse)));
    vec3 color = m;
    if (hi - lo > max(0.04, hi * 0.12)) {
        vec2 dir = vec2(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));
        float reduce = max((lnw + lne + lsw + lse) * 0.03125, 1.0 / 128.0);
        dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + reduce), vec2(-8), vec2(8)) * texel;
        vec3 a = 0.5 * (graded(uv + dir * (1.0 / 3.0 - 0.5)) + graded(uv + dir * (2.0 / 3.0 - 0.5)));
        vec3 b = a * 0.5 + 0.25 * (graded(uv - dir * 0.5) + graded(uv + dir * 0.5));
        float lb = luma(b);
        color = (lb < lo || lb > hi) ? a : b;
    }
    vec2 c = uv - 0.5;
    // Lens chromatic aberration towards the borders, stronger when hurt.
    vec2 shift = c * dot(c, c) * (0.007 + damage * 0.03);
    color.r = mix(color.r, graded(uv - shift).r, 0.85);
    color.b = mix(color.b, graded(uv + shift).b, 0.85);
    float vignette = smoothstep(0.95, 0.25, length(c * vec2(1.25, 1.0)));
    color *= mix(0.72, 1.0, vignette);
    color = mix(color, vec3(0.75, 0.05, 0.03), damage * (1.0 - vignette) * 0.85);
    // Gentle cool shadows / warm highlights grade.
    float l = luma(color);
    color = mix(color, color * vec3(0.92, 0.98, 1.08), (1.0 - l) * 0.35);
    color += (fract(sin(dot(uv * 431.7 + time, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    finalColor = vec4(color, 1.0);
}
)GLSL";

// Screen space ambient occlusion from the depth buffer alone, at half
// resolution: view space position and normal are rebuilt from depth and a
// spiral of hemisphere samples is tested against it.
constexpr auto ssao = R"GLSL(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0; // scene depth
uniform vec2 tanHalf;       // tan(fov / 2) scaled by the aspect ratio, tan(fov / 2)
uniform vec2 clip;          // near, far
uniform vec2 texel;         // one depth texel
uniform float radius;
out vec4 finalColor;
float linearDepth(vec2 uv) {
    float d = texture(texture0, uv).r * 2.0 - 1.0;
    return 2.0 * clip.x * clip.y / (clip.y + clip.x - d * (clip.y - clip.x));
}
vec3 viewPos(vec2 uv) {
    float z = linearDepth(uv);
    return vec3((uv * 2.0 - 1.0) * tanHalf * z, -z);
}
void main() {
    vec2 uv = fragTexCoord;
    if (texture(texture0, uv).r >= 0.99999) { finalColor = vec4(1.0); return; }
    vec3 p = viewPos(uv);
    // Normal from the neighbours on the same surface (the closer one in depth).
    vec3 r = viewPos(uv + vec2(texel.x, 0.0)) - p, l = p - viewPos(uv - vec2(texel.x, 0.0));
    vec3 u = viewPos(uv + vec2(0.0, texel.y)) - p, d = p - viewPos(uv - vec2(0.0, texel.y));
    vec3 n = normalize(cross(abs(r.z) < abs(l.z) ? r : l, abs(u.z) < abs(d.z) ? u : d));
    if (dot(n, p) > 0.0) n = -n;
    vec3 t = normalize(abs(n.y) < 0.99 ? cross(n, vec3(0.0, 1.0, 0.0)) : cross(n, vec3(1.0, 0.0, 0.0)));
    mat3 basis = mat3(t, cross(n, t), n);
    // Interleaved gradient noise rotates the spiral per pixel; the blur hides it.
    float angle = 6.2831853 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    float rad = radius * clamp(-p.z * 0.25, 0.35, 1.0);
    const int N = 12;
    float occlusion = 0.0;
    for (int i = 0; i < N; i++) {
        float k = (float(i) + 0.5) / float(N);
        float a = angle + float(i) * 2.39996;
        float h = sqrt(k);
        vec3 dir = basis * vec3(cos(a) * sqrt(1.0 - h * h), sin(a) * sqrt(1.0 - h * h), h);
        vec3 q = p + dir * rad * mix(0.15, 1.0, k * k);
        vec2 suv = q.xy / (-q.z * tanHalf) * 0.5 + 0.5;
        float scene = linearDepth(suv);
        float range = smoothstep(0.0, 1.0, rad / max(abs(-p.z - scene), 1e-4));
        occlusion += (scene < -q.z - 0.02 ? 1.0 : 0.0) * range;
    }
    finalColor = vec4(vec3(pow(1.0 - occlusion / float(N), 1.6)), 1.0);
}
)GLSL";
// Depth aware 4x4 blur of the occlusion.
constexpr auto ssaoBlur = R"GLSL(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0; // raw occlusion
uniform sampler2D depthMap;
uniform vec2 texel;         // one occlusion texel
uniform vec2 clip;
out vec4 finalColor;
float linearDepth(vec2 uv) {
    float d = texture(depthMap, uv).r * 2.0 - 1.0;
    return 2.0 * clip.x * clip.y / (clip.y + clip.x - d * (clip.y - clip.x));
}
void main() {
    float z = linearDepth(fragTexCoord);
    float sum = 0.0, weight = 0.0;
    for (int x = -2; x < 2; x++)
        for (int y = -2; y < 2; y++) {
            vec2 uv = fragTexCoord + (vec2(x, y) + 0.5) * texel;
            float w = exp(-abs(linearDepth(uv) - z) / max(z * 0.05, 0.02));
            sum += texture(texture0, uv).r * w;
            weight += w;
        }
    finalColor = vec4(vec3(sum / max(weight, 1e-4)), 1.0);
}
)GLSL";
// Average scene luminance (geometric mean of a 16x16 grid), blended over the
// previous value with the alpha to adapt smoothly.
constexpr auto luminance = R"GLSL(#version 330
uniform sampler2D texture0; // HDR scene
uniform float rate;
out vec4 finalColor;
void main() {
    float sum = 0.0;
    for (int x = 0; x < 16; x++)
        for (int y = 0; y < 16; y++) {
            vec2 uv = (vec2(x, y) + 0.5) / 16.0;
            float w = 1.0 - 0.5 * length(uv - 0.5); // the centre matters more
            vec3 c = texture(texture0, mix(vec2(0.1), vec2(0.9), uv)).rgb;
            sum += log(max(dot(c, vec3(0.2126, 0.7152, 0.0722)), 1e-4)) * w;
        }
    float norm = 0.0;
    for (int x = 0; x < 16; x++)
        for (int y = 0; y < 16; y++) norm += 1.0 - 0.5 * length((vec2(x, y) + 0.5) / 16.0 - 0.5);
    finalColor = vec4(vec3(exp(sum / norm)), rate);
}
)GLSL";

// The original CEGUI header stores the translucent menu bar and the
// opaque lettering in one texture. Keep only the lettering.
constexpr auto header = R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
void main(){
    vec4 texel = texture(texture0, fragTexCoord);
    float strength = smoothstep(.72, .975, texel.a);
    finalColor = vec4(pow(texel.rgb, vec3(.69)) * 1.22, strength);
}
)GLSL";
} // namespace lb::gl
