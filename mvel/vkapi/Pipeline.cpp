#include <mvel/vkapi/Pipeline.hpp>
#include <mvel/Vertex.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/MvelEngine.hpp>
#include <array>
#include <utility>
#include <vector>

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

        vk::PipelineColorBlendStateCreateInfo colorBlending {};
        if (config.blendEnable)
        {
            vk::PipelineColorBlendAttachmentState colorBlendAttachment {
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
            vk::PipelineColorBlendAttachmentState colorBlendAttachment {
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
