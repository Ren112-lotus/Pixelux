vec3 lutSample(ivec3 p,int n) {
    int i=4864+3*(p.x+n*(p.y+n*p.z));
    return vec3(uintBitsToFloat(entries[i]),uintBitsToFloat(entries[i+1]),uintBitsToFloat(entries[i+2]));
}
vec3 applyLUT(vec3 c) {
    int n=int(fx.tables.z);
    vec3 pos=clamp((c-fx.lutMin.rgb)*fx.lutScale.rgb,0.,1.)*(n-1);
    ivec3 a=ivec3(pos),b=min(a+1,ivec3(n-1));
    vec3 t=fract(pos);
    vec3 low=mix(mix(lutSample(a,n),lutSample(ivec3(b.x,a.yz),n),t.x),
                 mix(lutSample(ivec3(a.x,b.y,a.z),n),lutSample(ivec3(b.xy,a.z),n),t.x),t.y);
    vec3 high=mix(mix(lutSample(ivec3(a.xy,b.z),n),lutSample(ivec3(b.x,a.y,b.z),n),t.x),
                  mix(lutSample(ivec3(a.x,b.yz),n),lutSample(b,n),t.x),t.y);
    return mix(c,mix(low,high,t.z),clamp(fx.tables.w,0.,1.));
}
vec3 tonemap(vec3 c) {
    c=max(c,vec3(0));
    int mode=int(fx.meter.w);
    if(mode==1) return c/(1.+c);
    if(mode==2) return clamp((c*(2.51*c+.03))/(c*(2.43*c+.59)+.14),0.,1.);
    if(mode==4) {
        // A soft shoulder in luminance space keeps hue stable in bright
        // highlights. Compress remaining out-of-gamut chroma towards grey.
        float y=luma(c);
        float foot=y*mix(1.,y/(y+.065),fx.cinema.x);
        float knee=1.-fx.cinema.y*.75;
        float mapped=foot<knee?foot:knee+(1.-knee)*(1.-exp(-(foot-knee)/(1.-knee)));
        vec3 chroma=(c-y)*(mapped/max(y,1.e-6));
        float limit=min(1.,(1.-mapped)/max(peak(chroma),1.e-6));
        return vec3(mapped)+chroma*limit*(1.-fx.cinema.z*smoothstep(knee,1.8,y));
    }
    if(mode==3) {
        vec3 x=max(c-.004,vec3(0));
        return x*(6.2*x+.5)/(x*(6.2*x+1.7)+.06);
    }
    return clamp(c,0.,1.);
}
vec3 hueShift(vec3 c,float angle) {
    vec3 axis=vec3(.577350269);
    float s=sin(angle),co=cos(angle);
    return c*co+cross(axis,c)*s+axis*dot(axis,c)*(1.-co);
}
vec3 lookupRamp(int start,float t) {
    float pos=clamp(t,0.,1.)*255.;
    int i=int(pos);
    return mix(unpackUnorm4x8(entries[start+i]).rgb,unpackUnorm4x8(entries[start+min(i+1,255)]).rgb,fract(pos));
}
vec3 gradeColor(vec3 c) {
    float exposure=pc.exposure;
    if(fx.meter.x>0.) exposure*=mix(1.,adapted,clamp(fx.meter.x,0.,1.));
    c*=exposure*fx.balance.rgb*exp2(vec3(.45,.041,-.55)*fx.balance.w);
    c=tonemap(c);
    c=pow(max(c+fx.lift.rgb,vec3(0)),1./max(fx.gammaPower.rgb,vec3(.01)))*fx.gain.rgb;
    c=(c-.5)*fx.grade.x+.5;
    float l=luma(c);
    float chroma=clamp(peak(c)-min(c.r,min(c.g,c.b)),0.,1.);
    c=mix(vec3(l),c,fx.grade.y*(1.+fx.grade.z*(1.-chroma)));
    if(fx.grade.w!=0.) c=hueShift(c,fx.grade.w);
    float split=smoothstep(.12,.85,l);
    c+=mix(fx.shadows.rgb,fx.highlights.rgb,split);
    if(fx.tables.x>0.) c=vec3(lookupRamp(256,c.r).r,lookupRamp(256,c.g).g,lookupRamp(256,c.b).b);
    if(fx.tables.z>1.) c=applyLUT(c);
    if(fx.tables.y>0.) c=mix(c,lookupRamp(512,luma(c)),fx.tables.y);
    if(fx.tinting.x>0.) c=mix(c,vec3(luma(c)),fx.tinting.x);
    if(fx.tinting.y>0.) {
        vec3 sepia=vec3(dot(c,vec3(.393,.769,.189)),dot(c,vec3(.349,.686,.168)),dot(c,vec3(.272,.534,.131)));
        c=mix(c,sepia,fx.tinting.y);
    }
    c=mix(c,1.-c,fx.tinting.z);
    if(fx.tinting.w>=2.) c=round(c*(fx.tinting.w-1.))/(fx.tinting.w-1.);
    return clamp(c,0.,1.);
}

float thresholdAt(ivec2 p) {
    if(fx.quantize.y==1.) {
        // Recursive Bayer rank in an 8 x 8 tile.
        uint x=uint(p.x),y=uint(p.y),rank=0u;
        for(int i=0;i<3;++i) {
            rank=4u*rank+(((x^y)&1u)<<1)+(y&1u);
            x>>=1; y>>=1;
        }
        return (float(rank)+.5)/64.-.5;
    }
    if(fx.quantize.y==2.) return (float(entries[768+(p.x&63)+64*(p.y&63)])+.5)/4096.-.5;
    return 0.;
}
vec3 quantize(vec3 c,ivec2 p) {
    c=clamp(c+thresholdAt(p)*fx.quantize.z,0.,1.);
    if(fx.quantize.w<8.) {
        float levels=exp2(fx.quantize.w)-1.;
        c=round(c*levels)/levels;
    }
    if(fx.palette.y==0u) return c;
    int n=int(fx.palette.x),best=0;
    if(fx.palette.y==1u) {
        float nearest=1e6;
        for(int j=0;j<n;++j) {
            vec3 d=unpackUnorm4x8(entries[j]).rgb-c;
            float distance=dot(d*d,vec3(.28,.54,.18));
            if(distance<nearest) { nearest=distance;best=j; }
        }
    } else if(fx.palette.y==2u) best=int(round(luma(c)*(n-1)));
    else best=int(round(c.r*255.))%n;
    int start=int(fx.palette.z),count=int(fx.palette.w);
    if(count>0 && best>=start && best<start+count) {
        int cursor=int(mod(floor(pc.time*fx.quantize.x),float(count)));
        best=start+(best-start+count+cursor)%count;
    }
    return unpackUnorm4x8(entries[clamp(best,0,n-1)]).rgb;
}
