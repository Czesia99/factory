#pragma once

#include <vma/include/vk_mem_alloc.h>
#include <vulkan/vulkan_raii.hpp>
#include <cstdint>
#include <functional>
#include <vector>

#include "Instance.hpp"
#include "Device.hpp"
#include "Buffer.h"
#include "../Vertex.hpp"


namespace mvel
{
    struct AllocatedImage
    {
        VkImage image = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
        VkSampler sampler = VK_NULL_HANDLE;
        VmaAllocation allocation = VK_NULL_HANDLE;
        VkExtent2D extent{};
        VkFormat format = VK_FORMAT_UNDEFINED;
    };

    class GpuAllocator
    {
        public:
            void init(Device *device, Instance *instance);
            Buffer createBuffer(vk::DeviceSize size, VkBufferUsageFlags  usage, VmaMemoryUsage memoryUsage);
            Buffer createStagingBuffer(vk::DeviceSize size);
            Buffer createStorageBuffer(vk::DeviceSize size);
            Buffer createUniformBuffer(vk::DeviceSize size);
            void destroyBuffer(Buffer& buffer);
            AllocatedImage createDepthImage(uint32_t width, uint32_t height, VkFormat format, VkImageUsageFlags usage, VkSampleCountFlagBits samples);
            // AllocatedImage createImage(Buffer &imgBuffer, uint32_t width, uint32_t height, VkFormat format);
            AllocatedImage createImageTexture(Buffer &imgBuffer, uint32_t width, uint32_t height, uint32_t mipLevels, VkFormat format);
            AllocatedImage createColorAttachment(uint32_t width, uint32_t height, VkFormat format, VkSampleCountFlagBits samples);

            void flushBuffer(const Buffer& buffer, vk::DeviceSize size);
            void destroyImage(AllocatedImage &image);
            void immediateSubmit(std::function<void(vk::raii::CommandBuffer&)> fn);
            void uploadVertex(const std::vector<Vertex> &vertices, Buffer &buffer);
            void uploadIndices(const std::vector<uint32_t> &indices, Buffer &buffer);
            void cleanup();
        private:
            void generateMipmaps(vk::raii::CommandBuffer& cmd, VkImage image, VkFormat imageFormat, uint32_t width, uint32_t height, uint32_t mipLevels);
        private:
            Device *_device = nullptr;
            VmaAllocator allocator = VK_NULL_HANDLE;
            vk::raii::CommandPool transferPool = nullptr;
    };
}
