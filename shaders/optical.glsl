vec3 sceneSample(vec2 p) {
    int i=indexOf(ivec2(round(p)));
    vec3 behind=unpackUnorm4x8(pixels[i]).rgb;
    if(pc.water>0) {
        vec4 front=unpackUnorm4x8(pixels[i+pc.size.x*pc.size.y]);
        behind=behind*(1.-front.a)+front.rgb;
    }
    return behind;
}
// A material ID changes the optical response without adding another sprite
// layer. Screen-space transmission samples the unlit, pre-reflection canvas.
vec3 transmit(vec3 base,vec2 p,vec3 n,uint id) {
    vec4 coating=fx.coating[id];
    vec3 crystal=fx.crystal[id].xyz;
    vec3 tint=fx.absorption[id].rgb;
    float frost=crystal.z;
    float grain=smoothNoise(p*.48);
    vec2 slope=vec2(grain,smoothNoise(p*.48+17.))-.5;
    vec3 normal=normalize(n+vec3(slope*frost*.85,0.));
    vec3 ray=refract(vec3(0.,0.,-1.),normal,1./coating.y);
    vec2 displacement=ray.xy/max(.01,-ray.z)*crystal.x;
    vec2 center=p+displacement;
    vec3 light=sceneSample(center);
    if(crystal.y>0.) {
        light.r=sceneSample(center+displacement*crystal.y).r;
        light.b=sceneSample(center-displacement*crystal.y).b;
    }
    float blur=coating.z*coating.z*crystal.x;
    if(blur>.49) {
        vec3 around=sceneSample(center+vec2(blur,0))+sceneSample(center-vec2(blur,0))+
                    sceneSample(center+vec2(0,blur))+sceneSample(center-vec2(0,blur));
        light=mix(light,around*.25,min(.86,coating.z*1.8));
    }
    float r=(coating.y-1.)/(coating.y+1.);
    float fresnel=r*r+(1.-r*r)*pow(clamp(1.-normal.z,0.,1.),5.);
    vec3 pigment=pow(max(vec3(.001),tint),vec3(crystal.x/(13.*max(.3,-ray.z))));
    light*=pigment;
    float planes=1.-smoothstep(.0,.055,abs(smoothNoise(p*.094+grain*.073)-.5));
    light=mix(light,tint*(.77+.55*grain),frost*(.19+.39*planes+.11*grain));
    vec3 reflected=mix(fx.fogColor.rgb,fx.sunColor.rgb,clamp(.5-normal.y*.5,0.,1.));
    return mix(base,mix(light,reflected,fresnel),coating.x);
}
