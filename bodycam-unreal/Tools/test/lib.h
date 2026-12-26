#pragma once
#include "../../Source/HaldenWorks/Core/HwRagdoll.h"
#include <cstdio>
#include <fstream>
#include <iterator>
inline std::vector<uint8_t> file(const std::string& p) { std::ifstream f(p, std::ios::binary); return {std::istreambuf_iterator<char>(f), {}}; }
inline std::string words(const std::string& p) { auto b = file(p); return {b.begin(), b.end()}; }
struct Put { std::string n; std::vector<double> v; Put(const std::string& name) : n(name) {} Put& operator<<(double x) { v.push_back(x); return *this; } Put& operator<<(const hw::V3& a) { return *this << a.x << a.y << a.z; } Put& operator<<(const hw::Q4& a) { return *this << a.x << a.y << a.z << a.w; } ~Put() { std::printf("%s", n.c_str()); for (double x : v) std::printf(" %.12g", x); std::printf("\n"); } };
