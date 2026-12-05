#pragma once

#include <mvel/Material.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <mvel/shapes/shape.hpp>
#include <string>

namespace mvel
{
   uint32_t loadShapeModel(const Shape &shape);
}
