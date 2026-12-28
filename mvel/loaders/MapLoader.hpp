#pragma once

#include <rapidjson/document.h>

#include <filesystem>
#include <glm/glm.hpp>
#include <string>

#include <mvel/ecs/components/Transform.hpp>

namespace mvel
{
    class Scene;

    bool saveMapFile(const std::filesystem::path& path, Scene& scene);
    bool loadMapFile(const std::filesystem::path& path, Scene& scene);
}
