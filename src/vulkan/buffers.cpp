#include "buffers.hpp"
#include <cstring>

namespace px::vk {
Buffer& BufferManager::storage(Role role,VkDeviceSize bytes,bool hostVisible) {
    auto& b=buffers.at(role);
    auto device=host.device;
    bytes=std::max<VkDeviceSize>(bytes,16);
    if(bytes<=b.bytes && bool(b.mapped)==hostVisible) return b;
    const auto& limits=host.properties.limits;
    if(bytes>(role==Controls?limits.maxUniformBufferRange:limits.maxStorageBufferRange))
        throw std::length_error("Vulkan buffer range exceeded");
    release(role);
    VkBufferCreateInfo ci{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
    ci.size=bytes;
    ci.usage=role==Controls?VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT:
        (VK_BUFFER_USAGE_STORAGE_BUFFER_BIT|VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    if(role==Bins) ci.usage|=VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
    VK_TRY(vkCreateBuffer(device,&ci,nullptr,&b.handle));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(device,b.handle,&req);
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(host.gpu,&props);
    VkMemoryPropertyFlags flags=hostVisible ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
                                     : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    uint32_t type=0;
    for (;type<props.memoryTypeCount;++type)
        if ((req.memoryTypeBits&(1u<<type)) && (props.memoryTypes[type].propertyFlags&flags)==flags) break;
    if (type==props.memoryTypeCount) throw std::runtime_error("No suitable Vulkan buffer memory");
    VkMemoryAllocateInfo ai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    ai.allocationSize=req.size; ai.memoryTypeIndex=type;
    VK_TRY(vkAllocateMemory(device,&ai,nullptr,&b.memory));
    VK_TRY(vkBindBufferMemory(device,b.handle,b.memory,0));
    b.bytes=bytes;
    if (hostVisible) VK_TRY(vkMapMemory(device,b.memory,0,bytes,0,&b.mapped));
    return b;
}
Role BufferManager::upload(Role role,const void* src,size_t bytes,FrameStats* stats) {
    if(!bytes) return Empty;
    std::memcpy(storage(role,bytes,true).mapped,src,bytes);
    if(stats) stats->uploadedBytes+=bytes;
    return role;
}
void BufferManager::release(Role role) {
    auto& b=buffers.at(role);
    if(b.mapped) vkUnmapMemory(host.device,b.memory);
    if(b.handle) vkDestroyBuffer(host.device,b.handle,nullptr);
    if(b.memory) vkFreeMemory(host.device,b.memory,nullptr);
    b={};
}
void BufferManager::clear() {
    for(size_t i=0;i<buffers.size();++i) release(Role(i));
}
BufferManager::~BufferManager() {clear();}
uint64_t BufferManager::allocated() const {
    uint64_t total=0;
    for(const auto& b:buffers) total+=b.bytes;
    return total;
}
void BufferManager::bind(Pass pass,Role a,Role b,Role c,Role d,const Buffer* external) const {
    // Updating a previously bound set would change earlier dispatches too.
    Role slots[]={a,b,c,d,Controls};
    VkDescriptorBufferInfo infos[5]{};
    VkWriteDescriptorSet writes[5]{};
    for(uint32_t i=0;i<5;++i) {
        const auto& mem=i==2 && external?*external:buffers.at(slots[i]);
        if(!mem.handle) throw std::logic_error("Unallocated Pixelux render resource");
        infos[i]={mem.handle,0,mem.bytes};
        auto& write=writes[i];
        write.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        write.dstSet=sets[pass]; write.dstBinding=i; write.descriptorCount=1;
        write.descriptorType=i==4?VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER:VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        write.pBufferInfo=&infos[i];
    }
    vkUpdateDescriptorSets(host.device,5,writes,0,nullptr);
    VkPipelineBindPoint point=pass==DisplayPass?VK_PIPELINE_BIND_POINT_GRAPHICS:VK_PIPELINE_BIND_POINT_COMPUTE;
    vkCmdBindDescriptorSets(host.cmd,point,pipelines.layout,0,1,&sets[pass],0,nullptr);
}
} // namespace px::vk
