// SPDX-License-Identifier: MIT
#ifndef PS4_PADS_H
#define PS4_PADS_H

#include "core/object/class_db.h"
#include "core/object/object.h"
#include "joypad_ps4.h"

// The "PS4Pads" engine singleton. Godot 4.3 has no Input.set_joy_light() yet, so games call it here.
class PS4Pads : public Object {
	GDCLASS(PS4Pads, Object);

	JoypadPS4 *joypads = nullptr;

protected:
	static void _bind_methods() {
		ClassDB::bind_method(D_METHOD("set_joy_light", "device", "color"), &PS4Pads::set_joy_light);
	}

public:
	void set_joy_light(int p_device, const Color &p_color) {
		if (joypads) {
			joypads->set_light(p_device, p_color.srgb_to_linear());
		}
	}
	PS4Pads() {}
	explicit PS4Pads(JoypadPS4 *p_joypads) : joypads(p_joypads) {}
};

#endif
