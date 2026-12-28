#pragma once
#include <cstdint>
#include <string>
typedef std::string String;
template <class... A> String vformat(const char *p_format, A...) { return p_format; }
inline void print_line(const String &) {}
#define WARN_PRINT(m) ((void)(m))
#define ERR_FAIL_COND_MSG(c, m) if (c) { (void)(m); return; }
enum class JoyButton { SDL_MAX = 26 };
enum class JoyAxis { LEFT_X, LEFT_Y, RIGHT_X, RIGHT_Y, TRIGGER_LEFT, TRIGGER_RIGHT };
struct Vector2 {
	float x = 0, y = 0;
};
struct Color {
	float r = 0, g = 0, b = 0, a = 1;
};
struct Input {
	struct JoypadFeatures {
		virtual ~JoypadFeatures() {}
		virtual bool has_joy_vibration() const { return false; }
		virtual bool has_joy_light() const { return false; }
		virtual void set_joy_light(const Color &) {}
	};
	JoypadFeatures *features[8] = {};
	bool can_vibrate[8] = {};
	void set_joy_features(int d, JoypadFeatures *f) {
		features[d] = f;
		can_vibrate[d] = f->has_joy_vibration();
	}
	struct { float weak = 0, strong = 0, duration = 0; uint64_t started = 0; } vibration[8];
	Vector2 get_joy_vibration_strength(int d) { return { vibration[d].weak, vibration[d].strong }; }
	float get_joy_vibration_duration(int d) { return vibration[d].duration; }
	uint64_t get_joy_vibration_timestamp(int d) { return vibration[d].started; }
	bool connected[8] = {};
	bool button[8][21] = {};
	float axis[8][6] = {};
	static Input *get_singleton() { static Input input; return &input; }
	void add_joy_mapping(const String &) {}
	void joy_connection_changed(int d, bool on, const String &, const String & = "") { connected[d] = on; }
	void joy_button(int d, JoyButton b, bool on) { button[d][(int)b] = on; }
	void joy_axis(int d, JoyAxis a, float v) { axis[d][(int)a] = v; }
};
