#pragma once

#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace mvel
{
    struct ShaderField
    {
        std::string path;
        uint32_t offset = 0;
        uint32_t size = 0;
    };

    struct ShaderBinding
    {
        std::string name;
        uint32_t set = 0;
        uint32_t binding = 0;

        vk::DescriptorType type = vk::DescriptorType::eUniformBuffer;
        uint32_t count = 0;

        uint32_t blockSize = 0;
        std::vector<ShaderField> fields;
    };

    struct ShaderEntryPoint
    {
        std::string name;
        vk::ShaderStageFlagBits stage = vk::ShaderStageFlagBits::eVertex;
        std::vector<ShaderBinding> bindings;
    };

    struct ShaderInterface
    {
        std::vector<ShaderEntryPoint> entryPoints;
    };
}
