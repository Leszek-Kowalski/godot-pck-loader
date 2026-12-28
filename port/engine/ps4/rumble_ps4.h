// SPDX-License-Identifier: MIT
#ifndef RUMBLE_PS4_H
#define RUMBLE_PS4_H

#include <stdint.h>

// Turns Godot's "start with strength and duration" into motor levels for one pad.
struct PS4Rumble {
	// The console stops the motors by itself after a few seconds without a new command.
	static constexpr uint64_t REPEAT_USEC = 1000000;

	uint8_t large = 0; // Left motor, slow and strong.
	uint8_t small = 0; // Right motor, fast and weak.
	uint64_t next_send_usec = 0;

	static uint8_t level(float p_strength) {
		if (!(p_strength > 0.0f)) {
			return 0;
		}
		const int value = static_cast<int>(p_strength * 255.0f + 0.5f);
		return static_cast<uint8_t>(value < 1 ? 1 : (value > 255 ? 255 : value));
	}

	// Returns true when the pad needs a new command. Duration 0 means "until stopped".
	bool update(uint64_t p_now, uint64_t p_started, float p_weak, float p_strong, float p_duration) {
		const bool over = p_duration > 0.0f && p_now >= p_started + static_cast<uint64_t>(p_duration * 1000000.0f);
		const uint8_t new_large = over ? 0 : level(p_strong);
		const uint8_t new_small = over ? 0 : level(p_weak);
		const bool changed = new_large != large || new_small != small;
		const bool running = new_large != 0 || new_small != 0;
		if (!changed && !(running && p_now >= next_send_usec)) {
			return false;
		}
		large = new_large;
		small = new_small;
		next_send_usec = p_now + REPEAT_USEC;
		return true;
	}
};

#endif
