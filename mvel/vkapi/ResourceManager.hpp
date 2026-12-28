#pragma once

#include "GpuAllocator.hpp"
#include "Device.hpp"
#include "Buffer.h"
#include <mvel/Material.hpp>
#include <mvel/Mesh.hpp>
#include <mvel/Vertex.hpp>
#include <vulkan/vulkan_raii.hpp>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
#include <mvel/MeshItem.hpp>

namespace mvel
{
    class ResourceManager
    {
        public:
            struct EmbeddedTextureSource
            {
                std::string modelPath; // Normalized absolute Assimp model path.
                std::string key;       // Canonical Assimp texture token, e.g. "*0".
            };

            std::vector<Mesh> meshes;

            std::unordered_multimap<std::string, uint32_t> texPathIndex;
            std::unordered_map<uint32_t, AllocatedImage> textures;
            std::unordered_map<uint32_t, EmbeddedTextureSource> embeddedTextureSources;

            std::unordered_map<uint32_t, Material> materials;

            std::unordered_map<std::string, uint32_t> modelPathIndex;
            std::unordered_map<uint32_t, std::vector<MeshItem>> models;

        private:
            GpuAllocator *_allocator;
            Device *_device;
        public:
            static ResourceManager& get();

            ResourceManager() = default;

            void init(GpuAllocator *allocator, Device *device);

            const Mesh &getMesh(uint32_t index);
            uint32_t createMesh(const std::vector<Vertex>&, const std::vector<uint32_t>&);
            uint32_t createTextureImage(std::string path, VkFormat format = VK_FORMAT_R8G8B8A8_SRGB);
            uint32_t createTextureImageFromMemory(const void* buffer, size_t bufferSize, EmbeddedTextureSource source, VkFormat format);

            Buffer createUniformBuffer(vk::DeviceSize size);
            Buffer createStorageBuffer(vk::DeviceSize size);
            void flushBuffer(const Buffer& buffer, vk::DeviceSize size);
            void destroyBuffer(Buffer& buffer);

            uint32_t cloneMaterial(uint32_t materialID);
            void setModelMaterialsPipeline(uint32_t modelID, uint32_t pipelineID);
            void cleanup();
        private:
            std::optional<uint32_t> findTexture(const std::string& path, VkFormat format) const;
            vk::raii::ShaderModule createShaderModule(const std::vector<char>& code) const;
    };
}
