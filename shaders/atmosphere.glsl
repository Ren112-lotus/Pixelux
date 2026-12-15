// Slice interpolation gives the density field a continuous third axis.
float noise3(vec3 p) {
    float f=fract(p.z);
    vec2 shift=vec2(31.17,17.31);
    vec2 q=p.xy+floor(p.z)*shift;
    return mix(smoothNoise(q),smoothNoise(q+shift),f*f*(3.-2.*f));
}
float cloudDensity(vec3 p) {
    float f=.58*noise3(p)+.27*noise3(p*2.27+3.76)+.15*noise3(p*5.17);
    float profile=smoothstep(0.,.22,p.z)*(1.-smoothstep(.58,1.,p.z));
    return profile*smoothstep(.86-fx.cloudLayers.y*.78,1.12-fx.cloudLayers.y*.78,f);
}
vec3 atmosphereAt(vec3 color,vec2 uv,float depth) {
    vec2 sun=fx.sky.xy-uv;
    vec2 stretch=vec2(float(pc.size.x)/pc.size.y,1.);
    float cosine=inversesqrt(1.+dot(sun*stretch,sun*stretch)*3.);
    float g=fx.scattering.y;
    float phase=(1.-g*g)*pow(1.+g*g-2.*g*cosine,-1.5);
    int steps=int(fx.cloudLayers.w);
    float ds=1./float(steps);
    if(fx.cloudLayers.x>0. && uv.y<fx.cloudLayers.z && depth>.5) {
        float altitude=fx.cloudLayers.z-uv.y;
        vec2 pos=(uv-.5)*stretch*max(fx.world.x,.05)*4.+fx.sky.zw*pc.time;
        vec3 lightDir=normalize(vec3(sun*stretch,-.32));
        vec3 acc=vec3(0.);
        float trans=1.;
        for(int k=0;k<steps && trans>.015;++k) {
            float z=(float(k)+.5)*ds;
            vec3 p=vec3(pos+(uv-.5)*z*2.,z);
            float density=cloudDensity(p);
            if(density<.001) continue;
            float shadow=cloudDensity(p+lightDir*.23);
            float sunlight=exp(-2.1*shadow);
            float alpha=1.-exp(-density*ds*4.);
            vec3 energy=fx.fogColor.rgb*(.34+.46*(1.-z))+
                        fx.sunColor.rgb*sunlight*(.36+.105*phase);
            acc+=trans*alpha*energy;
            trans*=1.-alpha;
        }
        float coat=fx.cloudLayers.x*smoothstep(0.,.12,altitude)*smoothstep(.5,.86,depth);
        color=mix(color,acc+trans*color,coat);
    }
    if(fx.scattering.x>0.) {
        float trans=1.,sum=0.;
        for(int k=0;k<steps;++k) {
            float t=(float(k)+.5)*ds;
            vec2 q=uv+sun*t;
            if(fx.scene.x!=0u) {
                ivec2 samplePos=ivec2(floor(q*pc.size));
                if(!outside(samplePos)) {
                    uvec4 block=surface[indexOf(samplePos)];
                    float density=float(block.z>>24)/255.;
                    trans*=1.-density*smoothstep(.01,.12,depth+.15-depthOf(block));
                }
            }
            float mist=.22+.78*smoothNoise(q*vec2(6.,9.)*fx.world.x+pc.time*fx.sky.zw);
            float scatter=1.-exp(-mist*ds*1.7);
            sum+=trans*scatter;
            trans*=1.-scatter;
        }
        color+=fx.sunColor.rgb*(sum*fx.scattering.x*phase*.24*(.25+.75*depth));
    }
    return color;
}
