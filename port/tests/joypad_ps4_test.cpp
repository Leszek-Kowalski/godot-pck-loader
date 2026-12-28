// Host check: clang++ -std=c++17 -I<stubs> joypad_ps4_test.cpp -o joypad-test
// Runs the real joypad_ps4.cpp against a fake console with up to four users.
#include "mock-joypad/console.h"
#include "../engine/ps4/joypad_ps4.cpp"
#include <cassert>
#include <cstdio>

static void second(JoypadPS4 &p_joypads) {
	OS::get_singleton()->now += 1000001;
	p_joypads.process();
}

int main() {
	FakeConsole &c = console();
	JoypadPS4 joypads;
	Input *in = Input::get_singleton();

	// The initial user is second in the login list but must still be player one.
	c.initial = 20;
	c.logged_in = { 10, 20, -1, -1 };
	c.pads[10].connected = c.pads[20].connected = true;
	joypads.initialize();
	joypads.process();
	assert(in->connected[0] && in->connected[1] && !in->connected[2]);
	assert(in->can_vibrate[0] && in->can_vibrate[1]);
	c.pads[20].buttons = ORBIS_PAD_BUTTON_CROSS;
	c.pads[10].buttons = ORBIS_PAD_BUTTON_SQUARE;
	c.pads[10].left_x = 255;
	joypads.process();
	assert(in->button[0][0] && !in->button[0][2] && !in->button[1][0] && in->button[1][2]);
	assert(in->axis[0][0] == 0.0f && in->axis[1][0] == 1.0f);

	// Two more people join while the game runs. One of them has no pad yet.
	c.logged_in = { 10, 20, 30, 40 };
	c.pads[30].connected = true;
	second(joypads);
	assert(in->connected[2] && !in->connected[3]);
	c.pads[40].connected = true;
	joypads.process();
	assert(in->connected[3]);

	// A lost pad frees only its own device and comes back in the same place.
	c.pads[10].connected = false;
	joypads.process();
	assert(in->connected[0] && !in->connected[1] && in->connected[2] && in->connected[3]);
	c.pads[10].connected = true;
	joypads.process();
	assert(in->connected[1]);

	// Logging out closes the handle, nobody else moves, and a new user takes the gap.
	c.logged_in = { 20, 30, 40, -1 };
	second(joypads);
	assert(!in->connected[1] && in->connected[0] && in->connected[2] && in->connected[3]);
	assert(c.open_handles() == 3);
	c.logged_in = { 20, 30, 40, 50 };
	c.pads[50].connected = true;
	second(joypads);
	assert(in->connected[1] && c.open_handles() == 4);

	// A failing read is retried, and a failing login list keeps working pads.
	c.pads[30].fail_read = true;
	joypads.process();
	assert(!in->connected[2] && in->connected[3]);
	c.pads[30].fail_read = false;
	c.list_error = -5;
	second(joypads);
	assert(in->connected[0] && in->connected[1] && in->connected[2] && in->connected[3]);

	// Vibration reaches only its own pad, ends on time and is repeated while it lasts.
	OS *os = OS::get_singleton();
	in->vibration[2] = { 0.5f, 1.0f, 0.25f, os->now };
	joypads.process();
	assert(c.pads[30].large == 255 && c.pads[30].small == 128 && c.pads[20].commands == 0 && c.pads[40].commands == 0);
	joypads.process();
	assert(c.pads[30].commands == 1);
	os->now += 250000;
	joypads.process();
	assert(c.pads[30].large == 0 && c.pads[30].small == 0 && c.pads[30].commands == 2);
	in->vibration[0] = { 0.0f, 0.001f, 0.0f, os->now };
	joypads.process();
	assert(c.pads[20].large == 1 && c.pads[20].small == 0 && c.pads[20].commands == 1);
	second(joypads);
	assert(c.pads[20].large == 1 && c.pads[20].commands == 2);
	c.pads[20].connected = false;
	joypads.process();
	c.pads[20].connected = true;
	joypads.process();
	assert(c.pads[20].commands == 3); // Still wanted after the pad came back.

	// A color reaches only its own pad, survives a reconnect and ends with the game.
	assert(in->features[0]->has_joy_light() && c.pads[20].light == -1);
	in->features[0]->set_joy_light({ 1.0f, 0.5f, 0.0f });
	joypads.process();
	assert(c.pads[20].light == 0xff8000 && c.pads[30].light == -1 && c.pads[40].light == -1);
	c.pads[20].connected = false;
	joypads.process();
	c.pads[20].light = 0x0000ff; // The console chose its own color for the pad that came back.
	c.pads[20].connected = true;
	joypads.process();
	assert(c.pads[20].light == 0xff8000);

	joypads.finish();
	assert(c.pads[20].light == -1);
	assert(c.pads[20].large == 0); // No pad may keep buzzing after the game.
	assert(c.open_handles() == 0 && !in->connected[0] && !in->connected[3]);

	// Without a login list the initial user still gets a pad, as before this change.
	JoypadPS4 single;
	single.initialize();
	second(single);
	assert(in->connected[0] && !in->connected[1] && c.open_handles() == 1);
	single.finish();
	puts("PS4 joypad PASS: four users, stable devices, late join, logout, reconnect, read and list errors, vibration, light bar");
}
