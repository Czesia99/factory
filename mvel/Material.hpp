#pragma once

#include <cstdint>
#include <string>
#include <mvel/MaterialTextures.hpp>

namespace mvel
{
    struct Material
    {
        std::string name;
        MaterialTextures textureBindings;

        void setTexture(const std::string& resourceName, uint32_t textureID)
        {
            textureBindings.setTexture(resourceName, textureID);
        }

        uint32_t getTexture(const std::string& resourceName) const
        {
            return textureBindings.getTexture(resourceName);
        }

        uint64_t getTextureRevision() const
        {
            return textureBindings.getRevision();
        }
    };
}
