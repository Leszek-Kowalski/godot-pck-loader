// SPDX-License-Identifier: MIT
#ifndef AUDIO_DRIVER_PS4_H
#define AUDIO_DRIVER_PS4_H

#include "core/os/mutex.h"
#include "core/os/thread.h"
#include "core/templates/safe_refcount.h"
#include "servers/audio/audio_driver.h"

class AudioDriverPS4 : public AudioDriver {
	static constexpr int FRAMES = 256;
	static constexpr int MIX_RATE = 48000;
	int port = -1;
	Mutex mutex;
	Thread thread;
	SafeFlag active;
	SafeFlag exit_thread;
	alignas(32) int32_t mix_buffer[FRAMES * 2] = {};
	alignas(32) int16_t output_buffer[FRAMES * 2] = {};
	static void thread_func(void *p_userdata);

public:
	const char *get_name() const override { return "PS4 AudioOut"; }
	Error init() override;
	void start() override { active.set(); }
	int get_mix_rate() const override { return MIX_RATE; }
	SpeakerMode get_speaker_mode() const override { return SPEAKER_MODE_STEREO; }
	// shortcut: one device buffer is an estimate, measure end-to-end latency on PS4 before rhythm calibration.
	float get_latency() override { return float(FRAMES) / MIX_RATE; }
	void lock() override { mutex.lock(); }
	void unlock() override { mutex.unlock(); }
	void finish() override;
	~AudioDriverPS4() override { finish(); }
};

#endif
