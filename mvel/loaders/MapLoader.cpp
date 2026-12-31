#include <mvel/loaders/MapLoader.hpp>
#include <mvel/MvelEngine.hpp>
#include <mvel/ecs/components/BoxCollider.hpp>
#include <mvel/ecs/components/Name.hpp>
#include <mvel/ecs/components/RenderComponent.hpp>
#include <mvel/loaders/AssimpLoader.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <rapidjson/error/en.h>
#include <rapidjson/istreamwrapper.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace mvel
{
    using rapidjson::Document;
    using rapidjson::Value;
    using Allocator = Document::AllocatorType;

    namespace fs = std::filesystem;

    namespace
    {
        const Value* find(const Value& obj, const char* key)
        {
            const auto it = obj.FindMember(key);
            return it == obj.MemberEnd() ? nullptr : &it->value;
        }

        const Value& member(const Value& obj, const char* key)
        {
            if (const auto* value = find(obj, key))
                return *value;
        }

        std::string readString(const Value& value)
        {
            return {value.GetString(), value.GetStringLength()};
        }

        float readFloat(const Value& value)
        {
            return value.GetFloat();
        }

        int32_t readInt(const Value& value)
        {
            return value.GetInt();
        }

        uint32_t readUint(const Value& value)
        {
            return value.GetUint();
        }

        bool readBool(const Value& value)
        {
            return value.GetBool();
        }

        Value::ConstArray readArray(const Value& value)
        {
            return value.GetArray();
        }

        Value::ConstObject readObject(const Value& value)
        {
            return value.GetObject();
        }

        Value text(const std::string& str, Allocator& alloc)
        {
            return Value(str.data(), static_cast<rapidjson::SizeType>(str.size()), alloc);
        }

        std::string relativeAsset(const fs::path& directory, const std::string& path)
        {
            if (path.empty()) return {};
            const fs::path source(std::u8string(path.begin(), path.end()));
            auto relative = fs::absolute(source).lexically_normal().lexically_relative(directory);
            const auto utf8 = relative.generic_u8string();
            return {utf8.begin(), utf8.end()};
        }

        std::string resolveAsset(const fs::path& directory, const Value& value)
        {
            const auto path = readString(value);
            if (path.empty()) return {};
            const fs::path asset(std::u8string(path.begin(), path.end()));
            const auto utf8 = (directory / asset).lexically_normal().generic_u8string();
            return {utf8.begin(), utf8.end()};
        }
    }

    static void writeVec3(Value& obj, const glm::vec3& v, Allocator& alloc)
    {
        obj.SetObject();
        obj.AddMember("x", v.x, alloc);
        obj.AddMember("y", v.y, alloc);
        obj.AddMember("z", v.z, alloc);
    }

    static void writeTransform(Value& obj, const Transform& t, Allocator& alloc)
    {
        obj.SetObject();
        Value pos, rot, scl;
        writeVec3(pos, t.position, alloc);
        writeVec3(rot, t.rotation, alloc);
        writeVec3(scl, t.scale, alloc);
        obj.AddMember("position", pos, alloc);
        obj.AddMember("rotation", rot, alloc);
        obj.AddMember("scale", scl, alloc);
    }

    static void readVec3(const Value& obj, glm::vec3& v)
    {
        v = {readFloat(member(obj, "x")), readFloat(member(obj, "y")), readFloat(member(obj, "z"))};
    }

    static void readTransform(const Value& obj, Transform& t)
    {
        readVec3(member(obj, "position"), t.position);
        readVec3(member(obj, "rotation"), t.rotation);
        readVec3(member(obj, "scale"), t.scale);
    }

    namespace
    {
        Value vec3(const glm::vec3& vec, Allocator& alloc)
        {
            Value value;
            writeVec3(value, vec, alloc);
            return value;
        }

        Value vec4(const glm::vec4& vec, Allocator& alloc)
        {
            auto value = vec3(glm::vec3(vec), alloc);
            value.AddMember("w", vec.w, alloc);
            return value;
        }

        glm::vec4 readVec4(const Value& obj)
        {
            glm::vec3 xyz;
            readVec3(obj, xyz);
            return {xyz, readFloat(member(obj, "w"))};
        }

        Value writeLight(const DirLight& light, Allocator& alloc)
        {
            Value obj(rapidjson::kObjectType);
            obj.AddMember("direction", vec4(light.direction, alloc), alloc);
            obj.AddMember("color", vec4(light.color, alloc), alloc);
            obj.AddMember("ambient", vec4(light.ambient, alloc), alloc);
            return obj;
        }

        DirLight readDirLight(const Value& obj)
        {
            return {readVec4(member(obj, "direction")), readVec4(member(obj, "color")), readVec4(member(obj, "ambient"))};
        }

        // Value writeLight(const LightComponent& light, Allocator& alloc)
        // {
        //     Value obj(rapidjson::kObjectType);
        //     obj.AddMember("type", static_cast<unsigned>(light.type), alloc);
        //     obj.AddMember("color", vec4(light.color, alloc), alloc);
        //     obj.AddMember("ambient", vec4(light.ambient, alloc), alloc);
        //     obj.AddMember("intensity", light.intensity, alloc);
        //     obj.AddMember("cutOff", light.cutOff, alloc);
        //     obj.AddMember("outerCutOff", light.outerCutOff, alloc);
        //     return obj;
        // }

        // LightComponent readLight(const Value& obj)
        // {
        //     const auto type = readUint(member(obj, "type"));
        //     return {static_cast<LightType>(type), readVec4(member(obj, "color")), readVec4(member(obj, "ambient")),
        //             readFloat(member(obj, "intensity")), readFloat(member(obj, "cutOff")), readFloat(member(obj, "outerCutOff"))};
        // }

        Value writeBoxCollider(const BoxCollider& box, Allocator& alloc)
        {
            Value obj(rapidjson::kObjectType);
            obj.AddMember("center", vec3(box.center, alloc), alloc);
            obj.AddMember("size", vec3(box.size, alloc), alloc);
            // obj.AddMember("halfExtents", vec3(box.halfExtents, alloc), alloc);
            return obj;
        }

        BoxCollider readBoxCollider(const Value& obj)
        {
            BoxCollider box;
            readVec3(member(obj, "center"), box.center);
            readVec3(member(obj, "size"), box.size);
            return box;
        }

        Value writePipeline(std::optional<uint32_t> id, const PipelineManager& pipelines, Allocator& alloc)
        {
            return id ? text(pipelines.getPipeline(*id).name, alloc) : Value();
        }

        std::optional<uint32_t> readPipeline(const Value& value, const PipelineManager& pipelines)
        {
            if (value.IsNull())
                return std::nullopt;
            return pipelines.getPipelineID(readString(value));
        }

        constexpr std::array parameterTypes{
            "float", "int", "uint", "vec2", "vec3", "vec4", "ivec2", "ivec3", "ivec4",
            "uvec2", "uvec3", "uvec4", "mat4"
        };
        static_assert(parameterTypes.size() == std::variant_size_v<MaterialValue>);

        Value writeParameter(const MaterialValue& parameter, Allocator& alloc)
        {
            Value obj(rapidjson::kObjectType);
            obj.AddMember("type", text(parameterTypes.at(parameter.index()), alloc), alloc);

            Value data;

            const auto writeArray = [&](const auto* first, int size) {
                data.SetArray();
                for (int i = 0; i < size; ++i)
                    data.PushBack(first[i], alloc);
            };

            switch (parameter.index())
            {
                case 0: data.SetFloat(std::get<float>(parameter)); break;
                case 1: data.SetInt(std::get<int32_t>(parameter)); break;
                case 2: data.SetUint(std::get<uint32_t>(parameter)); break;
                case 3: writeArray(glm::value_ptr(std::get<glm::vec2>(parameter)), 2); break;
                case 4: writeArray(glm::value_ptr(std::get<glm::vec3>(parameter)), 3); break;
                case 5: writeArray(glm::value_ptr(std::get<glm::vec4>(parameter)), 4); break;
                case 6: writeArray(glm::value_ptr(std::get<glm::ivec2>(parameter)), 2); break;
                case 7: writeArray(glm::value_ptr(std::get<glm::ivec3>(parameter)), 3); break;
                case 8: writeArray(glm::value_ptr(std::get<glm::ivec4>(parameter)), 4); break;
                case 9: writeArray(glm::value_ptr(std::get<glm::uvec2>(parameter)), 2); break;
                case 10: writeArray(glm::value_ptr(std::get<glm::uvec3>(parameter)), 3); break;
                case 11: writeArray(glm::value_ptr(std::get<glm::uvec4>(parameter)), 4); break;
                case 12: writeArray(glm::value_ptr(std::get<glm::mat4>(parameter)), 16); break;
            }
            obj.AddMember("value", data, alloc);
            return obj;
        }

        Value::ConstArray readArray(const Value& data, unsigned size)
        {
            const auto values = readArray(data);
            return values;
        }

        MaterialValue readParameter(const Value& obj)
        {
            const auto type = readString(member(obj, "type"));
            const auto& data = member(obj, "value");
            if (type == "float") return readFloat(data);
            if (type == "int")   return readInt(data);
            if (type == "uint")  return readUint(data);

            if (type == "vec2" || type == "vec3" || type == "vec4" || type == "mat4")
            {
                const auto values = readArray(data, type == "mat4" ? 16 : type.back() - '0');
                float components[16];
                std::transform(values.Begin(), values.End(), components, readFloat);
                if (type == "vec2") return glm::make_vec2(components);
                if (type == "vec3") return glm::make_vec3(components);
                if (type == "vec4") return glm::make_vec4(components);
                return glm::make_mat4(components);
            }

            if (type == "ivec2" || type == "ivec3" || type == "ivec4")
            {
                const auto values = readArray(data, type.back() - '0');
                int32_t components[4];
                std::transform(values.Begin(), values.End(), components, readInt);
                if (type == "ivec2") return glm::make_vec2(components);
                if (type == "ivec3") return glm::make_vec3(components);
                return glm::make_vec4(components);
            }

            if (type == "uvec2" || type == "uvec3" || type == "uvec4")
            {
                const auto values = readArray(data, type.back() - '0');
                uint32_t components[4];
                std::transform(values.Begin(), values.End(), components, readUint);
                if (type == "uvec2") return glm::make_vec2(components);
                if (type == "uvec3") return glm::make_vec3(components);
                return glm::make_vec4(components);
            }
        }

        const std::string& texturePath(const ResourceManager& resources, uint32_t id)
        {
            for (const auto& [path, textureID] : resources.texPathIndex)
                if (id == textureID) return path;
        }

        Value writeMaterial(const Material& material, const VulkanContext& context, const fs::path& directory, Allocator& alloc)
        {
            Value obj(rapidjson::kObjectType);
            obj.AddMember("name", text(material.name, alloc), alloc);
            obj.AddMember("pipeline", writePipeline(material.pipelineID, context.pipelineManager, alloc), alloc);
            Value textures(rapidjson::kObjectType);

            const auto& resources = context.resourceManager;
            for (const auto& [name, id] : material.textureBindings.entries()) {
                Value source(rapidjson::kObjectType);
                const auto format = resources.textures.at(id).format;
                source.AddMember("srgb", format == VK_FORMAT_R8G8B8A8_SRGB, alloc);
                if (const auto it = resources.embeddedTextureSources.find(id); it != resources.embeddedTextureSources.end()) {
                    source.AddMember("model", text(relativeAsset(directory, it->second.modelPath), alloc), alloc);
                    source.AddMember("embedded", text(it->second.key, alloc), alloc);
                } else {
                    source.AddMember("path", text(relativeAsset(directory, texturePath(resources, id)), alloc), alloc);
                }
                textures.AddMember(text(name, alloc), source, alloc);
            }
            obj.AddMember("textures", textures, alloc);

            Value parameters(rapidjson::kObjectType);
            for (const auto& [path, parameter] : material.parameters.entries())
                parameters.AddMember(text(path, alloc), writeParameter(parameter, alloc), alloc);
            obj.AddMember("parameters", parameters, alloc);
            return obj;
        }

        uint32_t readTexture(const Value& obj, ResourceManager& resources, const fs::path& directory)
        {
            const auto format = readBool(member(obj, "srgb")) ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
            if (const auto* embedded = find(obj, "embedded"))
            {
                const auto path = resolveAsset(directory, member(obj, "model"));
                const auto key = readString(*embedded);
                loadAssimpModel(path);
                for (const auto& [id, source] : resources.embeddedTextureSources)
                    if (source.modelPath == path && source.key == key && resources.textures.at(id).format == format)
                        return id;
            }
            return resources.createTextureImage(resolveAsset(directory, member(obj, "path")), format);
        }

        Material readMaterial(const Value& obj, VulkanContext& context, const fs::path& directory)
        {
            Material material;
            material.name = readString(member(obj, "name"));
            material.pipelineID = readPipeline(member(obj, "pipeline"), context.pipelineManager);
            for (const auto& binding : readObject(member(obj, "textures")))
                material.setTexture(readString(binding.name), readTexture(binding.value, context.resourceManager, directory));
            for (const auto& parameter : readObject(member(obj, "parameters")))
            {
                const auto path = readString(parameter.name);
                std::visit([&](const auto& value) { material.parameters.set(path, value); }, readParameter(parameter.value));
            }
            return material;
        }

        bool sameMaterial(const Material& a, const Material& b)
        {
            return a.name == b.name && a.pipelineID == b.pipelineID
                && a.textureBindings.entries() == b.textureBindings.entries()
                && a.parameters.entries() == b.parameters.entries();
        }

        struct MapWriter
        {
            const VulkanContext& context;
            const fs::path& directory;
            Allocator& alloc;
            Value materials{rapidjson::kArrayType};
            std::unordered_map<uint32_t, unsigned> materialIndices;

            Value writeRender(const RenderComponent& render)
            {
                const auto& resources = context.resourceManager;
                Value obj(rapidjson::kObjectType);
                Value model(rapidjson::kObjectType);
                bool found = false;
                for (const auto& [source, id] : resources.modelPathIndex) {
                    if (id != render.modelID) continue;

                    const fs::path path(std::u8string(source.begin(), source.end()));
                    if (path.is_absolute())
                        model.AddMember("path", text(relativeAsset(directory, source), alloc), alloc);
                    else
                        model.AddMember("shape", text(source, alloc), alloc);
                    found = true;
                    break;
                }
                obj.AddMember("model", model, alloc);
                obj.AddMember("pipeline", writePipeline(render.pipelineID, context.pipelineManager, alloc), alloc);

                const auto& meshes = resources.models.at(render.modelID);
                Value slots(rapidjson::kArrayType);
                for (std::size_t slot = 0; slot < meshes.size(); ++slot) {
                    const auto id = render.materialOverrides.resolve(slot, meshes[slot].matID);
                    const auto [it, inserted] = materialIndices.try_emplace(id, materials.Size());
                    if (inserted)
                        materials.PushBack(writeMaterial(resources.materials.at(id), context, directory, alloc), alloc);
                    Value entry(rapidjson::kObjectType);
                    entry.AddMember("material", it->second, alloc);
                    entry.AddMember("override", render.materialOverrides.bySlot.contains(slot), alloc);
                    slots.PushBack(entry, alloc);
                }
                obj.AddMember("materials", slots, alloc);
                return obj;
            }
        };

        struct RenderData
        {
            uint32_t modelID;
            std::optional<uint32_t> pipelineID;
            struct Slot { unsigned material; bool overrideMaterial; };
            std::vector<Slot> slots;
        };

        RenderData readRender(const Value& obj, const VulkanContext& context, const fs::path& directory)
        {
            const auto& model = member(obj, "model");
            RenderData render{};
            if (const auto* name = find(model, "shape"))
            {
                const auto shape = readString(*name);
                render.modelID = context.resourceManager.modelPathIndex.at(shape);
            }
            else
                render.modelID = loadAssimpModel(resolveAsset(directory, member(model, "path")));

            render.pipelineID = readPipeline(member(obj, "pipeline"), context.pipelineManager);
            const auto slots = readArray(member(obj, "materials"));
            render.slots.reserve(slots.Size());
            for (const auto& slot : slots)
                render.slots.push_back({readUint(member(slot, "material")), readBool(member(slot, "override"))});
            return render;
        }

        RenderComponent restoreRender(const RenderData& source, const std::vector<Material>& materials, ResourceManager& resources)
        {
            RenderComponent render{.pipelineID = source.pipelineID, .modelID = source.modelID};
            const auto& meshes = resources.models.at(source.modelID);
            std::unordered_map<unsigned, uint32_t> localMaterials;
            for (std::size_t slot = 0; slot < source.slots.size(); ++slot)
            {
                const auto& binding = source.slots[slot];
                const auto& material = materials.at(binding.material);
                if (!binding.overrideMaterial && sameMaterial(material, resources.materials.at(meshes[slot].matID)))
                    continue;

                // Overrides share a material within the object, not across objects.
                const auto id = static_cast<uint32_t>(resources.materials.size());
                const auto [it, inserted] = localMaterials.try_emplace(binding.material, id);
                if (inserted)
                    resources.materials.emplace(id, material);
                render.materialOverrides.bySlot.emplace(slot, it->second);
            }
            return render;
        }

        struct ObjectData
        {
            std::optional<NameComponent> name;
            std::optional<Transform> transform;
            std::optional<RenderData> render;
            std::optional<BoxCollider> box;
            std::optional<LightComponent> light;
        };

        Value writeSettings(Scene& scene, const VulkanContext& context, const fs::path& directory, Allocator& alloc)
        {
            Value settings(rapidjson::kObjectType);
            settings.AddMember("dirLight", writeLight(scene.getLight(), alloc), alloc);

            const auto& skybox = scene.getSkybox();
            Value sky(rapidjson::kObjectType), faces(rapidjson::kArrayType);

            sky.AddMember("folder", text(relativeAsset(directory, skybox.getFolder()), alloc), alloc);

            for (std::size_t face = 0; face < 6; ++face) {
                const auto id = skybox.getTextureID(face);
                faces.PushBack(id ? text(relativeAsset(directory, texturePath(context.resourceManager, *id)), alloc) : Value(), alloc);
            }

            sky.AddMember("faces", faces, alloc);
            settings.AddMember("skybox", sky, alloc);
            return settings;
        }
    }

    bool saveMapFile(const fs::path& path, Scene& scene)
    {
        fs::path temporary;
        const auto directory = fs::absolute(path).lexically_normal().parent_path();
        auto& engine = MvelEngine::get();
        auto& coordinator = engine.coordinator;

        Document doc(rapidjson::kObjectType);
        auto& alloc = doc.GetAllocator();
        MapWriter writer{engine.vctx, directory, alloc};
        Value objects(rapidjson::kArrayType);

        for (const auto entity : scene.getEntities()) {
            Value obj(rapidjson::kObjectType);
            if (coordinator.HasComponent<NameComponent>(entity))
                obj.AddMember("name", text(coordinator.GetComponent<NameComponent>(entity).name, alloc), alloc);

            if (coordinator.HasComponent<Transform>(entity)) {
                Value transform;
                writeTransform(transform, coordinator.GetComponent<Transform>(entity), alloc);
                obj.AddMember("transform", transform, alloc);
            }

            if (coordinator.HasComponent<RenderComponent>(entity))
                obj.AddMember("render", writer.writeRender(coordinator.GetComponent<RenderComponent>(entity)), alloc);

            if (coordinator.HasComponent<BoxCollider>(entity))
                obj.AddMember("boxCollider", writeBoxCollider(coordinator.GetComponent<BoxCollider>(entity), alloc), alloc);

            // if (coordinator.HasComponent<LightComponent>(entity))
                // obj.AddMember("light", writeLight(coordinator.GetComponent<LightComponent>(entity), alloc), alloc);

            objects.PushBack(obj, alloc);
        }

        doc.AddMember("version", 1u, alloc);
        doc.AddMember("settings", writeSettings(scene, engine.vctx, directory, alloc), alloc);
        doc.AddMember("materials", writer.materials, alloc);
        doc.AddMember("objects", objects, alloc);

        rapidjson::StringBuffer buffer;
        rapidjson::PrettyWriter<rapidjson::StringBuffer> json(buffer);
        if (!doc.Accept(json) || !json.IsComplete())
            return false;
        temporary = path;
        temporary += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        std::ofstream out(temporary, std::ios::binary);
        out.exceptions(std::ios::failbit | std::ios::badbit);

        out.write(buffer.GetString(), static_cast<std::streamsize>(buffer.GetSize()));
        out.put('\n');
        out.close();
        fs::rename(temporary, path);
        return true;
    }

    bool loadMapFile(const fs::path& path, Scene& scene)
    {
        std::ifstream in(path, std::ios::binary);

        rapidjson::IStreamWrapper stream(in);
        Document doc;

        doc.ParseStream<rapidjson::kParseValidateEncodingFlag | rapidjson::kParseFullPrecisionFlag>(stream);

        const auto directory = fs::absolute(path).lexically_normal().parent_path();
        const auto& settings = member(doc, "settings");
        const auto light = readDirLight(member(settings, "dirLight"));
        const auto& sky = member(settings, "skybox");

        auto skyFolder = resolveAsset(directory, member(sky, "folder"));
        const auto skyFaces = readArray(member(sky, "faces"), 6);
        std::array<std::string, 6> facePaths;
        for (rapidjson::SizeType face = 0; face < skyFaces.Size(); ++face)
            if (!skyFaces[face].IsNull())
                facePaths[face] = resolveAsset(directory, skyFaces[face]);

        const auto objects = readArray(member(doc, "objects"));
        const auto materialRecords = readArray(member(doc, "materials"));
        auto& engine = MvelEngine::get();
        auto& context = engine.vctx;
        auto& coordinator = engine.coordinator;


        std::vector<ObjectData> parsedObjects;
        parsedObjects.reserve(objects.Size());
        for (const auto& obj : objects)
        {
            auto& data = parsedObjects.emplace_back();
            if (const auto* value = find(obj, "name"))        data.name = NameComponent{readString(*value)};
            if (const auto* value = find(obj, "transform"))   readTransform(*value, data.transform.emplace());
            if (const auto* value = find(obj, "render"))      data.render = readRender(*value, context, directory);
            if (const auto* value = find(obj, "boxCollider")) data.box = readBoxCollider(*value);
            // if (const auto* value = find(obj, "light"))       data.light = readLight(*value);
        }

        std::vector<Material> materials;
        materials.reserve(materialRecords.Size());
        for (const auto& obj : materialRecords)
            materials.push_back(readMaterial(obj, context, directory));

        const auto oldEntities = scene.getEntities();
        std::vector<Entity> staged;
        staged.reserve(parsedObjects.size());
        auto& resources = context.resourceManager;
        const auto firstNewMaterial = static_cast<uint32_t>(resources.materials.size());
        try {
            for (const auto& obj : parsedObjects)
            {
                const auto entity = scene.createEntity();
                staged.push_back(entity);
                if (obj.name) coordinator.AddComponent(entity, *obj.name);
                if (obj.transform) coordinator.AddComponent(entity, *obj.transform);
                if (obj.box) coordinator.AddComponent(entity, *obj.box);
                if (obj.light) coordinator.AddComponent(entity, *obj.light);
                if (obj.render) coordinator.AddComponent(entity, restoreRender(*obj.render, materials, resources));
            }

            Skybox skybox;
            for (std::size_t face = 0; face < facePaths.size(); ++face)
                if (!facePaths[face].empty()) skybox.setFaceTexture(face, facePaths[face]);
            skybox.setSourceFolder(std::move(skyFolder));

            context.renderer.cleanupRenderObjects();
            scene.getSkybox() = std::move(skybox);
            scene.getLight() = light;
            for (const auto entity : oldEntities) scene.destroyEntity(entity);
        } catch (...) {
            for (const auto entity : staged) scene.destroyEntity(entity);
            for (auto id = static_cast<uint32_t>(resources.materials.size()); id > firstNewMaterial; )
                resources.materials.erase(--id);
            throw;
        }
        return true;
    }
}
