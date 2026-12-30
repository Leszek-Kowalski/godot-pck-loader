// SPDX-License-Identifier: MIT
// Host test: c++ -std=c++17 -Wall -Wextra capped_log_test.cpp -o /tmp/capped_log_test && /tmp/capped_log_test
#include "../engine/ps4/capped_log_ps4.h"

#undef NDEBUG
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void say(PS4CappedLog &p_log, const char *p_format, ...) {
	va_list list;
	va_start(list, p_format);
	p_log.write(p_format, list);
	va_end(list);
}

static long size_of(const std::string &p_path) {
	struct stat info = {};
	return stat(p_path.c_str(), &info) == 0 ? long(info.st_size) : -1;
}

int main() {
	char folder[] = "/tmp/capped_log_XXXXXX";
	assert(mkdtemp(folder));
	const std::string path = std::string(folder) + "/godot.log", old = std::string(folder) + "/godot-previous.log";
	{
		PS4CappedLog log(path, 1000);
		for (int i = 0; i < 100000; ++i) {
			say(log, "ERROR in frame %d\n", i);
		}
	}
	assert(size_of(path) > 900 && size_of(path) < 1100 && size_of(old) == -1);
	{
		PS4CappedLog log(path, 1000);
		say(log, "%s", std::string(9000, 'x').c_str()); // longer than the buffer and than the limit
	}
	assert(size_of(old) > 900 && size_of(path) < 100);
	{
		PS4CappedLog log(path, 1000);
		say(log, "second run\n");
	}
	assert(size_of(path) == 11 && size_of(old) < 100); // two files at most
	PS4CappedLog nowhere("/no/such/folder/godot.log");
	say(nowhere, "nothing happens\n");

	const std::string boot = std::string(folder) + "/boot.log";
	for (int i = 0; i < 500; ++i) {
		FILE *file = ps4_open_boot_log(boot.c_str(), 1000);
		assert(file);
		fprintf(file, "start number %d of the application\n", i);
		fclose(file);
		assert(size_of(boot) < 1100);
	}
	puts("capped log: OK");
	return 0;
}
