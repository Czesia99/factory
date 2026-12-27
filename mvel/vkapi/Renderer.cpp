#include "Renderer.hpp"
#include <algorithm>
#include <cassert>
#include <cstring>
#include <stdexcept>
#include <utility>

#include "imgui.h"
#include "imgui_impl_vulkan.h"

#include <mvel/Mesh.hpp>
#include <mvel/MeshItem.hpp>
#include <mvel/tools/Utils.hpp>
#include <mvel/MaterialPacking.hpp>


namespace mvel
{
    void Renderer::init(Device *device, Swapchain *swapchain, PipelineManager *pipelineManager, ResourceManager *resourceManager)
    {
        _device = device;
        _swapchain = swapchain;
        _pipelineManager = pipelineManager;
        _resourceManager = resourceManager;

        createCommandPool();
        createFrameData();
        status("RENDERER", "renderer initialized");

        _pipelineManager->createPipeline({
            .name = "skybox",
            .shaderPath = "../mvel/shaders/skybox.spv",
            .cullMode = vk::CullModeFlagBits::eNone,
            .depthTest = false,
            .depthWrite = false,
        });
    }

    void Renderer::cleanupRenderObjects()
    {
        _device->logicalDevice.waitIdle();

        clearMaterialSets();
        globalDescriptorSets.clear();

        for (auto& ubo : uniformBuffers) { _resourceManager->destroyBuffer(ubo); }
        uniformBuffers.clear();

        for (auto& bo : objectSSBOs) { _resourceManager->destroyBuffer(bo);}
        objectSSBOs.clear();

        objectCapacity = 0;
    }

    void Renderer::drawFrame(std::span<const RenderItem> items, const CameraData& camera, const DirLight& light, const Skybox& skybox, bool showEditor)
    {
        auto &frame = currentFrame();

        if (_pipelineManager->msaaChanged)
        {
            _device->logicalDevice.waitIdle();
            clearMaterialSets();
            _swapchain->recreateSwapChain();
            _pipelineManager->recreateAllPipelines();
            _pipelineManager->msaaChanged = false;
        }

        ensureResources(items.size());
        waitFence();

		auto [result, imageIndex] = _swapchain->swapChain.acquireNextImage(UINT64_MAX, *frame.presentSemaphore, nullptr);

        checkImageResult(result);

        _device->logicalDevice.resetFences(*frame.inFlightFence);

        updateUniformBuffer(frameIndex, items, camera, light);
        frame.commandBuffer.reset();
        recordCommandBuffer(imageIndex, items, skybox, showEditor);

        vk::PipelineStageFlags waitDestinationStageMask( vk::PipelineStageFlagBits::eColorAttachmentOutput );
		const vk::SubmitInfo submitInfo{.waitSemaphoreCount   = 1,
                                        .pWaitSemaphores      = &*frame.presentSemaphore,
                                        .pWaitDstStageMask    = &waitDestinationStageMask,
                                        .commandBufferCount   = 1,
                                        .pCommandBuffers      = &*frame.commandBuffer,
                                        .signalSemaphoreCount = 1,
                                        .pSignalSemaphores    = &*renderSemaphores[imageIndex]};

        _device->graphicsQueue.submit(submitInfo, *frame.inFlightFence);


		const vk::PresentInfoKHR presentInfoKHR{.waitSemaphoreCount = 1,
		                                        .pWaitSemaphores    = &*renderSemaphores[imageIndex],
		                                        .swapchainCount     = 1,
		                                        .pSwapchains        = &*_swapchain->swapChain,
		                                        .pImageIndices      = &imageIndex};

        result = _device->presentQueue.presentKHR(presentInfoKHR);

        if ((result == vk::Result::eSuboptimalKHR) || (result == vk::Result::eErrorOutOfDateKHR))
        {
            framebufferResized = false;
            _swapchain->recreateSwapChain();
        }
        else
        {
            assert(result == vk::Result::eSuccess);
        }


        frameIndex = (frameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
    }

    void Renderer::createFrameData()
    {
        vk::CommandBufferAllocateInfo allocInfo{
            .commandPool        = *commandPool,
            .level              = vk::CommandBufferLevel::ePrimary,
            .commandBufferCount = MAX_FRAMES_IN_FLIGHT
        };
        auto commandBuffers = vk::raii::CommandBuffers(_device->logicalDevice, allocInfo);

        for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
        {
            frames[i].commandBuffer   = std::move(commandBuffers[i]);
            frames[i].inFlightFence   = vk::raii::Fence(_device->logicalDevice, vk::FenceCreateInfo{ .flags = vk::FenceCreateFlagBits::eSignaled });
            frames[i].presentSemaphore = vk::raii::Semaphore(_device->logicalDevice, vk::SemaphoreCreateInfo{});
        }

        for (size_t i = 0; i < _swapchain->swapChainImages.size(); i++)
            renderSemaphores.emplace_back(_device->logicalDevice, vk::SemaphoreCreateInfo{});
    }

    void Renderer::createCommandPool()
    {
        vk::CommandPoolCreateInfo poolInfo{.flags = vk::CommandPoolCreateFlagBits::eResetCommandBuffer, .queueFamilyIndex = _device->graphicsIndex};
        commandPool = vk::raii::CommandPool(_device->logicalDevice, poolInfo);
    }

    void Renderer::createDescriptorPool()
    {
        constexpr uint32_t materialSetBudget = MAX_MATERIAL_SETS * MAX_FRAMES_IN_FLIGHT;
        constexpr uint32_t samplerBudgetPerMaterialSet = 4;

        std::array poolSize {
            vk::DescriptorPoolSize(vk::DescriptorType::eUniformBuffer, MAX_FRAMES_IN_FLIGHT + materialSetBudget),
            vk::DescriptorPoolSize(vk::DescriptorType::eStorageBuffer, MAX_FRAMES_IN_FLIGHT),
            vk::DescriptorPoolSize(vk::DescriptorType::eCombinedImageSampler, materialSetBudget * samplerBudgetPerMaterialSet),
        };

        vk::DescriptorPoolCreateInfo poolInfo{
            .flags         = vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
            .maxSets       = MAX_FRAMES_IN_FLIGHT + materialSetBudget,
            .poolSizeCount = static_cast<uint32_t>(poolSize.size()),
            .pPoolSizes    = poolSize.data()
        };

        descriptorPool = vk::raii::DescriptorPool(_device->logicalDevice, poolInfo);
    }

    void Renderer::ensureResources(size_t objectCount)
    {
        // if (objectCount == 0) return;

        const bool firstInit = uniformBuffers.empty();
        if (!firstInit && objectCount <= objectCapacity) return;

        _device->logicalDevice.waitIdle();

        if (firstInit)
        {
            createDescriptorPool();

            for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
                uniformBuffers.emplace_back(_resourceManager->createUniformBuffer(sizeof(UniformBufferObject)));

            const PipelineInstance& defaultPipeline = _pipelineManager->getPipeline(0);
            std::vector<vk::DescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT, *defaultPipeline.globalDescriptorSetLayout);
            vk::DescriptorSetAllocateInfo allocInfo{
                .descriptorPool     = *descriptorPool,
                .descriptorSetCount = static_cast<uint32_t>(layouts.size()),
                .pSetLayouts        = layouts.data()
            };
            globalDescriptorSets = _device->logicalDevice.allocateDescriptorSets(allocInfo);
        }

        for (auto& bo : objectSSBOs) _resourceManager->destroyBuffer(bo);
        objectSSBOs.clear();

        objectCapacity = std::max({ objectCount, objectCapacity * 2, size_t{ 64 } });
        for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
            objectSSBOs.emplace_back(_resourceManager->createStorageBuffer(objectCapacity * sizeof(ObjBufferObject)));

        writeGlobalDescriptorSets();
    }

    void Renderer::writeGlobalDescriptorSets()
    {
        for (size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; i++)
        {
            vk::DescriptorBufferInfo uboInfo{ .buffer = vk::Buffer(uniformBuffers[i].buffer), .offset = 0, .range = sizeof(UniformBufferObject) };
            vk::DescriptorBufferInfo ssboInfo{ .buffer = vk::Buffer(objectSSBOs[i].buffer), .offset = 0, .range = VK_WHOLE_SIZE };

            std::array<vk::WriteDescriptorSet, 2> writes{{
                { .dstSet = *globalDescriptorSets[i], .dstBinding = 0, .descriptorCount = 1,
                .descriptorType = vk::DescriptorType::eUniformBuffer, .pBufferInfo = &uboInfo },
                { .dstSet = *globalDescriptorSets[i], .dstBinding = 1, .descriptorCount = 1,
                .descriptorType = vk::DescriptorType::eStorageBuffer, .pBufferInfo = &ssboInfo }
            }};
            _device->logicalDevice.updateDescriptorSets(writes, nullptr);
        }
    }

    vk::DescriptorSet Renderer::getMaterialSet(uint32_t pipelineID, uint32_t matID)
    {
        const auto& material = _resourceManager->materials.at(matID);
        const auto& pipeline = _pipelineManager->getPipeline(pipelineID);

        const auto textureRevision = material.getTextureRevision();
        const auto parameterRevision = material.getParameterRevision();

        auto& cached = materialSets[MaterialKey{pipelineID, matID, frameIndex}];

        ensureMaterialBuffers(pipeline, cached);

        const bool updateDescriptors = !cached.initialized || cached.textureRevision != textureRevision;
        const bool updateParameters = !cached.initialized || cached.parameterRevision != parameterRevision;

        if (!updateDescriptors && !updateParameters)
        {
            return *cached.set;
        }

        if (updateParameters)
        {
            for (const auto& resource : pipeline.shaderInterface.bindings)
            {
                if (resource.set != 1 || resource.type != vk::DescriptorType::eUniformBuffer)
                    continue;

                const auto bytes = packMaterialBlock(resource, material);
                auto& uniform = cached.uniformBuffers.at(resource.binding);

                if (bytes.size() != uniform.size || uniform.buffer.mapped == nullptr)
                {
                    throw std::runtime_error("Invalid material UBO storage: " + resource.name);
                }

                std::memcpy(uniform.buffer.mapped, bytes.data(), bytes.size());

                _resourceManager->flushBuffer(uniform.buffer, uniform.size);
            }
        }

        // 2. Créer le descriptor set lors de sa première utilisation.
        if (!*cached.set)
        {
            vk::DescriptorSetAllocateInfo allocInfo{
                .descriptorPool = *descriptorPool,
                .descriptorSetCount = 1,
                .pSetLayouts = &*pipeline.materialDescriptorSetLayout
            };

            auto sets = _device->logicalDevice.allocateDescriptorSets(allocInfo);
            cached.set = std::move(sets[0]);
        }

        // 3. Brancher textures et buffers dans le descriptor set.
        if (updateDescriptors)
        {
            std::vector<vk::DescriptorImageInfo> imageInfos;
            std::vector<vk::DescriptorBufferInfo> bufferInfos;
            std::vector<vk::WriteDescriptorSet> writes;

            const auto capacity = pipeline.shaderInterface.bindings.size();

            imageInfos.reserve(capacity);
            bufferInfos.reserve(capacity);
            writes.reserve(capacity);

            for (const auto& resource : pipeline.shaderInterface.bindings)
            {
                if (resource.set != 1)
                {
                    continue;
                }

                vk::WriteDescriptorSet write{
                    .dstSet = *cached.set,
                    .dstBinding = resource.binding,
                    .descriptorCount = 1,
                    .descriptorType = resource.type
                };

                if (resource.type == vk::DescriptorType::eCombinedImageSampler)
                {
                    const auto textureID = material.getTexture(resource.name);
                    const auto& texture =
                        _resourceManager->textures.at(textureID);

                    imageInfos.push_back({
                        .sampler = texture.sampler,
                        .imageView = texture.view,
                        .imageLayout = vk::ImageLayout::eShaderReadOnlyOptimal
                    });

                    write.pImageInfo = &imageInfos.back();
                }
                else if (resource.type == vk::DescriptorType::eUniformBuffer)
                {
                    const auto& uniform =
                        cached.uniformBuffers.at(resource.binding);

                    bufferInfos.push_back({
                        .buffer = vk::Buffer(uniform.buffer.buffer),
                        .offset = 0,
                        .range = uniform.size
                    });

                    write.pBufferInfo = &bufferInfos.back();
                }
                else
                {
                    throw std::runtime_error(
                        "Unsupported material resource: " + resource.name);
                }

                writes.push_back(write);
            }

            if (!writes.empty())
            {
                _device->logicalDevice.updateDescriptorSets(writes, nullptr);
            }
        }

        cached.textureRevision = textureRevision;
        cached.parameterRevision = parameterRevision;
        cached.initialized = true;

        return *cached.set;
    }


    FrameData& Renderer::currentFrame()
    {
        return frames[frameIndex];
    }

    void Renderer::updateUniformBuffer(uint32_t currentImage, std::span<const RenderItem> items, const CameraData& camera, const DirLight& light)
    {
        if (uniformBuffers.empty()) return;

        UniformBufferObject ubo{};
        ubo.view   = camera.view;
        ubo.proj   = camera.proj;
        ubo.light  = light;
        ubo.camPos = camera.pos;
        memcpy(uniformBuffers[currentImage].mapped, &ubo, sizeof(ubo));

        auto* dst = static_cast<ObjBufferObject*>(objectSSBOs[currentImage].mapped);
        for (size_t i = 0; i < items.size(); i++)
            dst[i].model = items[i].modelMatrix;
    }

    void Renderer::recordCommandBuffer(uint32_t imageIndex, std::span<const RenderItem> items, const Skybox& skybox, bool showEditor)
    {
        auto &cmd = currentFrame().commandBuffer;
        cmd.begin({});

        transition_image_layout(
            cmd,
            _swapchain->swapChainImages[imageIndex],
            vk::ImageLayout::eUndefined,
            vk::ImageLayout::eColorAttachmentOptimal,
            {},
            vk::AccessFlagBits2::eColorAttachmentWrite,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::PipelineStageFlagBits2::eColorAttachmentOutput
        );

        if (_device->msaaSamples != vk::SampleCountFlagBits::e1)
        {
            transition_image_layout(
                cmd,
                _swapchain->msaaImage.image,
                vk::ImageLayout::eUndefined,
                vk::ImageLayout::eColorAttachmentOptimal,
                {},
                vk::AccessFlagBits2::eColorAttachmentWrite,
                vk::PipelineStageFlagBits2::eColorAttachmentOutput,
                vk::PipelineStageFlagBits2::eColorAttachmentOutput
            );
        }

        vk::ClearValue clearColor = vk::ClearColorValue(0.0f, 0.0f, 0.0f, 1.0f);
        vk::RenderingAttachmentInfo colorAttachment = {
            .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
            .loadOp = vk::AttachmentLoadOp::eClear,
            .clearValue = clearColor
        };

        if (_device->msaaSamples != vk::SampleCountFlagBits::e1)
        {
            colorAttachment.imageView = _swapchain->msaaImage.view;
            colorAttachment.resolveMode = vk::ResolveModeFlagBits::eAverage;
            colorAttachment.resolveImageView = *_swapchain->swapChainImageViews[imageIndex];
            colorAttachment.resolveImageLayout = vk::ImageLayout::eColorAttachmentOptimal;
            colorAttachment.storeOp = vk::AttachmentStoreOp::eDontCare;
        }
        else
        {
            colorAttachment.imageView = *_swapchain->swapChainImageViews[imageIndex];
            colorAttachment.resolveMode = vk::ResolveModeFlagBits::eNone;
            colorAttachment.resolveImageView = VK_NULL_HANDLE;
            colorAttachment.resolveImageLayout = vk::ImageLayout::eUndefined;
            colorAttachment.storeOp = vk::AttachmentStoreOp::eStore;
        }

        vk::ImageMemoryBarrier2 depthBarrier{
            .srcStageMask        = vk::PipelineStageFlagBits2::eEarlyFragmentTests,
            .srcAccessMask       = {},
            .dstStageMask        = vk::PipelineStageFlagBits2::eEarlyFragmentTests,
            .dstAccessMask       = vk::AccessFlagBits2::eDepthStencilAttachmentWrite,
            .oldLayout           = vk::ImageLayout::eUndefined,
            .newLayout           = vk::ImageLayout::eDepthAttachmentOptimal,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image               = _swapchain->depthImage.image,
            .subresourceRange    = {
                .aspectMask  = vk::ImageAspectFlagBits::eDepth,
                .levelCount  = 1,
                .layerCount  = 1
            }
        };
        vk::DependencyInfo depthDep{
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers    = &depthBarrier
        };
        cmd.pipelineBarrier2(depthDep);

        vk::RenderingAttachmentInfo depthAttachment{
            .imageView   = *_swapchain->depthImageView,
            .imageLayout = vk::ImageLayout::eDepthAttachmentOptimal,
            .loadOp      = vk::AttachmentLoadOp::eClear,
            .storeOp     = vk::AttachmentStoreOp::eDontCare,
            .clearValue  = vk::ClearDepthStencilValue{ 1.0f, 0 }
        };

        vk::RenderingInfo renderingInfo = {
            .renderArea = { .offset = { 0, 0 }, .extent = _swapchain->swapChainExtent },
            .layerCount = 1,
            .colorAttachmentCount = 1,
            .pColorAttachments = &colorAttachment,
            .pDepthAttachment = &depthAttachment
        };

        cmd.beginRendering(renderingInfo);

        cmd.setViewport(
            0,
            vk::Viewport(
                0.0f,
                static_cast<float>(_swapchain->swapChainExtent.height),
                static_cast<float>(_swapchain->swapChainExtent.width),
                -static_cast<float>(_swapchain->swapChainExtent.height),
                0.0f,
                1.0f
            )
        );

        cmd.setScissor(0, vk::Rect2D(vk::Offset2D(0, 0), _swapchain->swapChainExtent));

        //skybox
        if (skybox.isLoaded())
        {
            const uint32_t skyboxPipelineID = _pipelineManager->getPipelineID("skybox");
            const auto& skyboxPipeline = _pipelineManager->getPipeline(skyboxPipelineID);
            const auto& mesh = _resourceManager->getMesh(skybox.getMeshID());

            const auto& materialIDs = skybox.getMaterialIDs();

            cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *skyboxPipeline.pipeline);
            cmd.bindVertexBuffers(0, vk::Buffer(mesh.vertexBuffer.buffer), {0});
            cmd.bindIndexBuffer(vk::Buffer(mesh.indexBuffer.buffer), 0, vk::IndexType::eUint32);
            cmd.bindDescriptorSets(
                vk::PipelineBindPoint::eGraphics,
                *skyboxPipeline.pipelineLayout,
                0,
                *globalDescriptorSets[frameIndex],
                nullptr
            );

            constexpr uint32_t indicesPerFace = 6;

            for (uint32_t face = 0; face < materialIDs.size(); ++face)
            {
                cmd.bindDescriptorSets(
                    vk::PipelineBindPoint::eGraphics,
                    *skyboxPipeline.pipelineLayout,
                    1,
                    getMaterialSet(skyboxPipelineID, materialIDs[face]),
                    nullptr
                );

                cmd.drawIndexed(
                    indicesPerFace,
                    1,
                    face * indicesPerFace,
                    0,
                    0
                );
            }
        }
        //

        const auto defaultPipelineID = _pipelineManager->getPipelineID("default");
        uint32_t lastPipeline = UINT32_MAX;

        for (uint32_t i = 0; i < items.size(); ++i)
        {
            const RenderItem& item = items[i];
            const auto& meshes = _resourceManager->models.at(item.modelID);

            for (std::size_t slot = 0; slot < meshes.size(); ++slot)
            {
                const auto& meshItem = meshes[slot];
                const auto matID = item.materialOverrides.resolve(slot, meshItem.matID);
                const auto& material = _resourceManager->materials.at(matID);
                const auto pipelineID = item.pipelineID.value_or(material.pipelineID.value_or(defaultPipelineID));

                const auto& pipeline = _pipelineManager->getPipeline(pipelineID);

                if (pipelineID != lastPipeline)
                {
                    cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *pipeline.pipeline);
                    cmd.bindDescriptorSets(
                        vk::PipelineBindPoint::eGraphics,
                        *pipeline.pipelineLayout,
                        0,
                        *globalDescriptorSets[frameIndex],
                        nullptr);

                    lastPipeline = pipelineID;
                }

                ObjectPushConstants push{ .objectIndex = i };
                cmd.pushConstants(*pipeline.pipelineLayout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(push), &push);

                const Mesh& mesh = _resourceManager->getMesh(meshItem.meshID);
                cmd.bindVertexBuffers(0, vk::Buffer(mesh.vertexBuffer.buffer), {0});
                cmd.bindIndexBuffer(vk::Buffer(mesh.indexBuffer.buffer), 0, vk::IndexType::eUint32);

                cmd.bindDescriptorSets(
                    vk::PipelineBindPoint::eGraphics,
                    *pipeline.pipelineLayout,
                    1,
                    getMaterialSet(pipelineID, matID),
                    nullptr);

                cmd.drawIndexed(mesh.indexCount, 1, 0, 0, 0);
            }
        }

        const uint32_t animeID = _pipelineManager->getPipelineID("anime");
        const uint32_t outlineID = _pipelineManager->getPipelineID("anime_outline");
        const auto& outline = _pipelineManager->getPipeline(outlineID);
        const auto graphics = vk::PipelineBindPoint::eGraphics;

        cmd.bindPipeline(graphics, *outline.pipeline);
        cmd.bindDescriptorSets(graphics, *outline.pipelineLayout, 0, *globalDescriptorSets[frameIndex], nullptr);

        for (uint32_t i = 0; i < items.size(); ++i)
        {
            const RenderItem& item = items[i];

            ObjectPushConstants push{ .objectIndex = i };
            cmd.pushConstants(*outline.pipelineLayout, vk::ShaderStageFlagBits::eVertex, 0, sizeof(push), &push);

            const auto& meshes = _resourceManager->models.at(item.modelID);
            for (std::size_t slot = 0; slot < meshes.size(); ++slot)
            {
                const auto& meshItem = meshes[slot];
                const auto matID = item.materialOverrides.resolve(slot, meshItem.matID);
                const auto& material = _resourceManager->materials.at(matID);
                const auto materialPipelineID = item.pipelineID.value_or(material.pipelineID.value_or(defaultPipelineID));

                if (materialPipelineID != animeID)
                {
                    continue;
                }

                const Mesh& mesh = _resourceManager->getMesh(meshItem.meshID);
                cmd.bindVertexBuffers(0, vk::Buffer(mesh.vertexBuffer.buffer), { 0 });
                cmd.bindIndexBuffer(vk::Buffer(mesh.indexBuffer.buffer), 0, vk::IndexType::eUint32);

                cmd.bindDescriptorSets(graphics, *outline.pipelineLayout, 1, getMaterialSet(outlineID, matID), nullptr);
                cmd.drawIndexed(mesh.indexCount, 1, 0, 0, 0);
            }
        }

        cmd.endRendering();

        if (showEditor)
        {
            vk::RenderingAttachmentInfo imguiColorAttachment = {
                .imageView = *_swapchain->swapChainImageViews[imageIndex],
                .imageLayout = vk::ImageLayout::eColorAttachmentOptimal,
                .loadOp = vk::AttachmentLoadOp::eLoad,
                .storeOp = vk::AttachmentStoreOp::eStore
            };

            vk::RenderingInfo imguiRenderingInfo = {
                .renderArea = { .offset = { 0, 0 }, .extent = _swapchain->swapChainExtent },
                .layerCount = 1,
                .colorAttachmentCount = 1,
                .pColorAttachments = &imguiColorAttachment
            };

            cmd.beginRendering(imguiRenderingInfo);
            ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), *cmd);
            cmd.endRendering();
        }

        transition_image_layout(
            cmd,
            _swapchain->swapChainImages[imageIndex],
            vk::ImageLayout::eColorAttachmentOptimal,
            vk::ImageLayout::ePresentSrcKHR,
            vk::AccessFlagBits2::eColorAttachmentWrite,
            {},
            vk::PipelineStageFlagBits2::eColorAttachmentOutput,
            vk::PipelineStageFlagBits2::eBottomOfPipe
        );

        cmd.end();
    }

    float Renderer::aspectRatio() const
    {
        return static_cast<float>(_swapchain->swapChainExtent.width)
            / static_cast<float>(_swapchain->swapChainExtent.height);
    }

    void Renderer::waitFence()
    {
        auto &fence = currentFrame().inFlightFence;
		auto fenceResult = _device->logicalDevice.waitForFences(*fence, vk::True, UINT64_MAX);
		if (fenceResult != vk::Result::eSuccess)
		{
			throw std::runtime_error("failed to wait for fence!");
		}
    }

    void Renderer::checkImageResult(vk::Result result)
    {
        if (result == vk::Result::eErrorOutOfDateKHR)
        {
            _swapchain->recreateSwapChain();
            return;
        }
        if (result != vk::Result::eSuccess && result != vk::Result::eSuboptimalKHR)
        {
            assert(result == vk::Result::eTimeout || result == vk::Result::eNotReady);
            throw std::runtime_error("failed to acquire swap chain image!");
        }
    }

    void Renderer::transition_image_layout(
        vk::raii::CommandBuffer &cmd,
        vk::Image image,
        vk::ImageLayout oldLayout,
        vk::ImageLayout newLayout,
        vk::AccessFlags2 srcAccessMask,
        vk::AccessFlags2 dstAccessMask,
        vk::PipelineStageFlags2 srcStageMask,
        vk::PipelineStageFlags2 dstStageMask
    ) {
        vk::ImageMemoryBarrier2 barrier = {
            .srcStageMask = srcStageMask,
            .srcAccessMask = srcAccessMask,
            .dstStageMask = dstStageMask,
            .dstAccessMask = dstAccessMask,
            .oldLayout = oldLayout,
            .newLayout = newLayout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image,
            .subresourceRange = {
                .aspectMask = vk::ImageAspectFlagBits::eColor,
                .baseMipLevel = 0,
                .levelCount = 1,
                .baseArrayLayer = 0,
                .layerCount = 1
            }
        };
        vk::DependencyInfo dependencyInfo = {
            .dependencyFlags = {},
            .imageMemoryBarrierCount = 1,
            .pImageMemoryBarriers = &barrier
        };

        cmd.pipelineBarrier2(dependencyInfo);
    }

    void Renderer::ensureMaterialBuffers(const PipelineInstance& pipeline, CachedMaterialSet& cached)
    {
        for (const auto& resource : pipeline.shaderInterface.bindings)
        {
            if (resource.set != 1 || resource.type != vk::DescriptorType::eUniformBuffer)
            {
                continue;
            }

            if (resource.count != 1 || resource.blockSize == 0)
            {
                throw std::runtime_error("Invalid material UBO: " + resource.name);
            }

            auto& target = cached.uniformBuffers[resource.binding];

            if (target.buffer.buffer != VK_NULL_HANDLE)
            {
                if (target.size != resource.blockSize)
                {
                    throw std::runtime_error("Material UBO layout changed without cache reset: " + resource.name);
                }

                continue;
            }

            target.buffer = _resourceManager->createUniformBuffer(resource.blockSize);

            if (target.buffer.buffer == VK_NULL_HANDLE || target.buffer.mapped == nullptr)
            {
                throw std::runtime_error("Failed to create material UBO: " + resource.name);
            }

            target.size = resource.blockSize;
        }
    }

    void Renderer::clearMaterialSets()
    {
        // L'appelant doit avoir attendu la fin des utilisations GPU.
        for (auto& [key, cached] : materialSets)
        {
            cached.set = vk::raii::DescriptorSet{nullptr};

            for (auto& [binding, uniform] : cached.uniformBuffers)
            {
                if (uniform.buffer.buffer != VK_NULL_HANDLE)
                {
                    _resourceManager->destroyBuffer(uniform.buffer);
                }
            }
        }

        materialSets.clear();
    }
}
