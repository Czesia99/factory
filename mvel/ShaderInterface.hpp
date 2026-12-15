#pragma once

#include <vulkan/vulkan.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace mvel
{
    enum class ShaderScalarType
    {
        Unknown,
        Float,
        Int,
        UInt
    };

    enum class ShaderMatrixLayout
    {
        None,
        RowMajor,
        ColumnMajor
    };

    struct ShaderField
    {
        std::string path;
        uint32_t offset = 0;
        uint32_t size = 0;

        ShaderScalarType scalarType = ShaderScalarType::Unknown;
        uint32_t bitWidth = 0;
        uint32_t vectorSize = 1;

        uint32_t matrixRows = 0;
        uint32_t matrixColumns = 0;
        uint32_t matrixStride = 0;

        ShaderMatrixLayout matrixLayout = ShaderMatrixLayout::None;

        bool operator==(const ShaderField&) const = default;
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
        vk::ShaderStageFlags stages{};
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
        std::vector<ShaderBinding> bindings;
    };
}
