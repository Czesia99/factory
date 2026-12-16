#pragma once

#include <cstdint>
#include <string>
#include <optional>

#include <mvel/MaterialTextures.hpp>
#include <mvel/MaterialParameters.hpp>
#include <mvel/MaterialValidation.hpp>

namespace mvel
{
    struct Material
    {
        std::string name;
        std::optional<uint32_t> pipelineID;

        MaterialTextures textureBindings;
        MaterialParameters parameters;

        void setTexture(const std::string& resourceName, uint32_t textureID)
        {
            textureBindings.setTexture(resourceName, textureID);
        }

        uint32_t getTexture(const std::string& resourceName) const
        {
            return textureBindings.getTexture(resourceName);
        }

        std::optional<uint32_t> findTexture(const std::string& resourceName) const
        {
            return textureBindings.findTexture(resourceName);
        }

        uint64_t getTextureRevision() const
        {
            return textureBindings.getRevision();
        }

        template<typename T>
        void set(const ShaderInterface& shader, const std::string& path, const T& value)
        {
            const MaterialValue parameter(std::in_place_type<T>, value);
            validateMaterialParameter(shader, path, parameter);
            parameters.set(path, value);
        }

        const MaterialValue* findParameter(const std::string& path) const
        {
            return parameters.find(path);
        }

        uint64_t getParameterRevision() const
        {
            return parameters.getRevision();
        }
    };
}
