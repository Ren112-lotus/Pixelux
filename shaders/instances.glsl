// Mapping is column-major. Input has the forward transform and destination
// origin, raster jobs have the inverse basis and the original origin.
struct Instance {vec4 basis; vec4 rect; uvec4 tex;};
uint binOffset(uint tile) {return 4u+fx.batch.z*fx.batch.w+tile*fx.binning.x;}
