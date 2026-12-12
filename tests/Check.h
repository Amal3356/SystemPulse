#pragma once
#include <cstdio>
#include <cstdlib>
// Stays active in Release builds, unlike assert().
#define CHECK(x) do { if (!(x)) { std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
