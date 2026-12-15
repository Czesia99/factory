#pragma once

#include <mvel/MaterialParameters.hpp>
#include <mvel/ShaderInterface.hpp>

#include <stdexcept>
#include <string>
#include <type_traits>

namespace mvel
{
    inline const ShaderField& requireMaterialField(const ShaderInterface& shader, const std::string& path)
    {
        const ShaderField* result = nullptr;

        for (const auto& binding : shader.bindings)
        {
            if (binding.set != 1 || binding.type != vk::DescriptorType::eUniformBuffer || binding.count != 1)
            {
                continue;
            }

            for (const auto& field : binding.fields)
            {
                if (field.path != path)
                {
                    continue;
                }

                if (result != nullptr)
                {
                    throw std::invalid_argument("Ambiguous material parameter: " + path);
                }
                result = &field;
            }
        }

        if (result == nullptr)
        {
            throw std::invalid_argument("Unknown material parameter: " + path);
        }
        return *result;
    }

    inline bool materialValueMatches(const ShaderField& field, const MaterialValue& value)
    {
        if (field.bitWidth != 32)
        {
            return false;
        }

        return std::visit([&](const auto& typedValue) -> bool
            {
                using T = std::decay_t<decltype(typedValue)>;

                if constexpr (std::is_same_v<T, glm::mat4>)
                {
                    return field.scalarType == ShaderScalarType::Float
                        && field.matrixRows == 4
                        && field.matrixColumns == 4;
                }
                else
                {
                    if (field.matrixRows != 0 || field.matrixColumns != 0)
                    {
                        return false;
                    }

                    ShaderScalarType scalarType = ShaderScalarType::Unknown;
                    uint32_t components = 1;

                    if constexpr (std::is_same_v<T, float>)
                    {
                        scalarType = ShaderScalarType::Float;
                    }
                    else if constexpr (std::is_same_v<T, int32_t>)
                    {
                        scalarType = ShaderScalarType::Int;
                    }
                    else if constexpr (std::is_same_v<T, uint32_t>)
                    {
                        scalarType = ShaderScalarType::UInt;
                    }
                    else
                    {
                        using Scalar = typename T::value_type;

                        if constexpr (std::is_same_v<Scalar, float>)
                        {
                            scalarType = ShaderScalarType::Float;
                        }
                        else if constexpr (std::is_same_v<Scalar, int32_t>)
                        {
                            scalarType = ShaderScalarType::Int;
                        }
                        else if constexpr (std::is_same_v<Scalar, uint32_t>)
                        {
                            scalarType = ShaderScalarType::UInt;
                        }

                        components = static_cast<uint32_t>(T::length());
                    }

                    return scalarType != ShaderScalarType::Unknown && field.scalarType == scalarType && field.vectorSize == components;
                }
            },
            value);
    }

    inline void validateMaterialParameter(const ShaderInterface& shader, const std::string& path, const MaterialValue& value)
    {
        const auto& field = requireMaterialField(shader, path);

        if (!materialValueMatches(field, value))
        {
            throw std::invalid_argument("Material parameter type mismatch: " + path);
        }
    }
}
