// stand-in for tests on Windows
#pragma once
#include <cstddef>
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_SHARED 1
#define MAP_FAILED ((void*)-1)
#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif
#ifndef _SC_PAGESIZE
#define _SC_PAGESIZE 30
#endif
static void* fakeMap();
static inline void* mmap(void*, size_t, int, int, int, long long) { return fakeMap(); }
static inline void* mmap64(void*, size_t, int, int, int, long long) { return fakeMap(); }
#ifdef TEST_OWN_MAPS
static void* secondMap(); static void dropMap(void*);
static inline int munmap(void* p, size_t) { dropMap(p); return 0; }
#else
static inline int munmap(void*, size_t) { return 0; }
#endif
#include <sys/types.h>
static inline ssize_t readlink(const char*, char*, size_t) { return -1; }
#ifdef TEST_OWN_MAPS
static inline int mincore(void* p, size_t, unsigned char*) { MEMORY_BASIC_INFORMATION i; return VirtualQuery(p, &i, sizeof i) && i.State == MEM_COMMIT ? 0 : -1; }
#else
static inline int mincore(void*, size_t, unsigned char*) { return 0; }
#endif
static inline long sysconf(int) { return 4096; }
