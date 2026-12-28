// SPDX-License-Identifier: MIT
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

// On the console, libkernel's access() does not find files that exist. Godot 4.8 asks it in
// FileAccess::exists(), where 4.3 opened the file, so without this the engine sees no saved files or shader caches.
// shortcut: checks mode bits of any user class; the open itself still reports a real refusal.
extern "C" int access(const char *p_path, int p_mode) {
	struct stat info;
	if (stat(p_path, &info) != 0) {
		return -1;
	}
	if (((p_mode & R_OK) && !(info.st_mode & 0444)) || ((p_mode & W_OK) && !(info.st_mode & 0222)) ||
			((p_mode & X_OK) && !(info.st_mode & 0111))) {
		errno = EACCES;
		return -1;
	}
	return 0;
}
