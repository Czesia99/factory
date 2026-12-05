#pragma once

#include "Material.hpp"
#include <mvel/ecs/components/RenderComponent.hpp>
#include <string>
#include <mvel/Vertex.hpp>

namespace mvel
{
   uint32_t loadAssimpModel(const std::string &path);
   uint32_t loadShapeModel(const Shape &shape);
}
