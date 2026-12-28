// SPDX-License-Identifier: MIT
#ifndef PACK_PS4_H
#define PACK_PS4_H

#include <string>

struct PS4PackSelection {
	std::string pack = "/app0/eboot.pck";
	std::string user_dir = "/data/godot-4.8-userdata/bundled";
	std::string message = "No launch.txt selection; using bundled demo";
	bool external = false;
};

PS4PackSelection ps4_select_pack(const std::string &p_games_root, const std::string &p_user_root);

#endif
