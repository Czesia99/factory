#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace mvel
{
    struct MaterialOverrides
    {
        std::unordered_map<std::size_t, uint32_t> bySlot;

        uint32_t resolve(std::size_t slot, uint32_t originalID) const
        {
            const auto it = bySlot.find(slot);
            return it != bySlot.end() ? it->second : originalID;
        }
    };
}
