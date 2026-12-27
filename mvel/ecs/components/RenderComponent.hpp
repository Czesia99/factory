#pragma once

#include <cstdint>
#include <optional>
#include <mvel/MaterialOverrides.hpp>

namespace mvel
{
    struct RenderComponent
    {
        std::optional<uint32_t> pipelineID;
        uint32_t modelID;
        MaterialOverrides materialOverrides;

        void setModel(uint32_t newModelID)
        {
            if (modelID != newModelID)
            {
                modelID = newModelID;
                materialOverrides.bySlot.clear();
            }
        }
    };
}
