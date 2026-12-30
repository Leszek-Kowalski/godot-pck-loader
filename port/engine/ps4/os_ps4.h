// SPDX-License-Identifier: MIT
#ifndef OS_PS4_H
#define OS_PS4_H

#include "drivers/unix/os_unix.h"
#include "audio_driver_ps4.h"
#include "joypad_ps4.h"
#include "ps4_pads.h"

// Native PS4 services; Vulkan/VideoOut is registered when enabled.
class OS_PS4 : public OS_Unix {
	MainLoop *main_loop = nullptr;
	AudioDriverPS4 audio_driver;
	JoypadPS4 joypads;
	PS4Pads *pads_api = nullptr;
	String user_data_dir;
	bool random_ready = false;

protected:
	void initialize() override;
	void initialize_joypads() override;
	void finalize() override;
	void set_main_loop(MainLoop *p_main_loop) override;
	void delete_main_loop() override;
	bool _check_internal_feature_support(const String &p_feature) override;

public:
	explicit OS_PS4(const String &p_user_data_dir = "/data/opensaber/godot");
	Error get_entropy(uint8_t *r_buffer, int p_bytes) override;
	void delay_usec(uint32_t p_usec) const override;
	// Native GDExtensions stay disabled until DSO loading/lifetimes are implemented.
	Error open_dynamic_library(const String &, void *&r_handle, GDExtensionData * = nullptr) override {
		r_handle = nullptr;
		return ERR_UNAVAILABLE;
	}
	Error close_dynamic_library(void *) override { return ERR_UNAVAILABLE; }
	String get_name() const override { return "PS4"; }
	String get_identifier() const override { return "ps4"; }
	String get_executable_path() const override { return "/app0/eboot.bin"; }
	String get_user_data_dir() const override { return user_data_dir; }
	MainLoop *get_main_loop() const override { return main_loop; }
	void run();
	using OS::add_logger; // Protected in Godot 4.3.
};

#endif
