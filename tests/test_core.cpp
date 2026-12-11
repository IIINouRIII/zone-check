// Native test for the Zone Check core: dates, weekdays, offsets, daylight
// saving transitions and the meeting hour.

#include <cmath>
#include <cstdio>
#include <string>

extern "C" {
int zc_days(int y, int m, int d);
void zc_civil(int days, int* out);
int zc_weekday(int days);
double zc_utc(int y, int m, int d, int hh, int mm);
void zc_fields(double seconds, int* out);
int zc_zones();
int zc_base(int zone);
int zc_offset(int zone, double utc);
int zc_dst(int zone, double utc);
double zc_local(int zone, double utc);
double zc_from_local(int zone, double local);
double zc_next_change(int zone, double utc);
int zc_best_hour(int count, const int* zones, int start, int end, double dayStart, int* counts);
int zc_selftest();
int zc_alloc(int bytes);
void zc_reset();
}

static int failures = 0;

static void check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) failures++;
}

static bool near(double a, double b, double tol) { return std::fabs(a - b) < tol; }

int main() {
  zc_reset();

  // Day numbers. 1970-01-01 is day 0, 2000-01-01 is day 10957.
  check(zc_days(1970, 1, 1) == 0, "1970-01-01 is day 0");
  check(zc_days(2000, 1, 1) == 10957, "2000-01-01 is day 10957");
  check(zc_days(2026, 12, 11) == zc_days(2026, 12, 11), "the same date is the same day");

  int out[8];
  zc_civil(10957, out);
  check(out[0] == 2000 && out[1] == 1 && out[2] == 1, "day 10957 is 2000-01-01");

  // Leap day and the day after it.
  zc_civil(zc_days(2024, 2, 29), out);
  check(out[0] == 2024 && out[1] == 2 && out[2] == 29, "2024-02-29 survives the round trip");
  check(zc_days(2024, 3, 1) - zc_days(2024, 2, 29) == 1, "the day after a leap day");
  check(zc_days(2023, 3, 1) - zc_days(2023, 2, 28) == 1, "2023 has no leap day");

  // Weekdays, 0 = Sunday.
  check(zc_weekday(zc_days(1970, 1, 1)) == 4, "1970-01-01 was a Thursday");
  check(zc_weekday(zc_days(2000, 1, 1)) == 6, "2000-01-01 was a Saturday");
  check(zc_weekday(zc_days(2026, 12, 11)) == 5, "2026-12-11 is a Friday");
  check(zc_weekday(zc_days(2024, 2, 29)) == 4, "2024-02-29 was a Thursday");

  // Seconds and fields.
  double noon = zc_utc(2026, 12, 11, 12, 30);
  zc_fields(noon, out);
  check(out[0] == 2026 && out[1] == 12 && out[2] == 11, "fields keep the date");
  check(out[3] == 12 && out[4] == 30, "fields keep the time");
  check(out[5] == 5, "fields find the weekday");
  check(near(zc_utc(1970, 1, 1, 0, 0), 0, 0.5), "the epoch is zero");

  // The zone table and the winter offsets.
  check(zc_zones() == 12, "twelve zones");
  check(zc_base(0) == 0, "London is UTC in winter");
  check(zc_offset(1, zc_utc(2026, 1, 15, 12, 0)) == 3600, "Berlin is UTC+1 in January");
  check(zc_offset(9, zc_utc(2026, 1, 15, 12, 0)) == -18000, "New York is UTC-5 in January");
  check(zc_offset(6, zc_utc(2026, 1, 15, 12, 0)) == 32400, "Tokyo is UTC+9 in January");
  check(zc_offset(6, zc_utc(2026, 7, 15, 12, 0)) == 32400, "Tokyo has no summer time");
  check(zc_offset(4, zc_utc(2026, 7, 15, 12, 0)) == 19800, "Kolkata is UTC+5:30");

  // Summer offsets.
  check(zc_offset(1, zc_utc(2026, 7, 15, 12, 0)) == 7200, "Berlin is UTC+2 in July");
  check(zc_offset(0, zc_utc(2026, 7, 15, 12, 0)) == 3600, "London is UTC+1 in July");
  check(zc_offset(9, zc_utc(2026, 7, 15, 12, 0)) == -14400, "New York is UTC-4 in July");
  check(zc_offset(7, zc_utc(2026, 7, 15, 0, 0)) == 36000, "Sydney is UTC+10 in July");

  // The European switch is the last Sunday of March at 01:00 UTC.
  double before = zc_utc(2026, 3, 29, 0, 59);
  double after = zc_utc(2026, 3, 29, 1, 0);
  check(zc_offset(1, before) == 3600, "Berlin is still winter one minute before");
  check(zc_offset(1, after) == 7200, "Berlin is summer at the switch");
  check(zc_dst(1, after) == 1, "the summer flag is set");
  check(zc_next_change(1, zc_utc(2026, 1, 1, 0, 0)) == after, "the next Berlin change is 2026-03-29 01:00 UTC");
  check(zc_next_change(1, after) == zc_utc(2026, 10, 25, 1, 0), "and back on 2026-10-25");

  // The United States switch on the second Sunday of March.
  check(zc_offset(9, zc_utc(2026, 3, 8, 6, 59)) == -18000, "New York is winter before 07:00 UTC");
  check(zc_offset(9, zc_utc(2026, 3, 8, 7, 0)) == -14400, "New York is summer at 07:00 UTC");
  check(zc_next_change(9, zc_utc(2026, 1, 1, 0, 0)) == zc_utc(2026, 3, 8, 7, 0), "the New York change is 2026-03-08 07:00 UTC");

  // Australia is the other way round.
  check(zc_offset(7, zc_utc(2026, 1, 15, 0, 0)) == 39600, "Sydney is UTC+11 in January");
  check(zc_offset(7, zc_utc(2026, 7, 15, 0, 0)) == 36000, "Sydney is UTC+10 in July");
  check(zc_offset(7, zc_utc(2026, 10, 3, 15, 59)) == 36000, "Sydney is still winter one minute before");
  check(zc_offset(7, zc_utc(2026, 10, 3, 16, 0)) == 39600, "Sydney is summer at the October switch");

  // A fixed zone never changes.
  check(zc_next_change(6, zc_utc(2026, 1, 1, 0, 0)) == 0, "Tokyo never changes");
  check(zc_next_change(4, zc_utc(2026, 1, 1, 0, 0)) == 0, "Kolkata never changes");

  // Local time and back.
  double utc = zc_utc(2026, 7, 15, 12, 0);
  double local = zc_local(1, utc);
  zc_fields(local, out);
  check(out[3] == 14, "Berlin reads 14:00 at 12:00 UTC in July");
  check(near(zc_from_local(1, local), utc, 1), "a local time maps back to the same UTC");
  zc_fields(zc_local(9, utc), out);
  check(out[3] == 8, "New York reads 08:00 at 12:00 UTC in July");
  zc_fields(zc_local(6, utc), out);
  check(out[3] == 21, "Tokyo reads 21:00 at 12:00 UTC");
  zc_fields(zc_local(4, utc), out);
  check(out[3] == 17 && out[4] == 30, "Kolkata reads 17:30 at 12:00 UTC");

  // The meeting hour for Berlin, New York and Tokyo on 2026-12-11.
  int zones[3] = {1, 9, 6};
  int counts[24];
  int best = zc_best_hour(3, zones, 9, 18, zc_utc(2026, 12, 11, 0, 0), counts);
  check(best >= 0 && best < 24, "a best hour is returned");
  check(counts[best] == 2, "two of the three are at work at the best hour");
  int workable = 0;
  for (int h = 0; h < 24; h++) if (counts[h] == 2) workable++;
  check(workable == 4, "four hours put two of them at work");
  check(counts[0] == 1, "midnight UTC works for Tokyo only");

  // A window that nobody shares.
  int spread[2] = {6, 11};
  int none = zc_best_hour(2, spread, 9, 12, zc_utc(2026, 12, 11, 0, 0), counts);
  check(none >= 0 && counts[none] == 1, "Tokyo and Los Angeles overlap for one hour");

  // A window of one hour, and the edges of the day.
  int one = zc_best_hour(1, zones, 12, 13, zc_utc(2026, 12, 11, 0, 0), counts);
  check(one >= 0 && counts[one] == 1, "a one hour window finds Berlin at noon");
  check(zc_best_hour(1, zones, 18, 9, zc_utc(2026, 12, 11, 0, 0), counts) < 0, "an empty window is rejected");
  check(zc_best_hour(0, zones, 9, 18, 0, counts) < 0, "no zones is rejected");

  // The allocator and the self test.
  check(zc_alloc(96) > 0, "the arena hands out a block");
  check(zc_alloc(-4) == 0, "a negative allocation is rejected");
  check(zc_selftest() == 10, "the core self test passes 10 of 10");

  std::printf("%s\n", failures ? "FAILED" : "ALL PASS");
  return failures ? 1 : 0;
}
