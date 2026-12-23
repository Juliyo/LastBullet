#pragma once
#include <string>
// GLSL 3.30 programs. Scene shading is HDR; the composite pass tone maps.
namespace lb::gl
{
inline constexpr int kMaxLights = 64, kMostLights = 128; // the second, only by day
inline constexpr int kLightSide = 32, kLightTall = 8; // cells of the grid of lights

// Raylib maps the second UV pair to attribute 5. The weights occupy
// normalised vertex colour and the live palette is shared by all passes.
inline const std::string skinning = R"GLSL(#version 330
in vec3 vertexPosition;
in vec2 vertexTexCoord;
in vec2 vertexTexCoord2;
in vec4 vertexColor;
uniform mat4 mvp;
uniform int surface;
in mat4 instanceTransform;
uniform int instanced;
// The 65 bones of the clothes' skeleton, then the two gloves; two joint
// indices are packed in each texture coordinate (tools/rig_outfits.py).
uniform mat4 joints[67];
// A collapsing building: the place of each chunk, four texels apiece.
uniform sampler2D chunkMap;
mat4 skin() {
    if (instanced != 0) return instanceTransform;
    if (surface == 8) {
        int at = int(vertexTexCoord2.x + .5);
        ivec2 cell = ivec2(at % 256 * 4, at / 256);
        return transpose(mat4(texelFetch(chunkMap, cell, 0), texelFetch(chunkMap, cell + ivec2(1, 0), 0),
                              texelFetch(chunkMap, cell + ivec2(2, 0), 0), vec4(0., 0., 0., 1.)));
    }
    if (surface != 6 && surface != 11) return mat4(1.);
    ivec2 pair = ivec2(vertexTexCoord2 + .5) % 16384; // above, what trajes.py marks
    return joints[pair.x / 128] * vertexColor.r + joints[pair.x % 128] * vertexColor.g
         + joints[pair.y / 128] * vertexColor.b + joints[pair.y % 128] * vertexColor.a;
}
)GLSL";

inline const std::string litVertex = skinning + R"GLSL(
in vec3 vertexNormal;
in vec4 vertexTangent;
out vec4 fragPaint;
out vec3 localPosition;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 lightVP;
uniform float depthBias; // pulls stacked coplanar props forward
out vec3 fragPosition;
out vec2 fragTexCoord;
out vec3 fragNormal;
out vec4 fragTangent;
out vec4 fragShadow;
flat out vec4 chunkState; // damage, load, material of a lump (-1: falling), rubble on it
flat out int chunkTone;   // whose colours a chunk wears; 0, nobody's
void main() {
    chunkState = vec4(0.);
    if (surface == 8) {
        int at = int(vertexTexCoord2.x + .5);
        chunkState = texelFetch(chunkMap, ivec2(at % 256 * 4 + 3, at / 256), 0);
    }
    mat4 bones = skin();
    vec4 p = bones * vec4(vertexPosition, 1.0);
    vec4 world = instanced != 0 ? p : matModel * p;
    fragPosition = world.xyz;
    fragPaint = vertexColor;
    // Clothes: how open to the light, and how much of an edge.
    if (surface == 6) fragPaint = vec4(floor((vertexTexCoord2 + .5) / 16384.) / 63., 0., 1.);
    localPosition = vertexPosition;
    chunkTone = 0;
    if (surface == 8) {
        // Patterns run along the walls of the building, whichever way it faces.
        chunkTone = int(floor(vertexTexCoord2.y / 8. + .0001));
        float yaw = vertexTexCoord2.y - 8.*float(chunkTone), c = cos(yaw), s = sin(yaw);
        localPosition = vec3(c*vertexPosition.x - s*vertexPosition.z, vertexPosition.y,
                             s*vertexPosition.x + c*vertexPosition.z);
    }
    fragTexCoord = vertexTexCoord;
    vec3 normal = vertexNormal;
    vec3 tangent = mat3(bones) * vertexTangent.xyz;
    if (instanced != 0) {
        // The columns are orthogonal with independent scale along each axis.
        vec3 scale2 = vec3(dot(bones[0].xyz, bones[0].xyz), dot(bones[1].xyz, bones[1].xyz),
                           dot(bones[2].xyz, bones[2].xyz));
        normal = mat3(bones) * (normal / max(scale2, vec3(1e-8)));
    } else {
        normal = mat3(matNormal) * (mat3(bones) * normal);
        tangent = mat3(matModel) * tangent;
    }
    // Some soldier vertices have no normal: never normalize a zero vector.
    fragNormal = dot(normal, normal) > 1e-8 ? normalize(normal) : vec3(0.0, 1.0, 0.0);
    fragTangent = vec4(tangent, vertexTangent.w);
    fragShadow = lightVP * world;
    gl_Position = mvp * p;
    gl_Position.z -= depthBias * gl_Position.w;
}
)GLSL";

// Team mates behind walls: an outline in their colour, brightest at the edges.
constexpr auto xrayFragment = R"GLSL(#version 330
in vec3 fragPosition;
in vec3 fragNormal;
uniform vec3 viewPos;
uniform vec4 xrayColor;
out vec4 finalColor;
void main() {
    vec3 v = normalize(viewPos - fragPosition);
    float rim = 1.0 - abs(dot(normalize(fragNormal), v));
    float edge = smoothstep(0.45, 0.85, rim);
    finalColor = vec4(xrayColor.rgb * (0.9 + 1.6 * edge), xrayColor.a * (0.3 + 0.7 * edge));
}
)GLSL";

// Noise, cracks and broken masonry, for all that comes down.
constexpr auto crumbling = R"GLSL(
float surfaceNoise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f*f*(3.-2.*f);
    vec4 h = fract(sin(vec4(dot(i,vec2(127.1,311.7)),dot(i+vec2(1,0),vec2(127.1,311.7)),
                            dot(i+vec2(0,1),vec2(127.1,311.7)),dot(i+vec2(1,1),vec2(127.1,311.7))))*43758.55);
    return mix(mix(h.x,h.y,f.x),mix(h.z,h.w,f.x),f.y);
}
// Paint, plaster and what is behind them, in the place each chunk was built:
// the pattern stays on a piece wherever it falls. Height feeds the relief.
vec3 fissures(vec3 paint, vec2 p, float harm) {
    // Fine cracks between random cells, in two sizes; past half, the paint
    // comes off along them.
    float web = 0., bare = 0.;
    for (int size = 0; size < 2; size++) {
        vec2 q = p*(size == 0 ? .55 : 1.7), cell = floor(q);
        float first = 9., second = 9., pick = 0.;
        for (int i = 0; i < 9; i++) {
            vec2 at = cell+vec2(i%3-1,i/3-1);
            vec2 seed = fract(sin(vec2(dot(at,vec2(127.1,311.7)),dot(at,vec2(269.5,183.3))))*43758.55);
            float far = length(at+seed-q);
            if (far < first) { second = first; first = far; pick = seed.y; }
            else second = min(second,far);
        }
        float reach = size == 0 ? smoothstep(.03,.4,harm) : smoothstep(.45,.95,harm)*step(.45,pick);
        float wide = (.006+.022*harm)*(size == 0 ? .7 : 1.);
        float soft = fwidth(q.x)+fwidth(q.y);
        web = max(web,(1.-smoothstep(wide,wide+soft+.008,second-first))*reach);
        if (size == 0) bare = smoothstep(.16*harm,.0,second-first)*smoothstep(.5,.9,harm);
    }
    bare *= step(.4,surfaceNoise(p*4.1));
    paint = mix(paint*(1.-.12*harm),vec3(.47,.44,.40)*(.8+.3*surfaceNoise(p*8.)),bare*.85);
    return mix(paint,vec3(.10,.09,.08),web*.8);
}
// Broken masonry: stones of two sizes in their own dust. Height for the relief.
vec3 rubble(vec2 p, out float height) {
    vec3 paint = vec3(.60,.57,.52)*(.72+.3*surfaceNoise(p*7.)+.12*surfaceNoise(p*.6));
    height = .25*surfaceNoise(p*9.);
    for (int size = 1; size >= 0; size--) {
        vec2 q = p*(size == 0 ? 1.05 : 2.9)+float(size)*7.3, cell = floor(q);
        float first = 9., second = 9.;
        vec2 pick = vec2(0.);
        for (int i = 0; i < 9; i++) {
            vec2 at = cell+vec2(i%3-1,i/3-1);
            vec2 seed = fract(sin(vec2(dot(at,vec2(127.1,311.7)),dot(at,vec2(269.5,183.3))))*43758.55);
            float far = length(at+seed-q);
            if (far < first) { second = first; first = far; pick = seed; }
            else second = min(second,far);
        }
        if (pick.x > (size == 0 ? .45 : .75)) continue;
        float edge = second-first, soft = fwidth(q.x)+fwidth(q.y);
        float stone = smoothstep(.10,.16+soft,edge);
        float tone = fract(pick.y*17.3);
        vec3 c = pick.y < .22 ? vec3(.58,.33,.25) : mix(vec3(.48,.46,.43),vec3(.76,.73,.68),tone);
        c *= .78+.34*surfaceNoise(q*3.+pick*9.);
        paint = mix(paint*mix(1.,smoothstep(.0,.13+soft,edge)*.55+.45,.8),c,stone);
        height = mix(height,(size == 0 ? 2.4 : 1.2)*(.6+.4*tone)+dot(fract(q)-.5,pick-.5)*2.,stone);
    }
    return paint;
}
)GLSL";

constexpr auto litHead = R"GLSL(#version 330
#define MAX_LIGHTS 64
uniform vec3 viewPos;
uniform vec3 sunDir;            // towards the light
uniform vec3 sunColor;
uniform int byDay;              // in Haneul: lit by its sky and its probes, see shaders_day.hpp
)GLSL";
inline const std::string litFragment = std::string(R"GLSL(
in vec3 fragPosition;
in vec4 fragPaint;
in vec3 localPosition;
uniform mat4 matModel;
uniform int surface;
uniform float time;
uniform sampler2D detailMap;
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
uniform vec3 skyAmbient;
uniform vec3 groundAmbient;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float cloudTop;         // the sea of clouds under Haneul; 0: none
uniform float emissiveGain;
uniform float shadowTexel;
uniform mat4 lightVP;
// Which lights can reach each part of the arena, 64 bits in two texels.
uniform sampler2D lightGrid;
uniform vec3 gridFrom;
uniform vec3 gridScale;
uniform int bodyCount;
uniform vec4 feet[12];
uniform vec4 lightPos[MAX_LIGHTS];   // xyz, range
uniform vec4 lightColor[MAX_LIGHTS]; // rgb * intensity
uniform vec4 lightDir[MAX_LIGHTS];   // xyz, cos(outer cone) or -2 for point lights
uniform vec4 tint;                   // overlay colour (rgb) and strength (a)
uniform float ghost;                 // share of the pixels left out, for cloaks
uniform float teamHue;               // < 0: keep the original blue soldier
uniform vec4 rim;                    // fresnel rim colour (rgb) and strength (a): soldiers read from afar
uniform vec4 weave;                  // clothes: tiles in the texture (under 0, no dust on them), loose fibre, relief, seen from afar
uniform vec3 aimWay;                 // where the local pilot looks, for the sight
uniform float ownView;               // the arms of the local pilot: their own shadows
uniform float ownSun;                // whether the sun gets to the pilot's face
uniform mat4 ownVP;
uniform sampler2D ownShadow;
uniform int debugMask;               // LASTBULLET_DEBUG: 1 shadows, 2 relief, 4 normal maps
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

float shadowFactor(vec3 n, vec3 at) {
    // Normal offset: look the shadow up from a point lifted off the surface
    // along its geometric normal, by a few shadow texels and more at grazing
    // sun. A depth bias alone left regular stripes of self-shadowing (acne)
    // on walls lit from the side. The normal-mapped n plays no part here.
    vec3 g = normalize(fragNormal);
    float nl = clamp(dot(g, sunDir), 0.0, 1.0);
    float texelWorld = 2.0 * shadowTexel / length(vec3(lightVP[0][0], lightVP[1][0], lightVP[2][0]));
    vec4 lifted = lightVP * vec4(at + g * texelWorld * (1.0 + 2.5 * sqrt(1.0 - nl * nl)), 1.0);
    vec3 p = lifted.xyz / lifted.w * 0.5 + 0.5;
    if (p.x <= 0.0 || p.x >= 1.0 || p.y <= 0.0 || p.y >= 1.0 || p.z >= 1.0) return 1.0;
    float bias = 0.00025;
    float lit = 0.0;
    for (int x = -2; x <= 2; x++)
        for (int y = -2; y <= 2; y++) {
            float d = texture(shadowMap, p.xy + vec2(x, y) * shadowTexel).r;
            lit += p.z - bias > d ? 0.0 : 1.0;
        }
    return lit / 25.0;
}

float sunHere(vec3 n) {
    vec3 g = normalize(fragNormal), at = fragPosition;
    float own = 1.;
    if (ownView > 0.) {
        // Looked up from beyond the pilot's own head, which would shade it all.
        at += sunDir * 2.6;
        float texel = 1. / float(textureSize(ownShadow, 0).x), size = 2. * texel / length(vec3(ownVP[0][0], ownVP[1][0], ownVP[2][0]));
        float nl = clamp(dot(g, sunDir), 0., 1.);
        vec4 l = ownVP * vec4(fragPosition + g * size * (1. + 2.5 * sqrt(1. - nl * nl)), 1.);
        vec3 p = l.xyz / l.w * .5 + .5;
        own = ownSun;
        if (all(greaterThan(p.xy, vec2(.004))) && all(lessThan(p.xy, vec2(.996))) && p.z < 1.) own *= penumbra(ownShadow, p, texel, .0008, leaning(ownVP, g));
    }
    return own <= 0. ? 0. : own * (byDay != 0 ? sunlight(at, g) : shadowFactor(n, at));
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

// Cracks follow the borders between neighbouring cells and become visible
// at the same damage level that is replicated to remote players.
vec3 fractures(vec3 paint, vec2 p, float micro, float harm) {
    vec2 cell = floor(p);
    float first = 9., second = 9., loose = 0.;
    for (int i = 0; i < 9; i++) {
        vec2 at = cell+vec2(i%3-1,i/3-1);
        vec2 seed = fract(sin(vec2(dot(at,vec2(127.1,311.7)),dot(at,vec2(269.5,183.3))))*43758.55);
        float far = length(at+seed-p);
        if (far < first) { second = first; first = far; loose = seed.x; }
        else second = min(second,far);
    }
    float wide = .012+.055*harm;
    float soft = fwidth(p.x)+fwidth(p.y)+.006;
    float crack = (1.-smoothstep(wide,wide+soft,second-first))*smoothstep(.02,.3,harm);
    float hole = step(1.-.42*harm,loose)*step(.2,harm);
    paint *= 1.-.13*harm-.10*loose*harm;
    paint = mix(paint,vec3(.31,.27,.24)*(.7+.5*micro),hole*.8);
    paint = mix(paint,vec3(.11,.09,.08),crack*.9);
    return paint;
}

flat in vec4 chunkState;
flat in int chunkTone;
uniform float strainView;
)GLSL") + crumbling + std::string(R"GLSL(
// The colours of Distrito: three squads, and what belongs to nobody.
vec3 squadPlaster() { return chunkTone == 1 ? vec3(.61,.71,.73) : chunkTone == 2 ? vec3(.76,.60,.48) :
                             chunkTone == 3 ? vec3(.66,.60,.74) : vec3(.68,.66,.61); }
vec3 squadPaint() { return chunkTone == 1 ? vec3(.11,.56,.64) : chunkTone == 2 ? vec3(.85,.41,.17) :
                           chunkTone == 3 ? vec3(.49,.31,.72) : vec3(.79,.63,.23); }
vec3 squadDeep() { return chunkTone == 1 ? vec3(.08,.27,.32) : chunkTone == 2 ? vec3(.36,.18,.11) :
                          chunkTone == 3 ? vec3(.22,.15,.33) : vec3(.23,.26,.30); }
vec3 squadNeon() { return chunkTone == 1 ? vec3(.02,.74,1.) : chunkTone == 2 ? vec3(1.,.20,.012) :
                          chunkTone == 3 ? vec3(.46,.11,1.) : vec3(1.,.54,.045); }
// Haneul, by day: the tower, the plant rooms, the tea house, the works, the
// depot and the cafe. A pale wall, a dark one and a mark for each.
vec3 roofWall() { return chunkTone == 5 ? vec3(.87,.86,.83) : chunkTone == 6 ? vec3(.74,.75,.74) :
                         chunkTone == 7 ? vec3(.91,.88,.81) : chunkTone == 8 ? vec3(.66,.64,.60) :
                         chunkTone == 9 ? vec3(.80,.82,.82) : vec3(.85,.88,.85); }
vec3 roofDeep() { return chunkTone == 5 ? vec3(.23,.24,.26) : chunkTone == 6 ? vec3(.31,.34,.37) :
                         chunkTone == 7 ? vec3(.33,.20,.14) : chunkTone == 8 ? vec3(.42,.41,.40) :
                         chunkTone == 9 ? vec3(.30,.34,.38) : vec3(.17,.35,.37); }
vec3 roofMark() { return chunkTone == 5 ? vec3(.68,.54,.36) : chunkTone == 7 ? vec3(.42,.26,.17) :
                         chunkTone == 8 ? vec3(.93,.42,.10) : chunkTone == 10 ? vec3(.24,.58,.57) : vec3(.96,.71,.11); }
vec3 rooftop(int kind, vec2 uv, bool level, float fine, float mid, float broad, float near, inout float rough,
             inout float height, inout vec3 glow) {
    float px = max(.02,fwidth(uv.y)), across = max(.02,fwidth(uv.x));
    if (kind == 10) { // crates and containers: boards
        float plank = fract(uv.y/.45), gap = 1.-smoothstep(.02,.07,min(plank,1.-plank));
        rough = .75;
        return mix(vec3(.72,.55,.35),vec3(.60,.43,.26),surfaceNoise(uv*vec2(1.2,14.)))*(1.-.55*gap);
    }
    if (kind == 4) { // large pale tiles
        vec2 e = abs(fract(uv/2.4)-.5)*2.4;
        float joint = 1.-smoothstep(.02,.02+max(.02,across),1.2-max(e.x,e.y));
        float tone = fract(sin(dot(floor(uv/2.4),vec2(12.99,78.23)))*43758.5);
        rough = .42;
        height -= joint*.4;
        vec3 c = vec3(.76,.75,.71)*(.92+.10*tone+.05*broad);
        c = mix(c,mix(vec3(.45,.43,.40),vec3(.92,.90,.86),fract(broad*9.)),smoothstep(.66,.8,surfaceNoise(uv*13.))*near*.45);
        return mix(c,vec3(.42,.42,.41),joint*.7);
    }
    if (kind == 6) { // ceilings with long lamps
        vec2 bay = (fract(uv/vec2(8.7,10.6))-.5)*vec2(8.7,10.6);
        vec2 g = abs(fract(uv/2.6)-.5)*2.6;
        float grid = 1.-smoothstep(.02,.05,1.3-max(g.x,g.y));
        vec2 lamp = abs(bay)-vec2(.17,2.3);
        glow = vec3(1.,.95,.86)*step(max(lamp.x,lamp.y),0.)*(chunkState.z < -.5 ? 0. : 2.6);
        return vec3(.88,.87,.84)*(.93+.05*broad+.04*fine)*(1.-.22*grid);
    }
    if (kind == 7 && chunkTone == 7) { // fired tiles, in rows down the slope
        float row = abs(fract(uv.x/.8)-.5)*2., course = fract(uv.y/.95);
        rough = .55;
        height += (1.-row*row)*1.4+course*.3;
        return mix(vec3(.17,.19,.22),vec3(.36,.39,.42),smoothstep(.25,1.,1.-row))*(.85+.25*fine)*(.86+.14*smoothstep(.0,.12,course));
    }
    if (kind == 7) { // a membrane welded in strips
        float seam = 1.-smoothstep(.03,.03+max(.03,across),abs(fract(uv.x/3.4)-.5)*3.4);
        float stain = smoothstep(.45,.9,broad*.7+mid*.3);
        rough = .8;
        height += seam*.4;
        return mix(vec3(.70,.71,.69),vec3(.55,.56,.55),stain)*(.92+.12*fine)*(1.-.22*seam);
    }
    if (level) return vec3(.60,.60,.58)*(.88+.16*fine);
    float up = mod(uv.y,8.);
    #define STRIPE(a,b) (smoothstep((a)-px,(a)+px,up)*(1.-smoothstep((b)-px,(b)+px,up)))
    float alight = chunkState.z < -.5 ? 0. : 1.;
    if (kind == 3) {
        vec3 c = mix(roofWall(),vec3(.90,.88,.84),.6);
        float slat = smoothstep(.10,.14,abs(fract(uv.x/.36)-.5)*.36);
        c = mix(mix(roofMark(),roofDeep(),.45)*(1.-.35*slat*near),c,STRIPE(1.55,9.));
        c = mix(c,vec3(.25,.26,.27),1.-smoothstep(.22,.22+px,up));
        return c*(.95+.05*broad+.05*fine);
    }
    float rim = STRIPE(7.2,8.1);
    vec3 c;
    if (kind == 1 && chunkTone == 9) { // corrugated sheet
        float rib = abs(fract(uv.x/.62)-.5)*2.;
        rough = .5;
        height += smoothstep(.35,.6,rib)*1.3*near;
        c = roofWall()*mix(1.,.80+.24*smoothstep(.35,.6,rib),near);
        c = mix(c,roofMark(),STRIPE(5.75,6.6));
    } else if (kind == 1 && chunkTone == 7) { // plaster between timbers
        float beam = 1.-smoothstep(.16,.16+across,abs(fract(uv.x/2.8)-.5)*2.8);
        beam = max(beam,max(STRIPE(.0,.42),max(STRIPE(1.2,1.42),STRIPE(5.35,5.6))));
        c = mix(roofWall()*(.94+.06*broad+.05*fine),roofMark()*(.8+.35*surfaceNoise(uv*vec2(9.,1.4))),beam);
        height += beam*.8;
    } else if (kind == 1) { // panels of concrete, each a little its own colour
        vec2 size = vec2(2.35,2.4), cell = floor(uv/size), e = abs(fract(uv/size)-.5)*size;
        float joint = max(1.-smoothstep(.02,.02+max(.03,across),size.x*.5-e.x),1.-smoothstep(.02,.02+max(.03,px),size.y*.5-e.y));
        float tone = fract(sin(dot(cell,vec2(12.99,78.23)))*43758.5);
        c = roofWall()*(.93+.08*tone+.06*broad+.04*fine);
        c *= 1.-.12*smoothstep(.55,.95,surfaceNoise(vec2(uv.x*1.9,uv.y*.14)))*smoothstep(1.,5.5,up);
        vec2 hole = abs(e-size*vec2(.32,.30));
        c *= 1.-.45*(1.-smoothstep(.05,.09,length(hole)))*near;
        c *= 1.-.38*joint;
        height -= joint*.6;
    } else if (chunkTone == 7) {
        c = roofMark()*(.72+.45*surfaceNoise(uv*vec2(8.,1.1)))*(1.-.4*(1.-smoothstep(.02,.05,abs(fract(uv.x/.5)-.5)*.5))*near);
        rough = .6;
    } else { // the ground floor: dark, fluted
        float flute = abs(fract(uv.x/.5)-.5)*2.;
        c = mix(roofDeep(),roofWall(),chunkTone == 8 ? .55 : .06)*(.88+.14*mid+.08*fine);
        c *= mix(1.,.80+.24*smoothstep(.2,.7,flute),near);
        height += flute*.5*near;
        c = mix(c,roofMark(),STRIPE(6.45,6.62));
        rough = .6;
        if (chunkTone == 5 || chunkTone == 10) glow = vec3(1.,.86,.62)*STRIPE(6.30,6.38)*alight*1.5;
    }
    c = mix(c,chunkTone == 7 ? roofMark()*.8 : roofWall()*.96,rim);
    c = mix(c,roofMark(),STRIPE(7.36,7.56));
    #undef STRIPE
    return c;
}
vec3 masonry(int kind, vec3 at, vec3 axis, out float rough, out float height, out vec3 glow) {
    bool level = axis.y > max(axis.x,axis.z);
    vec2 uv = level ? at.xz : axis.x > axis.z ? at.zy : at.xy;
    float fine = surfaceNoise(uv*9.), mid = surfaceNoise(uv*2.3+17.), broad = surfaceNoise(uv*.31+5.);
    float near = 1.-smoothstep(.02,.12,max(fwidth(uv.x),fwidth(uv.y)));
    glow = vec3(0.);
    rough = .88;
    height = mix(.5,fine,near)*.4+mid*.6;
    if (kind == 32) { // concrete, with its aggregate
        float pebble = smoothstep(.62,.8,surfaceNoise(uv*5.5+3.))*near;
        vec3 c = mix(vec3(.50,.48,.45),vec3(.62,.60,.56),mid);
        c = mix(c,mix(vec3(.38,.34,.31),vec3(.70,.66,.60),fract(broad*7.)),pebble*.55);
        height += pebble*.8;
        return c*(.82+.3*fine);
    }
    if (kind == 33) { // brick
        vec2 b = uv/vec2(1.05,.42);
        b.x += .5*mod(floor(b.y),2.);
        vec2 cell = floor(b), in_ = fract(b);
        vec2 edge = min(in_,1.-in_)*vec2(1.05,.42);
        float mortar = 1.-smoothstep(.02,.05,min(edge.x,edge.y));
        float tone = fract(sin(dot(cell,vec2(12.99,78.23)))*43758.5);
        vec3 c = mix(vec3(.50,.23,.16),vec3(.66,.35,.24),tone)*(.8+.35*fine);
        height += (1.-mortar)*.7;
        return mix(c,vec3(.62,.58,.52)*(.85+.25*fine),mortar*mix(.5,1.,near));
    }
    if (kind == 34) return mix(vec3(.70,.68,.64),vec3(.82,.80,.76),fine)*(.9+.1*mid);
    if (kind == 35) { rough = .15; return vec3(.55,.70,.72); }
    if (kind == 8 && chunkTone > 4) { // by day the panes mirror the sky
        float streak = smoothstep(.45,.55,surfaceNoise(vec2((uv.x+uv.y*.6)*.35,3.)));
        rough = .08;
        glow = mix(vec3(.13,.22,.29),vec3(.26,.38,.46),streak);
        return vec3(.38,.55,.62);
    }
    if (kind == 8) { rough = .1; return vec3(.10,.15,.17); }
    if (kind == 36 || kind == 9) {
        rough = .42;
        return mix(vec3(.33,.37,.41),vec3(.40,.28,.20),smoothstep(.55,.8,broad*.6+fine*.4)*.7);
    }
    if (kind == 40) { rough = .6; return vec3(.36,.20,.13)*(.7+.6*fine); }
    if (kind == 41) { rough = .5; return mix(vec3(.13,.14,.13),vec3(.75,.55,.08),step(.6,fract((uv.x+uv.y)*3.))); }
    if (kind == 49) { glow = vec3(6.,.35,.15)*(.35+.65*step(.5,fract(time*2.))); return vec3(.4,.02,.02); }
    if (kind == 42) { // the yard: slabs with a painted grid
        vec2 g = abs(fract(uv/6.+.5)-.5)*6.;
        float joint = 1.-smoothstep(.03,.03+max(.03,fwidth(uv.x)),min(g.x,g.y));
        float line = 1.-smoothstep(.12,.12+max(.04,fwidth(uv.x)),abs(max(abs(uv.x)-27.,abs(uv.y)-21.)));
        vec3 c = vec3(.42,.43,.44)*(.78+.2*broad+.16*mid+.1*fine);
        c = mix(c,vec3(.24,.25,.26),joint*.7);
        height -= joint*.6;
        return mix(c,vec3(.92,.66,.12),line*.85*step(.25,mid));
    }
    if (kind == 43) return vec3(.55,.56,.57)*(.86+.06*broad+.14*fine);
    if (chunkTone > 4 && kind > 0 && kind < 11 && kind != 5)
        return rooftop(kind,uv,level,fine,mid,broad,near,rough,height,glow);
    if (kind == 10 && chunkTone > 0) { // containers in the colour of the street
        rough = .55;
        if (level) return vec3(.20,.22,.25)*(.8+.3*fine);
        float rib = smoothstep(.10,.16,abs(fract(uv.x/.42)-.5)*.42);
        float frame = step(.93,abs(fract(uv.y/8.)*8./2.5*2.-1.));
        height += rib*.7;
        return mix(mix(squadPaint(),squadDeep(),rib*.75),vec3(.20,.23,.27),frame)*(.85+.15*mid+.08*fine);
    }
    if (kind == 10) { // crates
        float plank = fract(uv.y/.45), gap = 1.-smoothstep(.02,.07,min(plank,1.-plank));
        rough = .75;
        return mix(vec3(.62,.45,.27),vec3(.50,.34,.19),surfaceNoise(uv*vec2(1.2,14.)))*(1.-.6*gap);
    }
    float alight = chunkState.z < -.5 ? 0. : 1.;
    if (chunkTone > 0 && (kind == 1 || kind == 2 || kind == 3)) {
        // The buildings of Distrito, with storeys of 8.
        float up = mod(at.y,8.), soft = max(.02,fwidth(at.y));
        if (level) return mix(vec3(.36,.37,.39),vec3(.46,.46,.47),mid)*(.85+.2*fine);
        // A stripe between two heights, from 0 to 1.
        #define STRIPE(a,b) (smoothstep((a)-soft,(a)+soft,up)*(1.-smoothstep((b)-soft,(b)+soft,up)))
        if (kind == 3) {
            vec3 c = mix(mix(squadDeep(),vec3(.45,.46,.47),.35),mix(squadPlaster(),vec3(.80,.78,.74),.6),STRIPE(2.1,9.));
            c = mix(c,squadPaint(),STRIPE(2.0,2.22));
            c = mix(c,vec3(.17,.18,.20),1.-smoothstep(.30,.30+soft,up));
            return c*(.90+.09*broad+.07*fine);
        }
        float joint = 1.-smoothstep(.02,.02+max(.03,fwidth(uv.x)),abs(fract(uv.x/3.05)-.5)*3.05);
        joint = max(joint,STRIPE(2.62,2.68)*.8);
        float band = STRIPE(6.52,6.92), rim = STRIPE(7.2,8.1);
        vec3 c;
        if (kind == 1) {
            c = squadPlaster()*(.86+.12*broad+.09*mid+.05*fine);
            c *= 1.-.20*smoothstep(.52,.9,surfaceNoise(vec2(uv.x*1.9,uv.y*.14)))*smoothstep(1.,5.5,up);
            // Dark panels between the windows of some bays.
            c = mix(c,squadDeep()*(.9+.2*fine),STRIPE(.78,1.42)*step(.45,fract(floor(uv.x/3.05+.5)*.381)));
            c *= 1.-.45*joint;
        } else {
            c = mix(squadDeep(),vec3(.42,.43,.44),.26)*(.84+.18*mid+.10*fine);
            c *= 1.-.55*joint;
            rough = .72;
        }
        height -= joint*.6;
        c = mix(c,vec3(.33,.33,.35)*(.85+.25*fine),1.-smoothstep(.7,.7+soft,up));
        c = mix(c,squadPaint()*(.88+.14*mid),band);
        c = mix(c,vec3(.19,.22,.25)*(.9+.15*fine),rim);
        c = mix(c,squadPaint()*(.88+.14*mid),STRIPE(7.42,7.72));
        float neon = STRIPE(6.28,6.36);
        glow = squadNeon()*neon*alight*(kind == 1 ? 1.5 : 1.9);
        #undef STRIPE
        return mix(c,squadPaint(),neon);
    }
    if (chunkTone > 0 && kind == 6) { // ceilings, with their lamps
        vec2 bay = vec2(fract(uv.x/8.7)-.5,fract(uv.y/10.6)-.5)*vec2(8.7,10.6);
        vec2 g = abs(fract(uv/2.6)-.5)*2.6;
        float grid = 1.-smoothstep(.02,.05,1.3-max(g.x,g.y));
        vec2 lamp = abs(bay)-vec2(.20,2.3), box = abs(bay)-vec2(.36,2.5);
        vec3 c = vec3(.50,.51,.53)*(.88+.08*broad+.06*fine)*(1.-.35*grid);
        c = mix(c,vec3(.09,.10,.11),step(max(box.x,box.y),0.));
        glow = vec3(1.,.86,.66)*step(max(lamp.x,lamp.y),0.)*alight*1.5;
        return c;
    }
    // From here on, painted faces. The storeys are 7.5 tall.
    float storey = mod(at.y,7.5);
    if (kind == 1) { // facade: render, with a joint and a stain under each sill
        float joint = 1.-smoothstep(.04,.08,abs(storey-.12));
        vec3 c = vec3(.83,.74,.60)*(.88+.10*broad+.08*mid+.05*fine);
        c *= 1.-.16*smoothstep(.55,.9,surfaceNoise(vec2(uv.x*2.1,uv.y*.16)));
        height -= joint*.6;
        return mix(c,vec3(.35,.31,.27),joint*.6);
    }
    if (kind == 2) {
        float seam = level ? 0. : 1.-smoothstep(.02,.05,abs(fract(uv.x/3.17)-.5)*3.17);
        rough = .7;
        return mix(vec3(.09,.34,.38),vec3(.13,.42,.45),mid)*(.88+.15*fine)*(1.-.4*seam);
    }
    if (kind == 3) {
        float band = smoothstep(1.86,1.9,storey);
        vec3 c = mix(vec3(.42,.52,.50),vec3(.86,.84,.79),band);
        c = mix(vec3(.30,.27,.24),c,smoothstep(.0,.03,abs(storey-1.88)-.05));
        c = mix(vec3(.32,.28,.24),c,smoothstep(.30,.34,storey));
        return c*(.93+.06*broad+.05*fine);
    }
    if (kind == 4 && chunkTone > 0) { // paving, with a studded strip here and there
        vec2 q = uv/vec2(2.2,1.1);
        q.x += .5*mod(floor(q.y),2.);
        vec2 e = min(fract(q),1.-fract(q))*vec2(2.2,1.1);
        float joint = 1.-smoothstep(.02,.02+max(.02,fwidth(uv.x)),min(e.x,e.y));
        float tone = fract(sin(dot(floor(q),vec2(12.99,78.23)))*43758.5);
        rough = .52;
        height -= joint*.5;
        return mix(vec3(.43,.45,.48)*(.84+.18*tone+.10*broad+.08*fine),vec3(.20,.21,.23),joint*.75);
    }
    if (kind == 4) {
        vec2 g = abs(fract(uv/1.3)-.5)*1.3;
        float joint = 1.-smoothstep(.02,.02+max(.02,fwidth(uv.x)),.65-max(g.x,g.y));
        float odd = mod(floor(uv.x/1.3)+floor(uv.y/1.3),2.);
        rough = .38;
        height -= joint*.5;
        return mix(mix(vec3(.72,.70,.66),vec3(.36,.40,.42),odd)*(.92+.1*fine),vec3(.30,.29,.28),joint*.8);
    }
    if (kind == 5) {
        float row = floor(uv.y/.62), along = uv.x/4.4+fract(sin(row*91.7)*437.5);
        float tone = fract(sin(dot(vec2(row,floor(along)),vec2(12.9,78.2)))*4375.8);
        vec2 e = vec2(abs(fract(along)-.5)*4.4,abs(fract(uv.y/.62)-.5)*.62);
        float gap = 1.-smoothstep(.0,.03,min(2.2-e.x,.31-e.y));
        rough = .5;
        return mix(vec3(.50,.32,.18),vec3(.64,.44,.26),tone)*(.8+.3*surfaceNoise(uv*vec2(1.5,16.)))*(1.-.55*gap*near);
    }
    if (kind == 6) {
        vec2 g = abs(fract(uv/2.6)-.5)*2.6;
        float joint = 1.-smoothstep(.02,.05,1.3-max(g.x,g.y));
        return vec3(.88,.87,.84)*(.93+.05*broad+.04*fine)*(1.-.3*joint);
    }
    rough = .95;
    return vec3(.33,.32,.31)*(.7+.4*fine+.2*broad); // gravel on the roof
}

uvec2 lightsHere() {
    vec3 at = (fragPosition - gridFrom) * gridScale;
    if (any(lessThan(at,vec3(0.))) || any(greaterThanEqual(at,vec3(32.,8.,32.)))) return uvec2(0u);
    ivec3 c = ivec3(at);
    ivec2 cell = ivec2(c.x * 4, c.y * 32 + c.z);
    uvec4 a = uvec4(texelFetch(lightGrid, cell, 0) * 255. + .5);
    uvec4 b = uvec4(texelFetch(lightGrid, cell + ivec2(1, 0), 0) * 255. + .5);
    return uvec2(a.x | a.y << 8 | a.z << 16 | a.w << 24, b.x | b.y << 8 | b.z << 16 | b.w << 24);
}
void main() {
    bool hero = surface >= 10;
    bool equipment = surface == 5 || surface == 6;
    bool district = surface == 7;
    int finish = district ? int(floor(fragPaint.a*255.+.5)) : 0;
    if (finish == 96 || finish == 80) {
        // Original 8 x 8 spectator sequence. Offset neighbouring sections
        // and inset the sample area so mipmaps never bleed into another frame.
        vec2 uv = finish == 96 ? vec2(atan(fragPosition.x,fragPosition.z)*(48./PI),
                                      -fragPosition.y/19.) : fragTexCoord;
        float start = dot(floor(uv),vec2(13.,29.));
        float frame = mod(floor(time*18.)+start,64.);
        vec2 cell = vec2(mod(frame,8.), floor(frame/8.));
        vec2 at = (cell + .014 + fract(uv)*.972)/8.;
        float mip = clamp(log2(max(.01, length(viewPos-fragPosition)*.025)), .1, 2.45);
        vec3 fans = pow(textureLod(texture0,at,mip).rgb,vec3(2.2));
        vec3 crowd = vec3(.008,.015,.031) + fans*vec3(.97,.92,1.24);
        float haze = smoothstep(25.,480.,length(viewPos-fragPosition));
        finalColor = vec4(mix(crowd, fogColor, haze*.28),1.);
        return;
    }
    vec4 base = texture(texture0, fragTexCoord) * colDiffuse;
    if (surface != 2 && !equipment && !hero && base.a < (district ? .16 : .4)) discard;
    if (district) base.rgb *= fragPaint.rgb;
    if (ghost > 0. && fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(.06711056,.00583715)))) < ghost) discard;
    // 0 original items, 1 architecture, 2 GLB kit, 3 pressure suit, 4 helmet.
    // Keep the artists' colour blocking, independently of props in the same clip.
    float shell = 0.;
    vec3 team = hsv2rgb(vec3(max(0.,teamHue),.755,.96));
    if (surface == 3 || surface == 4) {
        vec3 hsv = rgb2hsv(base.rgb);
        float blue = smoothstep(.54,.6,hsv.x)*(1.-smoothstep(.76,.83,hsv.x))*smoothstep(.15,.55,hsv.y);
        float white = (1.-hsv.y)*smoothstep(.45,.94,hsv.z);
        shell = smoothstep(.16,.85,blue);
        vec3 under = mix(.135 + base.rgb*.23,vec3(.59,.62,.65),white);
        vec2 st = fragTexCoord * 210.;
        vec2 fade = 1.-smoothstep(vec2(.12),vec2(.5),fwidth(st));
        float twill = sin(st.x*6.28)*sin((st.y+.5*st.x)*6.28)*fade.x*fade.y;
        vec3 paint = team * (.43+.43*hsv.z);
        float fleck = texture(detailMap,fragTexCoord*3.1).g;
        base.rgb = mix(under*(1.+.135*twill),paint,blue);
        if (surface == 3) {
            float y = fragPaint.r * 255.;
            float aa = max(.2,fwidth(y)*.6);
            // Reinforced boots and ribbing in the suit's reference pose.
            float boot = 1.-smoothstep(20.-aa,20.+aa,y);
            float sole = 1.-smoothstep(4.-aa,4.+aa,y);
            float cuff = 1.-smoothstep(2.-aa,2.+aa,abs(y-17.5));
            float straps = min(min(abs(y-29.),abs(y-52.)),min(abs(y-67.),abs(y-111.)));
            float webbing = 1.-smoothstep(1.7-aa,1.7+aa,straps);
            vec3 rubber = mix(vec3(.135,.156,.18),vec3(.29,.335,.37),smoothstep(4.,12.,y));
            base.rgb = mix(base.rgb,rubber,boot);
            base.rgb = mix(base.rgb,vec3(.075,.085,.094),sole);
            base.rgb = mix(base.rgb,team*.79,cuff);
            base.rgb = mix(base.rgb,vec3(.108,.127,.148),webbing*.94);
            float reflective = min(abs(y-33.),abs(y-68.));
            base.rgb = mix(base.rgb,team,.8*(1.-smoothstep(.65-aa,.65+aa,reflective)));
            shell *= (1.-.84*boot)*(1.-webbing);
            float sleeve = 1.-fragPaint.g;
            vec3 fibre = mix(vec3(.091,.109,.137), vec3(.185,.222,.266),hsv.z);
            float piping = 1.-smoothstep(.85-aa,.85+aa,abs(y-131.6));
            base.rgb = mix(base.rgb,mix(fibre*(1.+.18*twill),team*.69,piping),sleeve);
            shell *= 1.-sleeve;
        }
        base.rgb *= .78+.43*fleck;
    }
    vec3 albedo = pow(base.rgb, vec3(2.2));
    if (!district) albedo = mix(albedo, albedo * tint.rgb * 1.6, tint.a);
    float specMask = texture(texture1, fragTexCoord).r;
    float rough = mix(0.88, 0.32, specMask);
    vec3 f0 = vec3(mix(0.03, 0.22, specMask));
    if (surface == 3 || surface == 4) {
        rough = surface==4 ? .33 : mix(.81,.46,shell);
        f0 = vec3(mix(.029,.063,shell));
    }

    vec3 n = dot(fragNormal, fragNormal) > 1e-8 ? normalize(fragNormal) : vec3(0.0, 1.0, 0.0);
    if (!gl_FrontFacing) n = -n;
    vec4 normalMap = (surface <= 1 || equipment || hero || district) ? texture(texture2, fragTexCoord) : vec4(.5,.5,1.,0.);
    if (finish == 64) {
        vec2 flow = vec2(.021, -.009)*time;
        vec2 wave = texture(texture2,fragTexCoord*.31+flow).xy + texture(texture2,fragTexCoord-flow).xy - 1.;
        normalMap = vec4(wave*.27+.5,1.,.04);
    }
    if ((debugMask & 4) == 0 && (surface <= 1 || equipment || hero || district) && dot(fragTangent.xyz, fragTangent.xyz) > 0.01) {
        vec3 t = normalize(fragTangent.xyz - n * dot(n, fragTangent.xyz));
        vec3 b = cross(n, t) * (fragTangent.w < 0.0 ? -1.0 : 1.0);
        vec3 tn = normalMap.xyz * 2.0 - 1.0;
        if (surface == 6 && base.a < .93) {
            // The weave over the folds and the seams of the garment.
            float hard = 1. - smoothstep(.42, .60, base.a);
            tn.xy = tn.xy * 1.15 + (texture(texture1, fragTexCoord * abs(weave.x)).xy * 2. - 1.) * weave.z * mix(1., .25, hard);
        }
        vec3 mapped = mat3(t, b, n) * tn;
        if (dot(mapped, mapped) > 1e-8) n = normalize(mapped);
    }
    // Tile the original concrete atlas at constant density. Keep the GLB
    // projection local so fine wear on moving armour or props travels with it.
    vec3 selfLight = vec3(0);
    float gloss = 0.;
    // Alameda carries opaque PBR materials, cutouts, glazing and lighting
    // in the supplied texture set. Vertex alpha selects the finish per part.
    if (district) {
        float metal = normalMap.a;
        rough = clamp(base.a, .19, .87);
        f0 = mix(vec3(.039), max(albedo, vec3(.08)), metal);
        if (finish == 224 || finish == 64) {
            rough = .17;
            f0 = vec3(.12,.16,.19);
        }
        if (finish == 32) {
            // Nonmetallic pavements pack the supplied puddle mask in the
            // unused alpha of the normal map. Read it in world coordinates
            // so that film and wear continue across tile and kerb seams.
            vec2 street = fragPosition.xz;
            float pools = texture(texture2,street*.021).a;
            float film = texture(texture2,street*.0081+.174).a;
            float flatness = smoothstep(.925,.998,fragNormal.y);
            float wet = flatness*smoothstep(.35,.52,pools+.26*film);
            metal = 0.;
            albedo *= 1.-.28*wet-.13*film;
            rough = mix(clamp(rough,.47,.86),.17,wet);
            f0 = vec3(.039 + .029*wet);
            n = normalize(mix(n,fragNormal,.84*wet));
            gloss = (.05+.63*wet)*flatness;
        }
        if (finish == 192 || base.a >= .95) selfLight = albedo * 3.4;
        if (finish == 160) selfLight = albedo * .74;
        if (finish == 48) {
            float pulse = fract(fragTexCoord.x*.064-time*.09);
            selfLight = albedo * (.82 + .6*smoothstep(.72,.76,pulse));
        }
        if (finish == 128) {
            // Thin, two-sided foliage: broad highlights and transmitted light.
            rough = .96;
            f0 = vec3(.012);
            selfLight = albedo * (.074+.26*abs(dot(n,sunDir)));
        }
        albedo *= 1. - .62 * metal;
        if (tint.a > .01) {
            // Use a world projection: one fracture can cross glass, paint and
            // wood on the same panel without restarting at their UV seams.
            vec3 axis = abs(fragNormal);
            vec2 wall = axis.y > max(axis.x,axis.z) ? fragPosition.xz :
                        axis.x > axis.z ? fragPosition.zy : fragPosition.xy;
            vec2 warp = .082*sin(wall.yx*6.4)+.034*sin(wall*17.3);
            albedo = fractures(albedo,wall*.92+warp,base.r,tint.a);
            rough = .84;
            f0 = vec3(.034);
            selfLight *= .18;
        }
    }
    float open = 1., fuzz = 0., flesh = 0.;
    if (surface == 10 && fragPaint.b < .5) {
        // The pane of a sight: a trace of reflection, and a reticle far away
        // along the look, so that it is always where the shot goes.
        vec3 look = normalize(fragPosition - viewPos), up = normalize(vec3(0., 1., 0.) - aimWay * aimWay.y), side = cross(aimWay, up);
        vec2 at = vec2(dot(look, side), dot(look, up)) / max(dot(look, aimWay), .01);
        float px = fwidth(at.x) + fwidth(at.y), far = length(at);
        float mark = 1. - smoothstep(.0016, .0016 + px, far);
        mark = max(mark, (1. - smoothstep(.0007, .0007 + px, abs(far - .021))) * smoothstep(.0045, .0060, min(abs(at.x), abs(at.y))));
        mark = max(mark, (1. - smoothstep(.0007, .0007 + px, min(abs(at.x), abs(at.y)))) * step(.021, far) * step(far, .027));
        float facing_ = abs(dot(look, normalize(fragNormal))), sheen = .04 + .5 * pow(1. - facing_, 5.);
        vec3 tone = vec3(4.2, .42, .07);
        float solid_ = clamp(sheen + mark * .95, 0., 1.);
        finalColor = vec4(mix(skyAmbient * vec3(.55, .75, .9), tone, mark), solid_);
        return;
    }
    if (hero) {
        // tools/personajes/glb.py: occlusion, roughness, metal; squad, cloth, skin.
        vec3 packed_ = texture(texture1, fragTexCoord).rgb, kinds = texture(emissionMap, fragTexCoord).rgb;
        open = packed_.r;
        rough = packed_.g;
        shell = kinds.r;
        fuzz = kinds.g;
        flesh = kinds.b;
        if (teamHue >= 0.) albedo *= mix(vec3(1.), pow(team, vec3(1.9)) * 1.1, shell);
        f0 = mix(vec3(flesh > .4 ? .028 : .04), albedo, packed_.b);
        albedo *= 1. - packed_.b;
        // The relief that is too fine for a pixel becomes roughness.
        vec3 bend = fwidth(n);
        rough = sqrt(sqrt(min(1., rough*rough*rough*rough + min(.12, dot(bend, bend)*.30))));
    }
    if (equipment) {
        // Packed by import_equipment.py. Alpha is material data on this
        // opaque surface, never coverage. Keep the same lighting in both views.
        rough = clamp(base.a, .19, .84);
        float metal = normalMap.a;
        if (surface == 6) {
            // Fabric panels receive team dye without tinting their fasteners.
            shell = normalMap.a;
            vec4 thread = texture(texture1, fragTexCoord * abs(weave.x));
            float soft = smoothstep(.42, .60, base.a);
            open = pow(fragPaint.r, .72);
            // Dyed as cloth is: never as bright nor as pure as light.
            float plain = dot(albedo, vec3(.3, .6, .1));
            albedo = mix(albedo, plain * (pow(team, vec3(2.1)) * .80 + .035), shell);
            // Not even black cloth swallows more than this.
            albedo = mix(albedo, albedo * .86 + vec3(.017, .018, .020), soft * (1. - shell));
            // Uneven by hand spans, as anything worn and washed.
            float broad = surfaceNoise(localPosition.xy * 9. + localPosition.z * 7.) * .6 + surfaceNoise(localPosition.zy * 31. + localPosition.x * 23.) * .4;
            albedo *= .84 + .32 * broad;
            albedo *= mix(1., .62 + .50 * thread.b, .35 + .65 * soft);
            // Rubbed at the edges, dirty in the hollows, dusty by the ground.
            float rubbed = smoothstep(.62, 1., fragPaint.g) * smoothstep(.35, .75, broad);
            albedo = mix(albedo, albedo * 1.35 + .022, rubbed * .55);
            albedo *= mix(.70, 1., smoothstep(.10, .55, fragPaint.r));
            float dust = smoothstep(.46, .02, localPosition.y) * smoothstep(.25, .8, broad + .25 * (1. - localPosition.y * 2.)) * .38 * step(0., weave.x);
            albedo = mix(albedo, vec3(.23, .20, .165), dust);
            rough = mix(clamp(base.a * .85 + .06, .24, .7), clamp(.60 + .42 * (base.a - .5), .56, .92), soft);
            rough = clamp(rough + (thread.a - .5) * mix(.45, .25, soft) - rubbed * .10 * (1. - soft) + dust * .4 + (broad - .5) * .14, .2, .97);
            fuzz = weave.y * soft * (1. - dust);
            metal = .26 * (1.-smoothstep(.26,.50,base.a)) * (1. - shell);
            // The relief that is too fine for a pixel becomes roughness.
            vec3 bend = fwidth(n);
            rough = sqrt(sqrt(min(1., rough*rough*rough*rough + min(.12, dot(bend, bend)*.30))));
            if (base.a > .93) {
                // Dark curved glass with a narrow illuminated reflection.
                float strip = exp(-abs(localPosition.y - 1.738 - abs(localPosition.x)*.14) * 92.);
                albedo = mix(vec3(.008,.025,.048), vec3(.12,.77,.94), .07+strip*.85);
                rough = .21;
                metal = .32;
            }
        }
        f0 = mix(vec3(surface == 6 ? .036 : .042), max(albedo, vec3(.12)), metal);
        selfLight = albedo * smoothstep(.91, .99, base.a) * 2.3;
        albedo *= 1. - .51 * metal;
    }
    if (surface == 8) {
        vec3 axis = abs(normalize(cross(dFdx(localPosition),dFdy(localPosition))));
        int kind = int(fragPaint.a*255.+.5);
        float height, harm = chunkState.x;
        if (chunkState.z > .5) kind = 31 + int(chunkState.z + .5);
        vec3 paint = masonry(kind,localPosition,axis,rough,height,selfLight);
        paint *= fragPaint.r*1.275;
        if (kind == 44) {
            // Thins out into dust towards its edge.
            float ragged = surfaceNoise(fragPosition.xz*1.3)*.6+surfaceNoise(fragPosition.xz*5.)*.4;
            if (fragPaint.g < ragged*.8+.02) discard;
            paint = mix(vec3(.62,.60,.56)*(.8+.25*ragged),rubble(fragPosition.xz,height),
                        smoothstep(.1,.45,fragPaint.g-ragged*.5));
            rough = .95;
        }
        if (harm > .02 && kind < 32 && kind != 8) {
            bool level = axis.y > max(axis.x,axis.z);
            vec2 uv = level ? localPosition.xz : axis.x > axis.z ? localPosition.zy : localPosition.xy;
            vec2 warp = .12*vec2(surfaceNoise(uv*3.),surfaceNoise(uv*3.+31.));
            paint = fissures(paint,uv+warp*2.,harm);
            rough = mix(rough,.9,harm);
        }
        if (chunkState.w > .02 && kind != 8 && kind < 40 && n.y > .35) {
            // What fell on it stays on it.
            vec2 uv = axis.y > max(axis.x,axis.z) ? localPosition.xz : axis.x > axis.z ? localPosition.zy : localPosition.xy;
            float ragged = surfaceNoise(uv*.8)*.6+surfaceNoise(uv*3.7)*.4, up;
            vec3 debris = rubble(uv,up);
            float cover = smoothstep(ragged-.08,ragged+.10,chunkState.w*1.15);
            paint = mix(mix(paint,vec3(.64,.62,.58)*(.8+.3*ragged),smoothstep(0.,.5,chunkState.w)*.7),debris,cover);
            height = mix(height,up,cover);
            rough = mix(rough,.95,cover);
        }
        albedo = pow(max(paint,vec3(0.)),vec3(2.2));
        f0 = vec3(kind == 8 ? .09 : kind == 9 || kind == 36 ? .22 : .035);
        vec3 px = dFdx(fragPosition), py = dFdy(fragPosition);
        vec3 rx = cross(py,n), ry = cross(n,px);
        float det = dot(px,rx);
        vec3 bump = (dFdx(height)*rx+dFdy(height)*ry)*sign(det)/max(abs(det),1e-8)*.02;
        n = normalize(n-bump/(1.+length(bump)*2.));
        if (strainView > .5) {
            float load = clamp(chunkState.y,0.,1.4);
            vec3 heat = load < .5 ? mix(vec3(.02,.10,.55),vec3(.02,.60,.25),load*2.)
                                  : mix(vec3(.85,.75,.03),vec3(1.,.05,.02),clamp((load-.5)*2.,0.,1.));
            albedo = mix(albedo*.25,heat,.8);
            selfLight += heat*(kind < 40 ? .35+.5*step(1.,load) : 0.);
        }
    }
    if (surface == 1 || surface == 2) {
        vec3 geom = normalize(cross(dFdx(fragPosition),dFdy(fragPosition)));
        if (dot(geom,geom) < .5 || any(isnan(geom))) geom = n;
        vec3 coord = fragPosition;
        vec3 axis = abs(geom);
        if (surface == 2) {
            coord = localPosition * vec3(length(matModel[0].xyz),length(matModel[1].xyz),length(matModel[2].xyz));
            axis = abs(cross(dFdx(coord),dFdy(coord)));
        }
        vec2 uv = axis.y > max(axis.x,axis.z) ? coord.xz : axis.x > axis.z ? coord.zy : coord.xy;
        vec2 detailUV = 1.-abs(fract(uv*.092)*2.-1.);
        float stone = texture(detailMap,detailUV).g;
        float micro = texture(detailMap,detailUV*3.13 + vec2(.38,.71)).b;
        float patina = 1.-smoothstep(.29,.49,stone*.62+micro*.38);
        // Screen-space derivatives yield a fine height response independent of
        // the OBJ tangent frame, even where an old UV island was mirrored.
        vec3 px = dFdx(fragPosition), py = dFdy(fragPosition);
        vec3 rx = cross(py,n), ry = cross(n,px);
        float det = dot(px,rx);
        float relief = (.52*stone+.48*micro);
        vec3 perturb = (dFdx(relief)*rx+dFdy(relief)*ry)*sign(det)/max(abs(det),1e-8);
        float amount = .00135;
        if (surface == 2) {
            // Blender vertex tints identify the finish. Only labels, screens
            // and selected material islands sample the original atlas directly.
            int kind = int(floor((1.-fragPaint.a)*255.+.5));
            vec3 paint = fragPaint.rgb;
            rough = .355 + .18*stone;
            f0 = vec3(.057);
            if (kind == 2) {
                f0 = paint*.47;
                paint *= .73;
                rough = .21+.2*micro;
                amount = .002;
            } else if (kind == 3 || kind == 10) {
                rough = .86;
                f0 = vec3(.026);
                if (kind == 10) {
                    paint *= .78+.22*smoothstep(.03,.25,fract(uv.x*9.+uv.y*8.));
                }
            } else if (kind == 4) {
                paint *= mix(.74,1.31,stone);
                rough = .83;
                amount = .007;
                f0 = vec3(.036);
            } else if (kind == 5) {
                float coords = (uv.y-uv.x*.82) * 2.71;
                float hazard = .5+.5*sin(coords*6.283);
                float aa = clamp(.84*fwidth(coords),.02,.52);
                paint = mix(vec3(.09,.1,.11),paint,smoothstep(.5-aa,.5+aa,hazard));
            } else if (kind == 6 || kind == 11 || kind == 12) {
                selfLight = pow(paint,vec3(2.2)) * (kind==12 ? 7.8 : kind==11 ? 2.+.55*sin(time*3.) : 3.2);
                amount = 0.;
            } else if (kind == 7) {
                vec2 coord = (fragTexCoord-vec2(.136,.223))*4.;
                float scan = .85+.15*sin(fragTexCoord.x*1440.+time*4.);
                float pulse = exp(-abs(length(coord)-fract(.22*time)*.61)*94.);
                selfLight = pow(base.rgb,vec3(1.7))*scan*2.7 + vec3(.03,.51,.95)*pulse*.61;
                paint = vec3(.027,.051,.071);
                rough = .175;
                f0 = vec3(.089);
                amount = 0.;
            } else if (kind == 8) {
                paint = base.rgb;
                rough = .53;
            } else if (kind == 9) {
                vec3 rust = texture(texture0,vec2(.01,.015)+fract(uv*.283)*vec2(.178,.32)).rgb;
                paint = mix(paint,rust,.73);
                rough = .48 + .32*stone;
                amount = .004;
                f0 = vec3(.109,.065,.044);
            } else if (kind == 13) {
                paint *= team*1.17;
                rough = .38;
            } else if (kind == 14) {
                vec3 r = reflect(normalize(fragPosition-viewPos),n);
                // The curved polycarbonate reflects the station horizon.
                // Procedural window mullions slide across the lens as it turns.
                float h = (localPosition.y-.4)*.142+.22*r.y;
                float longitude = atan(r.x,r.z);
                float notch = smoothstep(.08,.14,abs(fract(longitude*5.)-.5));
                float line = exp(-abs(h-.044)*16.);
                float windows = smoothstep(.07,.1,h)*(1.-smoothstep(.22,.31,h));
                float glow = smoothstep(-.12,.77,h);
                vec3 sky = mix(vec3(.009,.015,.031),vec3(.022,.196,.358),glow);
                selfLight = sky*(.64+.47*max(0.,r.y)) + vec3(.027,.11,.21)*line;
                selfLight += vec3(.039,.12,.19)*notch*windows*(.6+.4*sin(2.4*longitude));
                selfLight += vec3(.41,.72,1.)*pow(max(dot(r,normalize(vec3(.58,.8,.2))),0.),44.);
                paint *= .41;
                rough = .155;
                f0 = vec3(.044,.075,.11);
                amount = 0.;
            } else if (kind == 15) {
                selfLight = mix(team,vec3(1),.26)*2.9;
                amount = 0.;
            } else if (kind == 16) {
                vec2 grid = abs(fract(uv*vec2(1.05,1.76))-.5);
                float edge = smoothstep(.44,.49,max(grid.x,grid.y));
                paint += vec3(.14,.16,.22)*edge;
                rough = .23;
                f0 = vec3(.034,.082,.165);
            } else if (kind == 17) {
                rough = .16;
                f0 = vec3(.091,.236,.392);
                amount = 0.;
            } else if (kind == 18 || kind == 19) {
                // Fine weave on the undersuit and a smoother leather palm.
                // Band-limit the weave as pilots get farther from the eye.
                vec2 cloth = uv * 158.;
                vec2 fade = 1.-smoothstep(vec2(.12),vec2(.51),fwidth(cloth));
                float thread = sin(cloth.x*6.28)*sin((cloth.y+.42*cloth.x)*6.28)*fade.x*fade.y;
                float scale = kind == 18 ? .21 : .08;
                paint *= 1.+scale*thread;
                paint *= .73+.53*micro;
                f0 = vec3(kind == 18 ? .026 : .043);
                rough = kind == 18 ? .8 : .56;
                amount = kind==18?.003:.0013;
            } else if (kind == 20) {
                paint *= team*1.04;
                rough = .53;
                f0 = vec3(.051);
            } else if (kind == 21) {
                // Inlaid panels. Keep gaskets and fasteners band-limited
                // when looking across several decks at grazing angles.
                vec2 coord = uv/3.6;
                vec2 tile = floor(coord);
                vec2 edge = abs(fract(coord)-.5);
                float rim = max(edge.x,edge.y);
                float aa = clamp(fwidth(rim)*.67,.0006,.17);
                float groove = smoothstep(.494-aa,.494+aa,rim);
                float cut = smoothstep(.919-aa,.919+aa,edge.x+edge.y);
                float screw = 1.-smoothstep(.008-aa,.013+aa,length(edge-.436));
                float line = 1.-smoothstep(.0012,.0038+aa,abs(rim-.469));
                float tone = fract(dot(tile,vec2(.121,.681)));
                float mask = 1.-smoothstep(.025,.16,aa);
                paint *= .87+.15*tone;
                paint = mix(paint,vec3(.19,.228,.27),mask*max(groove,.69*cut));
                paint += .087*mask*line-.28*mask*screw;
                rough = .22+.17*micro+patina*.28+groove*.31;
                f0 = vec3(.076,.082,.087);
                gloss = smoothstep(.98,.999,n.y)*(.24+.44*tone)*(1.-groove)*(.99-.75*patina);
                amount = .002;
            } else if (kind == 22) {
                float angle = atan(localPosition.z, localPosition.x);
                float scroll = localPosition.y*.16-time*.45;
                float field = .5+.5*cos(angle*15.+sin(scroll*7.));
                float flare = exp(-abs(fract(scroll+.091*field)-.5)*15.);
                selfLight = vec3(.045,.59,1.)*(.54+field*.71+flare*2.7);
                selfLight += vec3(.43,.91,1.)*pow(field,7.);
                rough = .15;
                f0 = vec3(.13,.23,.34);
            } else if (kind == 23) {
                // Office towers: rows of windows, some of them lit. The grid
                // turns into its average before it can shimmer.
                float wall = 1.-step(.6,axis.y/max(length(axis),1e-6));
                vec2 grid = uv/vec2(2.7,3.5);
                vec2 cell = floor(grid), inner = abs(fract(grid)-.5);
                vec2 aa = fwidth(grid);
                float fade = 1.-smoothstep(.35,1.1,max(aa.x,aa.y));
                float glass = (1.-smoothstep(.33-aa.x,.33+aa.x,inner.x))*(1.-smoothstep(.29-aa.y,.29+aa.y,inner.y));
                vec2 seed = cell+floor(fragPosition.xz*.011)*37.;
                float pick = fract(sin(dot(seed,vec2(12.989,78.233)))*43758.5453);
                float storey = fract(sin(dot(vec2(cell.y,floor(fragPosition.x*.02)),vec2(39.34,11.13)))*24634.63);
                float on = step(.62-.2*storey,pick);
                vec3 tone = mix(vec3(1.,.63,.29),vec3(.55,.79,1.),step(.83,fract(pick*17.3)));
                selfLight = tone*mix(.17,on*glass*(.34+.75*fract(pick*7.1)),fade)*wall;
                paint = mix(paint,vec3(.07,.10,.15),glass*fade*wall);
                rough = mix(.62,.18,glass*wall);
                f0 = vec3(.05);
                amount = 0.;
            } else if (kind == 25) {
                // Curtain walls by day: panes that mirror the sky, each at its
                // own angle, and floors that show through.
                float wall = 1.-step(.6,axis.y/max(length(axis),1e-6));
                vec2 grid = uv/vec2(2.4,4.);
                vec2 cell = floor(grid), inner = abs(fract(grid)-.5), aa = fwidth(grid);
                float fade = 1.-smoothstep(.35,1.1,max(aa.x,aa.y));
                float pane = (1.-smoothstep(.45-aa.x,.45+aa.x,inner.x))*(1.-smoothstep(.41-aa.y,.41+aa.y,inner.y));
                float pick = fract(sin(dot(cell+floor(fragPosition.xz*.013)*31.,vec2(12.989,78.233)))*43758.5453);
                float share = mix(.72,pane,fade)*wall;
                vec3 frame = vec3(.72,.73,.72);
                paint = mix(frame,paint*mix(.72,.56+.42*pick,fade),share);
                float blind = step(.80,pick)*step(fract(grid.y),.35+.6*fract(pick*31.));
                paint = mix(paint,vec3(.80,.77,.70),blind*pane*fade*wall*.75);
                rough = mix(.6,.14,share);
                f0 = mix(vec3(.045),vec3(.13,.16,.19),share);
                amount = 0.;
            } else if (kind == 26) {
                // Paving stones, laid in a running bond.
                vec2 q = uv/vec2(3.,1.5);
                q.x += .5*mod(floor(q.y),2.);
                vec2 e = min(fract(q),1.-fract(q))*vec2(3.,1.5);
                float wide = max(.03,max(fwidth(uv.x),fwidth(uv.y)));
                float joint = (1.-smoothstep(.025,.025+wide,min(e.x,e.y)))*min(1.,.08/wide);
                float tone = fract(sin(dot(floor(q),vec2(12.99,78.23)))*43758.5);
                paint *= (.90+.14*tone)*(.86+.26*stone);
                paint = mix(paint,paint*.45,joint);
                rough = .70;
                f0 = vec3(.04);
                amount = .003;
            } else if (kind == 27) {
                float row = floor(uv.y/.55), along = uv.x/4.4+fract(sin(row*91.7)*437.5);
                float tone = fract(sin(dot(vec2(row,floor(along)),vec2(12.9,78.2)))*4375.8);
                float wide = max(.03,fwidth(uv.y));
                float gap = (1.-smoothstep(.02,.02+wide,(.5-abs(fract(uv.y/.55)-.5))*.55))*min(1.,.08/wide);
                paint *= (.78+.34*tone)*(.84+.3*surfaceNoise(uv*vec2(1.3,15.)))*(1.-.6*gap);
                rough = .62;
                f0 = vec3(.04);
                amount = .002;
            } else if (kind == 28) {
                float blade = surfaceNoise(uv*7.)*.5+surfaceNoise(uv*19.)*.5, patch_ = surfaceNoise(uv*.22);
                paint *= .66+.5*blade+.18*patch_;
                paint = mix(paint,paint*vec3(1.22,1.06,.72),smoothstep(.5,.9,surfaceNoise(uv*.6+9.)));
                rough = .95;
                f0 = vec3(.02);
                amount = .006;
            } else if (kind == 24) {
                rough = .9;
                f0 = vec3(.03);
                amount = .004;
            }
            if (tint.a > .01 && teamHue < 0. && kind != 6 && kind != 12) {
                // Damage (tint.a) opens a web of cracks in walls and floors.
                // The cracks follow the borders between random cells.
                vec2 p = uv*.62+.22*texture(detailMap,uv*.31).rg;
                paint = fractures(paint,p,micro,tint.a);
                rough = .9;
            }
            paint *= clamp(.75+.27*stone+.14*micro,.71,1.11);
            if (kind == 1 || kind == 5 || kind == 9) {
                float wear = smoothstep(.79,.995,patina);
                paint = mix(paint,vec3(.344,.296,.238),wear*.65);
                rough += wear*.14;
            }
            albedo = pow(max(paint,vec3(0)),vec3(2.2));
        } else {
            // Leave all the station's art, navigation markings and graffiti intact.
            float floorMask = smoothstep(.75,.95,geom.y);
            float enamel = smoothstep(.32,.68,base.g)*(1.-floorMask);
            rough = clamp(rough*.71+.11*micro+.13-.137*enamel,.22,.93);
            float polish = smoothstep(.26,.64,stone*.61+micro*.39);
            rough = mix(rough,.57-.28*polish+patina*.19,floorMask*.88);
            albedo *= clamp(.73+stone*.28+micro*.16,.71,1.16);
            albedo *= 1.-.24*patina;
            amount = mix(.0013,.0036,floorMask);
            f0 = mix(f0,vec3(.055),.68) + vec3(.037*floorMask*polish);
            // The original specular mask separates enamel, bare metal and tarmac.
            float lacquer = smoothstep(.06,.43,specMask);
            rough = mix(rough,.77,floorMask*(1.-lacquer)*.79);
            gloss = smoothstep(.985,.999,geom.y)*(.24+.72*polish)*(1.-.86*patina)*(.13+.87*lacquer);
        }
        if ((debugMask & 2) != 0) amount = 0.;
        n = normalize(n-perturb*amount/(1.+length(perturb)*amount*3.));
    }
    vec3 v = normalize(viewPos - fragPosition);
    if (surface == 6) hero = true; // lit with the same care

    // Hemispheric ambient with a cheap cavity term from the normal map.
    float hemi = n.y * 0.5 + 0.5;
    vec3 color = albedo * mix(groundAmbient, skyAmbient, hemi), mirrored = vec3(0.);
    if (byDay != 0) color = indirect(fragPosition, normalize(fragNormal), n, v, albedo, clamp(rough, .08, 1.), f0, open, mirrored);
    else if (hero) color *= open;

    // Specular ambient: a rough reflection of the sky and ground colours.
    vec3 r = reflect(-v, n);
    float nv = max(dot(n, v), 0.0);
    vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - nv, 5.0);
    vec3 env = mix(groundAmbient, skyAmbient * 1.8, smoothstep(-0.25, 0.6, r.y));
    if (finish == 224 || finish == 64 || (finish == 32 && gloss > .16)) {
        // Reflection and sky share the original camera heading and exposure.
        float u = (atan(r.x,r.z) - atan(sunDir.x,sunDir.z))/(2.*PI);
        float h = clamp(1.-asin(clamp(r.y,0.,1.))*2./PI, .006, .994);
        vec4 hdr = textureLod(detailMap, vec2(u,h), 2.25);
        vec3 reflection = hdr.rgb * (hdr.a * 26.) + vec3(.034,.073,.12);
        env = mix(groundAmbient*.68, reflection, smoothstep(-.23,.38,r.y));
    }
    float sun = sunHere(n);
    color += byDay != 0 ? mirrored : hero ? env * (f0 + (max(vec3(1. - rough), f0) - f0) * pow(1. - nv, 5.)) * open : env * fresnel * (1.0 - rough) * 1.6;
    if (hero) {
        // Loose fibres catch the light at the edges of cloth; skin lets some through.
        float edge = pow(1. - nv, 3.5);
        vec3 around = color / max(albedo, vec3(.05));
        color += fuzz * edge * around * (albedo * .55 + .035);
        if (flesh > 0.) {
            float reach = dot(n, sunDir), lit_ = clamp((reach + .45) / 1.45, 0., 1.) - max(reach, 0.);
            vec3 sunny = sunColor * sun;
            color += flesh * albedo * sunny * max(lit_, 0.) * vec3(.62, .17, .09) / PI * open;
        }
        color += fuzz * edge * albedo * sunColor * max(dot(n, sunDir), 0.) * .12;
    }
    if (finish == 128) color += albedo * skyAmbient * .32;

    color += shade(albedo, n, v, sunDir, sunColor * ((debugMask & 1) != 0 ? 1. : sun), rough, f0);
    if (ownView > 0.) {
        // What the ground and the walls around throw back on what is held up.
        vec3 bath = byDay != 0 ? probeLight(probesAround(fragPosition, vec3(0., 1., 0.)), vec3(0., 1., 0.)) : mix(groundAmbient, skyAmbient, .75);
        vec3 side = normalize(cross(aimWay, vec3(0., 1., 0.)));
        color += shade(albedo, n, v, normalize(vec3(0., .75, 0.) - aimWay * .55 - side * .55), bath * 2.3, max(rough, .3), f0) * open;
    }

    uvec2 lamps = lightsHere();
    while ((lamps.x | lamps.y) != 0u) {
        bool upper = lamps.x == 0u;
        uint word = upper ? lamps.y : lamps.x, lowest = word & (~word + 1u);
        int i = int((floatBitsToUint(float(lowest)) >> 23) - 127u) + (upper ? 32 : 0);
        if (upper) lamps.y ^= lowest; else lamps.x ^= lowest;
        vec3 d = lightPos[i].xyz - fragPosition;
        float dist = length(d);
        float range = lightPos[i].w;
        if (dist > range) continue;
        vec3 l = d / max(dist, .001);
        float falloff = pow(clamp(1.0 - pow(dist / range, 4.0), 0.0, 1.0), 2.0) / (dist * dist * 0.02 + 1.0);
        if (lightDir[i].w > -1.5) {
            float c = dot(-l, lightDir[i].xyz);
            falloff *= smoothstep(lightDir[i].w, mix(lightDir[i].w, 1.0, 0.45), c);
        }
        if (falloff <= 0.0) continue;
        color += shade(albedo, n, v, l, lightColor[i].rgb * falloff, rough, f0);
    }

    if ((surface == 1 || district || gloss > 0.) && n.y > .45) {
        float contact = 0.;
        for(int i=0; i<bodyCount; i++) {
            vec3 delta = fragPosition-feet[i].xyz;
            vec2 radial = delta.xz / feet[i].w;
            float strength = exp(-dot(radial,radial)*.85) * exp(-abs(delta.y)*1.46);
            contact = max(contact, strength);
        }
        color *= 1.-.72*contact;
    }
    color += selfLight;
    vec3 emission = surface == 2 || hero ? vec3(0.) : texture(emissionMap, fragTexCoord).rgb;
    color += pow(emission, vec3(2.2)) * emissiveGain;
    if (teamHue >= 0. && surface != 0) {
        // Clothes only need an outline from afar.
        float outline = surface == 6 ? weave.w : 1.;
        color += rim.rgb * rim.a * outline * pow(clamp(1.0 - nv,0.,1.), 3.0);
        color += team * (.047 * shell * outline);
        // Moving contour makes temporary respawn protection visible.
        color += tint.a * vec3(.12,.56,.9) * (pow(1.-min(nv,1.),2.) +
            .56*exp(-abs(fract(fragPosition.y*.36-time*.88)-.5)*45.));
    }

    // Fog thickens near the floor and glows towards the sunlight.
    float dist = length(viewPos - fragPosition);
    float height = exp(-max(fragPosition.y + 2.0, 0.0) * 0.06);
    float fog = 1.0 - exp(-pow(dist * fogDensity * (0.75 + 0.6 * height), 1.6));
    float scatter = pow(max(dot(-v, sunDir), 0.0), 6.0);
    // Only the station is immersed in the low mist. Keep orbital silhouettes clear.
    if (!district && cloudTop == 0.) fog *= 1.-.84*smoothstep(28.,67.,fragPosition.y);
    if (finish == 48 || finish == 192) fog *= .54;
    vec3 fogTint = fogColor + sunColor * scatter * 0.06;
    vec3 unveiled = color;
    color = mix(color, fogTint, clamp(fog, 0.0, cloudTop < 0. ? .96 : 0.85));
    if (byDay != 0) color = hazed(unveiled, fragPosition);
    else if (cloudTop < 0.) {
        vec2 drift = fragPosition.xz*.017+time*.006;
        float billow = surfaceNoise(drift)*.62+surfaceNoise(drift*2.7+4.)*.38;
        float deep = smoothstep(cloudTop+20.*billow,cloudTop-26.+20.*billow,fragPosition.y);
        color = mix(color,mix(fogTint,vec3(1.02,1.04,1.07),billow*.7),deep);
    }
    if (any(isnan(color)) || any(isinf(color))) color = vec3(0.0); // never let a NaN reach the bloom
    finalColor = vec4(color, gloss > 0. ? -gloss : surface == 8 && int(fragPaint.a*255.+.5) == 8 ? .34+.5*fresnel.x : 1.);
}
)GLSL");

inline const std::string depthVertex = skinning + R"GLSL(
out vec2 fragTexCoord;
flat out float cutout; // which of the pictures with holes, or -1
void main() { cutout = surface == 9 ? vertexTexCoord2.x - 100. : -1.; fragTexCoord = vertexTexCoord; gl_Position = mvp * (skin() * vec4(vertexPosition, 1.0)); }
)GLSL";
constexpr auto depthFragment = R"GLSL(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform sampler2DArray pictureColour;
flat in float cutout;
uniform int surface;
out vec4 finalColor;
void main() {
    if (surface == 9) { if (cutout > -.5 && texture(pictureColour, vec3(fragTexCoord, cutout)).a < .42) discard; finalColor = vec4(1.); return; }
    if (surface == 7 && texture(texture0, fragTexCoord).a < .16) discard;
    if (surface != 2 && surface < 5 && texture(texture0, fragTexCoord).a < 0.4) discard;
    finalColor = vec4(1.0);
}
)GLSL";

// Unlit additive/alpha sprites in HDR (particles, tracers, flashes).
constexpr auto spriteFragment = R"GLSL(#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
uniform float intensity;
uniform float phase;
out vec4 finalColor;
void main() {
    if (intensity < -1.5) {
        vec2 uv=2.*fragTexCoord-1.;
        float r=length(uv);
        float swirl=atan(uv.y,uv.x)+phase*1.17+2.6*r;
        vec2 p=vec2(cos(swirl),sin(swirl))*r;
        vec3 n=texture(texture0,p*.78+phase*.032).rgb;
        float mist=dot(n,vec3(.49,.29,.22));
        float edge=abs(r-.784+.082*(mist-.5));
        float ring=exp(-edge*31.) + exp(-edge*112.);
        float filament=pow(.5+.5*cos(33.*r+mist*6.2+phase*6.),6.);
        float veil=exp(-abs(r-.59)*3.)*(mist+.35*filament);
        vec3 c=vec3(.062,.014,.19)+vec3(.52,.09,1.66)*veil;
        c+=mix(vec3(.33,.64,1.),vec3(.94,.36,1.),n.g)*ring*2.7;
        float a=(1.-smoothstep(.85,1.,r))*(.33+.53*veil+.55*ring);
        finalColor=vec4(c,min(.97,a));
    } else if (intensity < 0.) {
        // Advect three noise scales through the billboards. The blue vertex
        // channel carries normalized age. Fire cools into dense rolling smoke.
        float age=fragColor.b;
        vec2 uv=fragTexCoord;
        vec2 drift=vec2(fragColor.g*.42,-age*.38);
        vec3 noise=texture(texture0,uv+drift).rgb;
        vec3 grain=texture(texture0,uv*1.67+vec2(age*.4,age*.22)+noise.rg*.18).rgb;
        float turbulence=dot(noise,vec3(.39,.17,.13))+dot(grain,vec3(.18,.09,.04));
        float r=length(uv*2.-1.);
        float field=1.-r+(turbulence-.52)*1.6;
        float heat=field*.67+.38*fragColor.g-.62*age+.17;
        vec3 c=mix(vec3(.045,.037,.04),vec3(.21,.045,.009),smoothstep(.06,.35,heat));
        c=mix(c,vec3(3.2,.29,.02),smoothstep(.28,.62,heat));
        c=mix(c,vec3(10.,3.05,.23),smoothstep(.55,.82,heat));
        c=mix(c,vec3(15.,10.4,4.2),smoothstep(.74,1.,heat));
        float a=smoothstep(.04,.31,field)*(1.-smoothstep(.67,.99,r))*(1.-smoothstep(.46,1.,age));
        finalColor=vec4(c,a*.91);
    } else {
        vec4 t = texture(texture0, fragTexCoord) * fragColor;
        finalColor = vec4(pow(t.rgb, vec3(2.2)) * intensity, t.a);
    }
}
)GLSL";

// Cast a ray into the orbital background. Both bodies, the clouds and the
// ground shadows share a world-space sun. The sphere normals provide real
// foreshortening at the limb, independent of the player's field of view.
constexpr auto sky = R"GLSL(#version 330
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0;
uniform sampler2D earthDay;
uniform sampler2D earthNight;
uniform sampler2D clouds;
uniform sampler2D moonMap;
uniform int arena;
uniform vec3 forwardDir, side, vertical, sunDir;
uniform float time;
const float PI = 3.14159265;
float hash(vec2 p) {
    vec3 n=fract(vec3(p.xyx)*.1031);
    n+=dot(n,n.yzx+33.33);
    return fract((n.x+n.y)*n.z);
}
float noise(vec2 p) {
    vec2 a=floor(p), f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(a),hash(a+vec2(1,0)),f.x),mix(hash(a+vec2(0,1)),hash(a+1.),f.x),f.y);
}
float wisps(vec2 p) {
    float a=0., gain=.52;
    for(int i=0;i<5;++i){
        a+=gain*noise(p);
        p=mat2(1.69,1.21,-1.21,1.69)*p+13.93;
        gain*=.499;
    }
    return a;
}
vec3 backdrop(vec3 d) {
    vec2 p=d.xz/(1.+abs(d.y));
    float low=wisps(p*6.93);
    float dust=wisps(p*34.+low*3.1);
    float band=dot(d,normalize(vec3(.18,.92,.35)))-.43+.23*(low-.5);
    float center=exp(-abs(band)*8.);
    vec3 neb=texture(texture0, p*.48+.5).rgb;
    vec3 c=vec3(.0014,.0028,.011);
    c+=pow(neb,vec3(2.4))*(.034+.31*low*low+.48*center*dust);
    c+=mix(vec3(.032,.065,.187),vec3(.195,.072,.191),low)*center*pow(dust,2.)*1.72;
    c+=vec3(.081,.128,.252)*exp(-abs(d.y)*5.);
    for(int j=0;j<3;j++){
        vec3 s=d*(84.+float(j)*97.);
        vec3 cell=floor(s);
        float star=hash(cell.xy+cell.z*17.13+float(j)*41.7);
        vec3 f=fract(s)-.5;
        float r=length(f-dot(f,d)*d);
        float mag=smoothstep(.949,1.,star);
        float spark=mag*mag*(.94+.06*sin(time*1.6+star*984.));
        vec3 hue=mix(vec3(.55,.74,1.),vec3(1.,.823,.679),hash(cell.zy+cell.x));
        c+=hue*spark*(exp(-r*r*104.)+exp(-r*r*570.)*3.)/(1.+1.16*float(j));
    }
    float light=length(d-sunDir);
    c+=vec3(1.,.774,.529)*(.48*exp(-light*7.)+2.6*exp(-light*41.)+15.*(1.-smoothstep(.017,.02,light)));
    return c;
}
vec2 globeUV(vec3 n,vec3 axis,vec3 front,float spin) {
    vec3 east=normalize(cross(front,axis));
    return vec2(atan(dot(n,east),dot(n,cross(east,axis)))/(2.*PI)+.5+spin,
                acos(clamp(dot(n,axis),-1.,1.))/PI);
}
vec3 globe(vec3 d,vec3 c,vec3 center,float radius,bool earth) {
    float t=dot(d,center);
    if(t<0.)return c;
    vec3 nearest=d*t-center;
    float dist=length(nearest);
    float edge=(dist-radius)/radius;
    float daylight=clamp(dot(nearest/radius,sunDir)*.78+.38,0.,1.);
    vec3 air=vec3(.087,.38,1.)*daylight;
    if(edge>0.){
        if(earth)c+=air*(1.34*exp(-edge*78.)+.23*exp(-edge*14.));
        return c;
    }
    vec3 n=(nearest-d*sqrt(max(radius*radius-dist*dist,0.)))/radius;
    float light=dot(n,sunDir);
    float grazing=1.-clamp(dot(n,-d),0.,1.);
    if(!earth){
        vec2 uv=globeUV(n,vec3(.08,.996,.029),center,time*.00012);
        vec3 rock=pow(texture(moonMap,uv).rgb,vec3(2.2));
        return rock*(vec3(.044,.066,.136)+vec3(1.,.845,.683)*max(light,0.)*1.42)+vec3(.009,.013,.024);
    }
    vec3 axis=normalize(vec3(-.698,.711,.069));
    float spin=.052+time*.00036;
    vec2 uv=globeUV(n,axis,center,spin);
    vec2 drift=vec2(.00039*time,.0);
    float cloud=texture(clouds,uv+drift).r;
    float shade=texture(clouds,uv+drift+vec2(.0013,-.0012)).r;
    vec3 rock=texture(earthDay,uv).rgb;
    vec3 night=texture(earthNight,uv).rgb;
    float water=smoothstep(.02,.18,rock.b-rock.g);
    float nl=max(0.,light);
    vec3 base=pow(rock,vec3(2.2))*mix(vec3(.72,.89,1.),vec3(.26,.66,1.06),water);
    base*=1.-.49*shade;
    base=mix(base,vec3(.91,.935,.992),pow(cloud,1.22));
    vec3 body=base*vec3(1.32,1.77,2.24)*pow(nl,.76);
    float dark=1.-smoothstep(-.19,.06,light);
    body+=vec3(.003,.007,.023)+base*vec3(.025,.034,.069);
    body+=pow(night,vec3(1.69))*vec3(3.2,2.21,1.29)*dark*(1.-cloud*.7);
    body+=vec3(1.,.84,.62)*pow(max(dot(reflect(d,n),sunDir),0.),64.)*water*(1.-cloud)*.76;
    body+=vec3(.032,.19,.63)*pow(grazing,.71)*smoothstep(-.15,.42,light);
    body+=air*(1.56*pow(grazing,5.)+.72*exp(edge*136.));
    body+=vec3(.71,.196,.075)*exp(-abs(light)*15.)*pow(grazing,2.);
    return body;
}
// A tilted disc in the same ray space as the globe. Occlusion is evaluated
// twice: from the eye for the near/far rings, then along the sunlight ray.
float discDensity(float r) {
    float bands = .45+.23*sin(113.*r)+.11*sin(349.*r+1.)+.19*noise(vec2(625.*r,61.));
    float inner = smoothstep(1.23,1.51,r)*(1.-smoothstep(1.82,1.844,r));
    float outer = smoothstep(1.88,1.903,r)*(1.-smoothstep(2.15,2.172,r));
    float slit = 1.-.91*(1.-smoothstep(.004,.012,abs(r-2.067)));
    return clamp((inner*.89+outer*slit*.62)*(.62+.66*bands),0.,1.);
}
vec3 kronos(vec3 d, vec3 c) {
    vec3 centre = normalize(vec3(.82,.43,-.44));
    vec3 axis = normalize(vec3(-.263,.917,-.305));
    const float radius = .353;
    float t = dot(d,centre);
    vec3 off = t*d-centre;
    float h = radius*radius-dot(off,off);
    float hit = 1000.;
    if (t>0.) {
        float edge = length(off)/radius-1.;
        float day = clamp(dot(off/radius,sunDir)*.78+.58,.14,1.);
        vec3 air = mix(vec3(.12,.27,.68),vec3(1.,.55,.29),day)*day;
        if (h>0.) {
            hit = t-sqrt(h);
            vec3 n = (hit*d-centre)/radius;
            float lat = dot(n,axis);
            vec2 uv = globeUV(n,axis,centre,time*.0006);
            float swirl = wisps(vec2(uv.x*38.,lat*14.));
            float alt = lat + .015*(swirl-.55);
            float clouds = noise(vec2(alt*41.,3.2))*.63+.26*noise(vec2(alt*310.,2.));
            float thin = (sin(alt*194.+.38)+sin(alt*397.))*.045;
            vec3 pigment = mix(vec3(.29,.103,.071),vec3(.92,.622,.37),clouds+.24*swirl+thin);
            pigment = mix(pigment,vec3(.13,.221,.276),smoothstep(.35,.91,abs(lat))*.87);
            pigment += vec3(.32,.23,.17)*smoothstep(.4,.91,clouds)*(.34+.66*swirl);
            float ringLight = -lat/dot(axis,sunDir);
            float shadow = ringLight > 0. ? discDensity(length(n+ringLight*sunDir)) : 0.;
            float light = max(dot(n,sunDir),0.);
            float fresnel = 1.-clamp(dot(n,-d),0.,1.);
            c = pigment*(vec3(.049,.058,.103)+vec3(1.63,1.45,1.31)*pow(light,.69)*(1.-shadow*.86));
            c += vec3(.005,.012,.043)+air*(.36*pow(fresnel,2.)+1.3*exp(edge*93.));
        } else {
            c += air*(1.16*exp(-edge*78.)+.21*exp(-edge*11.));
        }
    }
    float denom = dot(d,axis);
    if(abs(denom)>.0001){
        float plane = dot(centre,axis)/denom;
        if (plane>0. && plane<hit) {
            vec3 p = (plane*d-centre)/radius;
            float r = length(p);
            if(r>1.22 && r<2.18){
                float alpha = discDensity(r);
                float behind = max(-dot(sunDir,p),0.);
                float lit = smoothstep(.967,1.04,length(p+behind*sunDir));
                vec3 ice = mix(vec3(.33,.21,.157),vec3(1.32,1.076,.814),alpha);
                c = mix(c,ice*(.086+.85*lit),alpha);
            }
        }
    }
    return c;
}
void main() {
    vec2 uv=2.*fragTexCoord-1.;
    vec3 d=normalize(forwardDir+uv.x*side-uv.y*vertical);
    if (arena == 3) { // Haneul: a hazy morning over the clouds
        float up = max(d.y,0.), near = max(dot(d,sunDir),0.);
        vec3 day = mix(vec3(.70,.83,.97),vec3(.13,.36,.82),1.-exp(-up*2.6));
        vec2 sheet = d.xz/(up+.18);
        float cover = smoothstep(.42,.86,wisps(sheet*.7+time*.003)*.72+wisps(sheet*2.5+4.)*.36);
        day = mix(day,vec3(1.12,1.10,1.06)*(.80+.32*wisps(sheet*1.7+9.)),cover*smoothstep(.02,.24,d.y)*.85);
        day += vec3(1.,.86,.64)*(.30*pow(near,7.)+12.*smoothstep(.9990,.9996,near)*(1.-cover*.8));
        if (d.y < 0.) {
            vec2 sea = d.xz*min(62./max(-d.y,.02),1400.);
            float billow = wisps(sea*.012+time*.004);
            float lift = wisps(sea*.012+time*.004+normalize(sunDir.xz)*.35);
            vec3 cloud = mix(vec3(.66,.74,.84),vec3(1.10,1.09,1.06),clamp(.5+(billow-lift)*2.6+billow*.35,0.,1.));
            day = mix(day,cloud,smoothstep(0.,-.16,d.y));
        }
        finalColor = vec4(day,1.);
        return;
    }
    if (arena == 5) {
        // The imported panorama covers the upper hemisphere only.
        float u = (atan(d.x,d.z) - atan(sunDir.x,sunDir.z))/(2.*PI);
        float h = clamp(1.-asin(clamp(d.y,0.,1.))*2./PI,.001,.999);
        vec4 hdr = textureLod(texture0, vec2(u,h), .35);
        vec3 sky = hdr.rgb * (hdr.a * 26.) + vec3(.012,.017,.041);
        float daylight = max(dot(d,sunDir),0.);
        sky += vec3(1.,.45,.17)*(.22*pow(daylight,11.)+1.6*pow(daylight,1700.));
        finalColor = vec4(mix(vec3(.3,.15,.23), sky, smoothstep(.015,.40,d.y)),1.);
        return;
    }
    if (arena == 4) { // a clear day, for the demolition test
        float up = max(d.y,0.), near = max(dot(d,sunDir),0.);
        vec3 day = mix(vec3(.62,.72,.84),vec3(.10,.25,.60),1.-exp(-up*3.4));
        vec2 sheet = d.xz/(up+.14);
        float cover = smoothstep(.46,.86,wisps(sheet*.8+time*.004)*.7+wisps(sheet*2.7+4.)*.38);
        day = mix(day,vec3(1.05,1.02,.98)*(.75+.35*wisps(sheet*1.9+9.)),cover*smoothstep(.02,.22,d.y)*.8);
        day += vec3(1.,.82,.55)*(.25*pow(near,9.)+14.*smoothstep(.9992,.9996,near)*(1.-cover));
        finalColor = vec4(day,1.);
        return;
    }
    vec3 c=backdrop(d);
    c=globe(d,c,normalize(vec3(-.51,.49,-.91)),.123,false);
    if(arena==1) {
        c += vec3(.20,.067,.046)*exp(-abs(d.y+.07)*4.);
        c=kronos(d,c);
    } else if(arena==2) {
        // The last light over a city. Haze below the horizon, thin clouds
        // that catch the sun and the first stars at the top.
        float h=d.y;
        vec2 towards=normalize(sunDir.xz);
        // Clamped: rounding below zero would make the powers NaN.
        float west=clamp(.5+.5*dot(normalize(d.xz+1e-5),towards),0.,1.);
        vec3 low=mix(vec3(.20,.105,.20),vec3(1.25,.46,.15),pow(west,2.4));
        vec3 mid=mix(vec3(.052,.052,.155),vec3(.33,.135,.215),west);
        vec3 dusk=mix(low,mid,smoothstep(0.,.26,h));
        dusk=mix(dusk,vec3(.012,.022,.072),smoothstep(.16,.82,h));
        vec2 sheet=d.xz/(abs(h)+.16);
        float veil=wisps(sheet*1.35+vec2(time*.004,0.));
        float streaks=wisps(sheet*vec2(3.1,5.2)+7.);
        float cover=smoothstep(.43,.83,veil*.68+streaks*.36)*smoothstep(.02,.19,h);
        vec3 lining=mix(vec3(.15,.105,.21),vec3(1.5,.58,.235),pow(west,2.));
        dusk=mix(dusk,lining*(.55+.6*streaks),cover*(.78-.45*h));
        float sunset=length(d-sunDir);
        dusk+=vec3(1.,.52,.2)*(.62*exp(-sunset*5.)+9.*(1.-smoothstep(.034,.039,sunset))*(1.-cover*.7));
        vec3 haze=mix(vec3(.125,.075,.135),vec3(.34,.16,.12),west);
        dusk=mix(haze,dusk,smoothstep(-.10,.03,h));
        c=dusk+c*smoothstep(.22,.75,h)*(1.-cover)*.85;
    } else c=globe(d,c,normalize(vec3(.869,.437,-.249)),.309,true);
    finalColor=vec4(c,1.);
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

// Half-resolution screen-space reflections for the horizontal enamel decks.
// Only the opaque station shader writes negative alpha into the HDR buffer.
// Trace against the real depth, not a second mirrored copy of the arena.
constexpr auto reflections = R"GLSL(#version 330
in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform sampler2D depthMap;
uniform vec2 tanHalf;
uniform vec2 clip;
uniform vec3 upInView;
out vec4 finalColor;
float depthAt(vec2 uv) {
    float z = texture(depthMap,uv).r;
    return clip.x*clip.y / (clip.y - z * (clip.y - clip.x));
}
vec2 project(vec3 p) {
    return p.xy / (-p.z*tanHalf)*.5 + .5;
}
void main() {
    vec2 uv = fragTexCoord;
    float polish = -texture(texture0,uv).a;
    finalColor = vec4(0.,0.,0.,1.);
    if (polish <= .015) return;
    float depth = depthAt(uv);
    if (depth < .82 || depth > 65.) return;
    vec3 start = vec3((uv*2.-1.)*tanHalf,-1.)*depth;
    vec3 ray = reflect(normalize(start),upInView);
    if (dot(ray,upInView) < .024 || ray.z > .32) return;
    start += upInView*.034;
    float stepSize = .112 + min(depth,30.)*.011;
    float fresnel = .63 + .37*pow(1.-clamp(dot(ray,upInView),0.,1.),2.);
    float low = 0.;
    for(int i=0; i<26; ++i) {
        float high = low + stepSize;
        vec3 p = start+ray*high;
        if (p.z > -.4 || high > 47.) break;
        vec2 st = project(p);
        if (any(lessThan(st,vec2(.001))) || any(greaterThan(st,vec2(.999)))) break;
        float z = depthAt(st);
        if (-p.z > z+.018 && z > .75) {
            // Refine crossings; reject large discontinuities and view models.
            float a = low, b = high;
            for (int j=0; j<5; ++j) {
                float m = (a+b)*.5;
                vec3 q = start + ray*m;
                if (-q.z > depthAt(project(q))) b=m;
                else a=m;
            }
            p = start+ray*b;
            st = project(p);
            float diff = -p.z-depthAt(st);
            if (diff<.48+.017*depth && diff>-.08) {
                vec2 edge = smoothstep(vec2(.003),vec2(.09),min(st,1.-st));
                float fade = edge.x*edge.y*(1.-smoothstep(27.,46.,b));
                fade *= 1.-smoothstep(35.,65.,depth);
                // Broaden the specular lobe with travel distance and roughness.
                vec2 o = (.013-.008*polish)*clamp(b/depth,.17,1.3) / tanHalf;
                vec3 hit = texture(texture0,st).rgb*2.;
                hit += texture(texture0,st+vec2(.37,.89)*o).rgb;
                hit += texture(texture0,st+vec2(-.37,-.89)*o).rgb;
                hit += texture(texture0,st+vec2(.93,-.33)*o).rgb;
                hit += texture(texture0,st+vec2(-.93,.33)*o).rgb;
                finalColor.rgb = min(hit/6.,vec3(3.35))*fade*fresnel;
                return;
            }
        }
        low=high;
        stepSize *= 1.156;
    }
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
uniform sampler2D radiance;
uniform int reflectDeck;
uniform sampler2D lumMap;    // 1x1 adapted scene luminance
uniform float aoStrength;
uniform float adaptKey;      // luminance that keeps the base exposure
uniform sampler3D grade;     // of Haneul
uniform int byDay;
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
    vec3 ambient = aoStrength > 0. ? texture(aoMap,uv).rgb : vec3(1.,0.,0.);
    vec4 scene = texture(texture0,uv);
    // What the sun already reaches is not in a corner.
    if (byDay != 0) ambient.r = mix(ambient.r, 1., .75 * smoothstep(.7, 2.4, dot(scene.rgb, vec3(.3, .6, .1))));
    vec3 hdr = scene.rgb * ambient.r + texture(bloomMap,uv).rgb * bloomStrength;
    if (reflectDeck != 0 && scene.a < 0.) {
        vec3 reflected = texture(radiance,uv).rgb;
        hdr += reflected*max(0.,-scene.a)*ambient.r*.355;
    }
    if (byDay != 0) hdr += ambient.g * vec3(.30,.27,.22);
    else hdr += ambient.g * vec3(.225,.151,.078) + ambient.b * vec3(.061,.184,.307);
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
    if (damage > .001) {
        vec2 shift = c * dot(c, c) * damage * .011;
        color.r = mix(color.r, graded(uv - shift).r, .62);
        color.b = mix(color.b, graded(uv + shift).b, .62);
    }
    float vignette = 1.0-smoothstep(0.25, 0.95, length(c * vec2(1.25, 1.0)));
    color *= mix(byDay != 0 ? .88 : .72, 1.0, vignette);
    color = mix(color, vec3(0.75, 0.05, 0.03), damage * (1.0 - vignette) * 0.85);
    // Gentle cool shadows / warm highlights grade.
    float l = luma(color);
    if (byDay != 0) color = texture(grade, clamp(color, 0., 1.) * (31. / 32.) + .5 / 32.).rgb;
    else color = mix(color, color * vec3(0.92, 0.98, 1.08), (1.0 - l) * 0.35);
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
uniform sampler2D occluders;
uniform mat4 lightVP;
uniform vec3 eye, rightDir, upDir, forwardDir, sunDir;
uniform int atmosphere, byDay;
uniform int shaftCount;
uniform vec4 shafts[12]; // housing centre and warm/cool mix

// Per-pixel rotation from a 4x4 Bayer matrix: every 4x4 block holds the 16
// values once, so the 4x4 blur that follows averages it to a flat result.
// (Gradient noise left vertical bands fixed to the screen after the blur.)
float bayer() {
    const int m[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
    ivec2 p = ivec2(gl_FragCoord.xy) & 3;
    return (float(m[p.y * 4 + p.x]) + 0.5) / 16.0;
}

// Reuse the two spare channels of the AO buffer for warm and cool scatter.
// Integrate the key light against the same shadow map as the opaque scene.
vec2 volume(vec3 view) {
    if (atmosphere == 0) return vec2(0.);
    float reach = min(length(view),75.);
    vec3 ray = normalize(view.x*rightDir+view.y*upDir-view.z*forwardDir);
    vec3 a = (lightVP * vec4(eye,1.)).xyz*.5+.5;
    vec3 b = (lightVP * vec4(ray*reach,0.)).xyz*.5;
    float jitter = bayer();
    float wind = 0.;
    const int STEPS = 12;
    for (int i=0;i<STEPS;i++) {
        float t = (float(i)+jitter)/float(STEPS);
        vec3 sampleAt = a+b*t;
        float altitude = eye.y+ray.y*reach*t;
        float fog = (1.-smoothstep(8.,23.,altitude))*exp(-.027*reach*t);
        wind += fog*step(sampleAt.z-.0004,texture(occluders,sampleAt.xy).r);
    }
    float toward = pow(max(dot(ray,sunDir),0.),4.);
    vec2 scatter = vec2(.37+toward*2.7,.11)*wind*reach/(float(STEPS)*83.);
    // The local lamps are vertical. Evaluate their soft cones at the closest
    // point of the visible segment, fading out at occluders and at the floor.
    for (int i=0;i<shaftCount;i++) {
        vec3 to = shafts[i].xyz-eye;
        float u = dot(ray.xz,to.xz)/max(.001,dot(ray.xz,ray.xz));
        if (u < -.7 || u > reach+4.) continue;
        vec3 diff = ray*clamp(u,0.,reach)-to;
        float h = -diff.y;
        float radius = .31+.30*clamp(h,0.,10.);
        float d = dot(diff.xz,diff.xz)/(radius*radius);
        float w = exp(-1.85*d)*smoothstep(-.4,.64,h)*(1.-smoothstep(3.,11.,h));
        w *= smoothstep(-1.,1.6,u)*smoothstep(-1.4,1.9,reach-u);
        scatter += mix(vec2(.03,.24),vec2(.26,.06),shafts[i].w)*w;
    }
    return clamp(scatter,0.,1.);
}
float linearDepth(vec2 uv) {
    float d = texture(texture0, uv).r * 2.0 - 1.0;
    return 2.0 * clip.x * clip.y / (clip.y + clip.x - d * (clip.y - clip.x));
}
vec3 viewPos(vec2 uv) {
    float z = linearDepth(uv);
    return vec3((uv * 2.0 - 1.0) * tanHalf * z, -z);
}
// By day: how much of the hemisphere stays open between the horizons on both
// sides of a few slices of it (Jimenez and others, 2016). No halos.
float horizons(vec2 uv, vec3 p, vec3 n) {
    vec3 v = normalize(-p);
    float reach = 1.7, turn = bayer(), jump = fract(turn * 7.31 + .37), open = 0.;
    float wide = min(reach / (-p.z * tanHalf.y * 2.), .22);
    for (int s = 0; s < 3; s++) {
        float phi = (float(s) + turn) * 1.0471976;
        vec2 way = vec2(cos(phi), sin(phi));
        vec3 along = vec3(way, 0.), axis = normalize(cross(along, v)), flat_ = n - axis * dot(n, axis);
        float size = length(flat_), c = clamp(dot(flat_, v) / max(size, 1e-4), -1., 1.);
        float tilt = sign(dot(along - dot(along, v) * v, flat_)) * acos(c);
        for (int side = -1; side <= 1; side += 2) {
            float top = -1.;
            for (int j = 0; j < 4; j++) {
                float t = (float(j) + jump) / 4.;
                vec2 at = uv + way * vec2(tanHalf.y / tanHalf.x, 1.) * float(side) * max(t * t * wide, 1.5 * texel.y * float(j + 1));
                vec3 d = viewPos(at) - p;
                float far = length(d);
                top = max(top, mix(dot(d / max(far, 1e-4), v), -1., smoothstep(reach * .35, reach, far)));
            }
            float h = float(side) * acos(clamp(top, -1., 1.));
            h = tilt + clamp(h - tilt, -1.5707963, 1.5707963);
            open += size * .25 * (c + 2. * h * sin(tilt) - cos(2. * h - tilt));
        }
    }
    return mix(.22, 1., clamp(open / 3., 0., 1.)); // light always finds a way in
}
void main() {
    vec2 uv = fragTexCoord;
    vec3 p = viewPos(uv);
    if (-p.z < .13) { finalColor = vec4(1.,0.,0.,1.); return; } // close-up model
    vec2 scatter = volume(p);
    if (texture(texture0, uv).r >= 0.99999) { finalColor = vec4(1.,scatter,1.); return; }
    // Normal from the neighbours on the same surface (the closer one in depth).
    vec3 r = viewPos(uv + vec2(texel.x, 0.0)) - p, l = p - viewPos(uv - vec2(texel.x, 0.0));
    vec3 u = viewPos(uv + vec2(0.0, texel.y)) - p, d = p - viewPos(uv - vec2(0.0, texel.y));
    vec3 n = normalize(cross(abs(r.z) < abs(l.z) ? r : l, abs(u.z) < abs(d.z) ? u : d));
    if (dot(n, p) > 0.0) n = -n;
    if (byDay != 0) { finalColor = vec4(horizons(uv, p, n), scatter, 1.); return; }
    vec3 t = normalize(abs(n.y) < 0.99 ? cross(n, vec3(0.0, 1.0, 0.0)) : cross(n, vec3(1.0, 0.0, 0.0)));
    mat3 basis = mat3(t, cross(n, t), n);
    // The spiral turns per pixel; the 4x4 blur averages the 16 rotations.
    float angle = 6.2831853 * bayer();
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
        float away = -p.z - scene;
        float range = smoothstep(0.0, 1.0, rad / max(abs(away), 1e-4));
        occlusion += (scene < -q.z - 0.02 ? 1.0 : 0.0) * range;
    }
    finalColor = vec4(pow(1.0 - occlusion / float(N), 1.77), scatter, 1.0);
}
)GLSL";
// Depth aware 4x4 blur of the occlusion, on texel centres so that it covers
// exactly one period of the Bayer rotation.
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
    float weight = 0.0;
    vec3 sum = vec3(0.);
    for (int x = -2; x < 2; x++)
        for (int y = -2; y < 2; y++) {
            vec2 uv = fragTexCoord + vec2(x, y) * texel;
            float w = exp(-abs(linearDepth(uv) - z) / max(z * 0.05, 0.02));
            sum += texture(texture0, uv).rgb * w;
            weight += w;
        }
    finalColor = vec4(sum / max(weight, 1e-4), 1.0);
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
