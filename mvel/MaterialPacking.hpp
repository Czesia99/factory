#pragma once

#include <mvel/Material.hpp>
#include <mvel/MaterialValidation.hpp>
#include <mvel/ShaderInterface.hpp>

#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace mvel
{
    namespace detail
    {
        template<typename T>
        void writeMaterialScalar(std::vector<std::byte>& bytes, size_t offset, const T& value)
        {
            static_assert(std::is_same_v<T, float> || std::is_same_v<T, int32_t> || std::is_same_v<T, uint32_t>);

            static_assert(sizeof(T) == 4);

            if (offset > bytes.size() || sizeof(T) > bytes.size() - offset)
            {
                throw std::invalid_argument("Material scalar write exceeds block size");
            }

            std::memcpy(bytes.data() + offset, &value, sizeof(T));
        }
    }

    inline std::vector<std::byte> packMaterialBlock(const ShaderBinding& block, const Material& material)
    {
        if (block.set != 1 || block.type != vk::DescriptorType::eUniformBuffer || block.count != 1 || block.blockSize == 0)
        {
            throw std::invalid_argument("Expected an individual material UBO");
        }

        std::vector<std::byte> bytes(block.blockSize, std::byte{0});

        for (const auto& field : block.fields)
        {
            if (field.matrixRows != 0 || field.matrixColumns != 0)
            {
                throw std::invalid_argument("Matrix packing is not implemented yet: " + field.path);
            }

            if (field.bitWidth != 32 || field.vectorSize < 1 || field.vectorSize > 4)
            {
                throw std::invalid_argument("Unsupported field shape: " + field.path);
            }

            const size_t offset = field.offset;
            const size_t payloadSize = static_cast<size_t>(field.vectorSize) * 4;

            if (offset > bytes.size() || field.size > bytes.size() - offset || payloadSize > field.size)
            {
                throw std::invalid_argument("Invalid field range: " + field.path);
            }

            const auto* value = material.findParameter(field.path);

            if (value == nullptr)
            {
                continue;
            }

            if (!materialValueMatches(field, *value))
            {
                throw std::invalid_argument("Material parameter type mismatch during packing: " + field.path);
            }

            std::visit([&](const auto& typedValue)
                {
                    using T = std::decay_t<decltype(typedValue)>;

                    if constexpr (std::is_same_v<T, glm::mat4>)
                    {
                        throw std::invalid_argument("Matrix packing is not implemented yet");
                    }
                    else if constexpr (std::is_arithmetic_v<T>)
                    {
                        detail::writeMaterialScalar(bytes, offset, typedValue);
                    }
                    else
                    {
                        for (glm::length_t i = 0; i < T::length(); ++i)
                        {
                            const auto component = typedValue[i];

                            detail::writeMaterialScalar(
                                bytes,
                                offset + static_cast<size_t>(i) * 4,
                                component);
                        }
                    }
                },
                *value);
        }

        return bytes;
    }
}
