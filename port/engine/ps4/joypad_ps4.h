// SPDX-License-Identifier: MIT
#ifndef JOYPAD_PS4_H
#define JOYPAD_PS4_H

#include "core/input/input.h"
#include "pad_slots_ps4.h"
#include "rumble_ps4.h"

// One DualShock 4 per logged-in user, up to four. Godot device = slot.
class JoypadPS4 {
	struct Features : public Input::JoypadFeatures {
		Color light; // Linear, as the engine passes it.
		bool has_light = false; // Until a game asks, the pad keeps the color chosen by the console.
		bool light_changed = false;

		bool has_joy_vibration() const override { return true; }
		bool has_joy_light() const override { return true; }
		void set_joy_light(const Color &p_color) override {
			light = p_color;
			has_light = light_changed = true;
		}
	};
	struct Pad {
		int handle = -1;
		int last_open_error = 0;
		int last_rumble_error = 0;
		int last_light_error = 0;
		Features features;
		PS4Rumble rumble;
		bool connected = false;
	};
	Pad pads[PS4_MAX_PADS];
	PS4PadSlots slots;
	int last_list_error = 0;
	uint64_t next_scan_usec = 0;
	bool initialized = false;

	void scan();
	void read(int p_device);
	void vibrate(int p_device, uint64_t p_now);
	void send_rumble(int p_device);
	void send_light(int p_device);
	void disconnect(int p_device);
	void close(int p_device);

public:
	void initialize();
	void process();
	void finish();
};

#endif
