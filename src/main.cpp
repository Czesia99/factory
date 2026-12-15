#include <iostream>
#include <exception>
#include <cstdlib>

#include <mvel/MvelEngine.hpp>
#include "TestScene.hpp"
#include "Clouds.hpp"

#include <mvel/Material.hpp>
#include <mvel/MaterialPacking.hpp>
#include <cstring>

using namespace mvel;

int main() {
    {
        mvel::ShaderInterface shader;

        mvel::ShaderBinding block;
        block.name = "params";
        block.set = 1;
        block.binding = 0;
        block.type = vk::DescriptorType::eUniformBuffer;
        block.count = 1;
        block.blockSize = 16;

        block.fields.push_back({
            .path = "params.density",
            .offset = 0,
            .size = 4,
            .scalarType = mvel::ShaderScalarType::Float,
            .bitWidth = 32
        });

        shader.bindings.push_back(std::move(block));

        mvel::Material material;

        material.set(shader, "params.density", 0.5f);

        auto expectRejected = [](auto operation)
        {
            try
            {
                operation();
            }
            catch (const std::invalid_argument&)
            {
                return;
            }

            throw std::runtime_error(
                "Expected parameter validation to reject the operation");
        };

        // Mauvais type : uint au lieu de float.
        expectRejected([&]
        {
            material.set(shader, "params.density", uint32_t{32});
        });

        // Mauvaise forme : vec3 au lieu de scalaire.
        expectRejected([&]
        {
            material.set(shader, "params.density", glm::vec3(1.0f));
        });

        // Champ inconnu.
        expectRejected([&]
        {
            material.set(shader, "params.missing", 0.8f);
        });

        if (material.getParameterRevision() != 1)
        {
            throw std::runtime_error(
                "Rejected operations modified the material revision");
        }

        const auto* value = material.findParameter("params.density");
        const auto* density =
            value ? std::get_if<float>(value) : nullptr;

        if (density == nullptr || *density != 0.5f)
        {
            throw std::runtime_error(
                "Rejected operations modified the stored value");
        }

        std::cout << "Material parameter validation passed\n";
    }
    {
        mvel::ShaderBinding block;
        block.name = "params";
        block.set = 1;
        block.binding = 0;
        block.type = vk::DescriptorType::eUniformBuffer;
        block.count = 1;
        block.blockSize = 32;

        // Ordre volontairement différent de l'ordre des offsets.
        block.fields.push_back({
            .path = "params.density",
            .offset = 12,
            .size = 4,
            .scalarType = mvel::ShaderScalarType::Float,
            .bitWidth = 32
        });

        block.fields.push_back({
            .path = "params.color",
            .offset = 0,
            .size = 12,
            .scalarType = mvel::ShaderScalarType::Float,
            .bitWidth = 32,
            .vectorSize = 3
        });

        block.fields.push_back({
            .path = "params.unset",
            .offset = 16,
            .size = 4,
            .scalarType = mvel::ShaderScalarType::Float,
            .bitWidth = 32
        });

        mvel::ShaderInterface shader;
        shader.bindings.push_back(block);

        mvel::Material material;
        material.set(shader, "params.density", 0.5f);
        material.set(shader, "params.color", glm::vec3(1.0f, 2.0f, 3.0f));

        const auto bytes =
            mvel::packMaterialBlock(shader.bindings.front(), material);

        if (bytes.size() != 32)
        {
            throw std::runtime_error("Unexpected packed block size");
        }

        auto readFloat = [&](size_t offset)
        {
            float value = 0.0f;
            std::memcpy(&value, bytes.data() + offset, sizeof(value));
            return value;
        };

        if (readFloat(0) != 1.0f
            || readFloat(4) != 2.0f
            || readFloat(8) != 3.0f
            || readFloat(12) != 0.5f)
        {
            throw std::runtime_error("Incorrect packed field values");
        }

        for (size_t i = 16; i < bytes.size(); ++i)
        {
            if (bytes[i] != std::byte{0})
            {
                throw std::runtime_error(
                    "Unset fields or padding were not zeroed");
            }
        }

        std::cout << "Material scalar/vector packing passed\n";
    }


    MvelEngine &app = MvelEngine::get();

    app.addScene("testscene", new factory::TestScene());
    app.addScene("clouds", new factory::Clouds());
    app.drawScene("clouds");

    try {
        app.run();
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
