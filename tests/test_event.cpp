// Standalone unit tests for the timestamp parsing and global-timeline math
// in Event.cpp - the trickiest and most breakage-prone logic in the app.
//
// Build & run:  make test
//
// No test framework: a couple of CHECK macros keep it dependency-free and
// buildable against the same libbe the app already links.

#include "Event.h"

#include <cstdio>


static int g_total = 0;
static int g_fail = 0;

#define CHECK(cond) \
	do { \
		g_total++; \
		if (!(cond)) { \
			g_fail++; \
			fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
		} \
	} while (0)

#define CHECK_EQ(a, b) \
	do { \
		g_total++; \
		long long va = (long long)(a); \
		long long vb = (long long)(b); \
		if (va != vb) { \
			g_fail++; \
			fprintf(stderr, "FAIL %s:%d  %s (%lld) != %s (%lld)\n", \
				__FILE__, __LINE__, #a, va, #b, vb); \
		} \
	} while (0)


static const bigtime_t kUS = 1000000LL;


static void
test_parse_timestamp()
{
	// Both Tesla separators describe the same instant -> same epoch.
	int64 iso = ParseTeslaTimestamp("2026-03-25T14:20:38");
	int64 file = ParseTeslaTimestamp("2026-03-25_14-20-38");
	CHECK(iso > 0);
	CHECK(file > 0);
	CHECK_EQ(iso, file);

	// One minute apart parses to a 60-second delta.
	int64 a = ParseTeslaTimestamp("2026-03-25_14-19-26");
	int64 b = ParseTeslaTimestamp("2026-03-25_14-20-26");
	CHECK_EQ(b - a, 60);

	// Malformed / short input is rejected.
	CHECK_EQ(ParseTeslaTimestamp(NULL), -1);
	CHECK_EQ(ParseTeslaTimestamp(""), -1);
	CHECK_EQ(ParseTeslaTimestamp("2026-03-25"), -1);
}


static Event
make_event()
{
	Event ev;
	Clip c0; c0.time = "2026-03-25_14-19-26";
	Clip c1; c1.time = "2026-03-25_14-20-26";	// +60s
	ev.clips.push_back(c0);
	ev.clips.push_back(c1);
	ev.timestamp = "2026-03-25T14:20:38";		// alarm at +72s
	ev.camera = -1;
	return ev;
}


static void
test_timeline()
{
	Event ev = make_event();

	// Clip start offsets on the global timeline.
	CHECK_EQ(ev.ClipStartMicros(0), 0);
	CHECK_EQ(ev.ClipStartMicros(1), 60 * kUS);

	// First clip's nominal duration is the gap to the next clip; the last
	// clip falls back to the 1-minute Tesla convention.
	CHECK_EQ(ev.ClipNominalDurationMicros(0), 60 * kUS);
	CHECK_EQ(ev.ClipNominalDurationMicros(1), 60 * kUS);

	// Alarm sits 72s into the event.
	CHECK_EQ(ev.AlarmGlobalMicros(), 72 * kUS);

	// A global time of 72s lands inside clip 1, 12s in.
	bigtime_t local = -1;
	int32 c = ev.FindClipForGlobalTime(72 * kUS, local);
	CHECK_EQ(c, 1);
	CHECK_EQ(local, 12 * kUS);

	// A time inside the first clip.
	c = ev.FindClipForGlobalTime(30 * kUS, local);
	CHECK_EQ(c, 0);
	CHECK_EQ(local, 30 * kUS);

	// Past the end clamps to the last clip.
	c = ev.FindClipForGlobalTime(1000 * kUS, local);
	CHECK_EQ(c, 1);
}


static void
test_empty_event()
{
	Event ev;
	CHECK_EQ(ev.ClipStartMicros(0), 0);
	CHECK_EQ(ev.AlarmGlobalMicros(), -1);
	bigtime_t local = 0;
	CHECK_EQ(ev.FindClipForGlobalTime(0, local), -1);
}


int
main()
{
	test_parse_timestamp();
	test_timeline();
	test_empty_event();

	printf("%d/%d checks passed\n", g_total - g_fail, g_total);
	return g_fail == 0 ? 0 : 1;
}
