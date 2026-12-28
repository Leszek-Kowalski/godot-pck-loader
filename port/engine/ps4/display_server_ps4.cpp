// SPDX-License-Identifier: MIT
#include "display_server_ps4.h"
#include "drivers/vulkan/rendering_context_driver_vulkan.h"
#include "servers/rendering/renderer_rd/renderer_compositor_rd.h"
#include "psvr_display.h"

#include <stdlib.h>

class RenderingContextDriverPS4 : public RenderingContextDriverVulkan {
	// The static ICD has no loader or validation layers to enumerate.
	bool _use_validation_layers() const override { return false; }
	const char *_get_platform_surface_extension() const override {
		// This fork deliberately maps the standard headless extension to native VideoOut.
		return VK_EXT_HEADLESS_SURFACE_EXTENSION_NAME;
	}

public:
	SurfaceID surface_create(const void *) override {
		ERR_FAIL_NULL_V(vkCreateHeadlessSurfaceEXT, 0);
		VkHeadlessSurfaceCreateInfoEXT info = {};
		info.sType = VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT;
		VkSurfaceKHR handle = VK_NULL_HANDLE;
		VkResult result = vkCreateHeadlessSurfaceEXT(instance_get(), &info, nullptr, &handle);
		ERR_FAIL_COND_V_MSG(result != VK_SUCCESS, 0, vformat("PS4 native Vulkan surface failed: %d", result));
		Surface *surface = memnew(Surface);
		surface->vk_surface = handle;
		return SurfaceID(surface);
	}
};

Vector<String> DisplayServerPS4::rendering_drivers() {
	Vector<String> result;
	result.push_back("vulkan");
	return result;
}

void DisplayServerPS4::register_driver() {
	register_create_function("ps4", create, rendering_drivers);
}

DisplayServer *DisplayServerPS4::create(const String &p_driver, WindowMode, VSyncMode p_vsync,
		uint32_t, const Vector2i *, const Vector2i &, int, DisplayServerEnums::Context, int64_t, Error &r_error) {
	r_error = ERR_UNAVAILABLE;
	ERR_FAIL_COND_V_MSG(p_driver != "vulkan", nullptr, "PS4 requires the native Vulkan rendering driver.");
	DisplayServerPS4 *server = memnew(DisplayServerPS4(p_vsync, r_error));
	if (r_error != OK) {
		memdelete(server);
		return nullptr;
	}
	return server;
}

DisplayServerPS4::DisplayServerPS4(VSyncMode p_vsync, Error &r_error) {
	size = Size2i(1920, 1080);
	// Mesa's existing per-present checkpoint is required for PS-menu suspend/close.
	r_error = ERR_CANT_CREATE;
	ERR_FAIL_COND_MSG(setenv("ORBIS_SUBMIT_DONE", "1", 1) != 0, "Cannot enable the required PS4 frame checkpoint.");
	context = memnew(RenderingContextDriverPS4);
	r_error = context->initialize();
	ERR_FAIL_COND_MSG(r_error != OK, "PS4 Vulkan context initialization failed.");
	r_error = context->window_create(MAIN_WINDOW_ID, nullptr);
	ERR_FAIL_COND_MSG(r_error != OK, "PS4 Vulkan window/surface initialization failed.");
	surface_ready = true;
	context->window_set_size(MAIN_WINDOW_ID, size.x, size.y);
	context->window_set_vsync_mode(MAIN_WINDOW_ID, p_vsync);
	device = memnew(RenderingDevice);
	r_error = device->initialize(context, MAIN_WINDOW_ID);
	ERR_FAIL_COND_MSG(r_error != OK, "PS4 Vulkan rendering device initialization failed.");
	r_error = device->screen_create(MAIN_WINDOW_ID);
	ERR_FAIL_COND_MSG(r_error != OK, "PS4 Vulkan swapchain initialization failed.");
	screen_ready = true;
	RendererCompositorRD::make_current();
	print_line("PS4 native Vulkan/VideoOut initialized; per-present SubmitDone enabled.");
	print_line(godot_psvr_display_available() ?
			"PSVR shared-display bridge available; compositor/XR activation not enabled." :
			"PSVR shared-display bridge compiled; no exclusive scanout available yet.");
}

DisplayServerPS4::~DisplayServerPS4() {
	if (device && screen_ready) {
		device->screen_free(MAIN_WINDOW_ID);
	}
	if (context && surface_ready) {
		context->window_destroy(MAIN_WINDOW_ID);
	}
	if (device) {
		memdelete(device);
	}
	if (context) {
		memdelete(context);
	}
}

Vector<DisplayServerEnums::WindowID> DisplayServerPS4::get_window_list() const {
	Vector<WindowID> result;
	result.push_back(MAIN_WINDOW_ID);
	return result;
}

void DisplayServerPS4::window_set_vsync_mode(VSyncMode p_mode, WindowID p_window) {
	ERR_FAIL_COND(p_window != MAIN_WINDOW_ID || !surface_ready);
	context->window_set_vsync_mode(p_window, p_mode);
}

DisplayServerEnums::VSyncMode DisplayServerPS4::window_get_vsync_mode(WindowID p_window) const {
	ERR_FAIL_COND_V(p_window != MAIN_WINDOW_ID || !surface_ready, DisplayServerEnums::VSYNC_ENABLED);
	return context->window_get_vsync_mode(p_window);
}
