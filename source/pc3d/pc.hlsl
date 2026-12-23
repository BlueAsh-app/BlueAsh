// The live 3D PC (source/pc_view.h). Compiled into source/pc_shaders.h by source/pc3d/shaders.cpp.
#pragma pack_matrix(row_major)
cbuffer Frame : register(b0) { float4x4 viewProj; float4 eye; float4 back; float4 look; float4 lamp[18]; } // look: x = how open, y = LED power; lamp: 6 x {centre + half width, u + half height, v + unused} and colours below
cbuffer Colours : register(b1) { float4 lampColour[6]; float4 sky; float4 mats[96]; }                      // mats: 3 per material {rgb metal, rough coat traces 0, emission}
cbuffer Group : register(b2) { float4x4 world; float4 part; }                                               // part: x = lit, y = stepped back, z = glass fade, w = id
Texture2D<float> traces : register(t0); SamplerState wrap : register(s0);
struct In { int4 p : POSITION; float4 n : NORMAL; float4 l : COLOR; };
struct V { float4 pos : SV_Position; centroid float3 p : P; centroid float3 n : N; centroid float light : L; centroid float2 uv : U; nointerpolation uint m : M; };
V vs(In i) { V o; float3 p = i.p.xyz / 300.0; float4 w = mul(float4(p, 1), world); o.p = w.xyz; o.n = mul(float4(i.n.xyz, 0), world).xyz; o.pos = mul(w, viewProj); o.light = lerp(i.l.x, i.l.y, look.x); o.uv = p.xz * .032; o.m = i.p.w; return o; }
float edge(float x, float w, float soft) { return 1 / (1 + exp(-1.7 * (w + x) / soft)) - 1 / (1 + exp(1.7 * (w - x) / soft)); } // how much of a soft-edged strip is seen
// What a mirror of this roughness sees of the six studio panels: each panel is a rectangle in space, its edge as soft as the blur is wide.
float3 mirror(float3 p, float3 r, float rough) {
    float3 sum = sky.rgb; float a = rough * rough;
    [unroll] for (int i = 0; i < 6; i++) {
        float3 c = lamp[i * 3].xyz, u = lamp[i * 3 + 1].xyz, v = lamp[i * 3 + 2].xyz, n = cross(u, v); float d = dot(r, n), t = dot(c - p, n) / (abs(d) < 1e-4 ? 1e-4 : d);
        if (t > 0) { float3 h = p + r * t - c; float soft = max(1.5, a * t * .62); sum += lampColour[i].rgb * edge(dot(h, u), lamp[i * 3].w, soft) * edge(dot(h, v), lamp[i * 3 + 1].w, soft); }
    }
    return sum;
}
float3 fill(float3 p, float3 n) {
    float3 sum = sky.rgb * (.75 + .25 * n.z);
    [unroll] for (int i = 0; i < 6; i++) {
        float3 c = lamp[i * 3].xyz - p, u = lamp[i * 3 + 1].xyz, v = lamp[i * 3 + 2].xyz; float r2 = dot(c, c); float3 l = c * rsqrt(r2);
        sum += lampColour[i].rgb * (4 * lamp[i * 3].w * lamp[i * 3 + 1].w / 3.14159) * abs(dot(l, cross(u, v))) / r2 * saturate((dot(n, l) + .15) / 1.15);
    }
    return sum;
}
float3 fresnel(float3 f0, float rough, float nv) { float4 r = rough * float4(-1, -.0275, -.572, .022) + float4(1, .0425, 1.04, -.04); float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y; float2 ab = float2(-1.04, 1.04) * a + r.zw; return f0 * ab.x + ab.y; }
float3 film(float3 c) { c = max(c, 0) * .62; c = c * (2.51 * c + .03) / (c * (2.43 * c + .59) + .14); return pow(saturate(c), 1 / 2.2); }
float3 shade(V i, out float spec) {
    float3 n = normalize(i.n), dx = ddx(n), dy = ddy(n); float bend = min(.30, .9 * (dot(dx, dx) + dot(dy, dy))); // where a surface bends within one point its shine is spread, or it sparkles while turning
    float3 e = normalize(eye.xyz - i.p); float nv = dot(n, e); if (nv < .1) { n = normalize(n + e * (.1 - nv)); nv = .1; }
    float4 a = mats[i.m * 3], b = mats[i.m * 3 + 1]; b.x = pow(saturate(b.x * b.x * b.x * b.x + bend * bend), .25); float3 base = a.rgb; if (b.z == 1) base = lerp(base, float3(.060, .080, .125), traces.Sample(wrap, i.uv));
    float3 r = reflect(-e, n), f0 = lerp(.04, base, a.a); float ao = i.light, so = saturate(pow(nv + ao, exp2(-10 * b.x - 1)) - 1 + ao);
    float3 f = fresnel(f0, b.x, nv), s = mirror(i.p, r, b.x) * f; if (b.y > 0) { float k = max(.16, b.x * .8); s += mirror(i.p, r, k) * fresnel(.04, k, nv) * b.y; }
    spec = max(f.x, max(f.y, f.z)); float3 c = base * (1 - a.a) * fill(i.p, n) * ao + s * so;
    c = c * (1 + 1.0 * part.x) + part.x * float3(.10, .20, .75) * pow(abs(1 - nv), 2.5) * .9;                    // the part pointed at: more light and a cobalt rim
    return c + mats[i.m * 3 + 2].rgb * mats[i.m * 3 + 2].rgb * 3.2 * look.y;
}
float4 ps(V i) : SV_Target { float s; return float4(lerp(film(shade(i, s)), back.rgb, part.y), 1); }
float4 glass(V i) : SV_Target { clip(dot(i.n, eye.xyz - i.p)); float s; float3 c = shade(i, s); return float4(film(c * .55) * .55 * part.z, saturate(.10 + s * .5) * part.z); }
float4 id(V i) : SV_Target { return part.w; }
// The ring on the floor that says "this turns": a line of even width all the way round, faint behind the PC, with an arrow to each side in front. world[0] = {towards the camera x, y, tilt, brightness}, part = {centre x, y, radius, height}.
struct R { float4 pos : SV_Position; float2 q : Q; };
R ringv(uint i : SV_VertexID) { R o; o.q = float2(i & 1 ? 1 : -1, i & 2 ? 1 : -1) * part.z * 1.2; o.pos = mul(float4(part.xy + o.q, part.w, 1), viewProj); return o; }
float4 ring(R i) : SV_Target {
    float2 f = world[0].xy, side = float2(-f.y, f.x); float l = length(i.q), px = max(fwidth(l), 1e-4), ang = atan2(dot(i.q, side), dot(i.q, f)), front = .5 + .5 * cos(ang), s = abs(ang) * part.z;
    float open = smoothstep(.150, .160, abs(ang)), c = saturate(2.6 - abs(l - part.z) / px) * open;             // the line leaves a gap in front
    float t = abs(l - part.z) * world[0].z, d = abs(s - (.115 * part.z - t)) * .7071, w = max(fwidth(s) * .7071, 1e-4); // ‹ › : 45 degrees as seen, whatever the tilt
    float a = saturate(3.1 - d / w) * step(t, .036 * part.z);
    float v = max(c * lerp(.24, .85, front * front), a) * world[0].w; return float4(float3(.70, .78, 1) * v, v);
}
Texture2D<float4> big : register(t0);
float4 full(uint i : SV_VertexID) : SV_Position { return float4(i == 1 ? 3 : -1, i == 2 ? -3 : 1, 0, 1); }
float4 shrink(float4 p : SV_Position) : SV_Target { int2 q = int2(p.xy) * 2; return (big[q] + big[q + int2(1, 0)] + big[q + int2(0, 1)] + big[q + int2(1, 1)]) * .25; }
