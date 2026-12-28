// SPDX-License-Identifier: MIT
#include "pack_ps4.h"

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>

static bool directory(const std::string &p_path) {
	struct stat info = {};
	return lstat(p_path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
}

static bool create_directories(const std::string &p_path) {
	for (size_t end = 1; end <= p_path.size(); ++end) {
		if (end != p_path.size() && p_path[end] != '/') {
			continue;
		}
		const std::string part = p_path.substr(0, end);
		if (mkdir(part.c_str(), 0755) != 0 && errno != EEXIST) {
			return false;
		}
		if (!directory(part)) {
			return false;
		}
	}
	return true;
}

static uint32_t word(const unsigned char *p_bytes) {
	return uint32_t(p_bytes[0]) | uint32_t(p_bytes[1]) << 8 | uint32_t(p_bytes[2]) << 16 | uint32_t(p_bytes[3]) << 24;
}

static uint64_t long_word(const unsigned char *p_bytes) {
	return uint64_t(word(p_bytes)) | uint64_t(word(p_bytes + 4)) << 32;
}

PS4PackSelection ps4_select_pack(const std::string &p_games_root, const std::string &p_user_root) {
	PS4PackSelection result;
	FILE *config = fopen((p_games_root + "/launch.txt").c_str(), "rb");
	if (!config) {
		if (errno != ENOENT) {
			result.message = "Cannot read launch.txt; using bundled demo";
		}
		return result;
	}
	char bytes[1025];
	const size_t count = fread(bytes, 1, sizeof(bytes), config);
	const bool read_failed = ferror(config) != 0;
	fclose(config);
	result.message = "Invalid launch.txt or pack; using bundled demo";
	if (read_failed || count == sizeof(bytes)) {
		return result;
	}
	std::string relative(bytes, count);
	// Accept the ordinary UTF-8 BOM/line endings written by phone and desktop editors.
	if (relative.compare(0, 3, "\xef\xbb\xbf") == 0) {
		relative.erase(0, 3);
	}
	const size_t first = relative.find_first_not_of(" \t\r\n");
	if (first == std::string::npos) {
		result.message = "Empty launch.txt; using bundled demo";
		return result;
	}
	relative = relative.substr(first, relative.find_last_not_of(" \t\r\n") - first + 1);
	if (relative.front() == '/' || relative.size() < 5 || relative.compare(relative.size() - 4, 4, ".pck") != 0) {
		return result;
	}
	for (unsigned char c : relative) {
		if (c < 32 || c == 127 || c == '\\' || c == ':') {
			return result;
		}
	}
	if (!directory(p_games_root)) {
		return result;
	}
	std::string pack = p_games_root;
	for (size_t start = 0; start < relative.size();) {
		const size_t slash = relative.find('/', start);
		const std::string component = relative.substr(start, slash == std::string::npos ? slash : slash - start);
		if (component.empty() || component == "." || component == "..") {
			return result;
		}
		pack += "/" + component;
		struct stat info = {};
		if (lstat(pack.c_str(), &info) != 0 || (slash == std::string::npos ? !S_ISREG(info.st_mode) : !S_ISDIR(info.st_mode))) {
			result.message = "Selected pack missing or invalid path; using bundled demo";
			return result;
		}
		if (slash == std::string::npos) {
			break;
		}
		start = slash + 1;
	}
	FILE *file = fopen(pack.c_str(), "rb");
	if (!file) {
		result.message = "Cannot read selected pack; using bundled demo";
		return result;
	}
	unsigned char header[100] = {};
	const size_t header_size = fread(header, 1, sizeof(header), file);
	struct stat info = {};
	const bool read_error = ferror(file) != 0 || fstat(fileno(file), &info) != 0;
	fclose(file);
	if (read_error || header_size != sizeof(header)) {
		result.message = "Cannot read/stat complete selected PCK header; using bundled demo";
		return result;
	}
	const uint32_t version = word(header + 4), major = word(header + 8), minor = word(header + 12), flags = word(header + 20);
	const bool format_ok = version >= 2 && version <= 4;
	if (word(header) == 0x43504447 && (!format_ok || major != 4 || minor > 8)) {
		result.message = "Incompatible pack: Godot " + std::to_string(major) + "." +
				std::to_string(minor) + "." + std::to_string(word(header + 16)) +
				", PCK v" + std::to_string(version) + "; requires Godot 4.0-4.8/PCK v2-v4. Using bundled demo";
		return result;
	}
	// shortcut: header preflight only, extend it if damaged-pack diagnostics need more detail.
	// Godot loads the index/project; PCK scripts are trusted code, not sandboxed.
	const uint64_t size = info.st_size > 0 ? uint64_t(info.st_size) : 0;
	bool valid = word(header) == 0x43504447 && size >= 104 && (flags & ~2U) == 0 && long_word(header + 24) <= size;
	if (valid && version == 2) {
		// The index follows the header: file count, then at least 40 bytes for each file.
		valid = word(header + 96) != 0 && word(header + 96) <= (size - 100) / 40;
	} else if (valid) {
		// Since v3 the header holds the offset of the index, which usually sits at the end.
		const uint64_t index = long_word(header + 32);
		valid = index >= 40 && index <= size - 4;
	}
	if (!valid) {
		result.message = "Expected unencrypted Godot 4.0-4.8 PCK v2-v4; using bundled demo";
		return result;
	}
	const std::string user_dir = p_user_root + "/" + relative;
	if (!create_directories(user_dir)) {
		result.message = "Cannot create separate game userdata; using bundled demo";
		return result;
	}
	result.pack = pack;
	result.user_dir = user_dir;
	result.external = true;
	result.message = "External project selected (fresh startup; separate userdata)";
	return result;
}
