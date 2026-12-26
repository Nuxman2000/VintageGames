// stand-in for tests on Windows
#pragma once
#define _IO(a, b) 0
#define _IOW(a, b, c) 0
#define _IOWR(a, b, c) 0
template <class... T> static inline int ioctl(int, unsigned long, T...) { return -1; }
