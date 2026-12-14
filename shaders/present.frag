#version 450
layout(location=0) in vec2 uv;
layout(location=0) out vec4 color;
layout(std430,binding=3) readonly buffer Result { uint result[]; };
layout(push_constant) uniform Params {
    ivec2 size;
    layout(offset=56) int srgb;
    int linearFilter;
} pc;
vec3 samplePixel(ivec2 p) {
    p=clamp(p,ivec2(0),pc.size-1);
    return unpackUnorm4x8(result[p.y*pc.size.x+p.x]).rgb;
}
void main() {
    vec2 position=uv*pc.size;
    vec3 c;
    if(pc.linearFilter==0) c=samplePixel(ivec2(position));
    else {
        vec2 t=fract(position-.5);
        ivec2 a=ivec2(floor(position-.5));
        c=mix(mix(samplePixel(a),samplePixel(a+ivec2(1,0)),t.x),
              mix(samplePixel(a+ivec2(0,1)),samplePixel(a+ivec2(1)),t.x),t.y);
    }
    if(pc.srgb!=0) c=mix(c/12.92,pow((c+.055)/1.055,vec3(2.4)),greaterThan(c,vec3(.04045)));
    color=vec4(c,1.);
}
