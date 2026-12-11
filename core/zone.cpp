// Zone Check core - civil dates, time zone offsets and the meeting hour.
//
// Freestanding C++17: no libc, no STL, no exceptions, no maths library. The
// same file builds for wasm32 (the page) and natively (the command line tool
// and the tests).
//
// Dates follow the proleptic Gregorian calendar and use Howard Hinnant's
// days_from_civil algorithm. Time is seconds since 1970-01-01 00:00 UTC, held
// in a double, which is exact for every second a person will use.
//
// Zones are an index into a table with a standard offset and a daylight rule.
// Three rules are enough here: the European Union, the United States and
// Australia.

typedef unsigned char u8;
typedef unsigned int u32;
typedef int i32;
typedef double f64;

// ---------------------------------------------------------------- memory ----

static const u32 kArenaBytes = 256u << 10;
__attribute__((aligned(16))) static u8 gArena[kArenaBytes];
static u32 gArenaTop = 0;

static void* alloc(u32 bytes) {
  u32 at = (gArenaTop + 15u) & ~15u;
  if (bytes > kArenaBytes || at + bytes > kArenaBytes) return 0;
  gArenaTop = at + bytes;
  u8* b = gArena + at;
  for (u32 i = 0; i < bytes; i++) b[i] = 0;
  return b;
}

static f64 floorf64(f64 x) { return __builtin_floor(x); }

// ------------------------------------------------------------- calendar -----

static i32 floorDiv(i32 a, i32 b) {
  i32 q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0))) q--;
  return q;
}

static i32 mod7(i32 v) {
  i32 r = v % 7;
  return r < 0 ? r + 7 : r;
}

// Days since 1970-01-01 for a civil date. 0 = Sunday in weekdayOf().
static i32 daysFromCivil(i32 y, i32 m, i32 d) {
  y -= m <= 2;
  i32 era = (y >= 0 ? y : y - 399) / 400;
  u32 yoe = (u32)(y - era * 400);
  u32 doy = (153u * (u32)(m + (m > 2 ? -3 : 9)) + 2u) / 5u + (u32)d - 1u;
  u32 doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;
  return era * 146097 + (i32)doe - 719468;
}

static void civilFromDays(i32 z, i32* y, i32* m, i32* d) {
  z += 719468;
  i32 era = (z >= 0 ? z : z - 146096) / 146097;
  u32 doe = (u32)(z - era * 146097);
  u32 yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
  i32 yy = (i32)yoe + era * 400;
  u32 doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
  u32 mp = (5u * doy + 2u) / 153u;
  u32 dd = doy - (153u * mp + 2u) / 5u + 1u;
  i32 mm = (i32)mp + (mp < 10u ? 3 : -9);
  *y = yy + (mm <= 2 ? 1 : 0);
  *m = mm;
  *d = (i32)dd;
}

static i32 weekdayOf(i32 days) { return mod7(days + 4); }  // 0 = Sunday

static i32 firstWeekday(i32 y, i32 m, i32 want) {
  i32 first = daysFromCivil(y, m, 1);
  return first + mod7(want - weekdayOf(first));
}

static i32 lastWeekday(i32 y, i32 m, i32 want) {
  i32 next = (m == 12) ? daysFromCivil(y + 1, 1, 1) : daysFromCivil(y, m + 1, 1);
  i32 last = next - 1;
  return last - mod7(weekdayOf(last) - want);
}

static i32 secondWeekday(i32 y, i32 m, i32 want) {
  return firstWeekday(y, m, want) + 7;
}

// --------------------------------------------------------------- seconds ----

static f64 ymdUtc(i32 y, i32 m, i32 d, i32 hh, i32 mm) {
  return (f64)daysFromCivil(y, m, d) * 86400.0 + (f64)(hh * 3600 + mm * 60);
}

static void fieldsOf(f64 seconds, i32* y, i32* m, i32* d, i32* hh, i32* mm) {
  i32 days = (i32)floorf64(seconds / 86400.0);
  i32 rest = (i32)(seconds - (f64)days * 86400.0);
  civilFromDays(days, y, m, d);
  *hh = rest / 3600;
  *mm = (rest % 3600) / 60;
}

// ---------------------------------------------------------------- zones -----

// 0 = London, 1 = Berlin, 2 = Athens, 3 = Dubai, 4 = Kolkata, 5 = Singapore,
// 6 = Tokyo, 7 = Sydney, 8 = Sao Paulo, 9 = New York, 10 = Chicago,
// 11 = Los Angeles. The page keeps the same order.
static const i32 kZoneCount = 12;

enum Rule { kFixed = 0, kEu = 1, kUs = 2, kAu = 3 };

struct Zone {
  i32 standard;  // seconds east of UTC in winter
  i32 rule;
};

static const Zone kZones[kZoneCount] = {
  {      0, kEu },     // London     GMT / BST
  {   3600, kEu },     // Berlin     CET / CEST
  {   7200, kEu },     // Athens     EET / EEST
  {  14400, kFixed },  // Dubai      GST
  {  19800, kFixed },  // Kolkata    IST, half an hour
  {  28800, kFixed },  // Singapore  SGT
  {  32400, kFixed },  // Tokyo      JST
  {  36000, kAu },     // Sydney     AEST / AEDT
  { -10800, kFixed },  // Sao Paulo  BRT
  {-18000, kUs },      // New York   EST / EDT
  {-21600, kUs },      // Chicago    CST / CDT
  {-28800, kUs }       // Los Angeles PST / PDT
};

static i32 yearOf(f64 t) {
  i32 y, m, d;
  civilFromDays((i32)floorf64(t / 86400.0), &y, &m, &d);
  (void)m;
  (void)d;
  return y;
}

static bool euSummer(f64 t) {
  i32 y = yearOf(t);
  f64 start = (f64)lastWeekday(y, 3, 0) * 86400.0 + 3600.0;   // 01:00 UTC
  f64 end = (f64)lastWeekday(y, 10, 0) * 86400.0 + 3600.0;
  return t >= start && t < end;
}

static bool usSummer(f64 t) {
  i32 y = yearOf(t);
  f64 start = (f64)secondWeekday(y, 3, 0) * 86400.0 + 7.0 * 3600.0;  // 02:00 EST
  f64 end = (f64)firstWeekday(y, 11, 0) * 86400.0 + 6.0 * 3600.0;    // 02:00 EDT
  return t >= start && t < end;
}

static bool auSummer(f64 t) {
  i32 y = yearOf(t);
  f64 start = (f64)firstWeekday(y, 10, 0) * 86400.0 - 8.0 * 3600.0;  // 02:00 AEST
  f64 end = (f64)firstWeekday(y, 4, 0) * 86400.0 - 8.0 * 3600.0;     // 03:00 AEDT
  return t >= start || t < end;  // the southern summer crosses the new year
}

static i32 offsetAt(i32 zone, f64 t) {
  if (zone < 0 || zone >= kZoneCount) zone = 0;
  const Zone& z = kZones[zone];
  if (z.rule == kEu && euSummer(t)) return z.standard + 3600;
  if (z.rule == kUs && usSummer(t)) return z.standard + 3600;
  if (z.rule == kAu && auSummer(t)) return z.standard + 3600;
  return z.standard;
}

// --------------------------------------------------------------- exports ----

extern "C" {

void zc_reset() { gArenaTop = 0; }

i32 zc_alloc(i32 bytes) {
  if (bytes <= 0) return 0;
  void* p = alloc((u32)bytes);
  if (!p) return 0;
#if defined(__wasm__)
  return (i32)(unsigned long)(p);
#else
  return (i32)((u8*)p - gArena) + 1;  // native: an offset, used by the tests
#endif
}

i32 zc_days(i32 y, i32 m, i32 d) { return daysFromCivil(y, m, d); }

void zc_civil(i32 days, i32* out) {
  if (!out) return;
  civilFromDays(days, out, out + 1, out + 2);
}

i32 zc_weekday(i32 days) { return weekdayOf(days); }

f64 zc_utc(i32 y, i32 m, i32 d, i32 hh, i32 mm) { return ymdUtc(y, m, d, hh, mm); }

// y, month, day, hour, minute, weekday (0 = Sunday)
void zc_fields(f64 seconds, i32* out) {
  if (!out) return;
  i32 y, m, d, hh, mm;
  fieldsOf(seconds, &y, &m, &d, &hh, &mm);
  out[0] = y;
  out[1] = m;
  out[2] = d;
  out[3] = hh;
  out[4] = mm;
  out[5] = weekdayOf((i32)floorf64(seconds / 86400.0));
}

i32 zc_zones() { return kZoneCount; }

i32 zc_base(i32 zone) {
  if (zone < 0 || zone >= kZoneCount) zone = 0;
  return kZones[zone].standard;
}

i32 zc_offset(i32 zone, f64 utc) { return offsetAt(zone, utc); }

i32 zc_dst(i32 zone, f64 utc) { return offsetAt(zone, utc) != zc_base(zone) ? 1 : 0; }

f64 zc_local(i32 zone, f64 utc) { return utc + (f64)offsetAt(zone, utc); }

// The UTC instant of a local wall time. In the hour that DST skips or repeats
// one of the two readings is returned; the page only shows whole hours.
f64 zc_from_local(i32 zone, f64 local) {
  i32 base = zc_base(zone);
  f64 utc = local - (f64)offsetAt(zone, local - (f64)base);
  i32 again = offsetAt(zone, utc);
  if (again != offsetAt(zone, local - (f64)base)) utc = local - (f64)again;
  return utc;
}

// The next instant this zone changes its offset, or 0 when it never does.
f64 zc_next_change(i32 zone, f64 utc) {
  if (zone < 0 || zone >= kZoneCount) zone = 0;
  if (kZones[zone].rule == kFixed) return 0;
  f64 start = floorf64(utc / 3600.0) * 3600.0;
  i32 before = offsetAt(zone, start);
  for (i32 i = 1; i <= 24 * 400; i++) {
    f64 t = start + (f64)i * 3600.0;
    if (offsetAt(zone, t) != before) return t;
  }
  return 0;
}

// For every UTC hour of the day (0..23) counts the zones whose local time is
// inside [start, end). Returns the best hour: most zones at work, then the
// hour whose local times sit closest to 13:00.
i32 zc_best_hour(i32 count, const i32* zones, i32 start, i32 end, f64 dayStart, i32* counts) {
  if (!zones || !counts || count <= 0 || count > 32) return -1;
  if (start < 0) start = 0;
  if (end > 24) end = 24;
  if (end <= start) return -1;

  i32 best = -1;
  i32 bestInside = -1;
  long long bestScore = 0;

  for (i32 h = 0; h < 24; h++) {
    i32 inside = 0;
    long long score = 0;
    for (i32 i = 0; i < count; i++) {
      i32 zone = zones[i];
      if (zone < 0 || zone >= kZoneCount) zone = 0;
      f64 local = zc_local(zone, dayStart + (f64)h * 3600.0);
      i32 days = (i32)floorf64(local / 86400.0);
      i32 rest = (i32)(local - (f64)days * 86400.0);
      i32 hour = rest / 3600;
      i32 minute = (rest % 3600) / 60;
      if (hour >= start && hour < end) inside++;
      long long away = (long long)(hour * 60 + minute) - 13 * 60;
      score += away < 0 ? -away : away;
    }
    counts[h] = inside;
    if (inside > bestInside || (inside == bestInside && score < bestScore)) {
      bestInside = inside;
      best = h;
      bestScore = score;
    }
  }
  return best;
}

// Ten checks in the core itself, used by the CLI and the page.
i32 zc_selftest() {
  i32 pass = 0;
  i32 y, m, d;

  civilFromDays(daysFromCivil(2026, 12, 11), &y, &m, &d);
  if (y == 2026 && m == 12 && d == 11) pass++;
  if (weekdayOf(daysFromCivil(2026, 12, 11)) == 5) pass++;   // a Friday
  if (weekdayOf(daysFromCivil(2000, 1, 1)) == 6) pass++;      // a Saturday

  if (zc_offset(1, ymdUtc(2026, 1, 15, 12, 0)) == 3600) pass++;
  if (zc_offset(1, ymdUtc(2026, 7, 15, 12, 0)) == 7200) pass++;
  if (zc_offset(9, ymdUtc(2026, 1, 15, 12, 0)) == -18000) pass++;
  if (zc_offset(9, ymdUtc(2026, 7, 15, 12, 0)) == -14400) pass++;

  if (zc_offset(7, ymdUtc(2026, 1, 15, 0, 0)) == 39600 &&
      zc_offset(7, ymdUtc(2026, 7, 15, 0, 0)) == 36000) pass++;

  f64 utc = ymdUtc(2026, 7, 15, 12, 0);
  f64 back = zc_from_local(1, zc_local(1, utc));
  if (back - utc < 1.0 && utc - back < 1.0) pass++;

  i32 zones[3] = {1, 9, 6};
  i32 counts[24];
  i32 best = zc_best_hour(3, zones, 9, 18, ymdUtc(2026, 12, 11, 0, 0), counts);
  if (best >= 0 && counts[best] == 2) pass++;

  return pass;
}

}
