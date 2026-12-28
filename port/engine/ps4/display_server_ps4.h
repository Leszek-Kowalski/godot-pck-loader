// SPDX-License-Identifier: MIT
#ifndef DISPLAY_SERVER_PS4_H
#define DISPLAY_SERVER_PS4_H

#include "servers/display/display_server_headless.h"
#include "servers/rendering/rendering_context_driver.h"
#include "servers/rendering/rendering_device.h"

// Reuse the no-desktop OS services, not its dummy rasterizer or draw state.
class DisplayServerPS4 : public DisplayServerHeadless {
	GDSOFTCLASS(DisplayServerPS4, DisplayServerHeadless);

	using WindowID = DisplayServerEnums::WindowID;
	using WindowMode = DisplayServerEnums::WindowMode;
	using VSyncMode = DisplayServerEnums::VSyncMode;
	static constexpr WindowID MAIN_WINDOW_ID = DisplayServerEnums::MAIN_WINDOW_ID;
	static constexpr WindowID INVALID_WINDOW_ID = DisplayServerEnums::INVALID_WINDOW_ID;
	static constexpr int SCREEN_OF_MAIN_WINDOW = DisplayServerEnums::SCREEN_OF_MAIN_WINDOW;
	RenderingContextDriver *context = nullptr;
	RenderingDevice *device = nullptr;
	bool surface_ready = false;
	bool screen_ready = false;

	static Vector<String> rendering_drivers();
	static DisplayServer *create(const String &p_driver, WindowMode, VSyncMode p_vsync,
			uint32_t, const Vector2i *, const Vector2i &, int, DisplayServerEnums::Context, int64_t p_parent_window, Error &r_error);
	DisplayServerPS4(VSyncMode p_vsync, Error &r_error);

public:
	static void register_driver();
	~DisplayServerPS4();
	String get_name() const override { return "ps4"; }
	int get_screen_count() const override { return 1; }
	Size2i screen_get_size(int = SCREEN_OF_MAIN_WINDOW) const override { return size; }
	Rect2i screen_get_usable_rect(int = SCREEN_OF_MAIN_WINDOW) const override { return Rect2i(Point2i(), size); }
	Vector<WindowID> get_window_list() const override;
	void window_set_size(const Size2i, WindowID = MAIN_WINDOW_ID) override {} // The TV output has one size.
	Size2i window_get_size(WindowID = MAIN_WINDOW_ID) const override { return size; }
	Size2i window_get_size_with_decorations(WindowID = MAIN_WINDOW_ID) const override { return size; }
	int window_get_current_screen(WindowID = MAIN_WINDOW_ID) const override { return 0; }
	WindowMode window_get_mode(WindowID = MAIN_WINDOW_ID) const override { return DisplayServerEnums::WINDOW_MODE_FULLSCREEN; }
	bool window_can_draw(WindowID p_window = MAIN_WINDOW_ID) const override { return screen_ready && p_window == MAIN_WINDOW_ID; }
	bool can_any_window_draw() const override { return screen_ready; }
	void window_set_vsync_mode(VSyncMode p_mode, WindowID p_window = MAIN_WINDOW_ID) override;
	VSyncMode window_get_vsync_mode(WindowID p_window) const override;
	WindowID create_sub_window(WindowMode, VSyncMode, uint32_t, const Rect2i & = Rect2i(), bool = false, WindowID = INVALID_WINDOW_ID) override { return INVALID_WINDOW_ID; }
};

#endif
