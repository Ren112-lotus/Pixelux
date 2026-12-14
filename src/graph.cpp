#include <pixelux/graph.hpp>
#include <fstream>
#include <functional>
#include <map>
#include <stdexcept>

namespace px {
ComputeShader::ComputeShader(std::vector<uint32_t> words):words_(std::move(words)) {
    if(words_.size()<5 || words_[0]!=0x07230203 || words_[4]!=0) throw std::invalid_argument("Invalid SPIR-V header");
    // Check common authoring mistakes before asking the device to create
    // a pipeline. This is not a substitute for validation of arbitrary code.
    uint32_t entry=0;
    bool group=false;
    for(size_t i=5;i<words_.size();) {
        auto n=words_[i]>>16,op=words_[i]&0xffff;
        if(n==0 || n>words_.size()-i) throw std::invalid_argument("Truncated SPIR-V instruction");
        if(op==15 && n>=5 && words_[i+1]==5 && words_[i+3]==0x6e69616d && words_[i+4]==0)
            entry=words_[i+2]; // OpEntryPoint GLCompute "main"
        if(op==16 && n==6 && words_[i+1]==entry && words_[i+2]==17)
            group=words_[i+3]==8 && words_[i+4]==8 && words_[i+5]==1;
        if(op==71 && n>=4 && ((words_[i+2]==33 && words_[i+3]>3) || (words_[i+2]==34 && words_[i+3]!=0)))
            throw std::invalid_argument("Use descriptor set 0, bindings 0 through 3");
        i+=n;
    }
    if(!entry || !group) throw std::invalid_argument("Expected a compute main with local_size 8x8x1");
}
std::shared_ptr<const ComputeShader> ComputeShader::load(const std::filesystem::path& file) {
    std::ifstream in(file,std::ios::binary|std::ios::ate);
    if(!in) throw std::runtime_error("Cannot open compute shader");
    std::streamoff length=in.tellg();
    if(length<20 || length>16*1024*1024 || length%4) throw std::invalid_argument("Invalid shader size");
    std::vector<uint32_t> words(size_t(length)/4);
    in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(words.data()),length)) throw std::runtime_error("Cannot read shader");
    return std::make_shared<const ComputeShader>(std::move(words));
}
RenderGraph& RenderGraph::add(GraphNode n) {
    if(n.name.empty() || n.name=="scene") throw std::invalid_argument("Reserved graph name");
    if((n.operation==Post::Custom)!=bool(n.shader)) throw std::invalid_argument("Invalid shader for graph node");
    for(auto x:n.parameters) if(!std::isfinite(x)) throw std::invalid_argument("Non-finite graph constant");
    for(auto& existing:nodes_) if(existing.name==n.name) throw std::invalid_argument("Duplicate graph node");
    nodes_.push_back(std::move(n));
    return *this;
}
std::shared_ptr<const RenderPlan> RenderGraph::compile(std::string_view output) const {
    std::map<std::string_view,const GraphNode*> byName;
    for(auto& n:nodes_) byName.emplace(n.name,&n);
    std::vector<const GraphNode*> sorted;
    std::map<std::string_view,int> marks;
    std::function<void(std::string_view)> visit=[&](std::string_view id) {
        if(id=="scene") return;
        if(!byName.contains(id)) throw std::invalid_argument("Missing graph input: "+std::string(id));
        int& state=marks[id];
        if(state==2) return;
        if(state==1) throw std::invalid_argument("Render graph cycle");
        if(marks.size()>RenderPlan::capacity) throw std::length_error("Maximum 16 active graph nodes");
        state=1;
        auto& n=*byName.at(id);
        visit(n.input);visit(n.second);
        state=2;
        sorted.push_back(&n);
    };
    visit(output);
    auto plan=std::make_shared<RenderPlan>();
    std::map<std::string_view,int> references,slots{{"scene",-1}};
    for(auto* n:sorted) {++references[n->input];++references[n->second];}
    std::vector<int> recycled;
    for(auto* n:sorted) {
        int dest;
        if(recycled.empty()) dest=plan->count_++;
        else {dest=recycled.back();recycled.pop_back();}
        plan->steps_.push_back({n->name,n->operation,slots.at(n->input),slots.at(n->second),
                                dest,n->parameters,n->shader});
        slots[n->name]=dest;
        for(auto* src:{&n->input,&n->second}) {
            if(--references.at(*src)==0 && *src!="scene") recycled.push_back(slots.at(*src));
        }
    }
    return plan;
}
} // namespace px
