// SPDX-License-Identifier: MIT
#include "os_ps4.h"
#include "random_ps4.h"
#include "ip_ps4.h"
#include "profile_ps4.h"
#include <orbis/UserService.h>
#include <orbis/SystemService.h>
#include <stdlib.h>
#include "main/main.h"
#include "core/config/engine.h"
#include "core/os/main_loop.h"
#include "servers/display_server.h"
#ifdef VULKAN_ENABLED
#include "display_server_ps4.h"
#endif
#include <orbis/Sysmodule.h>
#include <orbis/Net.h>
#include <orbis/NetCtl.h>
#include <orbis/libkernel.h>
#include <orbis/_types/errors.h>

OS_PS4::OS_PS4(const String &p_user_data_dir) :
		user_data_dir(p_user_data_dir) {
#ifdef VULKAN_ENABLED
	DisplayServerPS4::register_driver();
#endif
	random_ready = sceSysmoduleIsLoaded(ORBIS_SYSMODULE_RANDOM) == 0;
	if (!random_ready) {
		random_ready = sceSysmoduleLoadModule(ORBIS_SYSMODULE_RANDOM) == 0;
	}
	AudioDriverManager::add_driver(&audio_driver);
}

Error OS_PS4::get_entropy(uint8_t *r_buffer, int p_bytes) {
	if (p_bytes < 0 || (!r_buffer && p_bytes != 0)) {
		return ERR_INVALID_PARAMETER;
	}
	if (p_bytes == 0) {
		return OK;
	}
	if (!random_ready) {
		return ERR_UNAVAILABLE;
	}
	return ps4_fill_entropy(r_buffer, p_bytes) ? OK : FAILED;
}

void OS_PS4::delay_usec(uint32_t p_usec) const {
	// Use the native timer instead of the SDK's POSIX syscall path.
	const uint64_t start = get_ticks_usec();
	uint32_t remaining = p_usec;
	while (static_cast<uint32_t>(sceKernelUsleep(remaining)) == ORBIS_KERNEL_ERROR_EINTR) {
		const uint64_t elapsed = get_ticks_usec() - start;
		if (elapsed >= p_usec) {
			return;
		}
		remaining = p_usec - static_cast<uint32_t>(elapsed);
	}
}

void OS_PS4::initialize() {
	OS_Unix::initialize_core();
	IPPS4::make_default();
#ifdef PS4_STANDALONE_GAME
	unsetenv("GODOT_PS4_USER_ID");
	sceUserServiceInitialize(nullptr); // Audio/pad may already have initialized the shared service.
	int32_t user = -1;
	char profile[9]{};
	const int user_result = sceUserServiceGetInitialUser(&user);
	if (ps4_profile_id(user_result, user, profile) && setenv("GODOT_PS4_USER_ID", profile, 1) != 0) {
		ERR_PRINT("Cannot expose the PS4 account profile.");
	}
#endif
	int rc = sceNetInit();
	if (rc != 0) {
		WARN_PRINT(vformat("PS4 sceNetInit returned %d", rc));
	}
	rc = sceNetCtlInit();
	if (rc != 0) {
		WARN_PRINT(vformat("PS4 sceNetCtlInit returned %d", rc));
	}
}

void OS_PS4::initialize_joypads() {
	joypads.initialize();
	GDREGISTER_ABSTRACT_CLASS(PS4Pads);
	pads_api = memnew(PS4Pads(&joypads));
	Engine::get_singleton()->add_singleton(Engine::Singleton("PS4Pads", pads_api));
}

void OS_PS4::finalize() {
	if (pads_api) {
		memdelete(pads_api);
		pads_api = nullptr;
	}
	joypads.finish();
	delete_main_loop();
}

void OS_PS4::set_main_loop(MainLoop *p_main_loop) {
	main_loop = p_main_loop;
}

void OS_PS4::delete_main_loop() {
	if (main_loop) {
		memdelete(main_loop);
		main_loop = nullptr;
	}
}

bool OS_PS4::_check_internal_feature_support(const String &p_feature) {
	return p_feature == "ps4";
}

void OS_PS4::run() {
	if (!main_loop) {
		return;
	}
	print_line("PS4 main loop: tree initialize begin");
	main_loop->initialize();
	print_line("PS4 main loop: tree initialize complete; processing frames");
	bool splash_pending = true;
	while (true) {
		joypads.process();
		DisplayServer::get_singleton()->process_events();
		if (Main::iteration()) {
			break;
		}
		if (splash_pending) {
			// Shell pic1 is an OS overlay, independent of Godot's boot image/canvas.
			sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
			const int result = sceSystemServiceHideSplashScreen();
			if (result < 0) {
				ERR_PRINT(vformat("PS4 cannot dismiss the system splash: 0x%08x", result));
			} else {
				print_line("PS4 system splash dismissed after first frame.");
			}
			splash_pending = false;
		}
	}
	main_loop->finalize();
}
