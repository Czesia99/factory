#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace mvel
{
    class MaterialTextures
    {
        public:
            void setTexture(const std::string& name, uint32_t textureID)
            {
                if (name.empty())
                {
                    throw std::invalid_argument(
                        "Material texture name cannot be empty");
                }

                auto [it, inserted] = textures.try_emplace(name, textureID);

                if (inserted)
                {
                    ++revision;
                }
                else if (it->second != textureID)
                {
                    it->second = textureID;
                    ++revision;
                }
            }

            uint32_t getTexture(const std::string& name) const
            {
                const auto it = textures.find(name);

                if (it == textures.end())
                {
                    throw std::runtime_error(
                        "Missing material texture: " + name);
                }

                return it->second;
            }

            uint64_t getRevision() const
            {
                return revision;
            }

        private:
            std::unordered_map<std::string, uint32_t> textures;
            uint64_t revision = 0;
        };
}
