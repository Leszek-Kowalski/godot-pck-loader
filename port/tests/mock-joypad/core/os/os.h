#pragma once
#include <cstdint>
struct OS {
	uint64_t now = 0;
	static OS *get_singleton() { static OS os; return &os; }
	uint64_t get_ticks_usec() const { return now; }
};
