// Just enough Godot and console to compile and run joypad_ps4.cpp on a host.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <orbis/_types/pad.h>
#include <orbis/_types/user.h>

struct FakePad {
	bool connected = false;
	bool fail_read = false;
	uint32_t buttons = 0;
	uint8_t left_x = 128;
	uint8_t large = 0, small = 0;
	int commands = 0;
	int light = -1; // RGB set by the game, or -1 for the console's own color.
};

struct FakeConsole {
	int32_t initial = -1;
	std::array<int32_t, 4> logged_in = { -1, -1, -1, -1 };
	int list_error = 0;
	std::map<int32_t, FakePad> pads;
	std::map<int, int32_t> handles;
	int next_handle = 100;
	int open_handles() const { return (int)handles.size(); }
};

inline FakeConsole &console() {
	static FakeConsole c;
	return c;
}
