#pragma once
#include "console.h"
inline int scePadInit() { return 0; }
inline int scePadOpen(int32_t user, int, int, void *) {
	for (auto &h : console().handles) {
		if (h.second == user) {
			return -2; // Already open, as on the console.
		}
	}
	console().handles[console().next_handle] = user;
	return console().next_handle++;
}
inline int scePadClose(int handle) { return console().handles.erase(handle) ? 0 : -1; }
inline int scePadReadState(int handle, OrbisPadData *data) {
	const FakePad &pad = console().pads[console().handles.at(handle)];
	if (pad.fail_read) {
		return -3;
	}
	data->connected = pad.connected;
	data->buttons = pad.buttons;
	data->leftStick.x = pad.left_x;
	data->leftStick.y = data->rightStick.x = data->rightStick.y = 128;
	return 0;
}
inline int scePadSetVibration(int handle, const OrbisPadVibeParam *param) {
	FakePad &pad = console().pads[console().handles.at(handle)];
	pad.large = param->lgMotor;
	pad.small = param->smMotor;
	pad.commands++;
	return 0;
}
inline int scePadSetLightBar(int handle, OrbisPadColor *color) {
	console().pads[console().handles.at(handle)].light = color->r << 16 | color->g << 8 | color->b;
	return 0;
}
inline int scePadResetLightBar(int handle) {
	console().pads[console().handles.at(handle)].light = -1;
	return 0;
}
