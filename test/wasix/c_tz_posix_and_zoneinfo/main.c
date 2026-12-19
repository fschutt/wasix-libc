// localtime, mktime and strftime follow TZ: a POSIX TZ string with or
// without DST rules (without them, the US rules, as in glibc), a zoneinfo
// file found under /usr/share/zoneinfo by a path or a bare name, and a
// zoneinfo file named by an absolute path. Without TZ and /etc/localtime the
// time is UTC.
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

static int failures;

// check <TZ or NULL> <time> <hour> <isdst> <offset> <zone name>
static void check(const char *tz, time_t t, int hour, int isdst, long offset, const char *zone)
{
    struct tm tm;
    char name[16];
    if (tz) setenv("TZ", tz, 1); else unsetenv("TZ");
    tzset();
    if (!localtime_r(&t, &tm)) {
        printf("TZ=%s: localtime_r failed\n", tz ? tz : "(unset)");
        failures++;
        return;
    }
    strftime(name, sizeof name, "%Z", &tm);
    if (tm.tm_hour != hour || tm.tm_isdst != isdst || tm.tm_gmtoff != offset || strcmp(name, zone)) {
        printf("TZ=%s at %lld: hour %d isdst %d offset %ld zone %s, want %d %d %ld %s\n", tz ? tz : "(unset)",
               (long long)t, tm.tm_hour, tm.tm_isdst, (long)tm.tm_gmtoff, name, hour, isdst, offset, zone);
        failures++;
        return;
    }
    tm.tm_isdst = -1;
    if (mktime(&tm) != t) {
        printf("TZ=%s: mktime does not give %lld back\n", tz ? tz : "(unset)", (long long)t);
        failures++;
    }
}

static unsigned char *put32(unsigned char *p, uint32_t x)
{
    p[0] = x >> 24; p[1] = x >> 16; p[2] = x >> 8; p[3] = x;
    return p + 4;
}

static unsigned char *header(unsigned char *p, uint32_t timecnt, uint32_t typecnt, uint32_t charcnt)
{
    memcpy(p, "TZif2", 5);
    memset(p + 5, 0, 15);
    p += 20;
    p = put32(p, 0); // isutcnt
    p = put32(p, 0); // isstdcnt
    p = put32(p, 0); // leapcnt
    p = put32(p, timecnt);
    p = put32(p, typecnt);
    return put32(p, charcnt);
}

// A version 2 zoneinfo file: AAA (+1h) until 2026-01-01, BBB (+2h) until
// 2030-01-01, then AAA by the footer. The version 1 block is empty.
static int write_zone(const char *path)
{
    unsigned char buf[256], *p = buf;
    p = header(p, 0, 0, 0);
    p = header(p, 2, 2, 8);
    p = put32(p, 0); p = put32(p, 1767225600); // 2026-01-01T00:00Z
    p = put32(p, 0); p = put32(p, 1893456000); // 2030-01-01T00:00Z
    *p++ = 1; *p++ = 0;                        // the type of each
    p = put32(p, 3600); *p++ = 0; *p++ = 0;    // type 0: AAA
    p = put32(p, 7200); *p++ = 0; *p++ = 4;    // type 1: BBB
    memcpy(p, "AAA\0BBB\0", 8); p += 8;
    memcpy(p, "\nAAA-1\n", 7); p += 7;
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(buf, 1, p - buf, f) != (size_t)(p - buf) || fclose(f)) {
        printf("cannot write %s\n", path);
        return 1;
    }
    return 0;
}

int main(void)
{
    // no TZ and no /etc/localtime: UTC
    check(NULL, 1768478400, 12, 0, 0, "UTC");

    // a POSIX TZ string: US Eastern with its DST rules
    const char *est = "EST5EDT,M3.2.0,M11.1.0";
    check(est, 1768478400, 7, 0, -18000, "EST"); // 2026-01-15T12:00Z
    check(est, 1784116800, 8, 1, -14400, "EDT"); // 2026-07-15T12:00Z
    if (timezone != 18000 || daylight != 1 || strcmp(tzname[0], "EST") || strcmp(tzname[1], "EDT")) {
        printf("timezone %ld daylight %d tzname %s %s\n", timezone, daylight, tzname[0], tzname[1]);
        failures++;
    }
    check("<+0530>-5:30", 1768478400, 17, 0, 19800, "+0530");

    // DST without rules follows the US rules, as in glibc
    check("EST5EDT", 1768478400, 7, 0, -18000, "EST");
    check("EST5EDT", 1784116800, 8, 1, -14400, "EDT");

    // a zoneinfo file by name, under /usr/share/zoneinfo
    mkdir("/usr/share/zoneinfo/Test", 0755);
    if (write_zone("/usr/share/zoneinfo/Test/Zone") || write_zone("/usr/share/zoneinfo/TestZone") || write_zone("/work/zone"))
        return 1;
    check("Test/Zone", 1748779200, 13, 0, 3600, "AAA"); // 2025-06-01, before the first transition
    check("Test/Zone", 1780315200, 14, 0, 7200, "BBB"); // 2026-06-01, from the table
    check("Test/Zone", 1938081600, 13, 0, 3600, "AAA"); // 2031-06-01, from the footer

    // a bare name is a zoneinfo file first, as in glibc
    check("TestZone", 1780315200, 14, 0, 7200, "BBB");

    // a zoneinfo file by an absolute path, then back to a POSIX string
    check(":/work/zone", 1780315200, 14, 0, 7200, "BBB");
    check(est, 1784116800, 8, 1, -14400, "EDT");

    // a missing zoneinfo file is UTC
    check("Test/Missing", 1768478400, 12, 0, 0, "UTC");

    if (failures) return 1;
    printf("ok\n");
    return 0;
}
