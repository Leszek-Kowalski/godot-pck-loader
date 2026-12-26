// SPDX-License-Identifier: MIT
#ifndef JOYPAD_PS4_H
#define JOYPAD_PS4_H

#include "pad_slots_ps4.h"

// One DualShock 4 per logged-in user, up to four. Godot device = slot.
class JoypadPS4 {
	struct Pad {
		int handle = -1;
		int last_open_error = 0;
		bool connected = false;
	};
	Pad pads[PS4_MAX_PADS];
	PS4PadSlots slots;
	int last_list_error = 0;
	uint64_t next_scan_usec = 0;
	bool initialized = false;

	void scan();
	void read(int p_device);
	void disconnect(int p_device);
	void close(int p_device);

public:
	void initialize();
	void process();
	void finish();
};

#endif
