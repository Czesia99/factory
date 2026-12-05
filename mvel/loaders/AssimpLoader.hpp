#pragma once

#include <mvel/Material.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <string>

namespace mvel
{
   uint32_t loadAssimpModel(const std::string &path);
}
