// SPDX-License-Identifier: MIT
#define access ps4_access
#include "../engine/ps4/access_ps4.cpp"
#undef access

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>

int main() {
	char path[] = "/tmp/ps4-access-XXXXXX";
	const int file = mkstemp(path);
	assert(file >= 0);
	assert(fchmod(file, 0444) == 0);
	assert(ps4_access(path, F_OK) == 0 && ps4_access(path, R_OK) == 0 && ps4_access("/tmp", F_OK) == 0);
	assert(ps4_access(path, W_OK) == -1 && errno == EACCES);
	close(file);
	unlink(path);
	assert(ps4_access(path, F_OK) == -1 && errno == ENOENT);
	puts("PS4 access PASS: files, folders, mode bits, missing file");
}
