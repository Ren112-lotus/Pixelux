// Height-aware visibility in the logical pixel grid. Each continuous pane of
// translucent material attenuates the ray once, irrespective of pane thickness.
vec3 traceField(vec2 from,vec2 to,float z0,float z1) {
    vec2 direction=to-from;
    float len=length(direction);
    if(len<1.) return vec3(1.);
    direction/=len;
    vec3 throughput=vec3(1.);
    bool inside=false;
    float t=1.;
    for(int j=0;j<int(fx.reach.w) && t<len-.5;++j) {
        ivec2 p=ivec2(round(from+direction*t));
        if(outside(p)) break;
        int i=indexOf(p);
        float d=uintBitsToFloat(data[fx.distanceField.x+uint(i)]);
        if(d<0.) {
            uvec4 m=surface[i];
            float opacity=float(m.z>>24)/255.;
            float h=heightOf(m);
            if(h==0. && opacity>0.) h=1.;
            bool hit=opacity>0. && h>mix(z0,z1,t/len)+.002;
            if(hit && !inside) throughput*=mix(vec3(1.),unpackUnorm4x8(m.z).rgb,opacity);
            if(peak(throughput)<.002) return vec3(0.);
            inside=hit;
        } else inside=false;
        t+=max(.75,d-1.42);
    }
    return throughput;
}
vec3 traceVisibility(vec2 from,vec2 to,float z0,float z1) {
    if(fx.distanceField.y!=0u) return traceField(from,to,z0,z1);
    vec2 d=to-from;
    float count=min(ceil(max(abs(d.x),abs(d.y))),fx.reach.w);
    vec3 throughput=vec3(1.);
    bool inPane=false;
    for(float j=1.;j<count;j+=1.) {
        float u=j/count;
        ivec2 q=ivec2(round(from+d*u));
        if(outside(q)) break;
        uvec4 m=surface[indexOf(q)];
        float opacity=float(m.z>>24)/255.;
        float h=heightOf(m);
        if(h==0. && opacity>0.) h=1.;
        if(opacity>0. && h>mix(z0,z1,u)+.002) {
            if(!inPane) throughput*=mix(vec3(1),unpackUnorm4x8(m.z).rgb,opacity);
            if(peak(throughput)<.002) return vec3(0);
            inPane=true;
        } else inPane=false;
    }
    return throughput;
}
vec3 visibility(vec2 p,vec2 source,float height,float elevation,float softness) {
    float pitch=fx.reach.z;
    vec2 start=floor(p/pitch)*pitch+floor(pitch*.5);
    vec3 sum=traceVisibility(start,source,height,elevation);
    if(softness<=0.) return sum;
    vec2 delta=safeNormal(source-start);
    vec2 across=vec2(-delta.y,delta.x)*softness;
    for(int j=1;j<=3;++j) {
        vec2 shift=across*(float(j)/3.);
        sum+=traceVisibility(start,source+shift,height,elevation);
        sum+=traceVisibility(start,source-shift,height,elevation);
    }
    return sum/7.;
}
float localOcclusion(ivec2 p,float h) {
    if(fx.scene.x==0u || (fx.shading.x==0. && fx.shading.y==0.)) return 1.;
    float ao=0.,contact=0.;
    for(int i=0;i<12;++i) {
        float t=(i+.5)/12.;
        float a=i*2.39996;
        vec2 d=vec2(cos(a),sin(a))*max(1.,fx.reach.x*sqrt(t));
        uvec4 m=surface[indexOf(p+ivec2(round(d)))];
        float dh=max(heightOf(m)-h,0.);
        ao+=dh*inversesqrt(.02+.15*t+dh*dh);
        ivec2 nearPoint=p-ivec2(round(vec2(.68,1.)*(1.+t*fx.reach.x*.8)));
        float z=heightOf(surface[indexOf(nearPoint)]);
        contact+=smoothstep(.02,.18,z-h)*(1.-t);
    }
    return exp(-.25*ao*fx.shading.x-.37*contact*fx.shading.y);
}
float cloudField(vec2 uv) {
    vec2 v=uv*vec2(3.,4.)*fx.world.x+pc.time*fx.sky.zw;
    return smoothNoise(v)*.61+smoothNoise(v*2.17)*.27+smoothNoise(v*4.74)*.12;
}
// Integrate a few layers of participating media along a pseudo-depth ray.
float mistDensity(vec2 uv,float depth) {
    float density=0.;
    vec2 pos=uv*vec2(4.,5.7)*fx.world.x+pc.time*fx.sky.zw;
    for(int i=0;i<6;++i) {
        float z=(i+.5)/6.*(.2+depth);
        vec2 v=pos+z*(uv-.5)*3.7+vec2(.58,-.41)*z;
        float fog=.67*smoothNoise(v)+.33*smoothNoise(v*2.86+z);
        density+=smoothstep(.19,.84,fog);
    }
    return density/6.;
}
vec3 shade(ivec2 pixel,vec3 albedo) {
    int index=indexOf(pixel);
    uvec4 m=uvec4(0x8080u,0u,0u,0xffff8000u);
    if(fx.scene.x!=0u) m=surface[index];
    vec3 normal=normalOf(m);
    vec2 uv=screenUV(pixel),p=vec2(pixel);
    float z=heightOf(m);
    float depth=fx.scene.x!=0u?depthOf(m):1.-uv.y*.81;
    float spec=float((m.x>>16)&255u)/255.;
    uint id=0u;
    if(fx.diagnostics.y!=0u) id=surface[pc.size.x*pc.size.y+(index>>2)][index&3]&15u;
    vec4 coating=fx.coating[id];
    if(id!=0u && coating.x>0.) {
        albedo=transmit(albedo,p,normal,id);
        spec=max(spec,coating.x*(1.-coating.z*.65));
    }
    vec4 emission=unpackUnorm4x8(m.y);
    vec3 pool=vec3(0),surfaceLight=vec3(0);
    for(int j=0;j<pc.count;++j) {
        GpuLight light=fx.lights[j];
        if((light.options.y&(m.w>>16))==0u) continue;
        vec2 center=light.position.xy;
        vec2 axis=light.cone.xy;
        float radius=light.position.z;
        float strength=light.position.w;
        uint kind=light.options.x;
        if(kind==2u) {
            center=p-axis*radius;
        } else {
            if(kind==3u) center+=clamp(p-center,-light.shape.xy,light.shape.xy);
            vec2 d=(p-center)/radius;
            float q=dot(d,d);
            if(q>=1.) continue;
            strength*=(1.-q)*(1.-q)/(1.+q*9.);
            if(kind==1u) {
                float facing=dot(safeNormal(d),axis);
                strength*=smoothstep(light.cone.z,max(light.cone.w,light.cone.z+1e-5),facing);
            }
        }
        if(strength<.00001) continue;
        vec3 flux=light.tint.rgb*strength;
        if(light.options.w!=0u) {
            vec2 d=(p-light.position.xy)/radius;
            vec2 q=vec2(dot(d,vec2(axis.y,-axis.x)),dot(d,axis))*.5+.5;
            if(kind==2u) q=fract(q);
            ivec2 tile=clamp(ivec2(q*64.),ivec2(0),ivec2(63));
            vec4 cookie=unpackUnorm4x8(data[light.options.w-1u+uint(tile.x+64*tile.y)]);
            flux*=cookie.rgb*cookie.a;
        }
        if(light.options.z!=0u && fx.scene.x!=0u)
            flux*=visibility(p,center,z,light.tint.w,light.shape.z);
        vec3 incoming=vec3(center-p,(light.tint.w-z)*fx.shading.w);
        incoming/=max(length(incoming),.0001);
        float diffuse=max(0.,(dot(normal,incoming)+fx.lightArt.w)/(1.+fx.lightArt.w));
        float response=mix(1.,diffuse,clamp(max(fx.ambient.w,length(normal.xy)),0.,1.));
        if(fx.lightArt.z>1.) {
            float bands=fx.lightArt.z-1.;
            float l=peak(flux)*response;
            response=round(l*bands)/max(.0001,bands*peak(flux));
        }
        vec3 reflected=flux*mix(vec3(.56)+.58*albedo,albedo*1.24,fx.ambient.w)*response;
        reflected*=1.-coating.w*.87;
        if(spec>0. || coating.w>0.) {
            vec3 halfV=incoming+vec3(0,0,1);
            halfV/=max(length(halfV),.0001);
            float exponent=id==0u?32.:mix(3.,164.,pow(1.-coating.z,3.));
            vec3 glossy=mix(vec3(spec),albedo,coating.w);
            reflected+=flux*glossy*pow(max(0.,dot(halfV,normal)),exponent)*2.8;
        }
        surfaceLight+=reflected;
        pool+=flux;
    }
    vec3 c=(albedo*fx.ambient.rgb+surfaceLight)*localOcclusion(pixel,z);
    if(fx.fog.w>0.) c*=max(.05,1.-fx.fog.w*smoothstep(.31,.73,cloudField(uv)));
    c+=emission.rgb*emission.a*16.;
    if(fx.fog.x>0. || fx.fog.y>0. || fx.volume.y>0. || fx.volume.x>0.) {
        float mist=0.;
        if(fx.volume.y>0. || fx.volume.x>0.) mist=mistDensity(uv,depth);
        float opticalDepth=fx.fog.x*depth+fx.fog.y*smoothstep(fx.fog.z-.25,fx.fog.z+.31,uv.y)
                          +fx.volume.y*mist*(.22+depth);
        c=mix(c,fx.fogColor.rgb,1.-exp(-max(0.,opticalDepth)));
        c+=pool*fx.volume.x*mist*(.25+depth);
    }
    if(fx.volume.w>0.) {
        float d=length((uv-fx.sky.xy)*vec2(1.6,1));
        vec3 rayleigh=vec3(.11,.26,.59)*depth*(1.-uv.y*.58);
        vec3 mie=fx.sunColor.rgb*(.04/(.045+d*d));
        c+=fx.volume.w*(rayleigh+mie);
    }
    if(fx.cloudLayers.x>0. || fx.scattering.x>0.) c=atmosphereAt(c,uv,depth);
    return max(c,vec3(0));
}
