// SPDX-License-Identifier: MIT
#include "joypad_ps4.h"
#include "pad_state_ps4.h"
#include "core/input/input.h"
#include "core/os/os.h"
#include <orbis/Pad.h>
#include <orbis/UserService.h>

static constexpr const char *PAD_GUID = "5053344e41544956454453340000000000";
static_assert(ORBIS_USER_SERVICE_MAX_LOGIN_USERS == PS4_MAX_PADS, "Unexpected login list size");
static_assert(sizeof(OrbisPadData) == 120, "Unexpected native Pad ABI");
static_assert(sizeof(PS4_PAD_BUTTON_MASKS) / sizeof(uint32_t) == static_cast<size_t>(JoyButton::SDL_MAX), "Button map size mismatch");

void JoypadPS4::initialize() {
	int rc = sceUserServiceInitialize(nullptr);
	ERR_FAIL_COND_MSG(rc != 0 && rc != static_cast<int>(ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED),
			vformat("PS4 Pad UserService initialization failed: %d", rc));
	rc = scePadInit();
	ERR_FAIL_COND_MSG(rc != 0, vformat("PS4 Pad initialization failed: %d", rc));
	Input::get_singleton()->add_joy_mapping(String(PAD_GUID) + ",Native DualShock 4,"
			"a:b0,b:b1,x:b2,y:b3,back:b4,guide:b5,start:b6,leftstick:b7,rightstick:b8,"
			"leftshoulder:b9,rightshoulder:b10,dpup:b11,dpdown:b12,dpleft:b13,dpright:b14,"
			"touchpad:b20,leftx:a0,lefty:a1,rightx:a2,righty:a3,lefttrigger:a4,righttrigger:a5,");
	initialized = true;
	print_line("PS4 native DS4 input initialized; waiting for controllers of logged-in users.");
}

void JoypadPS4::disconnect(int p_device) {
	Pad &pad = pads[p_device];
	if (pad.connected && Input::get_singleton()) {
		Input::get_singleton()->joy_connection_changed(p_device, false, "");
		print_line(vformat("PS4 DS4 %d disconnected; input states released.", p_device));
	}
	pad.connected = false;
	pad.rumble = PS4Rumble();
}

void JoypadPS4::close(int p_device) {
	Pad &pad = pads[p_device];
	if (pad.rumble.large || pad.rumble.small) {
		pad.rumble = PS4Rumble();
		send_rumble(p_device);
	}
	disconnect(p_device);
	if (pad.handle >= 0) {
		if (pad.has_light) {
			scePadResetLightBar(pad.handle);
		}
		scePadClose(pad.handle);
	}
	pad = Pad();
}

// Once a second: follow logins and logouts, then open pads that are still missing.
void JoypadPS4::scan() {
	int initial_user = PS4_NO_USER;
	sceUserServiceGetInitialUser(&initial_user);
	OrbisUserServiceLoginUserIdList list = { { PS4_NO_USER, PS4_NO_USER, PS4_NO_USER, PS4_NO_USER } };
	const int rc = sceUserServiceGetLoginUserIdList(&list);
	if (rc != 0) {
		if (rc != last_list_error) {
			WARN_PRINT(vformat("PS4 login list failed: %d; using the initial user only", rc));
			last_list_error = rc;
		}
		// Keep pads that already work and fall back to the old single-user behavior.
		slots.add(initial_user);
	} else {
		last_list_error = 0;
		const uint32_t released = slots.update(initial_user, list.userId);
		for (int i = 0; i < PS4_MAX_PADS; i++) {
			if (released & (1u << i)) {
				close(i);
			}
		}
	}
	for (int i = 0; i < PS4_MAX_PADS; i++) {
		Pad &pad = pads[i];
		if (slots.users[i] == PS4_NO_USER || pad.handle >= 0) {
			continue;
		}
		const int handle = scePadOpen(slots.users[i], ORBIS_PAD_PORT_TYPE_STANDARD, 0, nullptr);
		if (handle >= 0) {
			pad.handle = handle;
			pad.last_open_error = 0;
		} else if (handle != pad.last_open_error) {
			WARN_PRINT(vformat("PS4 DS4 %d open failed: %d", i, handle));
			pad.last_open_error = handle;
		}
	}
}

void JoypadPS4::read(int p_device) {
	Pad &pad = pads[p_device];
	OrbisPadData data = {};
	const int rc = scePadReadState(pad.handle, &data);
	if (rc < 0) {
		close(p_device);
		WARN_PRINT(vformat("PS4 DS4 %d read failed: %d; retrying", p_device, rc));
		return;
	}
	if (!data.connected) {
		disconnect(p_device);
		return;
	}
	Input *input = Input::get_singleton();
	if (!pad.connected) {
		input->joy_connection_changed(p_device, true, "Native DualShock 4", PAD_GUID);
		pad.connected = true;
		pad.light_changed = pad.has_light; // A pad that comes back has forgotten its color.
		print_line(vformat("PS4 DS4 connected as Godot joypad %d.", p_device));
	}
	for (size_t i = 0; i < static_cast<size_t>(JoyButton::SDL_MAX); i++) {
		if (PS4_PAD_BUTTON_MASKS[i]) {
			input->joy_button(p_device, static_cast<JoyButton>(i), (data.buttons & PS4_PAD_BUTTON_MASKS[i]) != 0);
		}
	}
	input->joy_axis(p_device, JoyAxis::LEFT_X, ps4_stick_axis(data.leftStick.x));
	input->joy_axis(p_device, JoyAxis::LEFT_Y, ps4_stick_axis(data.leftStick.y));
	input->joy_axis(p_device, JoyAxis::RIGHT_X, ps4_stick_axis(data.rightStick.x));
	input->joy_axis(p_device, JoyAxis::RIGHT_Y, ps4_stick_axis(data.rightStick.y));
	input->joy_axis(p_device, JoyAxis::TRIGGER_LEFT, ps4_trigger_axis(data.analogButtons.l2));
	input->joy_axis(p_device, JoyAxis::TRIGGER_RIGHT, ps4_trigger_axis(data.analogButtons.r2));
}

void JoypadPS4::send_rumble(int p_device) {
	Pad &pad = pads[p_device];
	OrbisPadVibeParam param = {};
	param.lgMotor = pad.rumble.large;
	param.smMotor = pad.rumble.small;
	const int rc = scePadSetVibration(pad.handle, &param);
	if (rc != pad.last_rumble_error) {
		pad.last_rumble_error = rc;
		if (rc < 0) {
			WARN_PRINT(vformat("PS4 DS4 %d vibration failed: %d", p_device, rc));
		}
	}
}

void JoypadPS4::set_light(int p_device, const Color &p_linear) {
	if (p_device < 0 || p_device >= PS4_MAX_PADS || !pads[p_device].connected) {
		return;
	}
	pads[p_device].light = p_linear;
	pads[p_device].has_light = pads[p_device].light_changed = true;
}

void JoypadPS4::send_light(int p_device) {
	Pad &pad = pads[p_device];
	pad.light_changed = false;
	OrbisPadColor color = { PS4Rumble::level(pad.light.r), PS4Rumble::level(pad.light.g), PS4Rumble::level(pad.light.b), 255 };
	const int rc = scePadSetLightBar(pad.handle, &color);
	if (rc != pad.last_light_error) {
		pad.last_light_error = rc;
		if (rc < 0) {
			WARN_PRINT(vformat("PS4 DS4 %d light bar failed: %d", p_device, rc));
		}
	}
}

void JoypadPS4::vibrate(int p_device, uint64_t p_now) {
	Input *input = Input::get_singleton();
	const Vector2 strength = input->get_joy_vibration_strength(p_device); // x is weak, y is strong.
	if (pads[p_device].rumble.update(p_now, input->get_joy_vibration_timestamp(p_device),
				strength.x, strength.y, input->get_joy_vibration_duration(p_device))) {
		send_rumble(p_device);
	}
}

void JoypadPS4::process() {
	if (!initialized) {
		return;
	}
	const uint64_t now = OS::get_singleton()->get_ticks_usec();
	if (now >= next_scan_usec) {
		next_scan_usec = now + 1000000;
		scan();
	}
	for (int i = 0; i < PS4_MAX_PADS; i++) {
		if (pads[i].handle >= 0) {
			read(i);
		}
		if (pads[i].connected) {
			vibrate(i, now);
			if (pads[i].light_changed) {
				send_light(i);
			}
		}
	}
}

void JoypadPS4::finish() {
	for (int i = 0; i < PS4_MAX_PADS; i++) {
		close(i);
	}
	initialized = false;
}
