// stand-in for tests on Windows
#pragma once
#define SYS_gettid 0
static inline long syscall(long) { return 0; }
