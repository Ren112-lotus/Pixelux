float waveSample(uvec4 grid,ivec2 p) {
    ivec2 size=ivec2(grid.yz);
    p=clamp(p,ivec2(0),size-1);
    return uintBitsToFloat(data[grid.x+uint(p.x+p.y*size.x)]);
}

// The source below the horizon stores submerged scenery. The region above it
// supplies the mirror image. All offsets are rounded once in logical pixels.
vec3 waterAt(ivec2 p,GpuWater pool,vec2 detail) {
    int line=int(pool.values.x);
    float scale=unitScale();
    float depth=float(p.y-line)/max(1.,pool.bounds.y+pool.bounds.w-line);
    float x=p.x/scale;
    float y=(p.y-line)/scale;
    float t=pc.time*pool.motion.x;
    float row=floor(y);
    float phase=hash21(vec2(row,12.2))*6.2832;
    float wave=sin(x*.094+t*1.34+phase)+.54*sin(x*.25-t*1.9+y*1.6);
    float wave2=sin(x*.06+t*.81+row*.42)+sin(t*2.+phase+x*.11);
    float strength=(.22+depth*2.1)*pool.values.z;
    vec2 offset=scale*strength*vec2(1.6*wave,1.2*wave2);
    float foam=0.;
    if(pool.grid.y>0u) {
        ivec2 q=ivec2(vec2((float(p.x)-pool.bounds.x)/pool.bounds.z,depth)*pool.grid.yz);
        vec2 slope=vec2(waveSample(pool.grid,q+ivec2(1,0))-waveSample(pool.grid,q-ivec2(1,0)),
                        waveSample(pool.grid,q+ivec2(0,1))-waveSample(pool.grid,q-ivec2(0,1)));
        offset+=slope*scale*3.;
        foam+=clamp(abs(waveSample(pool.grid,q))*.25,0.,.8);
    }
    for(uint i=0;i<fx.scene.y;++i) {
        GpuRipple ring=fx.rings[i];
        vec2 dv=(vec2(p)-ring.shape.xy)*vec2(1,1.85);
        float d=length(dv)-ring.shape.z;
        float envelope=exp(-d*d/(ring.wave.x*ring.wave.x));
        float value=sin(d*6.283185/ring.wave.y)*envelope*ring.shape.w;
        offset+=safeNormal(dv)*value;
        foam+=max(0.,value)*.11;
    }
    ivec2 shift=ivec2(round(offset*pool.motion.y));
    ivec2 uv=ivec2(p.x,line-1-int(y*scale*pool.motion.z))+shift;
    uv.y=min(line-1,uv.y);
    vec3 image=unpackUnorm4x8(pixels[indexOf(uv)]).rgb;
    vec3 tint=unpackUnorm4x8(pool.colors.x).rgb;
    vec3 col=mix(image,tint,clamp(pool.values.y+.24*depth,0.,1.));
    col*=vec3(.91,.97,1.06)*(1.-depth*.30);
    float cosTheta=clamp(cos(pool.params.w)*(depth*.78+.29)-offset.y*.035/scale,0.,1.);
    float fresnel=.02+.98*pow(1.-cosTheta,5.);
    if(pool.motion.w>0.) {
        // A continuous surface gradient keeps fish silhouettes intact. Follow
        // the refracted ray from air into water to a depth-dependent sample.
        float a=x*.076+y*.119+t*1.32;
        float b=x*.154-y*.162-t*.91;
        vec2 gradient=vec2(.47*cos(a)+.26*cos(b),.34*sin(a)-.24*sin(b));
        gradient*=pool.values.z;
        gradient+=clamp(offset/scale,-5.,5.)*.047;
        vec3 normal=normalize(vec3(-gradient,1.));
        vec3 ray=refract(vec3(0,0,-1),normal,1./1.333);
        vec2 bend=ray.xy/max(.01,-ray.z)*scale*(16.+33.*depth)*pool.params.x;
        ivec2 submerged=p+ivec2(round(bend));
        submerged.y=max(submerged.y,line);
        vec3 bottom=unpackUnorm4x8(pixels[indexOf(submerged)]).rgb;
        float transmission=pool.motion.w*(1.-fresnel*pool.params.z);
        col=mix(col,bottom*vec3(.56,.87,.98),clamp(transmission,0.,1.));
    }
    if(pool.params.z>0.) col=mix(col,image,clamp(fresnel*pool.params.z,0.,1.));
    if(pool.params.y>0.) {
        vec2 q=vec2(x,y*1.6)*.16+offset*.08;
        float a=sin(q.x+1.8*sin(q.y*.68+t*.56)-t*.65)+sin(q.y*1.24+sin(q.x*.7+t*.3));
        float b=sin(1.37*q.x+t*.4-sin(q.y*1.7))+cos(q.y*1.21+1.7*sin(q.x*.7-t*.5));
        float caustic=exp(-7.*abs(a))+.76*exp(-10.*abs(b));
        col+=vec3(.42,.85,.98)*caustic*pool.params.y*(.42+.44*depth);
    }
    float ripples=hash21(vec2(floor(x/(2.+depth*4.)+wave2*.24),row));
    float fleck=smoothstep(.88,1.,ripples)*smoothstep(-.4,1.45,wave);
    col+=vec3(.14,.2,.22)*fleck+vec3(.46,.76,1.)*foam;
    if(pool.values.w>=0.) {
        float dx=(p.x-pool.values.w)/scale;
        float width=3.3+depth*19.;
        float center=dx+wave*width*.32+sin(phase+t)*width*.35;
        float path=exp(-center*center/(width*width));
        float glint=smoothstep(.48,.91,ripples*.56+wave2*.23+.27);
        vec3 gold=unpackUnorm4x8(pool.colors.y).rgb;
        col+=gold*(path*(.12+glint*.76)+.13*exp(-abs(dx)*.038));
    }
    if(detail.x>0.) {
        vec3 pigment=unpackUnorm4x8(pool.colors.x).rgb;
        vec3 trans=exp(-detail.x*depth*(vec3(1.6,1.1,.83)-pigment*.74));
        col=mix(pigment*.68,col,trans);
    }
    if(detail.y>0.) {
        float coast=abs(y-1.5-wave*.93-1.2*sin(x*.1+t));
        float bubbles=smoothstep(.23,.79,smoothNoise(vec2(x*.41+t*.56,y*.6)));
        float coverage=(1.-smoothstep(.55,2.65,coast))*(.34+bubbles);
        col=mix(col,vec3(.82,.97,1.),clamp(coverage*detail.y,0.,1.));
    }
    return col;
}

vec3 reflections(ivec2 p,vec3 base) {
    if(fx.waters.x==0u) {
        if(p.y<pc.water) return base;
        GpuWater pool=GpuWater(vec4(0.,0.,pc.size),fx.waterMotion,fx.waterParams,
            vec4(float(pc.water),pc.opacity,pc.amplitude,pc.shineX),
            uvec4(pc.tint,pc.shine,0,0),uvec4(0,fx.scene.zw,0));
        return waterAt(p,pool,fx.waterDetail[0].xy);
    }
    for(uint k=0u;k<fx.waters.x;++k) {
        GpuWater pool=fx.pools[k];
        vec2 uv=(vec2(p)+.5-pool.bounds.xy)/pool.bounds.zw;
        if(p.y<int(pool.values.x) || any(lessThan(uv,vec2(0))) || any(greaterThanEqual(uv,vec2(1)))) continue;
        float coverage=1.;
        if(pool.colors.w!=0u) {
            uvec2 dim=uvec2(pool.colors.w&65535u,pool.colors.w>>16);
            uvec2 q=min(uvec2(uv*dim),dim-1u);
            uint index=q.x+q.y*dim.x;
            coverage=float((data[pool.colors.z+index/4u]>>((index%4u)*8u))&255u)/255.;
        }
        if(coverage>0.) base=mix(base,waterAt(p,pool,fx.waterDetail[k+1u].xy),coverage);
    }
    return base;
}
