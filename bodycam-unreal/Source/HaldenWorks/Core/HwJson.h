// Reads the data files that the export scripts wrote. Enough JSON for that, and no more.
#pragma once
#include "HwMath.h"
namespace hw {
struct JsonEntry;
struct Json {
	enum Kind { Nil, Num, Str, List, Map } kind = Nil; double num = 0; std::string str; std::vector<Json> list; std::vector<JsonEntry> map;
	Json(); Json(const Json&); Json(Json&&) noexcept; Json& operator=(const Json&); Json& operator=(Json&&) noexcept; ~Json();
	const Json& operator[](const char* k) const;
	const Json& operator[](size_t i) const { static Json none; return i < list.size() ? list[i] : none; } const Json& operator[](int i) const { return (*this)[(size_t)i]; }
	double n(double d = 0) const { return kind == Num ? num : d; } bool yes() const { return kind == Num ? num != 0 : kind != Nil; } bool has(const char* k) const { return (*this)[k].kind != Nil; } size_t size() const;
	V3 v() const { return {(*this)[0].n(), (*this)[1].n(), (*this)[2].n()}; }
	static Json parse(const std::string& s) { const char *p = s.c_str(), *e = p + s.size(); return value(p, e); }
private:
	static void ws(const char*& p, const char* e) { while (p < e && (unsigned char)*p <= 32) p++; }
	static std::string text(const char*& p, const char* e) {
		std::string o; p++; while (p < e && *p != '"') { if (*p == '\\' && p + 1 < e) { p++; char c = *p++; if (c == 'n') o += '\n'; else if (c == 't') o += '\t'; else if (c == 'u' && p + 4 <= e) { unsigned u = (unsigned)std::strtoul(std::string(p, 4).c_str(), nullptr, 16); p += 4; if (u >= 0xD800 && u < 0xDC00 && p + 6 <= e && p[0] == '\\') { unsigned lo = (unsigned)std::strtoul(std::string(p + 2, 4).c_str(), nullptr, 16); p += 6; u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); } if (u < 0x80) o += (char)u; else if (u < 0x800) { o += (char)(0xC0 | (u >> 6)); o += (char)(0x80 | (u & 63)); } else if (u < 0x10000) { o += (char)(0xE0 | (u >> 12)); o += (char)(0x80 | ((u >> 6) & 63)); o += (char)(0x80 | (u & 63)); } else { o += (char)(0xF0 | (u >> 18)); o += (char)(0x80 | ((u >> 12) & 63)); o += (char)(0x80 | ((u >> 6) & 63)); o += (char)(0x80 | (u & 63)); } } else o += c; } else o += *p++; } if (p < e) p++; return o;
	}
	static Json value(const char*& p, const char* e);
};
struct JsonEntry { std::string first; Json second; };
inline Json::Json() {} inline Json::Json(const Json&) = default; inline Json::Json(Json&&) noexcept = default; inline Json& Json::operator=(const Json&) = default; inline Json& Json::operator=(Json&&) noexcept = default; inline Json::~Json() {}
inline const Json& Json::operator[](const char* k) const { for (auto& p : map) if (p.first == k) return p.second; static Json none; return none; }
inline size_t Json::size() const { return kind == Map ? map.size() : list.size(); }
inline Json Json::value(const char*& p, const char* e) {
	Json j; ws(p, e); if (p >= e) return j;
	if (*p == '{') { j.kind = Map; p++; for (;;) { ws(p, e); if (p >= e) break; if (*p == '}') { p++; break; } if (*p == ',') { p++; continue; } std::string k = text(p, e); ws(p, e); if (p < e && *p == ':') p++; j.map.push_back({std::move(k), value(p, e)}); } }
	else if (*p == '[') { j.kind = List; p++; for (;;) { ws(p, e); if (p >= e) break; if (*p == ']') { p++; break; } if (*p == ',') { p++; continue; } j.list.push_back(value(p, e)); } }
	else if (*p == '"') { j.kind = Str; j.str = text(p, e); }
	else if (*p == 't') { j.kind = Num; j.num = 1; p += 4; } else if (*p == 'f') { j.kind = Num; p += 5; } else if (*p == 'n') p += 4;
	else { char* q; j.kind = Num; j.num = std::strtod(p, &q); p = q > p ? q : p + 1; }
	return j;
}
} // namespace hw
