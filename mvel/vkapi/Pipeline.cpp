#include <mvel/vkapi/Pipeline.hpp>
#include <mvel/Vertex.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/MvelEngine.hpp>
#include <array>
#include <utility>
#include <vector>
#include <spirv_reflect.h>
#include <iostream>
#include <stdexcept>
#include <map>

#include <mvel/ShaderInterface.hpp>
#include <mvel/MaterialTextures.hpp>

namespace
{
    std::vector<mvel::ShaderBinding> mergeShaderBindings(const std::vector<mvel::ShaderEntryPoint>& entryPoints)
    {
        using BindingKey = std::pair<uint32_t, uint32_t>;

        std::map<BindingKey, mvel::ShaderBinding> merged;

        for (const auto& entry : entryPoints)
        {
            for (const auto& binding : entry.bindings)
            {
                const BindingKey key{binding.set, binding.binding};

                auto [it, inserted] = merged.try_emplace(key, binding);
                auto& destination = it->second;

                if (!inserted)
                {
                    const bool compatible =
                        destination.type == binding.type
                        && destination.count == binding.count
                        && destination.blockSize == binding.blockSize
                        && destination.name == binding.name
                        && destination.fields == binding.fields;

                    if (!compatible)
                    {
                        throw std::runtime_error(
                            "Incompatible shader binding: set="
                            + std::to_string(binding.set)
                            + " binding="
                            + std::to_string(binding.binding)
                            + " entryPoint="
                            + entry.name);
                    }
                }

                destination.stages |= entry.stage;
            }
        }

        std::vector<mvel::ShaderBinding> result;
        result.reserve(merged.size());

        for (auto& [key, binding] : merged)
        {
            result.push_back(std::move(binding));
        }

        return result;
    }

    mvel::ShaderField reflectField(const SpvReflectBlockVariable& member, const std::string& path)
    {
        if (member.type_description == nullptr)
        {
            throw std::runtime_error("Missing field type: " + path);
        }

        mvel::ShaderField field;
        field.path = path;
        field.offset = member.absolute_offset;
        field.size = member.size;
        field.bitWidth = member.numeric.scalar.width;

        const auto flags = member.type_description->type_flags;

        if (flags & SPV_REFLECT_TYPE_FLAG_FLOAT)
        {
            field.scalarType = mvel::ShaderScalarType::Float;
        }
        else if (flags & SPV_REFLECT_TYPE_FLAG_INT)
        {
            field.scalarType = member.numeric.scalar.signedness ? mvel::ShaderScalarType::Int : mvel::ShaderScalarType::UInt;
        }
        else
        {
            throw std::runtime_error("Unsupported field scalar type: " + path);
        }

        if (field.bitWidth != 32)
        {
            throw std::runtime_error("Only 32-bit field components are supported: " + path);
        }

        if (flags & SPV_REFLECT_TYPE_FLAG_MATRIX)
        {
            field.matrixRows = member.numeric.matrix.row_count;
            field.matrixColumns = member.numeric.matrix.column_count;
            field.matrixStride = member.numeric.matrix.stride;

            const bool rowMajor = (member.decoration_flags & SPV_REFLECT_DECORATION_ROW_MAJOR) != 0;

            const bool columnMajor = (member.decoration_flags & SPV_REFLECT_DECORATION_COLUMN_MAJOR) != 0;

            if (rowMajor == columnMajor || field.matrixStride == 0)
            {
                throw std::runtime_error("Missing or inconsistent matrix layout: " + path);
            }

            field.matrixLayout = rowMajor ? mvel::ShaderMatrixLayout::RowMajor : mvel::ShaderMatrixLayout::ColumnMajor;
        }
        else if (flags & SPV_REFLECT_TYPE_FLAG_VECTOR)
        {
            field.vectorSize = member.numeric.vector.component_count;
        }

        return field;
    }

    void collectBlockFields(const SpvReflectBlockVariable& block, const std::string& parentPath, std::vector<mvel::ShaderField>& fields)
    {
        for (uint32_t i = 0; i < block.member_count; ++i)
        {
            const auto& member = block.members[i];
            if (member.array.dims_count != 0)
            {
                throw std::runtime_error("UBO arrays are not supported yet: " + parentPath);
            }
            if (member.name == nullptr || member.name[0] == '\0')
            {
                throw std::runtime_error("Missing UBO member name: " + parentPath);
            }
            const std::string path = parentPath + "." + member.name;
            if (member.member_count != 0)
            {
                collectBlockFields(member, path, fields);
            } else {
                fields.push_back(reflectField(member, path));
            }
        }
    }

    mvel::ShaderInterface reflectShader(const std::vector<char>& code)
    {
        spv_reflect::ShaderModule module(code.size(), code.data());

        auto check = [](SpvReflectResult result)
        {
            if (result != SPV_REFLECT_RESULT_SUCCESS)
            {
                throw std::runtime_error("SPIRV-Reflect error: " + std::to_string(static_cast<int>(result)));
            }
        };

        check(module.GetResult());
        mvel::ShaderInterface result;
        const auto& info = module.GetShaderModule();

        for (uint32_t i = 0; i < info.entry_point_count; ++i)
        {
            const auto& entry = info.entry_points[i];

            mvel::ShaderEntryPoint outputEntry;
            outputEntry.name = entry.name;
            outputEntry.stage = static_cast<vk::ShaderStageFlagBits>(entry.shader_stage);
            uint32_t count = 0;
            check(module.EnumerateEntryPointDescriptorBindings(entry.name, &count, nullptr));

            std::vector<SpvReflectDescriptorBinding*> bindings(count);

            if (count != 0)
            {
                check(module.EnumerateEntryPointDescriptorBindings(entry.name, &count, bindings.data()));
            }

            for (const auto* binding : bindings)
            {
                mvel::ShaderBinding outputBinding;

                outputBinding.name = binding->name ? binding->name : "";
                outputBinding.set = binding->set;
                outputBinding.binding = binding->binding;
                outputBinding.type = static_cast<vk::DescriptorType>(binding->descriptor_type);
                outputBinding.count = binding->count;

                if (binding->descriptor_type == SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER)
                {
                    if (outputBinding.name.empty())
                    {
                        throw std::runtime_error("Missing UBO binding name");
                    }

                    outputBinding.blockSize = binding->block.padded_size;

                    collectBlockFields(binding->block, outputBinding.name, outputBinding.fields);
                }

                outputEntry.bindings.push_back(std::move(outputBinding));
            }

                result.entryPoints.push_back(std::move(outputEntry));
            }
            result.bindings = mergeShaderBindings(result.entryPoints);
            return result;
        }
    }

    void dumpBlockMembers(const SpvReflectBlockVariable& block, const std::string& parentPath, uint32_t indent)
    {
        for (uint32_t i = 0; i < block.member_count; ++i)
        {
            const auto& member = block.members[i];

            const std::string name = member.name ? member.name : "<unnamed>";
            const std::string path = parentPath + "." + name;

            std::cout
                << std::string(indent, ' ')
                << path
                << " offset=" << member.offset
                << " absoluteOffset=" << member.absolute_offset
                << " size=" << member.size
                << " paddedSize=" << member.padded_size;

            if (member.numeric.matrix.column_count != 0)
            {
                std::cout
                    << " matrix="
                    << member.numeric.matrix.row_count
                    << "x"
                    << member.numeric.matrix.column_count
                    << " matrixStride="
                    << member.numeric.matrix.stride;
            }

            std::cout << '\n';

            if (member.member_count != 0)
            {
                dumpBlockMembers(member, path, indent + 2);
            }
        }
    }

    void dumpShaderResources(const std::vector<char>& code, const std::string& path)
    {
        spv_reflect::ShaderModule module(code.size(), code.data());

        auto check = [](SpvReflectResult result)
        {
            if (result != SPV_REFLECT_RESULT_SUCCESS)
            {
                throw std::runtime_error("SPIRV-Reflect error: " + std::to_string(static_cast<int>(result)));
            }
        };

        check(module.GetResult());

        std::cout << "\nShader: " << path << '\n';

        const auto& info = module.GetShaderModule();

        for (uint32_t i = 0; i < info.entry_point_count; ++i)
        {
            const auto& entry = info.entry_points[i];

            std::cout << "  Entry point: " << entry.name << '\n';

            uint32_t count = 0;

            check(module.EnumerateEntryPointDescriptorBindings(entry.name, &count, nullptr));

            std::vector<SpvReflectDescriptorBinding*> bindings(count);

            if (count != 0)
            {
                check(module.EnumerateEntryPointDescriptorBindings(entry.name, &count, bindings.data()));
            }

            for (const auto* binding : bindings)
            {
                std::cout
                    << "    set=" << binding->set
                    << " binding=" << binding->binding
                    << " name="
                    << (binding->name ? binding->name : "<unnamed>")
                    << " type="
                    << static_cast<int>(binding->descriptor_type)
                    << " count=" << binding->count
                    << '\n';

                if (binding->descriptor_type == SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER)
                {
                    std::cout
                        << "      UBO size=" << binding->block.size
                        << " paddedSize=" << binding->block.padded_size
                        << '\n';

                    const std::string blockName =
                        binding->name ? binding->name : "<unnamed>";

                    dumpBlockMembers(binding->block, blockName, 8);
                }

            }
        }
    }

namespace mvel
{
    void PipelineManager::init(Swapchain *swapchain, Device *device)
    {
        _swapchain = swapchain;
        _device = device;
    }

    PipelineManager& PipelineManager::get()
    {
        return MvelEngine::get().vctx.pipelineManager;
    }

    const PipelineInstance& PipelineManager::getPipeline(uint32_t id) const
    {
        return pipelines.at(id);
    }

    const PipelineInstance& PipelineManager::getPipelineByName(std::string &name) const
    {
        return pipelines.at(getPipelineID(name));
    }

    const uint32_t PipelineManager::getPipelineID(const std::string &name) const
    {
        return nameIndex.at(name);
    }

    uint32_t PipelineManager::createPipeline(PipelineConfig config)
    {
        PipelineInstance instance;
        instance.name = config.name;
        instance.config = config;

        instance.globalDescriptorSetLayout = createGlobalDescriptorSetLayout();

        vk::PushConstantRange pushConstantRange{
            .stageFlags = vk::ShaderStageFlagBits::eVertex,
            .offset = 0,
            .size = sizeof(uint32_t)
        };

        auto code = readFile(config.shaderPath);

        // dumpShaderResources(code, config.shaderPath);
        instance.shaderInterface = reflectShader(code);
        instance.materialDescriptorSetLayout = createMaterialDescriptorSetLayout(instance.shaderInterface);
        //temporary
        std::cout << "\nMerged interface: " << config.shaderPath << '\n';

        for (const auto& binding : instance.shaderInterface.bindings)
        {
            std::cout
                << "  set=" << binding.set
                << " binding=" << binding.binding
                << " name=" << binding.name
                << " stages=" << vk::to_string(binding.stages)
                << std::endl;

            for (const auto& field : binding.fields)
            {
                std::cout
                    << "    " << field.path
                    << " scalarType=" << static_cast<int>(field.scalarType)
                    << " bits=" << field.bitWidth
                    << " vectorSize=" << field.vectorSize
                    << " offset=" << field.offset
                    << " size=" << field.size;

                if (field.matrixRows != 0)
                {
                    std::cout
                        << " matrix="
                        << field.matrixRows << "x" << field.matrixColumns
                        << " stride=" << field.matrixStride
                        << " layout="
                        << (field.matrixLayout == mvel::ShaderMatrixLayout::RowMajor
                            ? "row-major"
                            : "column-major");
                }

                std::cout << '\n';
            }
        }

        vk::ShaderModuleCreateInfo createInfo{
            .sType    = vk::StructureType::eShaderModuleCreateInfo,
            .codeSize = code.size(),
            .pCode    = reinterpret_cast<const uint32_t*>(code.data())
        };

        vk::PipelineShaderStageCreateInfo vertexStage{.pNext = &createInfo, .stage = vk::ShaderStageFlagBits::eVertex, .module = VK_NULL_HANDLE,  .pName = "vertMain"};
        vk::PipelineShaderStageCreateInfo fragmentStage{.pNext = &createInfo, .stage = vk::ShaderStageFlagBits::eFragment, .module = VK_NULL_HANDLE, .pName = "fragMain"};
        vk::PipelineShaderStageCreateInfo shaderStages[] = {vertexStage, fragmentStage};

        //pipeline vertex input
        auto bindingDescription = Vertex::getBindingDescription();
        auto attributeDescriptions = Vertex::getAttributeDescriptions();

        vk::PipelineVertexInputStateCreateInfo vertexInput  {   .vertexBindingDescriptionCount   = 1,
                                                                .pVertexBindingDescriptions      = &bindingDescription,
                                                                .vertexAttributeDescriptionCount = static_cast<uint32_t>(attributeDescriptions.size()),
                                                                .pVertexAttributeDescriptions    = attributeDescriptions.data() };


        vk::PipelineInputAssemblyStateCreateInfo inputAssembly {.topology = config.topology};

        vk::PipelineViewportStateCreateInfo viewportState{ .viewportCount = 1, .scissorCount = 1 };

        //hey
        // vk::Viewport{ 0.0f, 0.0f, static_cast<float>(_swapchain->swapChainExtent.width), static_cast<float>(_swapchain->swapChainExtent.height), 0.0f, 1.0f };
        // vk::Rect2D{vk::Offset2D{ 0, 0 }, _swapchain->swapChainExtent};


        vk::PipelineRasterizationStateCreateInfo rasterizer {
            .depthClampEnable = vk::False,
            .rasterizerDiscardEnable = vk::False,
            .polygonMode = config.polygonMode,
            .cullMode = config.cullMode,
            .frontFace = config.frontFace,
            .depthBiasEnable = vk::False,
            .depthBiasSlopeFactor = 1.0f,
            .lineWidth = 1.0f
        };

        vk::PipelineMultisampleStateCreateInfo multisampling {.rasterizationSamples = _device->msaaSamples, .sampleShadingEnable = vk::False};

        vk::PipelineColorBlendStateCreateInfo colorBlending {};
        vk::PipelineColorBlendAttachmentState colorBlendAttachment {};

        if (config.blendEnable)
        {
            colorBlendAttachment = {
                .blendEnable         = vk::True,
                .srcColorBlendFactor = vk::BlendFactor::eSrcAlpha,
                .dstColorBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
                .colorBlendOp        = vk::BlendOp::eAdd,
                .srcAlphaBlendFactor = vk::BlendFactor::eOne,
                .dstAlphaBlendFactor = vk::BlendFactor::eOneMinusSrcAlpha,
                .alphaBlendOp        = vk::BlendOp::eAdd,
                .colorWriteMask      = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
            };
            colorBlending = vk::PipelineColorBlendStateCreateInfo{.logicOpEnable = vk::False, .logicOp =  vk::LogicOp::eCopy, .attachmentCount = 1, .pAttachments =  &colorBlendAttachment };
        } else {
            colorBlendAttachment = {
                .blendEnable         = vk::False,
                .colorWriteMask      = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
            };
            colorBlending = vk::PipelineColorBlendStateCreateInfo{.logicOpEnable = vk::False, .logicOp =  vk::LogicOp::eCopy, .attachmentCount = 1, .pAttachments =  &colorBlendAttachment };
        }

        vk::PipelineDepthStencilStateCreateInfo depthStencil{
            .depthTestEnable       = config.depthTest  ? vk::True : vk::False,
            .depthWriteEnable      = config.depthWrite ? vk::True : vk::False,
            .depthCompareOp        = vk::CompareOp::eLess,
            .depthBoundsTestEnable = vk::False,
            .stencilTestEnable     = vk::False
        };

        std::vector dynamicStates = {vk::DynamicState::eViewport, vk::DynamicState::eScissor};
        vk::PipelineDynamicStateCreateInfo dynamicState{.dynamicStateCount = static_cast<uint32_t>(dynamicStates.size()), .pDynamicStates = dynamicStates.data()};

        std::vector<vk::DescriptorSetLayout> layouts = {
            *instance.globalDescriptorSetLayout,
            *instance.materialDescriptorSetLayout
        };

        vk::PipelineLayoutCreateInfo pipelineLayoutInfo {
            .setLayoutCount = static_cast<uint32_t>(layouts.size()),
            .pSetLayouts = layouts.data(),
            .pushConstantRangeCount = 1,
            .pPushConstantRanges = &pushConstantRange
        };

        instance.pipelineLayout = vk::raii::PipelineLayout(_device->logicalDevice, pipelineLayoutInfo);

        vk::PipelineRenderingCreateInfo renderingInfo{ .colorAttachmentCount = 1, .pColorAttachmentFormats = &(_swapchain->swapChainSurfaceFormat.format), .depthAttachmentFormat = config.depthFormat };

        vk::GraphicsPipelineCreateInfo pipelineInfo{
            .pNext               = &renderingInfo,
            .stageCount          = 2,
            .pStages             = shaderStages,
            .pVertexInputState   = &vertexInput,
            .pInputAssemblyState = &inputAssembly,
            .pViewportState      = &viewportState,
            .pRasterizationState = &rasterizer,
            .pMultisampleState   = &multisampling,
            .pDepthStencilState  = &depthStencil,
            .pColorBlendState    = &colorBlending,
            .pDynamicState       = &dynamicState,
            .layout              = *instance.pipelineLayout,
            .renderPass          = nullptr
        };

        instance.pipeline = vk::raii::Pipeline(_device->logicalDevice, nullptr, pipelineInfo);

        uint32_t id;
        if (nameIndex.find(config.name) != nameIndex.end())
        {
            id = nameIndex[config.name];
        }
        else
        {
            id = nextPipelineID++;
            nameIndex[config.name] = id;
        }

        pipelines[id] = std::move(instance);

        status("PIPELINE MANAGER", "pipeline created [" + config.name + "]");
        return id;
    }

    void PipelineManager::recreateAllPipelines()
    {
        // std::vector<std::pair<PipelineConfig, std::vector<char>>> data;
        std::vector<PipelineConfig> data;
        for (const auto& [id, instance] : pipelines)
        {
            data.push_back(instance.config);
        }

        for (const auto& config : data)
        {
            createPipeline(config);
        }
    }

    vk::raii::DescriptorSetLayout PipelineManager::createGlobalDescriptorSetLayout()
    {
        std::array bindings = {
            vk::DescriptorSetLayoutBinding(0, vk::DescriptorType::eUniformBuffer, 1, vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, nullptr),
            vk::DescriptorSetLayoutBinding(1, vk::DescriptorType::eStorageBuffer, 1, vk::ShaderStageFlagBits::eVertex | vk::ShaderStageFlagBits::eFragment, nullptr)
        };

        vk::DescriptorSetLayoutCreateInfo layoutInfo{.bindingCount = bindings.size(), .pBindings = bindings.data()};
        return vk::raii::DescriptorSetLayout(_device->logicalDevice, layoutInfo);
    }

    vk::raii::DescriptorSetLayout PipelineManager::createMaterialDescriptorSetLayout(const ShaderInterface& shaderInterface)
    {
        std::vector<vk::DescriptorSetLayoutBinding> bindings;

        for (const auto& resource : shaderInterface.bindings)
        {
            if (resource.set > 1)
            {
                throw std::runtime_error("Only descriptor sets 0 and 1 are supported");
            }

            if (resource.set != 1)
            {
                continue;
            }

            const bool supportedType = resource.type == vk::DescriptorType::eCombinedImageSampler || resource.type == vk::DescriptorType::eUniformBuffer;

            if (!supportedType || resource.count != 1)
            {
                throw std::runtime_error(
                    "Material resources support only individual "
                    "combined image samplers and uniform buffers");
            }

            bindings.push_back({
                .binding = resource.binding,
                .descriptorType = resource.type,
                .descriptorCount = resource.count,
                .stageFlags = resource.stages,
                .pImmutableSamplers = nullptr
            });
        }

        vk::DescriptorSetLayoutCreateInfo layoutInfo {
            .bindingCount = static_cast<uint32_t>(bindings.size()),
            .pBindings = bindings.empty() ? nullptr : bindings.data()
        };

        return vk::raii::DescriptorSetLayout(_device->logicalDevice, layoutInfo);
    }
}
