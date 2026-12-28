#include <mvel/vkapi/ResourceManager.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/MvelEngine.hpp>

#include <stb_image.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

namespace mvel
{
    void ResourceManager::init(GpuAllocator *allocator, Device *device)
    {
        _allocator = allocator;
        _device = device;
        status("RESOURCE MANAGER", "resource manager created");
    }

    ResourceManager& ResourceManager::get()
    {
        return MvelEngine::get().vctx.resourceManager;
    }

    const Mesh& ResourceManager::getMesh(uint32_t index)
    {
        return meshes[index];
    }

    uint32_t ResourceManager::createMesh(const std::vector<Vertex> &vertices, const std::vector<uint32_t> &indices)
    {
        Mesh mesh;

        _allocator->uploadVertex(vertices, mesh.vertexBuffer);
        _allocator->uploadIndices(indices, mesh.indexBuffer);

        mesh.indexCount = static_cast<uint32_t>(indices.size());
        uint32_t id = static_cast<uint32_t>(meshes.size());
        meshes.emplace_back(std::move(mesh));

        return id;
    }

    std::optional<uint32_t> ResourceManager::findTexture(const std::string& path, VkFormat format) const
    {
        const auto [first, last] = texPathIndex.equal_range(path);
        for (auto it = first; it != last; ++it)
        {
            const auto texture = textures.find(it->second);
            if (texture != textures.end() && texture->second.format == format)
                return it->second;
        }
        return std::nullopt;
    }

    uint32_t ResourceManager::createTextureImage(std::string path, VkFormat format)
    {
        std::error_code error;
        const std::filesystem::path texturePath{std::u8string(path.begin(), path.end())};
        const auto canonical = std::filesystem::canonical(texturePath, error);
        if (!error)
        {
            const auto utf8 = canonical.generic_u8string();
            path.assign(utf8.begin(), utf8.end());
        }
        if (const auto id = findTexture(path, format))
            return *id;

        int width, height, channels, mipLevels;
        stbi_uc *pixels = stbi_load(path.c_str(), &width, &height, &channels, STBI_rgb_alpha);

        if (!pixels) {
            throw std::runtime_error("failed to load texture image!");
        }

        vk::DeviceSize imageSize = width * height * 4;
        mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(width, height)))) + 1;

        Buffer imgBuffer = _allocator->createStagingBuffer(imageSize);
        memcpy(imgBuffer.mapped, pixels, imageSize);
        stbi_image_free(pixels);

        auto texture = _allocator->createImageTexture(imgBuffer, width, height, mipLevels, format);

        _allocator->destroyBuffer(imgBuffer);
        uint32_t id = static_cast<uint32_t>(textures.size());
        textures[id] = std::move(texture);
        texPathIndex.emplace(path, id);
        return id;
    }

    uint32_t ResourceManager::createTextureImageFromMemory(const void* buffer, size_t bufferSize, EmbeddedTextureSource source, VkFormat format)
    {
        for (const auto& [id, cachedSource] : embeddedTextureSources)
        {
            if (cachedSource.modelPath != source.modelPath || cachedSource.key != source.key)
                continue;

            const auto texture = textures.find(id);
            if (texture != textures.end() && texture->second.format == format)
                return id;
        }

        int width, height, channels, mipLevels;

        stbi_uc* pixels = stbi_load_from_memory(
            reinterpret_cast<const stbi_uc*>(buffer),
            static_cast<int>(bufferSize),
            &width,
            &height,
            &channels,
            STBI_rgb_alpha
        );

        if (!pixels) {
            throw std::runtime_error("failed to load texture image!");
        }

        vk::DeviceSize imageSize = width * height * 4;
        mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(width, height)))) + 1;

        Buffer imgBuffer = _allocator->createStagingBuffer(imageSize);
        memcpy(imgBuffer.mapped, pixels, imageSize);
        stbi_image_free(pixels);

        auto texture = _allocator->createImageTexture(imgBuffer, width, height, mipLevels, format);

        _allocator->destroyBuffer(imgBuffer);
        uint32_t id = static_cast<uint32_t>(textures.size());
        textures[id] = std::move(texture);
        embeddedTextureSources.emplace(id, std::move(source));
        return id;
    }

    vk::raii::ShaderModule ResourceManager::createShaderModule(const std::vector<char>& code) const
    {
        vk::ShaderModuleCreateInfo createInfo{ .codeSize = code.size() * sizeof(char), .pCode = reinterpret_cast<const uint32_t*>(code.data()) };
        vk::raii::ShaderModule shaderModule{ _device->logicalDevice, createInfo };
        return shaderModule;
    }

    Buffer ResourceManager::createUniformBuffer(vk::DeviceSize size)
    {
        return _allocator->createUniformBuffer(size);
    }

    Buffer ResourceManager::createStorageBuffer(vk::DeviceSize size)
    {
        return _allocator->createStorageBuffer(size);
    }

    void ResourceManager::flushBuffer(const Buffer& buffer, vk::DeviceSize size)
    {
        _allocator->flushBuffer(buffer, size);
    }

    void ResourceManager::destroyBuffer(Buffer& buffer)
    {
        _allocator->destroyBuffer(buffer);
    }

    uint32_t ResourceManager::cloneMaterial(uint32_t materialID)
    {
        const auto id = static_cast<uint32_t>(materials.size());
        if (!materials.try_emplace(id, materials.at(materialID)).second)
            throw std::runtime_error("Failed to allocate a unique material ID");
        return id;
    }

    void ResourceManager::setModelMaterialsPipeline(uint32_t modelID, uint32_t pipelineID)
    {
        const auto& meshes = models.at(modelID);

        for (const auto& mesh : meshes)
        {
            materials.at(mesh.matID).pipelineID = pipelineID;
        }
    }

    void ResourceManager::cleanup()
    {
        for (auto& mesh : meshes)
        {
            destroyBuffer(mesh.vertexBuffer);
            destroyBuffer(mesh.indexBuffer);
        }
        meshes.clear();

        for (auto &texture : textures)
        {
            _allocator->destroyImage(texture.second);
        }
        textures.clear();
        texPathIndex.clear();
        embeddedTextureSources.clear();
    }
}
