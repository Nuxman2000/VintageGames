// stand-in for tests on Windows
#pragma once
typedef unsigned int id_t;
#define PRIO_PROCESS 0
static inline int setpriority(int, id_t, int) { return 0; }
