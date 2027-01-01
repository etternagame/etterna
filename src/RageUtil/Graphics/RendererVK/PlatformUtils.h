#ifndef RENDERER_VK_PLATFORM_UTILS_H
#define RENDERER_VK_PLATFORM_UTILS_H

#include <vulkan/vulkan_raii.hpp>
#include <VkBootstrap.h>
#include "arch/LowLevelWindowVK/LowLevelWindowVK.h"

vk::raii::SurfaceKHR
CreateSurfaceKHR(const vk::raii::Instance& instance, LowLevelWindowVK* window);

vkb::Result<vkb::Instance>
CreateInstance(PFN_vkDebugUtilsMessengerCallbackEXT debugCallback);

#endif
