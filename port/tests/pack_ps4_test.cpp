// SPDX-License-Identifier: MIT
#include "../engine/ps4/pack_ps4.h"

#include <assert.h>
#include <stdint.h>
#include <stdlib.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;

static void write(const fs::path &path, const std::string &text) {
	std::ofstream output(path, std::ios::binary);
	output.write(text.data(), text.size());
	assert(output.good());
}

static std::string header(uint32_t major = 4, uint32_t minor = 8, uint32_t flags = 2) {
	std::string bytes(140, '\0');
	auto word = [&](size_t offset, uint32_t value) {
		for (int i = 0; i < 4; ++i) bytes[offset + i] = char(value >> (i * 8));
	};
	word(0, 0x43504447); word(4, 2); word(8, major); word(12, minor);
	word(20, flags); word(24, 140); word(96, 1);
	return bytes; // Synthetic header/index placeholder, not a runnable game.
}

static std::string new_header(uint32_t version, uint32_t index = 112) {
	std::string bytes = header();
	bytes[4] = char(version);
	bytes[96] = 0; // Reserved since v3.
	bytes[24] = 112;
	bytes[32] = char(index);
	return bytes;
}

int main(int argc, char **argv) {
	std::string temporary = fs::temp_directory_path().string() + "/ps4-pack-test-XXXXXX";
	const char *base = mkdtemp(temporary.data());
	assert(base);
	const fs::path root(base), games = root / "games", data = root / "userdata";
	fs::create_directories(games / "Squash The Creeps");
	const fs::path config = games / "launch.txt", pack = games / "Squash The Creeps/game.pck";
	const std::string relative = "Squash The Creeps/game.pck";
	auto select = [&]() { return ps4_select_pack(games.string(), data.string()); };
	auto fallback = [&]() {
		auto result = select();
		assert(!result.external && result.pack == "/app0/eboot.pck" && result.user_dir == "/data/godot-4.8-userdata/bundled");
	};
	fallback();
	write(config, ""); fallback();
	write(pack, header());
	for (const auto &text : {relative, relative + "\n", "\xef\xbb\xbf  " + relative + " \r\n"}) {
		write(config, text);
		auto result = select();
		assert(result.external && result.pack == pack.string());
		assert(result.user_dir == (data / relative).string() && fs::is_directory(result.user_dir));
	}
	write(data / relative / "save.dat", "do not erase");
	assert(select().external && fs::file_size(data / relative / "save.dat") == 12);
	for (const auto &text : std::vector<std::string>{"../escape.pck", "/absolute.pck", "./a.pck", "a//b.pck", "a/../b.pck", "a\\b.pck", "a:b.pck", "a.pck\nother.pck", "game.zip", "missing.pck", std::string("bad\0.pck", 8), std::string(1025, 'x')}) {
		write(config, text); fallback();
	}
	write(config, relative);
	for (const auto &contents : {std::string(), std::string("GDPC"), std::string(140, 'x'), header(5), header(4, 9), header(3), header(4, 8, 1), header(4, 8, 4), new_header(5), new_header(4, 0), new_header(4, 139), header().substr(0, 100)}) {
		write(pack, contents); fallback();
	}
	for (size_t offset : {4, 24, 96}) {
		auto corrupt = header(); corrupt[offset] = char(255);
		write(pack, corrupt); fallback();
	}
	auto legacy = header(3, 5);
	legacy[4] = 1; legacy[16] = 1;
	write(pack, legacy); fallback();
	assert(select().message.find("Godot 3.5.1, PCK v1") != std::string::npos);
	for (const auto &contents : {header(4, 3), new_header(3), new_header(4)}) {
		write(pack, contents); assert(select().external);
	}
	write(pack, header());
	fs::rename(pack, games / "real.pck");
	fs::create_symlink(games / "real.pck", pack); fallback(); fs::remove(pack);
	fs::create_directories(pack); fallback(); fs::remove(pack);
	fs::rename(games / "real.pck", pack);
	write(games / "second.pck", header()); write(config, "second.pck");
	assert(select().external && select().user_dir != (data / relative).string());
	fs::remove_all(data / "second.pck"); write(data / "second.pck", "keep"); fallback();
	assert(fs::file_size(data / "second.pck") == 4);
	fs::remove(data / "second.pck");
	if (argc > 1) {
		fs::copy_file(argv[1], games / "actual.pck"); write(config, "actual.pck");
		assert(select().external);
	}
	fs::remove_all(root);
	std::cout << "PS4 PCK selection PASS: paths/config/header guards, save separation/preservation, fallback and real exported pack\n";
}
