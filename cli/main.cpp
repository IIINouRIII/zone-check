// zone - command line front end for the Zone Check core.
//
// Usage: zone --zones berlin,new-york,tokyo [--date 2026-12-11]
//             [--start 9] [--end 18] [--json]
//        zone --selftest

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

extern "C" {
int zc_days(int y, int m, int d);
int zc_weekday(int days);
double zc_utc(int y, int m, int d, int hh, int mm);
void zc_fields(double seconds, int* out);
int zc_zones();
int zc_base(int zone);
int zc_offset(int zone, double utc);
int zc_dst(int zone, double utc);
double zc_local(int zone, double utc);
int zc_best_hour(int count, const int* zones, int start, int end, double dayStart, int* counts);
int zc_selftest();
}

static const int kZoneCount = 12;

static const char* kNames[kZoneCount] = {
  "london", "berlin", "athens", "dubai", "kolkata", "singapore",
  "tokyo", "sydney", "sao-paulo", "new-york", "chicago", "los-angeles"
};

static const char* kLabels[kZoneCount] = {
  "London", "Berlin", "Athens", "Dubai", "Kolkata", "Singapore",
  "Tokyo", "Sydney", "Sao Paulo", "New York", "Chicago", "Los Angeles"
};

static const char* kWeekdays[7] = {
  "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"
};

static int findZone(const char* name) {
  for (int i = 0; i < kZoneCount; i++) {
    if (!std::strcmp(name, kNames[i])) return i;
  }
  return -1;
}

static std::string offsetText(int seconds) {
  char buf[16];
  int sign = seconds < 0 ? -1 : 1;
  int value = seconds < 0 ? -seconds : seconds;
  std::snprintf(buf, sizeof(buf), "UTC%s%d:%02d", sign < 0 ? "-" : "+",
                value / 3600, (value % 3600) / 60);
  return buf;
}

static std::string hourText(int hour, int minute) {
  char buf[8];
  std::snprintf(buf, sizeof(buf), "%02d:%02d", hour, minute);
  return buf;
}

static bool parseDate(const char* text, int* y, int* m, int* d) {
  if (std::sscanf(text, "%d-%d-%d", y, m, d) != 3) return false;
  return *m >= 1 && *m <= 12 && *d >= 1 && *d <= 31 && *y >= 1970 && *y <= 2200;
}

int main(int argc, char** argv) {
  std::vector<int> zones;
  int startHour = 9;
  int endHour = 18;
  bool json = false;
  bool selftest = false;

  std::time_t now = std::time(0);
  std::tm utcNow;
#if defined(_WIN32)
  gmtime_s(&utcNow, &now);
#else
  gmtime_r(&now, &utcNow);
#endif
  int y = utcNow.tm_year + 1900;
  int m = utcNow.tm_mon + 1;
  int d = utcNow.tm_mday;

  for (int i = 1; i < argc; i++) {
    if (!std::strcmp(argv[i], "--json")) json = true;
    else if (!std::strcmp(argv[i], "--selftest")) selftest = true;
    else if (!std::strcmp(argv[i], "--date") && i + 1 < argc) {
      if (!parseDate(argv[++i], &y, &m, &d)) {
        std::fprintf(stderr, "zone: the date must be YYYY-MM-DD\n");
        return 2;
      }
    } else if (!std::strcmp(argv[i], "--start") && i + 1 < argc) startHour = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--end") && i + 1 < argc) endHour = std::atoi(argv[++i]);
    else if (!std::strcmp(argv[i], "--zones") && i + 1 < argc) {
      std::string list = argv[++i];
      size_t at = 0;
      while (at <= list.size()) {
        size_t comma = list.find(',', at);
        std::string name = list.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        int zone = findZone(name.c_str());
        if (zone < 0) {
          std::fprintf(stderr, "zone: unknown zone %s\n", name.c_str());
          std::fprintf(stderr, "zones:");
          for (int k = 0; k < kZoneCount; k++) std::fprintf(stderr, " %s", kNames[k]);
          std::fprintf(stderr, "\n");
          return 2;
        }
        zones.push_back(zone);
        if (comma == std::string::npos) break;
        at = comma + 1;
      }
    } else if (argv[i][0] != '-') {
      int zone = findZone(argv[i]);
      if (zone < 0) {
        std::fprintf(stderr, "zone: unknown zone %s\n", argv[i]);
        return 2;
      }
      zones.push_back(zone);
    }
  }

  if (selftest) {
    int pass = zc_selftest();
    std::printf("self test   %d of 10 checks passed\n", pass);
    return pass == 10 ? 0 : 1;
  }
  if (zones.empty()) {
    std::fprintf(stderr, "usage: zone --zones berlin,new-york,tokyo [--date YYYY-MM-DD]\n");
    std::fprintf(stderr, "            [--start 9] [--end 18] [--json]\n");
    std::fprintf(stderr, "       zone --selftest\n");
    return 2;
  }
  if (startHour < 0) startHour = 0;
  if (endHour > 24) endHour = 24;
  if (endHour <= startHour) {
    std::fprintf(stderr, "zone: the window must end after it starts\n");
    return 2;
  }

  std::vector<int> indexes(zones.begin(), zones.end());
  int counts[24];
  double dayStart = zc_utc(y, m, d, 0, 0);
  int best = zc_best_hour((int)indexes.size(), indexes.data(), startHour, endHour, dayStart, counts);
  if (best < 0) {
    std::fprintf(stderr, "zone: could not find an hour\n");
    return 1;
  }

  const int at = zc_days(y, m, d);
  std::vector<std::string> names;
  std::vector<int> localHours, localMinutes, shifts;
  for (size_t i = 0; i < indexes.size(); i++) {
    double local = zc_local(indexes[i], dayStart + (double)best * 3600.0);
    int f[6];
    zc_fields(local, f);
    names.push_back(kLabels[indexes[i]]);
    localHours.push_back(f[3]);
    localMinutes.push_back(f[4]);
    shifts.push_back(zc_days(f[0], f[1], f[2]) - at);
  }

  if (json) {
    std::printf("{\n");
    std::printf("  \"date\": \"%04d-%02d-%02d\",\n", y, m, d);
    std::printf("  \"weekday\": \"%s\",\n", kWeekdays[zc_weekday(at)]);
    std::printf("  \"window\": [%d, %d],\n", startHour, endHour);
    std::printf("  \"bestHourUtc\": %d,\n", best);
    std::printf("  \"inside\": %d,\n", counts[best]);
    std::printf("  \"counts\": [");
    for (int h = 0; h < 24; h++) std::printf("%d%s", counts[h], h == 23 ? "" : ", ");
    std::printf("],\n");
    std::printf("  \"zones\": [\n");
    for (size_t i = 0; i < indexes.size(); i++) {
      int local = localHours[i] * 3600 + localMinutes[i] * 60;
      bool work = localHours[i] >= startHour && localHours[i] < endHour;
      std::printf("    {\"name\": \"%s\", \"local\": \"%02d:%02d\", \"dayShift\": %d, "
                  "\"atWork\": %s, \"offset\": \"%s\"}%s\n",
                  names[i].c_str(), localHours[i], localMinutes[i], shifts[i],
                  work ? "true" : "false",
                  offsetText(zc_offset(indexes[i], dayStart + (double)best * 3600.0)).c_str(),
                  i + 1 == indexes.size() ? "" : ",");
      (void)local;
    }
    std::printf("  ]\n}\n");
    return 0;
  }

  std::printf("date        %04d-%02d-%02d, %s\n", y, m, d, kWeekdays[zc_weekday(at)]);
  std::printf("window      %02d:00 - %02d:00 local\n", startHour, endHour);
  std::printf("best        %02d:00 UTC, %d of %d at work\n", best, counts[best], (int)indexes.size());
  for (size_t i = 0; i < indexes.size(); i++) {
    bool work = localHours[i] >= startHour && localHours[i] < endHour;
    std::string time = hourText(localHours[i], localMinutes[i]);
    std::printf("  %-12s %s  %-7s %s%s\n", names[i].c_str(), time.c_str(),
                work ? "at work" : "off",
                offsetText(zc_offset(indexes[i], dayStart + (double)best * 3600.0)).c_str(),
                shifts[i] > 0 ? " +1 day" : shifts[i] < 0 ? " -1 day" : "");
  }
  return 0;
}
