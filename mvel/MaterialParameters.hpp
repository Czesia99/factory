#pragma once

#include <glm/glm.hpp>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>

namespace mvel
{
    using MaterialValue = std::variant<
        float,
        int32_t,
        uint32_t,

        glm::vec2,
        glm::vec3,
        glm::vec4,

        glm::ivec2,
        glm::ivec3,
        glm::ivec4,

        glm::uvec2,
        glm::uvec3,
        glm::uvec4,

        glm::mat4
    >;

    class MaterialParameters
    {
    public:
        const auto& entries() const { return values; }

        template<typename T>
        void set(const std::string& path, const T& value)
        {
            if (path.empty())
            {
                throw std::invalid_argument("Material parameter path cannot be empty");
            }

            MaterialValue parameter(std::in_place_type<T>, value);

            auto [it, inserted] = values.try_emplace(path, std::move(parameter));

            if (inserted)
            {
                ++revision;
            } else if (it->second != parameter)
            {
                it->second = std::move(parameter);
                ++revision;
            }
        }

        const MaterialValue* find(const std::string& path) const
        {
            const auto it = values.find(path);

            if (it == values.end())
            {
                return nullptr;
            }

            return &it->second;
        }

        uint64_t getRevision() const
        {
            return revision;
        }

    private:
        std::unordered_map<std::string, MaterialValue> values;
        uint64_t revision = 0;
    };
}
