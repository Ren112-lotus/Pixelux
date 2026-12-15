// Every compute stage uses at most four storage buffers plus this shared UBO.
struct GpuLight { vec4 position, tint, cone, shape; uvec4 options; };
struct GpuRipple { vec4 shape, wave; };
struct GpuWater { vec4 bounds,motion,params,values; uvec4 colors,grid; };
struct GpuPanel { vec4 panel,panelEffects,panelTint,panelGlow,panelShape; };
layout(std140,binding=4) uniform Settings {
#include "layout.inc"
} fx;
layout(push_constant) uniform Params {
    ivec2 size;
    int count;
    int water;
    float time;
    float bloom;
    float vignette;
    float exposure;
    uint tint;
    uint shine;
    float opacity;
    float amplitude;
    float shineX;
    int pass;
    int srgb;
    int linearFilter;
} pc;

int indexOf(ivec2 p) {
    p=clamp(p,ivec2(0),pc.size-1);
    return p.x+p.y*pc.size.x;
}
bool outside(ivec2 p) {
    return any(lessThan(p,ivec2(0))) || any(greaterThanEqual(p,pc.size));
}
float hash21(vec2 p) {
    vec3 v=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    v+=dot(v,v.yzx+33.33);
    return fract((v.x+v.y)*v.z);
}
float smoothNoise(vec2 p) {
    vec2 q=floor(p),u=fract(p);
    u=u*u*(3.-2.*u);
    return mix(mix(hash21(q),hash21(q+vec2(1,0)),u.x),
               mix(hash21(q+vec2(0,1)),hash21(q+vec2(1)),u.x),u.y);
}
float luma(vec3 c) { return dot(c,vec3(.2126,.7152,.0722)); }
float peak(vec3 c) { return max(c.r,max(c.g,c.b)); }
vec2 screenUV(ivec2 p) { return (vec2(p)+.5)/vec2(pc.size); }
vec2 safeNormal(vec2 d) { return d/max(length(d),.0001); }
float unitScale() { return max(.5,pc.size.y/270.); }
float depthOf(uvec4 m) { return float(m.w&65535u)/65535.; }
float heightOf(uvec4 m) { return float(m.x>>24)/255.; }
vec3 normalOf(uvec4 m) {
    vec2 n=(vec2(m.x&255u,(m.x>>8)&255u)-128.)/127.;
    return normalize(vec3(n,sqrt(max(0.,1.-dot(n,n)))));
}
