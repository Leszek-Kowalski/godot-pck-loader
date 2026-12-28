// SPDX-License-Identifier: MIT
#include "os_ps4.h"
#include "pack_ps4.h"
#include "core/profiling/profiling.h"
#include "main/main.h"
#ifdef VULKAN_ENABLED
#include "psvr/xr_interface_psvr.h"
#endif

#include <orbis/libkernel.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <string.h>
#include <vector>

int main(int argc, char **argv) {
	if ((mkdir("/data/opensaber", 0700) != 0 && errno != EEXIST) ||
			(mkdir("/data/opensaber/godot", 0755) != 0 && errno != EEXIST) ||
			(mkdir("/data/godot-4.8-userdata", 0755) != 0 && errno != EEXIST) ||
			(mkdir("/data/godot-4.8-userdata/bundled", 0755) != 0 && errno != EEXIST)) {
		perror("Cannot create Godot diagnostics directory");
		return EXIT_FAILURE;
	}
	// FTP runs under a different UID and needs read/traverse access to diagnostics.
	int mode_result = sceKernelChmod("/data/opensaber/godot", 0755);
	if (mode_result != 0) {
		fprintf(stderr, "Cannot enable FTP log access: 0x%x\n", mode_result);
	}
	// Bootstrap stages only; engine/script diagnostics use Godot's rotated file logger.
	// shortcut: boot.log is append-only, bound its size before repeated unattended console tests.
#ifdef PS4_STANDALONE_GAME
	FILE *boot = fopen("/data/opensaber/godot/opensaber-boot.log", "a");
#else
	FILE *boot = fopen("/data/godot-4.8-userdata/boot.log", "a");
#endif
	if (!boot) {
		perror("Cannot open Godot bootstrap log");
		return EXIT_FAILURE;
	}
	fprintf(boot, "\nGodot/OpenOrbis runtime bring-up, time=%lld, argc=%d\n", (long long)time(nullptr), argc);
	fflush(boot);
	std::vector<char *> arguments;
	bool explicit_pack = false;
	for (int i = 1; argv && i < argc; ++i) {
		arguments.push_back(argv[i]);
		explicit_pack |= strcmp(argv[i], "--main-pack") == 0;
	}
	PS4PackSelection selected;
#ifdef PS4_STANDALONE_GAME
	selected.user_dir = "/data/opensaber/game";
	selected.message = "Open Saber bundled game (OSAB00001)";
	if (mkdir(selected.user_dir.c_str(), 0755) != 0 && errno != EEXIST) {
		perror("Cannot create Open Saber userdata directory");
		fclose(boot);
		return EXIT_FAILURE;
	}
#else
	if (!explicit_pack) {
		selected = ps4_select_pack("/data/godot-4.8-games", "/data/godot-4.8-userdata");
	}
#endif
	char pack_option[] = "--main-pack";
	char log_option[] = "--log-file";
	std::string log_path = selected.user_dir + "/logs/godot.log";
	if (selected.external) {
		arguments.push_back(pack_option);
		arguments.push_back(selected.pack.data());
		arguments.push_back(log_option);
		arguments.push_back(log_path.data());
	}
	fprintf(boot, "PCK: %s; path=%s; userdata=%s\n", explicit_pack ? "Explicit CLI pack" : selected.message.c_str(),
			explicit_pack ? "(explicit --main-pack)" : selected.pack.c_str(), selected.user_dir.c_str());
	fflush(boot);
#ifndef PS4_STANDALONE_GAME
	if (!explicit_pack && !selected.external && setenv("GODOT_PS4_PACK_STATUS", selected.message.c_str(), 1) != 0) {
		fprintf(boot, "Cannot expose pack rejection to fallback HUD\n");
		fflush(boot);
	}
#endif
	godot_init_profiler();
	OS_PS4 os(String::utf8(selected.user_dir.c_str()));
	const char *executable = argc > 0 && argv && argv[0] ? argv[0] : "/app0/eboot.bin";
	Error err = Main::setup(executable, (int)arguments.size(), arguments.data());
	fprintf(boot, "Main::setup returned %d\n", (int)err);
	fflush(boot);
	if (err != OK) {
		fclose(boot);
		return err == ERR_HELP ? EXIT_SUCCESS : EXIT_FAILURE;
	}
#ifdef PS4_STANDALONE_GAME
	if (!getenv("GODOT_PS4_USER_ID")) {
		fprintf(boot, "Cannot identify the launch account; refusing shared profile access.\n");
		Main::cleanup();
		fclose(boot);
		return EXIT_FAILURE;
	}
#endif
#ifdef VULKAN_ENABLED
	register_psvr_interface();
#endif
	if (Main::start() == EXIT_SUCCESS) {
		fprintf(boot, "Entering Godot main loop\n");
		fflush(boot);
		os.run();
	} else {
		os.set_exit_code(EXIT_FAILURE);
	}
#ifdef VULKAN_ENABLED
	unregister_psvr_interface();
#endif
	Main::cleanup();
	fprintf(boot, "Shutdown, exit=%d\n", os.get_exit_code());
	fclose(boot);
	godot_cleanup_profiler();
	return os.get_exit_code();
}
