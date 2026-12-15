// Shared ordered traversal for color and material rasterization.
    for(uint k=0u;k<fx.binning.y;++k) {
        uint activeWords=words[base+1u+k];
        while(activeWords!=0u) {
            uint group=k*32u+uint(findLSB(activeWords));
            activeWords&=activeWords-1u;
            uint bits=words[base+1u+fx.binning.y+group];
            while(bits!=0u) {
                uint id=group*32u+uint(findLSB(bits));
                bits&=bits-1u;
                Instance item=jobs[id];
                bool mapped=(item.tex.w&512u)!=0u;
#ifdef MATERIALS
                if(!mapped) continue;
#endif
                vec2 uv=mat2(item.basis.xy,item.basis.zw)*(vec2(p)+.5-item.rect.xy);
                if(any(lessThan(uv,vec2(0.))) || any(greaterThanEqual(uv,item.rect.zw))) continue;
                uint src=item.tex.x+(mapped?6u:1u)*(uint(uv.x)+uint(uv.y)*item.tex.y);
#ifdef MATERIALS
                float coverage=float(texels[src]>>24)*float(item.tex.z>>24)*float(texels[src+5u]&255u)/(255.*255.*255.);
                if(coverage>0.) {
                    if(coverage>=.5) materialID=texels[src+5u]>>8;
                    uvec4 m=uvec4(texels[src+1u],texels[src+2u],texels[src+3u],texels[src+4u]);
                    surface=combine(surface,m,mat2(item.basis.xy,item.basis.zw),coverage);
                }
#else
                vec4 color=unpackUnorm4x8(texels[src])*unpackUnorm4x8(item.tex.z);
                uint operation=item.tex.w&255u;
                if((item.tex.w&256u)!=0u) above=composite(above,color,operation);
                else below=composite(below,color,operation);
#endif
            }
        }
    }
