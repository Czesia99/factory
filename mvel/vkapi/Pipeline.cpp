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

#include <mvel/ShaderInterface.hpp>

namespace
{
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
        instance.materialDescriptorSetLayout = createMaterialDescriptorSetLayout();

        vk::PushConstantRange pushConstantRange{
            .stageFlags = vk::ShaderStageFlagBits::eVertex,
            .offset = 0,
            .size = sizeof(uint32_t)
        };

        auto code = readFile(config.shaderPath);

        dumpShaderResources(code, config.shaderPath);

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


        vk::PipelineInputAssemblyStateCreateInfo inputAssembly {.topology = vk::PrimitiveTopology::eTriangleList};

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

        vk::PipelineColorBlendAttachmentState colorBlendAttachment {
            .blendEnable    = vk::False,
            .colorWriteMask = vk::ColorComponentFlagBits::eR | vk::ColorComponentFlagBits::eG | vk::ColorComponentFlagBits::eB | vk::ColorComponentFlagBits::eA
        };

        vk::PipelineColorBlendStateCreateInfo colorBlending{.logicOpEnable = vk::False, .logicOp =  vk::LogicOp::eCopy, .attachmentCount = 1, .pAttachments =  &colorBlendAttachment };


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

        pipelines.clear();
        nameIndex.clear();
        nextPipelineID = 0;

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

    vk::raii::DescriptorSetLayout PipelineManager::createMaterialDescriptorSetLayout()
    {
        std::array bindings = {
            vk::DescriptorSetLayoutBinding( 0, vk::DescriptorType::eCombinedImageSampler, 1, vk::ShaderStageFlagBits::eFragment, nullptr),
            vk::DescriptorSetLayoutBinding( 1, vk::DescriptorType::eCombinedImageSampler, 1, vk::ShaderStageFlagBits::eFragment, nullptr),
            vk::DescriptorSetLayoutBinding( 2, vk::DescriptorType::eCombinedImageSampler, 1, vk::ShaderStageFlagBits::eFragment, nullptr),
            vk::DescriptorSetLayoutBinding( 3, vk::DescriptorType::eCombinedImageSampler, 1, vk::ShaderStageFlagBits::eFragment, nullptr)
        };

        vk::DescriptorSetLayoutCreateInfo layoutInfo{.bindingCount = bindings.size(), .pBindings = bindings.data()};
        return vk::raii::DescriptorSetLayout(_device->logicalDevice, layoutInfo);
    }
}
