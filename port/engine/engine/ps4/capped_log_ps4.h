// SPDX-License-Identifier: MIT
#pragma once

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/stat.h>
#include <string>

// Logs that cannot fill the console. A log over its limit ends with one last line, and the log
// of the previous run is kept next to it, so a crash can still be read after the next start.

constexpr size_t PS4_LOG_LIMIT = 1024 * 1024;
constexpr long PS4_BOOT_LOG_LIMIT = 256 * 1024;

class PS4CappedLog {
	FILE *file = nullptr;
	size_t written = 0;
	size_t limit;

public:
	explicit PS4CappedLog(const std::string &p_path, size_t p_limit = PS4_LOG_LIMIT) :
			limit(p_limit) {
		const size_t dot = p_path.rfind('.');
		rename(p_path.c_str(), (p_path.substr(0, dot) + "-previous" + p_path.substr(dot)).c_str());
		file = fopen(p_path.c_str(), "wb");
	}
	~PS4CappedLog() {
		if (file) {
			fclose(file);
		}
	}
	PS4CappedLog(const PS4CappedLog &) = delete;
	PS4CappedLog &operator=(const PS4CappedLog &) = delete;

	void write(const char *p_format, va_list p_list) __attribute__((format(printf, 2, 0))) {
		if (!file) {
			return;
		}
		char line[4096];
		const int wanted = vsnprintf(line, sizeof(line), p_format, p_list);
		if (wanted <= 0) {
			return;
		}
		const size_t size = size_t(wanted) < sizeof(line) ? size_t(wanted) : sizeof(line) - 1;
		if (written + size > limit) {
			fputs("\nThe log is full, the rest of this run is not recorded.\n", file);
			fclose(file);
			file = nullptr;
			return;
		}
		written += fwrite(line, 1, size, file);
		// A crash must not lose the last lines.
		fflush(file);
	}
};

// Starts gather in the boot log. It begins again once it is over the limit.
inline FILE *ps4_open_boot_log(const char *p_path, long p_limit = PS4_BOOT_LOG_LIMIT) {
	struct stat info = {};
	const bool full = stat(p_path, &info) == 0 && info.st_size > p_limit;
	return fopen(p_path, full ? "w" : "a");
}
