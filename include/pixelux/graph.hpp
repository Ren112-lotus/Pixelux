#pragma once
#include <pixelux/canvas.hpp>
#include <memory>
#include <string_view>

namespace px {
// Trusted SPIR-V compiled for shaders/post.inc, main, 8x8x1 workgroups.
class ComputeShader {
public:
    explicit ComputeShader(std::vector<uint32_t> words);
    static std::shared_ptr<const ComputeShader> load(const std::filesystem::path&);
    std::span<const uint32_t> words() const {return words_;}
private:
    std::vector<uint32_t> words_;
};

enum class Post : uint32_t { Copy, Tint, Add, Mix, Multiply, Threshold, Invert, Blur, Custom };
struct GraphNode {
    std::string name;
    Post operation=Post::Copy;
    std::string input="scene",second="scene";
    std::array<float,12> parameters{};
    std::shared_ptr<const ComputeShader> shader;
};
class RenderPlan {
public:
    static constexpr int capacity=16;
    struct Step {
        std::string name;
        Post operation;
        int input,second,output; // -1 reads scene, nonnegative values index HDR transients
        std::array<float,12> parameters;
        std::shared_ptr<const ComputeShader> shader;
    };
    std::span<const Step> steps() const {return steps_;}
    int transients() const {return count_;}
private:
    friend class RenderGraph;
    std::vector<Step> steps_;
    int count_=0;
};
// Build once and share the immutable plan between frames. "scene" is the
// HDR scene after lens and warp effects, before tone mapping and dithering.
class RenderGraph {
public:
    RenderGraph& add(GraphNode node);
    std::shared_ptr<const RenderPlan> compile(std::string_view output) const;
private:
    std::vector<GraphNode> nodes_;
};
} // namespace px
