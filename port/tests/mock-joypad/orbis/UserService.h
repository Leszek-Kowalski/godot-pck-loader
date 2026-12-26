#pragma once
#include "console.h"
static constexpr uint32_t ORBIS_USER_SERVICE_ERROR_ALREADY_INITIALIZED = 0x80960003;
inline int sceUserServiceInitialize(void *) { return 0; }
inline int sceUserServiceGetInitialUser(int32_t *user) { *user = console().initial; return 0; }
inline int sceUserServiceGetLoginUserIdList(OrbisUserServiceLoginUserIdList *list) {
	if (console().list_error) {
		return console().list_error;
	}
	for (int i = 0; i < 4; i++) {
		list->userId[i] = console().logged_in[i];
	}
	return 0;
}
