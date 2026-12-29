#pragma once
// Haneul by day. `daylight` is shared with the shader of the pilots and their
// weapons, so that everything stands in the same light; `dayFragment` draws
// what the map is made of. See daylight.hpp for the textures behind it.
#include "client/shaders.hpp"

namespace lb::gl
{
// Needs before it: sunDir, sunColor, viewPos.
constexpr auto daylight = R"GLSL(
uniform sampler2DArray skyMap;   // layer 0: the sky without its sun, rougher by level
uniform sampler3D probeCube;     // light over pi that arrives from +x -x +y -y +z -z, one after another
uniform sampler3D probeLinks;    // where there is a wall before the next probe; w: 0 inside a solid
uniform vec3 probeFrom, probeStep;
uniform ivec3 probeSize;
uniform float sunAzimuth;
uniform sampler2D nearShadow, farShadow;
uniform mat4 nearVP, farVP;
uniform vec2 shadowTexels;       // of the near map and of the far one

vec3 skyAt(vec3 d, float level) {
    vec2 uv = vec2((atan(d.x, d.z) - sunAzimuth) / 6.2831853, acos(clamp(d.y, -1., 1.)) / 3.1415927);
    return textureLod(skyMap, vec3(uv, 0.), level).rgb;
}

// The eight probes around a point, each as far as it can be seen from there:
// not those behind the surface, nor those on the other side of a wall.
struct Around { ivec3 base; float w[8]; };
Around probesAround(vec3 p, vec3 n) {
    vec3 g = clamp((p + n * .3 - probeFrom) * probeStep, vec3(0.), vec3(probeSize) - 1.001);
    Around a;
    a.base = ivec3(g);
    vec3 f = g - vec3(a.base);
    vec4 link[8];
    for (int i = 0; i < 8; i++) link[i] = texelFetch(probeLinks, a.base + ivec3(i & 1, i >> 1 & 1, i >> 2), 0);
    vec3 size = 1. / probeStep;
    float all = 0.;
    for (int i = 0; i < 8; i++) {
        ivec3 o = ivec3(i & 1, i >> 1 & 1, i >> 2);
        vec3 side = mix(1. - f, f, vec3(o));
        float w = side.x * side.y * side.z * step(.5, link[i].a);
        float faint = w * .002;
        vec3 to = (vec3(a.base + o) / probeStep + probeFrom) - p;
        w *= smoothstep(-.25, .5, dot(to, n) );
        // Along each axis, this row's wall leaves the point on one of its sides.
        vec3 wall = vec3(link[i & 6].x, link[i & 5].y, link[i & 3].z);
        vec3 beyond = smoothstep(wall - .10, wall + .10, f);
        vec3 seen = mix(vec3(1.), mix(1. - beyond, beyond, vec3(o)), step(wall, vec3(.998)));
        w *= seen.x * seen.y * seen.z;
        a.w[i] = w + faint;
        all += a.w[i];
    }
    for (int i = 0; i < 8; i++) a.w[i] /= max(all, 1e-6);
    return a;
}
vec3 probeLight(Around a, vec3 n) {
    vec3 n2 = n * n, sum = vec3(0.);
    ivec3 way = ivec3(n.x > 0. ? 0 : 1, n.y > 0. ? 2 : 3, n.z > 0. ? 4 : 5) * probeSize.z;
    for (int i = 0; i < 8; i++) {
        if (a.w[i] < .002) continue;
        ivec3 c = a.base + ivec3(i & 1, i >> 1 & 1, i >> 2);
        sum += a.w[i] * (n2.x * texelFetch(probeCube, ivec3(c.xy, c.z + way.x), 0).rgb +
                         n2.y * texelFetch(probeCube, ivec3(c.xy, c.z + way.y), 0).rgb +
                         n2.z * texelFetch(probeCube, ivec3(c.xy, c.z + way.z), 0).rgb);
    }
    return sum;
}

// `lean`: how the depth of the lit face itself changes across the map.
float penumbra(sampler2D map, vec3 p, float texel, float bias, vec2 lean) {
    // A tent over 5 x 5 texels, each read between its neighbours.
    vec2 at = p.xy / texel - .5, f = fract(at);
    ivec2 base = ivec2(floor(at));
    float lit = 0.;
    vec3 wx0 = vec3(1. - f.x, 1., f.x);
    for (int y = -1; y <= 2; y++) {
        float wy = y == -1 ? 1. - f.y : y == 2 ? f.y : 1.;
        for (int x = -1; x <= 2; x++) {
            float wx = x == -1 ? 1. - f.x : x == 2 ? f.x : 1.;
            lit += wx * wy * step(p.z + dot((vec2(base + ivec2(x, y)) - at) * texel, lean) - bias, texelFetch(map, base + ivec2(x, y), 0).r);
        }
    }
    return lit / 9.;
}
vec2 leaning(mat4 vp, vec3 g) {
    vec3 r = vec3(vp[0][0], vp[1][0], vp[2][0]), u = vec3(vp[0][1], vp[1][1], vp[2][1]), f = vec3(vp[0][2], vp[1][2], vp[2][2]);
    float across = dot(g, f);
    across = across < 0. ? min(across, -.18 * length(f)) : max(across, .18 * length(f));
    return -vec2(dot(g, r) / dot(r, r), dot(g, u) / dot(u, u)) / across * dot(f, f);
}
float sunlight(vec3 at, vec3 g) {
    float nl = clamp(dot(g, sunDir), 0., 1.), slope = 1. + 2.5 * sqrt(1. - nl * nl);
    float size = 2. * shadowTexels.x / length(vec3(nearVP[0][0], nearVP[1][0], nearVP[2][0]));
    vec4 l = nearVP * vec4(at + g * size * slope, 1.);
    vec3 p = l.xyz / l.w * .5 + .5;
    vec2 e = abs(p.xy - .5);
    float inner = 1. - smoothstep(.44, .49, max(e.x, e.y));
    float near = 1., far = 1.;
    if (inner > 0. && p.z < 1.) near = penumbra(nearShadow, p, shadowTexels.x, .00025, leaning(nearVP, g));
    if (inner < 1.) {
        size = 2. * shadowTexels.y / length(vec3(farVP[0][0], farVP[1][0], farVP[2][0]));
        l = farVP * vec4(at + g * size * slope, 1.);
        p = l.xyz / l.w * .5 + .5;
        if (all(greaterThan(p.xy, vec2(.002))) && all(lessThan(p.xy, vec2(.998))) && p.z < 1.) far = penumbra(farShadow, p, shadowTexels.y, .00025, leaning(farVP, g));
    }
    return mix(far, near, inner);
}

// Sky and probes on a surface: what it scatters and what it mirrors.
vec3 indirect(vec3 at, vec3 g, vec3 n, vec3 v, vec3 albedo, float rough, vec3 f0, float open, out vec3 mirrored) {
    Around a = probesAround(at, g);
    float nv = clamp(dot(n, v), .001, 1.);
    vec3 r = reflect(-v, n);
    // The integral of the lobe, as Karis fitted it for phones.
    vec4 k = rough * vec4(-1., -.0275, -.572, .022) + vec4(1., .0425, 1.04, -.04);
    float x = min(k.x * k.x, exp2(-9.28 * nv)) * k.x + k.y;
    vec2 ab = vec2(-1.04, 1.04) * x + k.zw;
    vec3 near = probeLight(a, r), wide = skyAt(r, 5.);
    // Indoors only a part of that sky is there: the rest is the room itself.
    float share = clamp(dot(near, vec3(.3, .6, .1)) / max(dot(wide, vec3(.3, .6, .1)), .01), 0., 1.);
    float shown = smoothstep(.45, .95, share);
    vec3 env = mix(near, skyAt(r, rough * 5.), shown);
    float hollow = clamp(pow(nv + open, exp2(-16. * rough - 1.)) - 1. + open, 0., 1.);
    mirrored = env * (f0 * ab.x + ab.y) * hollow;
    // Colour that light picks up inside a hollow, not grey.
    vec3 bounced = max(vec3(open), ((open * (2.04 * albedo - .33) + (-4.8 * albedo + .64)) * open + (2.76 * albedo + .69)) * open);
    // Eyes get used to the dark, so what is in deep shade is shown brighter.
    vec3 light = probeLight(a, n);
    light = mix(vec3(dot(light, vec3(.3, .6, .1))), light, .72); // and to its blue
    float lift = 1. + 8. * exp(-7.5 * dot(light, vec3(.3, .6, .1)));
    mirrored *= mix(lift, 1., shown);
    return albedo * light * bounced * lift;
}

// Blue haze that swallows the city below and the far towers.
vec3 hazed(vec3 color, vec3 at) {
    vec3 d = at - viewPos;
    float dist = length(d);
    vec3 way = d / max(dist, .001);
    float low = min(at.y, viewPos.y), deep = smoothstep(-6., -95., at.y);
    float thick = 1. - exp(-max(dist - 24., 0.) * .0009 * (1. + 1.6 * smoothstep(20., -60., low)));
    thick = 1. - (1. - thick) * (1. - deep * .97);
    vec3 tint = mix(skyAt(normalize(vec3(way.x, max(way.y, .015) + .02, way.z)), 3.), vec3(.86, .95, 1.06), .6);
    tint += sunColor * .012 * pow(max(dot(way, sunDir), 0.), 5.);
    // The well of the unfinished tower: no haze in it, and soon no light.
    if (at.y < 71. && at.x > -21.3 && at.x < 15.8 && at.z > -83.6 && at.z < -46.9) {
        float left = clamp((at.y - 38.) / 32., 0., 1.);
        return color * left * left;
    }
    return mix(color, tint, clamp(thick, 0., .985));
}
)GLSL";

inline std::string dayVertex()
{
    return skinning + R"GLSL(
in vec3 vertexNormal;
in vec4 vertexTangent;   // of a prop: its place in its own map
out vec3 fragPosition;
out vec3 localPosition;
out vec3 fragNormal;
out vec2 fragTexCoord;
out vec4 fragPaint;
flat out vec4 chunkState;
flat out int chunkTone;
out vec3 fragOwn;
flat out vec2 fragMaterial;   // of a prop: which one, and how much it shines on its own
uniform mat4 matModel;
void main() {
    chunkState = vec4(0.);
    chunkTone = 0;
    fragMaterial = vec2(0.);
    fragOwn = vec3(0.);
    localPosition = vertexPosition;
    mat4 place = instanced != 0 ? instanceTransform : matModel;
    vec3 normal = vertexNormal;
    if (surface == 8) {
        int at = int(vertexTexCoord2.x + .5);
        ivec2 cell = ivec2(at % 256 * 4, at / 256);
        chunkState = texelFetch(chunkMap, cell + ivec2(3, 0), 0);
        place = transpose(mat4(texelFetch(chunkMap, cell, 0), texelFetch(chunkMap, cell + ivec2(1, 0), 0),
                               texelFetch(chunkMap, cell + ivec2(2, 0), 0), vec4(0., 0., 0., 1.)));
        // Patterns run along the walls of the building, whichever way it faces.
        chunkTone = int(floor(vertexTexCoord2.y / 8. + .0001));
        float yaw = vertexTexCoord2.y - 8.*float(chunkTone), c = cos(yaw), s = sin(yaw);
        localPosition = vec3(c*vertexPosition.x - s*vertexPosition.z, vertexPosition.y, s*vertexPosition.x + c*vertexPosition.z);
    } else {
        fragMaterial = vertexTexCoord2;
        fragOwn = vertexTangent.xyz;
        vec3 size = vec3(dot(place[0].xyz, place[0].xyz), dot(place[1].xyz, place[1].xyz), dot(place[2].xyz, place[2].xyz));
        normal /= max(size, vec3(1e-8));
    }
    vec4 world = place * vec4(vertexPosition, 1.);
    fragPosition = world.xyz;
    fragNormal = normalize(mat3(place) * normal);
    fragTexCoord = vertexTexCoord;
    fragPaint = vertexColor;
    gl_Position = mvp * (instanced != 0 || surface == 8 ? world : vec4(vertexPosition, 1.));
}
)GLSL";
}

inline std::string dayFragment()
{
    return std::string(R"GLSL(#version 330
in vec3 fragPosition;
in vec3 localPosition;
in vec3 fragNormal;
in vec2 fragTexCoord;
in vec4 fragPaint;
flat in vec4 chunkState;
flat in int chunkTone;
in vec3 fragOwn;
flat in vec2 fragMaterial;
out vec4 finalColor;
uniform int surface;              // 8: buildings, 9: props and ground
uniform int glass;                // the panes of the buildings, over the rest
uniform float time;
uniform vec3 viewPos, sunDir, sunColor;
uniform float strainView;
uniform sampler2DArray layerColour; // colour over its mean, roughness
uniform sampler2DArray layerRelief; // normal
uniform sampler2DArray layerDepth;  // occlusion, height
uniform sampler2DArray pictureColour, pictureRelief; // the same for what has its own
uniform sampler2DArray ownRelief, ownMasks, scans; // of each prop: normal; worn edge, dirt, rust, occlusion; photographs
uniform vec4 ownAt, scanAt;         // where: corner, side, layer (negative: nowhere)
uniform vec4 bare[64];              // what is under each material, and whether it is metal
uniform vec4 age[64];               // how much it wears at the edges, takes dirt, dust, rust
uniform vec4 materials[64];         // layer, pattern per unit, metal, relief
uniform vec4 polish[64];            // roughness: times, plus
uniform vec4 looks[176];            // sixteen looks of eleven finishes: colour, material
uniform vec4 accents[16];           // colour, pattern
uniform vec4 stuffs[6];
uniform vec2 pictureWorn[16];       // roughness, metal
uniform sampler2D lightGrid;
uniform vec3 gridFrom, gridScale;
uniform int bodyCount;
uniform vec4 feet[12];
uniform sampler2D lampTable;        // a light to the row: place and reach, colour, way and cone
const float PI = 3.14159265;
)GLSL") + crumbling + daylight + std::string(R"GLSL(
float distributionGGX(float nh, float r) {
    float a = r * r, a2 = a * a, d = nh * nh * (a2 - 1.) + 1.;
    return a2 / (PI * d * d);
}
vec3 lobe(vec3 albedo, vec3 n, vec3 v, vec3 l, float rough, vec3 f0) {
    vec3 h = normalize(v + l);
    float nl = max(dot(n, l), 0.), nv = max(dot(n, v), 1e-3), nh = max(dot(n, h), 0.);
    float k = (rough + 1.) * (rough + 1.) / 8.;
    vec3 f = f0 + (1. - f0) * pow(1. - max(dot(h, v), 0.), 5.);
    vec3 spec = distributionGGX(nh, rough) * f / (4. * (nv * (1. - k) + k) * (nl * (1. - k) + k));
    return ((1. - f) * albedo / PI + spec) * nl;
}

struct Skin { vec3 albedo; float rough, metal, open, height; vec3 bump, glow; };
// A layer, tinted. The mean of what is stored is .36.
Skin wear(vec4 which, vec2 uv, float repeat) {
    int id = int(which.w + .5);
    vec4 m = materials[id], q = polish[id];
    vec2 st = uv * m.y * repeat;
    vec4 c = texture(layerColour, vec3(st, m.x));
    vec2 n = texture(layerRelief, vec3(st, m.x)).xy * 2. - 1.;
    vec2 d = texture(layerDepth, vec3(st, m.x)).xy;
    if (q.z > .5) {
        // Patterns without joints: another part of the picture, turned, in
        // patches that follow the relief, so that the eye finds no repeats.
        vec2 other = vec2(.8 * st.x - .6 * st.y, .6 * st.x + .8 * st.y) + vec2(.37, .61);
        vec2 d2 = texture(layerDepth, vec3(other, m.x)).xy;
        float patch_ = smoothstep(.22, .78, surfaceNoise(st * .83 + 3.) + (d2.y - d.y) * .3);
        vec2 n2 = texture(layerRelief, vec3(other, m.x)).xy * 2. - 1.;
        n2 = vec2(.8 * n2.x + .6 * n2.y, -.6 * n2.x + .8 * n2.y);
        c = mix(c, texture(layerColour, vec3(other, m.x)), patch_);
        // Its broad stains, evened out against a much blurred copy.
        vec3 wide = mix(textureLod(layerColour, vec3(st, m.x), 7.).rgb, textureLod(layerColour, vec3(other, m.x), 7.).rgb, patch_);
        c.rgb *= mix(vec3(1.), vec3(.36) / max(wide, vec3(.05)), .85);
        n = mix(n, n2, patch_);
        d = mix(d, d2, patch_);
    }
    Skin s;
    s.albedo = which.rgb * mix(vec3(1.), c.rgb / .36, q.w);
    s.rough = c.a * q.x + q.y;
    s.metal = m.z;
    s.open = mix(1., d.x, min(m.w, 1.));
    s.height = d.y;
    s.bump = vec3(n * m.w, sqrt(max(0., 1. - dot(n, n))));
    s.glow = vec3(0.);
    return s;
}
Skin blend(Skin a, Skin b, float t) {
    return Skin(mix(a.albedo, b.albedo, t), mix(a.rough, b.rough, t), mix(a.metal, b.metal, t), mix(a.open, b.open, t),
                mix(a.height, b.height, t), mix(a.bump, b.bump, t), mix(a.glow, b.glow, t));
}
// A groove between two panels: dark at the bottom, with rounded edges.
void groove(inout Skin s, float away, float px, float wide, vec2 across) {
    float in_ = 1. - smoothstep(wide * .5 - px * .5, wide * .5 + px * .5, abs(away));
    float fade = min(1., wide / max(px, 1e-4));
    float rim = exp(-pow(abs(away) / (wide * 1.4), 2.)) * (1. - in_) * step(px, wide * 1.5);
    s.albedo *= 1. - .72 * in_ * fade;
    s.open *= 1. - .55 * in_ * fade;
    s.bump.xy += across * sign(away) * rim * .45;
}
float hash1(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float band(float up, float a, float b, float px) { return smoothstep(a - px, a + px, up) * (1. - smoothstep(b - px, b + px, up)); }

// Marks of use and small fittings (tools/haneul/marks.py), one at most in each
// cell of the wall or floor: the place says which of those allowed, and where.
const int FLOOR_MARKS = 56, WALL_MARKS = 57;
void marked(inout Skin s, vec2 uv, int sheet, float first, float count, vec2 cell, vec2 loose, float size, float chance, float seed) {
    vec2 dx = dFdx(uv), dy = dFdy(uv), c = floor(uv / cell);
    float h = hash1(c + seed);
    if (h > chance) return;
    bool upright = sheet == WALL_MARKS;
    int which = int(first + hash1(c + seed + 3.7) * (count - .001));
    if (loose.x + loose.y > 1.) size *= .75 + .5 * h / chance;
    if (upright && which == 10) size *= .32; // stickers are the size of a hand
    vec2 in_ = uv - (c + .5) * cell - (vec2(hash1(c + seed + 7.1), hash1(c + seed + 11.9)) - .5) * loose;
    float a = hash1(c + seed + 17.3) * 6.2832, k = upright ? 1. : cos(a), l = upright ? 0. : sin(a);
    mat2 turn = mat2(k, l, -l, k);
    vec2 q = turn * in_ / size + .5;
    if (min(q.x, q.y) < .004 || max(q.x, q.y) > .996) return;
    vec2 st = (vec2(which & 3, which >> 2) + q) * .25;
    dx = turn * dx / size * .25;
    dy = turn * dy / size * .25;
    float layer = materials[sheet].x;
    vec4 m = textureGrad(layerColour, vec3(st, layer), dx, dy);
    if (m.a < .01) return;
    vec2 n = textureGrad(layerRelief, vec3(st, layer), dx, dy).xy * 2. - 1.;
    n = vec2(n.x, -n.y) * turn; // back to the way of the wall
    s.albedo = mix(s.albedo, m.rgb, m.a);
    s.rough = mix(s.rough, textureGrad(layerDepth, vec3(st, layer), dx, dy).y, m.a);
    s.metal *= 1. - m.a;
    s.bump.xy = s.bump.xy * (1. - .7 * m.a) + vec2(n.x, -n.y) * m.a;
}

// Open floors are never of one colour: old patches, water marks, the way people take.
void trodden(inout Skin s, vec2 p) {
    float wide = surfaceNoise(p * .045 + 3.), mid = surfaceNoise(p * .17 + 17.), fine = surfaceNoise(p * .9 + 5.);
    float patch_ = smoothstep(.50, .62, wide * .7 + mid * .3), mark = smoothstep(.56, .60, mid * .75 + fine * .25);
    float rim = mark * (1. - smoothstep(.60, .66, mid * .75 + fine * .25));
    s.albedo *= (1. - .20 * patch_) * (1. - .10 * mark - .10 * rim) * (.90 + .16 * fine);
    s.rough = clamp(s.rough - .10 * mark, .05, 1.);
}

const float STOREY = 9.5, SLAB = .8;
Skin building(int kind, int look, vec3 at, bool level, vec2 uv, vec3 facing) {
    vec4 accent = accents[look];
    int pattern = int(accent.w + .5);
    Skin s = wear(looks[look * 11 + kind], uv, 1.);
    float broad = surfaceNoise(uv * .13 + float(look) * 3.7), mid = surfaceNoise(uv * .55 + 11.), px = max(fwidth(uv.x), fwidth(uv.y));
    float up = mod(at.y + .001, STOREY), alight = chunkState.z < -.5 ? 0. : 1.;
    if (level) {
        if (kind == 6) { // a suspended ceiling, with its panels of light
            vec2 cell = floor(uv / 2.52), in_ = uv / 2.52 - cell;
            // Not under beams nor flights of stairs.
            alight *= step(.999, abs(facing.y)) * step(abs(up - 9.5 + SLAB), .06);
            float lamp = step(mod(cell.x, 4.), .5) * step(mod(cell.y, 3.), .5) * step(abs(up - 9.5 + SLAB), .06);
            vec2 e = abs(in_ - .5);
            float inside_ = 1. - smoothstep(.455, .455 + max(px / 2.52, .004), max(e.x, e.y));
            float who = hash1(cell + 5.), flat_ = step(abs(up - 9.5 + SLAB), .06) * step(.999, abs(facing.y));
            s.albedo *= .95 + .06 * who;
            if (pattern != 6 && pattern != 3) {
                s.glow = vec3(1., .965, .90) * lamp * inside_ * alight * 4.2;
                s.albedo = mix(s.albedo, vec3(.75), lamp * inside_);
                // Between them the air comes in, through its cones of sheet; and a hatch, or a sounder.
                float air = step(mod(cell.x, 4.), 2.5) * step(1.5, mod(cell.x, 4.)) * step(mod(cell.y, 3.), .5) * step(who, .62) * flat_, r = max(e.x, e.y);
                float cone = fract(r * 13.), clear_ = 1. - smoothstep(.02, .08, px / 2.52);
                s.albedo *= 1. - air * step(r, .42) * mix(.35, smoothstep(.45, .95, cone) * .85, clear_);
                s.bump.xy += air * step(r, .42) * clear_ * .5 * (e.x > e.y ? vec2(sign(in_.x - .5), 0.) : vec2(0., -sign(in_.y - .5)));
                float round_ = length(in_ - .5), horn = step(mod(cell.x, 4.), 3.5) * step(2.5, mod(cell.x, 4.)) * step(1.5, mod(cell.y, 3.)) * step(who, .30) * flat_;
                s.albedo *= 1. - horn * (.45 * step(round_, .15) + .35 * step(abs(round_ - .16), .010)) * clear_;
            } else { // bare: long tubes hung from it
                float tube = step(mod(cell.x, 5.), .5) * (1. - smoothstep(.05, .05 + max(px / 2.52, .004), abs(in_.x - .5))) * step(.9, mod(cell.y, 3.));
                s.glow = vec3(1., .94, .84) * tube * alight * 8.;
            }
            return s;
        }
        if (kind == 7) { // waterproof paint, with patches, seams and where the water stands
            float old = smoothstep(.45, .75, surfaceNoise(uv * .21 + 40.) * .7 + mid * .3);
            s.albedo *= mix(vec3(1.), vec3(.80, .86, .86), old * .7) * (.90 + .2 * broad);
            float wet = smoothstep(.60, .72, surfaceNoise(uv * .085 + 7.) * .75 + surfaceNoise(uv * .37) * .25);
            s.albedo *= 1. - .34 * wet;
            s.rough = mix(s.rough, .16, wet * .55);
            s.bump.xy *= 1. - .6 * wet;
            groove(s, (fract(uv.x / 8.4 + .5) - .5) * 8.4, px, .05, vec2(1., 0.));
            groove(s, (fract(uv.y / 12.6 + .5) - .5) * 12.6, px, .05, vec2(0., 1.));
            if (pattern != 3) { // neither mortar nor drains on a roof of boards
                marked(s, uv, FLOOR_MARKS, 4., 7., vec2(11.), vec2(5.), 6., .55, 3.);
                marked(s, uv, FLOOR_MARKS, 14., 2., vec2(26.), vec2(18.), 2.1, .5, 29.);
            }
        } else {
            // Where people walk, the shine goes.
            float worn = smoothstep(.40, .75, surfaceNoise(uv * .17 + 23.) * .6 + mid * .4);
            s.rough = clamp(s.rough + .16 * worn - .04, .05, 1.);
            s.albedo *= (.93 + .10 * broad) * (1. - .10 * worn);
            bool rough_ = pattern == 6 && kind != 5; // boards get neither mortar nor drains
            marked(s, uv, FLOOR_MARKS, 0., rough_ ? 12. : 4.9, vec2(9.), vec2(4.), 4.6, rough_ ? .5 : .32, 7.);
            if (rough_) marked(s, uv, FLOOR_MARKS, 14., 2., vec2(24.), vec2(16.), 2., .4, 31.);
        }
        return s;
    }
    // Walls. `up` is the height in the storey, and the slab comes at its end.
    if (kind == 1 || kind == 2) {
        vec2 q = vec2(uv.x, up);
        float slab_ = band(up, 8.62, 9.6, px);
        if (pattern == 0) { // large panels, some of them in the colour of the place
            vec2 size = vec2(4.75, kind == 1 ? 4.31 : 8.62), cell = floor(q / size), in_ = (q / size - cell) * size;
            float tone = hash1(cell + floor(at.y / STOREY) * 7.);
            s.albedo *= .95 + .08 * tone;
            s.rough += .06 * (tone - .5);
            float block = hash1(floor(vec2(uv.x / 19., at.y / STOREY)) + floor(facing.xz * 1.7 + .5) * 5.);
            if (kind == 1 && block > .80) s.albedo = mix(s.albedo, accent.rgb * (s.albedo / max(looks[look * 11 + 1].rgb, vec3(.01))), 1.);
            groove(s, min(in_.x, size.x - in_.x) == in_.x ? in_.x : in_.x - size.x, px, .07, vec2(1., 0.));
            groove(s, min(in_.y, size.y - in_.y) == in_.y ? in_.y : in_.y - size.y, px, .07, vec2(0., -1.));
        } else if (pattern == 1) { // render over a plinth
            groove(s, (fract(uv.x / 9.5) - .5) * 9.5, px, .05, vec2(1., 0.));
        } else if (pattern == 3 && kind == 1) { // plaster between timbers
            Skin wood = wear(vec4(looks[look * 11 + 2].rgb, looks[look * 11 + 2].w), uv.yx, 1.);
            float x = (fract(uv.x / 4.75) - .5) * 4.75;
            float beam = max(1. - smoothstep(.26, .26 + px, abs(x)), max(band(up, -.1, .55, px), band(up, 6.3, 6.75, px)));
            groove(s, abs(x) - .3, px, .06, vec2(1., 0.));
            s = blend(s, wood, beam);
        } else if (pattern == 6 && kind == 1) { // the marks of the boards and the holes of their ties
            vec2 size = vec2(4.75, 4.31), in_ = abs(fract(q / size) - .5) * size;
            float hole = length(abs(in_) - size * vec2(.27, .24));
            float round_ = 1. - smoothstep(.10, .10 + px, hole);
            s.albedo *= 1. - .6 * round_;
            s.open *= 1. - .6 * round_;
            groove(s, size.x * .5 - in_.x, px, .05, vec2(1., 0.));
        }
        // The edge of each floor, with a stripe of the colour of the place.
        if (pattern != 4 && pattern != 6) {
            Skin edge = wear(vec4(pattern == 3 ? looks[look * 11 + 2].rgb : vec3(.52, .53, .53), pattern == 3 ? looks[look * 11 + 2].w : 1.), uv, 1.);
            s = blend(s, edge, slab_);
        }
        if (pattern != 0 || kind == 2) s.albedo = mix(s.albedo, accent.rgb * (.85 + .3 * mid), band(up, 8.05, 8.45, px) * (pattern == 3 ? 0. : 1.));
        groove(s, up - 8.62, px, .08, vec2(0., -1.));
        // Water that ran down from it, and what splashes up from the floor.
        float run = texture(layerDepth, vec3(uv.x * .24, uv.y * .09 + floor(at.y / STOREY) * .37, 34.)).y;
        float drip = smoothstep(.35, .8, run) * smoothstep(1.5, 8.6, up) * (1. - slab_) * smoothstep(.35, .7, broad + .2);
        s.albedo *= 1. - .30 * drip * vec3(.9, 1., 1.15);
        s.rough = min(1., s.rough + .1 * drip);
        float splash = (1. - smoothstep(0., 1.5 + mid * 1.4, up)) * (.4 + .6 * surfaceNoise(uv * 1.7));
        s.albedo *= 1. - .32 * splash;
        s.albedo *= .93 + .13 * broad;
        float storey = floor(at.y / STOREY) * 13. + dot(floor(facing.xz * 1.7 + .5), vec2(5., 9.));
        if (up < 8.62) marked(s, vec2(uv.x, -up), WALL_MARKS, kind == 1 ? 3. : 4., kind == 1 ? 6. : 7., vec2(12., 9.5), vec2(6., 3.), 4.6, pattern == 6 ? .5 : .36, storey);
    } else if (kind == 3) { // inner walls: a skirting, a rail and a lower part that takes the knocks
        float rail = band(up, 2.55, 2.75, px);
        if (pattern != 6 && pattern != 3) {
            s.albedo = mix(s.albedo, mix(accent.rgb, looks[look * 11 + 3].rgb, .25) * (.92 + .12 * mid), 1. - smoothstep(2.55 - px, 2.55 + px, up));
            s.albedo = mix(s.albedo, vec3(.72), rail);
            s.rough = mix(s.rough, .4, rail);
            groove(s, up - 2.55, px, .05, vec2(0., -1.));
        }
        s.albedo *= 1. - .35 * exp(-max(up - .30, 0.) * 9.) * step(.29, up); // the line of dust over the skirting
        float scuff = smoothstep(.62, .80, surfaceNoise(uv * vec2(1.7, 19.)) * .6 + surfaceNoise(uv * vec2(.5, 2.)) * .4) * band(up, .4, 2.3, .4);
        s.albedo *= 1. - .13 * scuff;
        s.rough = min(1., s.rough + .12 * scuff);
        s.albedo *= .95 + .08 * broad;
        float storey = floor(at.y / STOREY) * 13. + dot(floor(facing.xz * 1.7 + .5), vec2(5., 9.));
        bool rough_ = pattern == 6 || pattern == 2;
        if (up < 8.62) marked(s, vec2(uv.x, -up), WALL_MARKS, 0., rough_ ? 12. : 4.9, vec2(8.4, 9.5), vec2(4., 3.4), 3.4, rough_ ? .55 : .42, storey);
        marked(s, vec2(uv.x, 9.5 - (up - .78)), WALL_MARKS, 12., 1., vec2(6.9, 19.), vec2(.9, 0.), .46, .62, storey + 41.);
        marked(s, vec2(uv.x, 9.5 - (up - 7.7)), WALL_MARKS, rough_ ? 15. : 13., 1., vec2(17., 19.), vec2(.9, 0.), rough_ ? 2. : 1.6, .55, storey + 47.);
        marked(s, vec2(uv.x, 9.5 - (up - 3.05)), WALL_MARKS, 14., 1., vec2(13., 19.), vec2(.9, 0.), .62, .45, storey + 53.);
    } else if (kind == 9) {
        s.albedo *= .94 + .1 * broad;
    }
    return s;
}

// What the years do to a prop: the paint goes from its edges, dirt gathers in
// its hollows and runs down, dust settles on it.
const int SCAN = 59;
void aged(inout Skin s, int id, vec4 mark, vec3 g, float mid, float fine, float broad) {
    vec4 a = age[id], under = bare[id];
    float chip = smoothstep(.60, .74, mark.r * (.34 + .30 * broad) + (mid - .5) * .46 + (fine - .5) * .40) * a.x * smoothstep(.15, .6, mark.r);
    float dirt = clamp(mark.g * (.65 + .6 * mid), 0., 1.) * a.y;
    float rust = smoothstep(.30, .72, mark.b * (.75 + .5 * fine)) * a.w;
    s.albedo = mix(s.albedo, under.rgb * (.8 + .4 * fine), chip);
    s.metal = mix(s.metal, under.w, chip);
    s.rough = mix(s.rough, mix(.62, .36, under.w) + .15 * (mid - .5), chip);
    vec3 brown = mix(vec3(.16, .055, .022), vec3(.30, .115, .035), fine);
    s.albedo = mix(s.albedo, brown, rust * .85);
    s.metal *= 1. - rust;
    s.rough = mix(s.rough, .88, rust);
    s.albedo = mix(s.albedo, s.albedo * vec3(.34, .31, .28) + vec3(.006, .005, .004), dirt * .8);
    s.metal *= 1. - .7 * dirt;
    s.rough = mix(s.rough, .86, dirt * .75);
    float dust = smoothstep(.72, .97, g.y) * a.z * smoothstep(.25, .75, mid * .55 + broad * .45) * (.35 + .65 * mark.a);
    s.albedo = mix(s.albedo, vec3(.36, .335, .30), dust * .38);
    s.metal *= 1. - .6 * dust;
    s.rough = mix(s.rough, .92, dust * .7);
}

// The towers below and around: storeys of glass and spandrels, by drawing.
const int TOWER = 60;
// What is behind a pane: a room of `size`, by where the look through it ends.
vec3 room(vec2 at, vec3 way, vec2 cell, vec3 size, float who) {
    vec3 from = vec3(at, 0.);
    vec3 far = (mix(vec3(0.), size, step(0., way)) - from) / (sign(way) * max(abs(way), vec3(1e-4)));
    float t = min(far.x, min(far.y, far.z));
    vec3 hit = from + way * t;
    vec3 wall = mix(vec3(.42, .40, .37), mix(vec3(.30, .36, .40), vec3(.46, .38, .29), hash1(cell + 5.)), .6), c;
    float deep = hit.z / size.z;
    bool lit = who > .45;
    if (t == far.y) {
        float strip = step(abs(fract(hit.z / 3.) - .5), .13) * step(abs(fract(hit.x / 3.2) - .5), .34);
        c = way.y > 0. ? vec3(.50) + (lit ? 3.4 : 0.) * strip * vec3(1., .93, .82) : vec3(.17, .16, .15);
    } else {
        c = wall * (.75 + .25 * hit.y / size.y);
        // Desks, shelves and people come to this from down there: a dark lower part.
        float shelf = step(hit.y / size.y, .16 + .3 * hash1(floor(vec2((t == far.z ? hit.x : hit.z) * .9, who * 9.)))); 
        c = mix(c, vec3(.07, .065, .06), shelf * .75);
    }
    return c * (lit ? .42 : .13) * mix(1.35, .55, deep);
}
Skin tower(int kind, vec3 tint, vec2 uv) {
    vec2 size = kind == 0 ? vec2(3.2, 8.4) : vec2(6.4, 7.8), cell = floor(uv / size), at = uv - cell * size;
    float px = max(fwidth(uv.x), fwidth(uv.y)), away = smoothstep(.5, 2.2, px);
    float who = hash1(cell), floor_ = hash1(vec2(cell.y, 3.)), house = hash1(floor(tint.rg * 64. + .37)); // a whole number: the colour differs a hair from pixel to pixel
    // The look from the pane inwards: along it, up, and in.
    vec3 g = normalize(fragNormal), dx = dFdx(fragPosition), dy = dFdy(fragPosition), look = normalize(fragPosition - viewPos);
    vec2 ux = dFdx(uv), uy = dFdy(uv);
    vec3 r1 = cross(dy, g), r2 = cross(g, dx), T = normalize((r1 * ux.x + r2 * uy.x) * sign(dot(dx, r1)) + 1e-9);
    vec3 way = vec3(dot(look, T), look.y, max(-dot(look, g), .06));
    Skin s = wear(vec4(tint, kind == 0 ? 15. : 1.), uv, 1.);
    if (kind == 0) { // a curtain wall: mullions, a pane, and opaque glass over the slab
        float bar = max(1. - smoothstep(.09, .09 + px, min(at.x, size.x - at.x)), 1. - smoothstep(.07, .07 + px, min(abs(at.y - 2.1), min(at.y, size.y - at.y))));
        float spandrel = 1. - smoothstep(2.1 - px, 2.1 + px, at.y);
        float drop = step(.62, who) * .62 * fract(who * 13.), blind = smoothstep(size.y * (1. - drop) - px, size.y * (1. - drop) + px, at.y);
        vec2 suite = vec2(floor(cell.x / 3.), cell.y);
        vec3 inside = room(vec2(at.x + mod(cell.x, 3.) * size.x, at.y - 1.4), way, suite, vec3(size.x * 3., 7., 11.), hash1(suite + 2.));
        inside = mix(inside, vec3(.42, .41, .38), blind * .85);
        inside = mix(inside * mix(vec3(.55, .66, .70), tint * 1.6, .35), vec3(.055, .068, .076), away);
        vec3 glass = mix(inside, tint * .34 + .01, spandrel * (1. - .45 * away));
        s.albedo = mix(vec3(0.), mix(vec3(.10, .11, .12), tint * .55, .4), max(bar * (1. - away), .05 * away));
        s.glow = glass * (1. - bar * (1. - away)) * .75;
        s.albedo += (1. - bar) * vec3(.012);
        s.rough = mix(.055 + .05 * who * (1. - away) + .16 * away, .38, bar * (1. - away));
        s.metal = 0.;
        s.open = mix(1., .82, bar);
        s.bump = normalize(vec3((who - .5) * .022, (hash1(cell + 9.) - .5) * .016, 1.));
        groove(s, min(at.x, size.x - at.x) - .11, px, .03, vec2(1., 0.));
        return s;
    }
    // Windows in a wall: each with its reveal, its frame, its sill and what the rain leaves under it.
    vec2 low = vec2(1.05, 2.1), high = size - vec2(1.05, 1.35);
    if (house > .62) { low.x = .55; high.x = size.x - .55; low.y = 2.6; }
    float gap = band(at.x, low.x, high.x, px) * band(at.y, low.y, high.y, px);
    vec2 back = at + way.xy / way.z * .42;                 // on the glass, set back
    float pane = band(back.x, low.x, high.x, px) * band(back.y, low.y, high.y, px);
    s.albedo *= .93 + .10 * floor_;
    groove(s, at.y - .1, px, .10, vec2(0., -1.));
    float under = band(at.x, low.x - .1, high.x + .1, px) * (1. - smoothstep(0., 2., low.y - at.y)) * step(at.y, low.y);
    float run = smoothstep(.40, .75, surfaceNoise(vec2(uv.x * 2.6, uv.y * .22)));
    s.albedo *= 1. - (.30 * run * under + .12 * surfaceNoise(uv * vec2(.35, .06))) * (1. - .6 * away);
    float sill = band(at.x, low.x - .16, high.x + .16, px) * band(at.y, low.y - .22, low.y, px) * (1. - away);
    s.albedo = mix(s.albedo, vec3(.50, .49, .47), sill);
    s.open *= 1. - .55 * band(at.x, low.x - .1, high.x + .1, px) * band(at.y, low.y - .5, low.y - .22, px) * (1. - away);
    // Some hang the outer half of their cooler by the window.
    vec2 box_ = at - vec2(low.x + .2, .32);
    float cooler = step(.74, hash1(cell + 31.)) * (1. - away) * band(box_.x, 0., 1.9, px) * band(box_.y, 0., 1.35, px);
    if (cooler > 0.) {
        float ring = length(box_ - vec2(.72, .67));
        vec3 body = vec3(.62, .62, .59) * (.9 + .1 * box_.y);
        body = mix(body, vec3(.07), (1. - smoothstep(.50, .50 + px, ring)) * (.55 + .45 * step(.5, fract(ring * 9.))));
        s.albedo = mix(s.albedo, body, cooler);
        s.rough = mix(s.rough, .5, cooler);
    }
    vec2 half_ = vec2(abs(back.x - size.x * .5), min(back.y - low.y, high.y - back.y));
    float frame = max(max(1. - smoothstep(.07, .07 + px, half_.x), smoothstep(size.x * .5 - low.x - .15 - px, size.x * .5 - low.x - .15 + px, half_.x)), 1. - smoothstep(.13, .13 + px, half_.y));
    vec3 inside = room(vec2(back.x, back.y - 1.), way, cell, vec3(size.x, 7., 8.), who);
    float drop = step(.45, who) * .75 * fract(who * 17.), blind = smoothstep(high.y - (high.y - low.y) * drop - px, high.y - (high.y - low.y) * drop + px, back.y);
    inside = mix(inside, mix(vec3(.45, .43, .39), vec3(.30, .34, .36), fract(who * 5.)) * .8, blind);
    inside = mix(inside, vec3(.055, .064, .070), away);
    // The reveal, lit as its wall but darker; then the window at its end.
    s.albedo = mix(s.albedo, s.albedo * .62, gap * (1. - away));
    s.open *= 1. - .35 * gap * (1. - away);
    float opened = gap * mix(pane, .92, away);
    vec3 dark = house > .4 ? vec3(.055, .06, .065) : vec3(.52, .52, .50);
    float glazed = opened * (1. - frame * (1. - away));
    s.albedo = mix(s.albedo, dark, opened * frame * (1. - away));
    s.albedo = mix(s.albedo, vec3(.012), glazed);
    s.glow = inside * .75 * glazed;
    s.rough = mix(s.rough, .06 + .06 * who * (1. - away) + .16 * away, glazed);
    s.metal *= 1. - opened;
    s.bump = mix(s.bump, normalize(vec3((who - .5) * .022, (floor_ - .5) * .016, 1.)), opened);
    return s;
}

ivec2 lightCell() { // where its lights are listed, or nowhere
    vec3 at = (fragPosition - gridFrom) * gridScale;
    if (any(lessThan(at, vec3(0.))) || any(greaterThanEqual(at, vec3(32., 8., 32.)))) return ivec2(-1);
    ivec3 c = ivec3(at);
    return ivec2(c.x * 4, c.y * 32 + c.z);
}
uint lightWord(ivec2 at) {
    uvec4 a = uvec4(texelFetch(lightGrid, at, 0) * 255. + .5);
    return a.x | a.y << 8 | a.z << 16 | a.w << 24;
}
vec3 lampLight(int i, vec3 albedo, vec3 n, vec3 v, float rough, vec3 f0) {
    vec4 place = texelFetch(lampTable, ivec2(0, i), 0);
    vec3 d = place.xyz - fragPosition;
    float dist = length(d);
    if (dist > place.w) return vec3(0.);
    vec3 l = d / max(dist, .001);
    float falloff = pow(clamp(1. - pow(dist / place.w, 4.), 0., 1.), 2.) / (dist * dist * .02 + 1.);
    vec4 way = texelFetch(lampTable, ivec2(2, i), 0);
    if (way.w > -1.5) falloff *= smoothstep(way.w, mix(way.w, 1., .45), dot(-l, way.xyz));
    if (falloff < .0005) return vec3(0.);
    return lobe(albedo, n, v, l, max(rough, .16), f0) * texelFetch(lampTable, ivec2(1, i), 0).rgb * falloff;
}

void main() {
    vec3 g = normalize(fragNormal);
    vec3 v = normalize(viewPos - fragPosition);
    if (!gl_FrontFacing && !(surface != 8 && fragMaterial.y < 0.)) g = -g; // leaves carry the normal of their crown
    vec2 uv = fragTexCoord;
    float alpha = 1.;
    Skin s;
    vec3 px = dFdx(fragPosition), py = dFdy(fragPosition);
    vec2 own = vec2(0.);
    if (surface == 8) {
        vec3 axis = abs(normalize(cross(dFdx(localPosition), dFdy(localPosition))));
        bool level = axis.y > max(axis.x, axis.z);
        uv = level ? localPosition.xz : axis.x > axis.z * 1.2 ? vec2(localPosition.z, -localPosition.y) : vec2(localPosition.x, -localPosition.y);
        int kind = int(fragPaint.a * 255. + .5), look = clamp(chunkTone - 17, 0, 15);
        float harm = chunkState.x, height = 0.;
        if (chunkState.z > .5) kind = 31 + int(chunkState.z + .5);
        if (kind == 8 || kind == 35) {
            s = Skin(vec3(.045, .062, .066), .035, 0., 1., .5, vec3(0., 0., 1.), vec3(0.));
            s.bump.xy = .004 * (vec2(surfaceNoise(uv * .45), surfaceNoise(uv * .45 + 9.)) - .5); // float glass is never quite flat
            float dust = smoothstep(.45, .9, surfaceNoise(uv * .5) * .6 + surfaceNoise(uv * 2.3) * .4);
            s.rough += .10 * dust;
            alpha = .20 + .10 * dust;
        } else if (kind == 0) {
            s = wear(looks[look * 11], uv, 1.);
            s.albedo *= .9 + .18 * surfaceNoise(uv * .2);
            if (level && g.y > .5) {
                trodden(s, uv);
                marked(s, uv, FLOOR_MARKS, 3., 11., vec2(11.), vec2(4.), 6.4, .55, 19.);
            }
        } else if (kind < 11) s = building(kind, look, localPosition, level, uv, g);
        else if (kind >= 32 && kind < 38) {
            s = wear(stuffs[kind - 32], uv, 1.);
        } else if (kind == 45) { // window frames: anodised, in the metal of the place
            s = wear(vec4(looks[look * 11 + 9].rgb * .55, looks[look * 11 + 9].w), uv, 1.);
            s.rough = clamp(s.rough - .08, .2, 1.);
            s.albedo *= .9 + .16 * surfaceNoise(uv * 1.7);
        } else if (kind == 46) { // skirtings, scuffed by whatever passes
            s = wear(vec4(.085, .09, .095, looks[look * 11 + 9].w), uv, 1.);
            s.albedo = mix(s.albedo, vec3(.26, .25, .235), .5 * smoothstep(.58, .80, surfaceNoise(uv * vec2(1.1, 6.)) * .7 + surfaceNoise(uv * 9.) * .3));
        } else if (kind == 47) s = Skin(vec3(.016), .72, 0., .8, .5, vec3(0., 0., 1.), vec3(0.));
        else if (kind == 40) s = wear(vec4(.30, .13, .07, 18.), uv, 2.);
        else if (kind == 44) {
            float ragged = surfaceNoise(fragPosition.xz * 1.3) * .6 + surfaceNoise(fragPosition.xz * 5.) * .4;
            if (fragPaint.g < ragged * .8 + .02) discard;
            uv = fragPosition.xz;
            s = blend(wear(vec4(.50, .47, .42, 31.), uv, .8), wear(stuffs[0], uv, .7), smoothstep(.25, .75, surfaceNoise(uv * .4)));
        } else s = Skin(kind == 49 ? vec3(.4, .01, .01) : mix(vec3(.02), vec3(.55, .30, .01), step(.6, fract((uv.x + uv.y) * 3.))), .5, 0., 1., .5, vec3(0., 0., 1.),
                        kind == 49 ? vec3(6., .35, .15) * (.35 + .65 * step(.5, fract(time * 2.))) : vec3(0.));
        s.albedo *= fragPaint.r * 1.275;
        if (harm > .02 && kind < 32 && kind != 8) {
            vec2 warp = .12 * vec2(surfaceNoise(uv * 3.), surfaceNoise(uv * 3. + 31.));
            vec3 paint = fissures(pow(max(s.albedo, 0.), vec3(1. / 2.2)), uv + warp * 2., harm);
            s.albedo = pow(max(paint, 0.), vec3(2.2));
            s.rough = mix(s.rough, .9, harm);
        }
        if (chunkState.w > .02 && kind != 8 && kind < 40 && g.y > .35) { // what fell on it stays on it
            float ragged = surfaceNoise(uv * .8) * .6 + surfaceNoise(uv * 3.7) * .4;
            float cover = smoothstep(ragged - .08, ragged + .10, chunkState.w * 1.15);
            s.albedo = mix(s.albedo, vec3(.36, .33, .29) * (.8 + .3 * ragged), smoothstep(0., .5, chunkState.w) * .7);
            s = blend(s, wear(vec4(stuffs[0].rgb, 31.), uv, 1.1), cover);
            s.rough = mix(s.rough, .95, cover);
        }
        if (strainView > .5) {
            float load = clamp(chunkState.y, 0., 1.4);
            vec3 heat = load < .5 ? mix(vec3(.02, .10, .55), vec3(.02, .60, .25), load * 2.) : mix(vec3(.85, .75, .03), vec3(1., .05, .02), clamp((load - .5) * 2., 0., 1.));
            s.albedo = mix(s.albedo * .25, heat, .8);
            s.glow += heat * .4;
        }
    } else {
        int id = int(fragMaterial.x + .5);
        vec3 tint = pow(fragPaint.rgb, vec3(2.2));
        if (id == TOWER || id == TOWER + 1) s = tower(id - TOWER, tint, uv);
        else if (id < 100) {
            bool mapped = ownAt.w >= 0. && fragOwn.z > .5;
            vec4 mark = vec4(0., 0., 0., fragPaint.a);
            if (mapped) {
                vec3 at = vec3(ownAt.xy + fragOwn.xy * ownAt.z, ownAt.w);
                own = texture(ownRelief, at).xy * 2. - 1.;
                own *= step(.012, abs(own)); // the grain of the picture is not relief
                mark = texture(ownMasks, at);
            }
            if (id == SCAN) {
                vec4 c = texture(scans, vec3(scanAt.xy + fragOwn.xy * scanAt.z, scanAt.w));
                s = Skin(c.rgb * tint, c.a, mark.r, 1., .5, vec3(0., 0., 1.), vec3(0.));
                mark.r = 0.;
            } else s = wear(vec4(tint, float(id)), uv, 1.);
            float broad = surfaceNoise(fragPosition.xz * .4 + fragPosition.y * .3), mid = surfaceNoise(uv * 2.3 + 7.), fine = surfaceNoise(uv * 17.);
            s.albedo *= .92 + .14 * broad;
            s.albedo /= 1. + .42 * s.albedo * s.albedo * (1. - s.metal); // no paint is as white as paper
            s.rough = clamp(s.rough + .15 * (mid - .5) * (1. - s.rough * .6), .04, 1.);
            if (id != SCAN) aged(s, id, mark, g, mid, fine, broad);
            if (g.y > .97 && fragMaterial.y == 0. && !mapped) {
                trodden(s, fragPosition.xz);
                if (materials[id].x < 9.) { // concrete, granite, paving: not the grass
                    marked(s, fragPosition.xz, FLOOR_MARKS, 2., 11., vec2(12.), vec2(5.), 6.4, .5, 13.);
                    marked(s, fragPosition.xz, FLOOR_MARKS, 14., 2., vec2(27.), vec2(18.), 2.2, .5, 37.);
                }
            }
            s.open *= mark.a;
            if (fragMaterial.y > 0.) s.glow = tint * fragMaterial.y;
        } else {
            float layer = float(id - 100);
            vec4 c = texture(pictureColour, vec3(uv, layer));
            if (c.a < .42) discard;
            if (fragMaterial.y < 0.) c.rgb *= 1.55; // a leaf by day
            vec2 worn = pictureWorn[int(layer)];
            vec2 n = texture(pictureRelief, vec3(uv, layer)).xy * 2. - 1.;
            s = Skin(c.rgb * tint, worn.x, worn.y, fragPaint.a, .5, vec3(n, sqrt(max(0., 1. - dot(n, n)))), c.rgb * max(fragMaterial.y, 0.));
        }
    }
    // The frame of the pattern on this surface, from how both change on screen.
    vec2 ux = dFdx(uv), uy = dFdy(uv);
    vec3 rx = cross(py, g), ry = cross(g, px);
    vec3 T = rx * ux.x + ry * uy.x, B = rx * ux.y + ry * uy.y;
    float most = max(dot(T, T), dot(B, B));
    vec3 n = g;
    if (most > 1e-14) {
        float k = inversesqrt(most);
        n = normalize(T * k * s.bump.x - B * k * s.bump.y + g * max(s.bump.z, .05));
    }
    if (dot(own, own) > 0.) { // the relief of its own map, in the frame of that one
        ux = dFdx(fragOwn.xy);
        uy = dFdy(fragOwn.xy);
        T = rx * ux.x + ry * uy.x;
        B = rx * ux.y + ry * uy.y;
        most = max(dot(T, T), dot(B, B));
        if (most > 1e-16) n = normalize(n + (T * own.x - B * own.y) * inversesqrt(most));
    }
    if (dot(n, v) < .02) n = normalize(n + v * (.02 - dot(n, v)));
    float rough = clamp(s.rough, .045, 1.);
    // Edges bend too fast for a pixel: widen the highlight there.
    vec3 bend = fwidth(g);
    rough = sqrt(sqrt(min(1., rough * rough * rough * rough + min(.18, dot(bend, bend) * .35))));
    vec3 f0 = mix(vec3(.04), s.albedo, s.metal), albedo = s.albedo * (1. - s.metal);

    bool leaf = surface != 8 && fragMaterial.y < 0.;
    float direct = dot(g, sunDir) > 0. || leaf ? sunlight(fragPosition, leaf ? sunDir : g) : 0.;
    if (surface == 8 && s.glow.g > 0. && g.y < -.5) {
        // Under a cornice there are no lamps: the open sky lights it from the side.
        Around side = probesAround(fragPosition - vec3(0., 1.2, 0.), g);
        vec3 most = max(max(probeLight(side, vec3(1., 0., 0.)), probeLight(side, vec3(-1., 0., 0.))),
                        max(probeLight(side, vec3(0., 0., 1.)), probeLight(side, vec3(0., 0., -1.))));
        s.glow *= 1. - smoothstep(.62, .95, dot(most, vec3(.3, .5, .2)));
    }
    vec3 mirrored, color = indirect(fragPosition, g, n, v, albedo, rough, f0, s.open, mirrored);
    if (leaf) color = color * 1.9 + albedo * vec3(.80, 1., .45) * probeLight(probesAround(fragPosition, g), -g) * .9; // the sky comes through them too
    color += lobe(albedo, n, v, sunDir, rough, f0) * sunColor * direct;
    if (leaf) color += albedo * sunColor * direct * vec3(.42, .46, .20) * (1. - max(dot(n, sunDir), 0.)); // through the leaves
    ivec2 listed = lightCell();
    if (listed.x >= 0) {
        vec3 lamps = vec3(0.);
        for (int part = 0; part < 4; part++) {
            uint word = lightWord(listed + ivec2(part, 0));
            for (int turn = 0; turn < 32; turn++) {
                if (word == 0u) break;
                uint lowest = word & (~word + 1u);
                word ^= lowest;
                lamps += lampLight(int((floatBitsToUint(float(lowest)) >> 23) - 127u) + part * 32, albedo, n, v, rough, f0);
            }
        }
        color += lamps * mix(1., s.open, .6);
    }
    if (n.y > .45) {
        float contact = 0.;
        for (int i = 0; i < bodyCount; i++) {
            vec3 delta = fragPosition - feet[i].xyz;
            vec2 radial = delta.xz / feet[i].w;
            contact = max(contact, exp(-dot(radial, radial) * .85) * exp(-abs(delta.y) * 1.46));
        }
        color *= 1. - .6 * contact;
    }
    if (glass != 0) { // what it mirrors covers what is behind
        float nv = max(dot(n, v), 0.), fresnel = .04 + .96 * pow(1. - nv, 5.);
        color += mirrored;
        alpha = clamp(alpha + fresnel, 0., 1.);
        color /= max(alpha, .05);
        color = hazed(color, fragPosition);
        finalColor = vec4(color, alpha);
        return;
    }
    color += mirrored + s.glow;
    color = hazed(color, fragPosition);
    if (any(isnan(color)) || any(isinf(color))) color = vec3(0.);
    // A negative alpha asks for the reflections of what is on the screen.
    float gloss = g.y > .98 ? clamp((.42 - rough) * 2.4, 0., 1.) : 0.;
    finalColor = vec4(min(color, vec3(200.)), gloss > .02 ? -gloss : 1.);
}
)GLSL");
}

inline std::string daySky()
{
    return std::string(R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform vec3 forwardDir, side, vertical, sunDir, sunColor, viewPos;
)GLSL") + daylight + std::string(R"GLSL(
void main() {
    vec2 uv = 2. * fragTexCoord - 1.;
    vec3 d = normalize(forwardDir + uv.x * side - uv.y * vertical);
    float u = (atan(d.x, d.z) - sunAzimuth) / 6.2831853, h = acos(clamp(d.y, -1., 1.)) / 1.5707963;
    // Derivatives worked out by hand: they jump where the panorama closes.
    float mip = log2(max(length(dFdx(d)), 1e-6) * 8192. / 6.2831853);
    vec3 c = pow(textureLod(texture0, vec2(u, clamp(h, .0005, .9985)), clamp(mip, 0., 6.)).rgb, vec3(2.2)) * 3.;
    float near = max(dot(d, sunDir), 0.);
    c += vec3(1., .88, .70) * (.22 * pow(near, 40.) + 60. * smoothstep(.99990, .99996, near));
    // The far haze, which joins the sky and the city below.
    vec3 tint = mix(skyAt(normalize(vec3(d.x, max(d.y, .015) + .02, d.z)), 3.), vec3(.86, .95, 1.06), .6);
    c = mix(c, tint, 1. - smoothstep(-.01, .16, d.y));
    finalColor = vec4(c, 1.);
}
)GLSL");
}
} // namespace lb::gl
