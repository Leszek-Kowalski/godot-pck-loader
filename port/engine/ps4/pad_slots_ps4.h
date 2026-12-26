// SPDX-License-Identifier: MIT
#ifndef PAD_SLOTS_PS4_H
#define PAD_SLOTS_PS4_H

#include <stdint.h>

static constexpr int PS4_MAX_PADS = 4;
static constexpr int32_t PS4_NO_USER = -1;

// Keeps every logged-in user on the same Godot device for as long as they stay
// logged in. The user who started the app always gets a slot before the others.
struct PS4PadSlots {
	int32_t users[PS4_MAX_PADS] = { PS4_NO_USER, PS4_NO_USER, PS4_NO_USER, PS4_NO_USER };

	int find(int32_t p_user) const {
		for (int i = 0; i < PS4_MAX_PADS; i++) {
			if (users[i] == p_user) {
				return i;
			}
		}
		return -1;
	}

	void add(int32_t p_user) {
		if (p_user == PS4_NO_USER || find(p_user) >= 0) {
			return;
		}
		const int free_slot = find(PS4_NO_USER);
		if (free_slot >= 0) {
			users[free_slot] = p_user;
		}
	}

	// Returns a bit mask of slots whose user logged out; the caller closes those pads.
	uint32_t update(int32_t p_initial_user, const int32_t (&p_logged_in)[PS4_MAX_PADS]) {
		uint32_t released = 0;
		for (int i = 0; i < PS4_MAX_PADS; i++) {
			if (users[i] == PS4_NO_USER) {
				continue;
			}
			bool present = false;
			for (int32_t user : p_logged_in) {
				present = present || user == users[i];
			}
			if (!present) {
				users[i] = PS4_NO_USER;
				released |= 1u << i;
			}
		}
		for (int32_t user : p_logged_in) {
			if (user == p_initial_user) {
				add(user);
			}
		}
		for (int32_t user : p_logged_in) {
			add(user);
		}
		return released;
	}
};

#endif
