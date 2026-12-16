#ifdef _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#ifdef __unix__
#define VK_USE_PLATFORM_XLIB_KHR
#endif
#ifdef __APPLE__
#define VK_USE_PLATFORM_METAL_EXT
#endif
#include "PlatformUtils.h"

#ifdef _WIN32
#include "archutils/Win32/GraphicsWindow.h"
#endif
#ifdef __unix__
#include "archutils/Unix/X11Helper.h"
#endif
#include <RageUtil/Graphics/RageDisplay.h>

vkb::Result<vkb::Instance>
CreateInstance(PFN_vkDebugUtilsMessengerCallbackEXT debugCallback)
{
	vkb::InstanceBuilder builder;

	if (DISPLAY->DisplayDebugModeEnabled()) {
		builder =
		  builder.use_default_debug_messenger()
			.request_validation_layers(true)
			.add_validation_feature_enable(
			  VK_VALIDATION_FEATURE_ENABLE_BEST_PRACTICES_EXT)
#ifndef __APPLE__ // enabling these causes shaders to not compile because yes
			.add_validation_feature_enable(
			  VK_VALIDATION_FEATURE_ENABLE_GPU_ASSISTED_EXT)
#endif
			.add_validation_feature_enable(
			  VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT)
			.set_debug_callback(debugCallback);
	}

	auto instanceResult =
	  builder.require_api_version(1, 3, 0)
		.enable_extension(VK_KHR_SURFACE_EXTENSION_NAME)
#ifdef _WIN32
		.enable_extension(VK_KHR_WIN32_SURFACE_EXTENSION_NAME)
		.enable_extension(VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME)
#endif
#ifdef __unix__
		.enable_extension(VK_KHR_XLIB_SURFACE_EXTENSION_NAME)
#endif
#ifdef __APPLE__
		.enable_extension(
		  VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME) // TODO: this breaks
														 // KosmicKrisp
		.enable_extension(
		  VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME)
		.enable_extension(VK_EXT_METAL_SURFACE_EXTENSION_NAME)
#endif
		.build();

	return instanceResult;
}

vk::raii::SurfaceKHR
CreateSurfaceKHR(const vk::raii::Instance& instance, LowLevelWindowVK* window)
{
#ifdef _WIN32
	VkWin32SurfaceCreateInfoKHR createInfo = {};
	createInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
	createInfo.hwnd = GraphicsWindow::GetHwnd();
	createInfo.hinstance = GetModuleHandle(nullptr);
	return instance.createWin32SurfaceKHR(createInfo);
#endif
#ifdef __unix__
	VkXlibSurfaceCreateInfoKHR createInfo = {};
	createInfo.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
	createInfo.dpy = X11Helper::Dpy;
	createInfo.window = X11Helper::Win;

	return instance.createXlibSurfaceKHR(createInfo);
#endif
#ifdef __APPLE__
	VkMetalSurfaceCreateInfoEXT createInfo = {};
	createInfo.sType = VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT;
	createInfo.pLayer = window->GetLayer();

	return instance.createMetalSurfaceEXT(createInfo);
#endif
}
