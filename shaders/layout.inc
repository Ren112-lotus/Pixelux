// Shared by GLSL std140 and C++ (gpu_settings.hpp). Use only 16-byte slots.
vec4 ambient;       // rgb, diffuse response
vec4 shading;       // AO, contact, bounce, height scale
vec4 reach;         // AO radius, bounce radius, shadow pixel, maximum march length
uvec4 scene;        // material map, ripple count, wave grid w,h
vec4 waterParams;   // refraction, caustics, Fresnel, view angle in radians
vec4 waterMotion;   // speed, distortion, mirror scale, transmission
vec4 fogColor;
vec4 sunColor;
vec4 volume;        // light, fog, god rays, atmospheric scattering
vec4 fog;           // distance, height, horizon, cloud shadow
vec4 sky;           // sun uv, wind xy
vec4 world;         // atmosphere frequency, delta time, reset history, history valid
vec4 lens;          // threshold, bloom radius, bloom pitch, halation
vec4 flare;         // lens flare, dirt, horizontal flare, chromatic aberration
vec4 focus;         // DOF, focus plane, bokeh, tilt
vec4 blur;          // motion, radial, Gaussian, directional
vec4 vectors;       // motion xy, blur direction xy
vec4 optics;        // flare source UV, barrel distortion, HDR lighting
vec4 meter;         // auto exposure, key, speed, tone mapper
vec4 balance;       // white balance rgb, temperature
vec4 grade;         // contrast, saturation, vibrance, hue radians
vec4 lift;
vec4 gammaPower;
vec4 gain;
vec4 shadows;
vec4 highlights;
vec4 tinting;       // monochrome, sepia, invert, posterize
vec4 tables;        // curve switch, gradient weight, LUT edge, LUT weight
vec4 lutMin;
vec4 lutScale;
uvec4 palette;      // palette count, mode, cycle start, cycle count
vec4 quantize;      // cycling speed, dither, dither strength, bits
vec4 blocks;        // pixel pitch, adaptive scale, reduced resolution, transition
vec4 pixelFX;       // outline, displacement, pixel sorting, sorting threshold
vec4 outlineColor;
vec4 crt;           // CRT, scanlines, phosphor mask, persistence
vec4 analog;        // curvature, VHS, NTSC, noise
vec4 physical;      // interference, LCD grid, ghosting, film grain
vec4 film;          // scratches, flicker, unused, unused
vec4 warp;          // distortion, shockwave, glitch, RGB split
vec4 temporal;      // datamosh, feedback, feedback offset xy
vec4 edges;         // ripple, edge detection, sharpen, emboss
vec4 pattern;       // halftone, ASCII, kaleidoscope, heat
vec4 vision;        // thermal, night vision, cell size, kaleidoscope sectors
vec4 shock;         // center UV, radius, width
vec4 emitter;       // origin xy, spread xy
vec4 velocity;      // initial velocity xy, variation xy
vec4 force;         // acceleration xy, turbulence, lifetime
vec4 sprite;        // size, radiance, floor, bounce
vec4 particleStart;
vec4 particleEnd;
uvec4 population;   // count, seed, collision, reset particles
uvec4 outputInfo;   // output size xy, filter base, has overlay
vec4 target;        // viewport within the high resolution output
vec4 viewArea;      // rectangle of a secondary render target
uvec4 viewInfo;     // source size xy, revealed width in output pixels, divider RGBA
GpuLight lights[96];
GpuRipple rings[16];
uvec4 batch;        // instance count, tile edge, tile columns, tile rows
uvec4 binning;      // words per tile, hierarchy word count, reserved
uvec4 waters;       // surface count
GpuWater pools[16];
uvec4 distanceField; // data offset, shadow acceleration, cascade count, probe spacing
vec4 radiance;       // GI strength, base interval, attenuation distance, diffuse reflectance
vec4 skyRadiance;    // RGB environment, indirect-only view
uvec4 diagnostics;   // signed distance preview, final material IDs, CPU material IDs
vec4 lightArt;       // GI edge guard, saturation, direct light bands, wrap
vec4 cloudLayers;    // strength, coverage, horizon, number of integration steps
vec4 scattering;     // shadowed scattering, anisotropy
vec4 cinema;         // toe, shoulder, highlight desaturation
vec4 well;           // particle attraction center, radial and tangential acceleration
vec4 trails;         // particle drag, trail length, end size, twinkle
vec4 subpixel;       // camera offset in base pixels
vec4 panel;          // overlay effect bounds in final pixels
vec4 panelEffects;   // backdrop blur, shadow strength, glow strength, dissolve
vec4 panelTint;
vec4 panelGlow;
vec4 panelShape;     // shadow offset and sampling radius
vec4 waterDetail[17]; // unbounded water followed by regions
vec4 coating[16];    // transmission, ior, roughness, metallic
vec4 crystal[16];    // thickness, dispersion, frost
vec4 absorption[16]; // transmission tint
uvec4 regionInfo;    // number of additional UI regions
GpuPanel panels[16];
