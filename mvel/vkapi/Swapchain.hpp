#pragma once

#define NOMINMAX
#include <vulkan/vulkan_raii.hpp>
#include <vector>

#include "Device.hpp"
#include "GpuAllocator.hpp"
#include "WindowSurface.hpp"
#include <GLFW/glfw3.h>

namespace mvel
{
    class Swapchain
    {
        public:
            vk::raii::SwapchainKHR swapChain = nullptr;
            std::vector<vk::Image> swapChainImages;
            vk::SurfaceFormatKHR swapChainSurfaceFormat;
            vk::Extent2D swapChainExtent;
            std::vector<vk::raii::ImageView> swapChainImageViews;

            AllocatedImage      msaaImage      = {};
            AllocatedImage      depthImage     = {};
            vk::raii::ImageView depthImageView = nullptr;
            vk::Format          depthFormat    = vk::Format::eD32Sfloat;

        private:
            Device *_device = nullptr;
            WindowSurface *_surface = nullptr;
            GLFWwindow *_window = nullptr;
            GpuAllocator *_allocator = nullptr;

        public:
            Swapchain() = default;
            void init(Device *device, WindowSurface *surface, GLFWwindow *window, GpuAllocator *allocator);
            void createSwapChain();
            void recreateSwapChain();
            void createImageViews();
            void createDepthResources();
            void createColorResources();
            void cleanup();
            void cleanupColorResources();
            void cleanupDepthResources();
            void cleanupImageViews();
        private:
            vk::SurfaceFormatKHR chooseSwapSurfaceFormat(const std::vector<vk::SurfaceFormatKHR>& availableFormats);
            vk::PresentModeKHR chooseSwapPresentMode(const std::vector<vk::PresentModeKHR>& availablePresentModes);
            vk::Extent2D chooseSwapExtent(const vk::SurfaceCapabilitiesKHR& capabilities);
    };
}
