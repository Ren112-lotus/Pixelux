#pragma once
#include <pixelux/pipeline.hpp>

namespace px {
struct FrameStats {
    uint64_t frame=0,uploadedBytes=0,allocatedBytes=0;
    uint32_t submitted=0,visible=0,activeTiles=0,dispatches=0;
    double updateMs=0,drawMs=0,gpuMs=-1,recordMs=0;
    // Adjacent GPU timestamp intervals. The secondary view includes all its
    // passes. Lighting includes SDF generation. -1 means no GPU timestamps.
    struct Timings {
        double secondary=-1,sprites=-1,lighting=-1,indirect=-1,post=-1,present=-1;
    } gpu;
    uint32_t reusedSurfaces=0,reusedFields=0;
    uint32_t activeEmitters=0,activeParticles=0,restartedEmitters=0,overlayRegions=0;
    std::array<uint32_t,renderStageCount> stageDispatches{}; // both views
    uint64_t scheduledStages=0; // RenderStep::bit() mask
    uint64_t tick=0;           // completed fixed updates at draw time
    uint32_t updateSteps=0;
    double droppedSeconds=0;   // cumulative real-time clamp
};
} // namespace px
