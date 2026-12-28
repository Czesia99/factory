#pragma once

#include <string>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace mvel
{
    class Skybox
    {
        public:
            bool isLoaded() const { return loaded; }
            uint32_t getMeshID() const { return skyboxMeshID.value_or(0); }
            const std::string& getFolder() const { return skyboxFolder; }

            std::optional<uint32_t> getTextureID(std::size_t face) const
            {
                return face < skyboxTextureIDs.size() ? skyboxTextureIDs[face] : std::nullopt;
            }

            const std::array<uint32_t, 6>& getMaterialIDs() const
            {
                return skyboxMaterialIDs;
            }

        private:
            std::string skyboxFolder;
            std::optional<uint32_t> skyboxMeshID;
            std::array<uint32_t, 6> skyboxMaterialIDs {};
            std::array<std::optional<uint32_t>, 6> skyboxTextureIDs {};
            static constexpr std::array<const char*, 6> faceFiles{"px.png", "nx.png", "py.png", "ny.png", "pz.png", "nz.png"};
            bool loaded = false;
            void ensureMesh();
        public:
            void setSkybox(const std::string &path);
            void setFaceTexture(std::size_t face, const std::string &path);
            void setSourceFolder(std::string path) { skyboxFolder = std::move(path); }
    };
}
