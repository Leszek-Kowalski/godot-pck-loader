#pragma once
#include <string>
typedef std::string String;
template <class... A> String vformat(const char *p_format, A...) { return p_format; }
inline void print_line(const String &) {}
#define WARN_PRINT(m) ((void)(m))
#define ERR_FAIL_COND_MSG(c, m) if (c) { (void)(m); return; }
enum class JoyButton { SDL_MAX = 21 };
enum class JoyAxis { LEFT_X, LEFT_Y, RIGHT_X, RIGHT_Y, TRIGGER_LEFT, TRIGGER_RIGHT };
struct Input {
	bool connected[8] = {};
	bool button[8][21] = {};
	float axis[8][6] = {};
	static Input *get_singleton() { static Input input; return &input; }
	void add_joy_mapping(const String &) {}
	void joy_connection_changed(int d, bool on, const String &, const String & = "") { connected[d] = on; }
	void joy_button(int d, JoyButton b, bool on) { button[d][(int)b] = on; }
	void joy_axis(int d, JoyAxis a, float v) { axis[d][(int)a] = v; }
};
