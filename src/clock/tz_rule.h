// POSIX TZ rules such as "CET-1CEST,M3.5.0,M10.5.0/3". Free of hardware calls so it can be tested on a PC.
#pragma once
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "../bus/messages.h"

// Offsets are as written in the rule: minutes WEST of UTC.
struct TzInfo {
  char stdName[12], dstName[12];
  int stdWest, dstWest;  // equal when the zone has no DST
  bool hasDst;
};

namespace tz_detail {

// "CET" or "<+0545>", copied with its brackets.
inline bool name(const char*& p, char (&out)[12]) {
  const char* start = p;
  if (*p == '<') {
    p++;
    while (isalnum((unsigned char)*p) || *p == '+' || *p == '-') p++;
    if (*p++ != '>' || p - start < 5) return false;
  } else {
    while (isalpha((unsigned char)*p)) p++;
    if (p - start < 3) return false;
  }
  size_t length = p - start;
  if (length >= sizeof(out)) return false;
  memcpy(out, start, length);
  out[length] = 0;
  return true;
}

inline bool number(const char*& p, int max, int& value) {
  if (!isdigit((unsigned char)*p)) return false;
  value = 0;
  while (isdigit((unsigned char)*p)) {
    value = value * 10 + (*p++ - '0');
    if (value > max) return false;
  }
  return true;
}

// [+|-]hours[:minutes]
inline bool offset(const char*& p, int& minutes) {
  int sign = *p == '-' ? -1 : 1;
  if (*p == '+' || *p == '-') p++;
  int h, m = 0;
  if (!number(p, 24, h)) return false;
  if (*p == ':') {
    p++;
    if (!number(p, 59, m)) return false;
  }
  minutes = sign * (h * 60 + m);
  return true;
}

// One transition, for example ",M3.5.0/2". Only its characters are checked.
inline bool transition(const char*& p) {
  if (*p++ != ',') return false;
  const char* start = p;
  while (*p && strchr("MJ0123456789./:+-", *p)) p++;
  return p > start;
}

inline void format(char* out, size_t size, const char* name, int west) {
  int m = west < 0 ? -west : west;
  snprintf(out, size, "%s%s%d:%02d", name, west < 0 ? "-" : "", m / 60, m % 60);
}

}  // namespace tz_detail

// False if the rule is malformed or longer than TZ_RULE_LEN - 1.
inline bool parseTz(const char* rule, TzInfo& info) {
  using namespace tz_detail;
  info = TzInfo{};
  if (strlen(rule) >= TZ_RULE_LEN) return false;
  const char* p = rule;
  if (!name(p, info.stdName) || !offset(p, info.stdWest)) return false;
  info.dstWest = info.stdWest;
  if (!*p) return true;
  info.hasDst = true;
  if (!name(p, info.dstName)) return false;
  info.dstWest = info.stdWest - 60;  // the default: one hour ahead
  if (*p != ',' && !offset(p, info.dstWest)) return false;
  return transition(p) && transition(p) && !*p;
}

// The TZ string for a rule and a DST mode. OFF and ON pick the smaller and the larger
// offset from UTC, not the first and second: Europe/Dublin has negative DST.
inline bool tzString(const char* rule, DstMode mode, char* out, size_t size) {
  TzInfo info;
  if (!parseTz(rule, info)) return false;
  if (mode == DST_AUTO || !info.hasDst) {
    snprintf(out, size, "%s", rule);
    return true;
  }
  bool secondIsAhead = info.dstWest < info.stdWest;
  if (secondIsAhead == (mode == DST_ON)) tz_detail::format(out, size, info.dstName, info.dstWest);
  else tz_detail::format(out, size, info.stdName, info.stdWest);
  return true;
}

// Standard (winter) time in minutes EAST of UTC; 0 for a malformed rule.
inline int standardOffsetMinutes(const char* rule) {
  TzInfo info;
  if (!parseTz(rule, info)) return 0;
  return -(info.stdWest > info.dstWest ? info.stdWest : info.dstWest);
}
