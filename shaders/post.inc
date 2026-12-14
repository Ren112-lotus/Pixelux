// Pixelux HDR graph ABI. All buffers have extent.x * extent.y RGBA32F pixels,
// row-major, origin at the top left. Parameters are twelve user-supplied floats.
layout(local_size_x=8,local_size_y=8,local_size_z=1) in;
layout(push_constant) uniform User {
    ivec2 extent;
    float time;
    uint operation;
    vec4 param[3];
} post;
layout(std430,set=0,binding=0) readonly buffer FirstInput {vec4 inputA[];};
layout(std430,set=0,binding=1) readonly buffer SecondInput {vec4 inputB[];};
layout(std430,set=0,binding=2) readonly buffer Original {vec4 scene[];};
layout(std430,set=0,binding=3) writeonly buffer Result {vec4 outputColor[];};
int offsetOf(ivec2 pixel) {
    pixel=clamp(pixel,ivec2(0),post.extent-1);
    return pixel.x+pixel.y*post.extent.x;
}
bool inBounds(ivec2 p) {return all(lessThan(p,post.extent)) && all(greaterThanEqual(p,ivec2(0)));}
