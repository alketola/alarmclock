// Cities offered in the "Time zone" menu, west to east. Free of hardware calls so it can be tested on a PC.
// The rules are only the starting values: newer ones are downloaded after a time sync.
#pragma once
#include <string.h>

struct Zone {
  const char* label;  // shown after the UTC offset, and the NVS key: at most 15 characters
  const char* name;   // IANA name, as in the downloaded file
  const char* rule;   // POSIX TZ rule
};

constexpr Zone ZONES[] = {
  { "Honolulu", "Pacific/Honolulu", "HST10" },
  { "Anchorage", "America/Anchorage", "AKST9AKDT,M3.2.0,M11.1.0" },
  { "Los Angeles", "America/Los_Angeles", "PST8PDT,M3.2.0,M11.1.0" },
  { "Denver", "America/Denver", "MST7MDT,M3.2.0,M11.1.0" },
  { "Chicago", "America/Chicago", "CST6CDT,M3.2.0,M11.1.0" },
  { "Mexico City", "America/Mexico_City", "CST6" },
  { "New York", "America/New_York", "EST5EDT,M3.2.0,M11.1.0" },
  { "Halifax", "America/Halifax", "AST4ADT,M3.2.0,M11.1.0" },
  { "St Johns", "America/St_Johns", "NST3:30NDT,M3.2.0,M11.1.0" },
  { "Sao Paulo", "America/Sao_Paulo", "<-03>3" },
  { "Buenos Aires", "America/Argentina/Buenos_Aires", "<-03>3" },
  { "Azores", "Atlantic/Azores", "<-01>1<+00>,M3.5.0/0,M10.5.0/1" },
  { "London", "Europe/London", "GMT0BST,M3.5.0/1,M10.5.0" },
  { "Dublin", "Europe/Dublin", "IST-1GMT0,M10.5.0,M3.5.0/1" },
  { "Madrid", "Europe/Madrid", "CET-1CEST,M3.5.0,M10.5.0/3" },
  { "Berlin", "Europe/Berlin", "CET-1CEST,M3.5.0,M10.5.0/3" },
  { "Helsinki", "Europe/Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4" },
  { "Athens", "Europe/Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4" },
  { "Cairo", "Africa/Cairo", "EET-2EEST,M4.5.5/0,M10.5.4/24" },
  { "Johannesburg", "Africa/Johannesburg", "SAST-2" },
  { "Istanbul", "Europe/Istanbul", "<+03>-3" },
  { "Moscow", "Europe/Moscow", "MSK-3" },
  { "Dubai", "Asia/Dubai", "<+04>-4" },
  { "Karachi", "Asia/Karachi", "PKT-5" },
  { "Kolkata", "Asia/Kolkata", "IST-5:30" },
  { "Kathmandu", "Asia/Kathmandu", "<+0545>-5:45" },
  { "Dhaka", "Asia/Dhaka", "<+06>-6" },
  { "Bangkok", "Asia/Bangkok", "<+07>-7" },
  { "Shanghai", "Asia/Shanghai", "CST-8" },
  { "Singapore", "Asia/Singapore", "<+08>-8" },
  { "Perth", "Australia/Perth", "AWST-8" },
  { "Tokyo", "Asia/Tokyo", "JST-9" },
  { "Adelaide", "Australia/Adelaide", "ACST-9:30ACDT,M10.1.0,M4.1.0/3" },
  { "Sydney", "Australia/Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3" },
  { "Auckland", "Pacific/Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3" },
};
constexpr int ZONE_COUNT = sizeof(ZONES) / sizeof(ZONES[0]);

// Index of the city with this label, or -1.
inline int findZone(const char* label) {
  for (int i = 0; i < ZONE_COUNT; i++) {
    if (strcmp(ZONES[i].label, label) == 0) return i;
  }
  return -1;
}

constexpr int DEFAULT_ZONE = 14;  // Madrid
