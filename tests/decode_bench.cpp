// Command-line decode benchmark: opens one or more Tesla clips with the same
// BMediaFile/BMediaTrack path VideoView uses and decodes them as fast as
// possible, reporting throughput. This measures whether the machine can
// sustain real-time playback of the 4 cameras (4 x ~36 fps = ~144 fps) and
// quantifies the cost the clock-driven "catch up" loop was paying.
//
// Build:  g++ -std=c++17 -O2 tests/decode_bench.cpp -o obj/decode_bench -lbe -lmedia
// Run:    obj/decode_bench <clip1.mp4> [clip2.mp4 ...]

#include <Application.h>
#include <Bitmap.h>
#include <Entry.h>
#include <MediaDefs.h>
#include <MediaFile.h>
#include <MediaTrack.h>
#include <OS.h>

#include <cstdio>
#include <vector>


struct Stream {
	BMediaFile*		file;
	BMediaTrack*	track;
	BBitmap*		bitmap;
	int32			width, height;
	float			fps;
	int64			frames;
	bool			eof;
	bigtime_t		firstTime, lastTime;
};


static bool
open_stream(const char* path, Stream& s)
{
	s.file = NULL; s.track = NULL; s.bitmap = NULL;
	s.frames = 0; s.eof = false;

	entry_ref ref;
	if (get_ref_for_path(path, &ref) != B_OK) return false;
	s.file = new BMediaFile(&ref);
	if (s.file->InitCheck() != B_OK) return false;

	for (int32 i = 0; i < s.file->CountTracks(); i++) {
		BMediaTrack* t = s.file->TrackAt(i);
		media_format f = {};
		if (t->EncodedFormat(&f) == B_OK && f.IsVideo()) { s.track = t; break; }
		s.file->ReleaseTrack(t);
	}
	if (s.track == NULL) return false;

	media_format decoded = {};
	decoded.type = B_MEDIA_RAW_VIDEO;
	decoded.u.raw_video = media_raw_video_format::wildcard;
	decoded.u.raw_video.display.format = B_RGB32;
	if (s.track->DecodedFormat(&decoded) != B_OK) return false;

	s.width  = decoded.u.raw_video.display.line_width;
	s.height = decoded.u.raw_video.display.line_count;
	s.fps    = decoded.u.raw_video.field_rate > 0
		? decoded.u.raw_video.field_rate : 30.0f;
	BRect b(0, 0, s.width - 1, s.height - 1);
	s.bitmap = new BBitmap(b, B_RGB32);
	return s.bitmap->IsValid();
}


static bool
read_one(Stream& s)
{
	int64 got = 0;
	media_header h;
	status_t r = s.track->ReadFrames(s.bitmap->Bits(), &got, &h);
	if (r != B_OK || got == 0) { s.eof = true; return false; }
	if (s.frames == 0) s.firstTime = h.start_time;
	s.lastTime = h.start_time;
	s.frames++;
	return true;
}


int
main(int argc, char* argv[])
{
	setbuf(stdout, NULL);	// unbuffered so partial output survives
	// The Media Kit needs an application context to reach the media server.
	BApplication app("application/x-vnd.teslaviewer-decodebench");
	if (argc < 2) {
		fprintf(stderr, "usage: %s <clip.mp4> [clip2 ...]\n", argv[0]);
		return 2;
	}
	const int64 kMaxPerStream = 600;	// sample enough to measure, stay quick

	std::vector<Stream> streams;
	for (int i = 1; i < argc; i++) {
		Stream s;
		if (!open_stream(argv[i], s)) {
			fprintf(stderr, "could not open %s\n", argv[i]);
			return 1;
		}
		printf("opened %-48s %dx%d @ %.2f fps\n",
			argv[i], s.width, s.height, s.fps);
		streams.push_back(s);
	}

	// Decode round-robin (one frame per stream per "tick"), exactly like the
	// playback loop, as fast as the CPU allows until every stream hits EOF.
	bigtime_t start = system_time();
	int64 total = 0;
	bool anyAlive = true;
	while (anyAlive) {
		anyAlive = false;
		for (size_t i = 0; i < streams.size(); i++) {
			if (streams[i].eof || streams[i].frames >= kMaxPerStream) continue;
			if (read_one(streams[i])) { total++; anyAlive = true; }
		}
	}
	bigtime_t elapsed = system_time() - start;

	double secs = (double)elapsed / 1000000.0;
	printf("\ndecoded %lld frames across %zu stream(s) in %.2f s\n",
		(long long)total, streams.size(), secs);
	printf("combined throughput: %.1f frames/s (%.1f per stream)\n",
		total / secs, (total / secs) / streams.size());

	// A clip is ~1 minute of real time; report the real-time factor.
	double videoSeconds = 0;
	for (size_t i = 0; i < streams.size(); i++)
		videoSeconds += streams[i].frames / streams[i].fps;
	printf("real-time factor: %.2fx (>1 means faster than real time)\n",
		videoSeconds / streams.size() / secs);

	printf("\nframe timestamps (header.start_time):\n");
	for (size_t i = 0; i < streams.size(); i++) {
		printf("  stream %zu: first=%lld us  last=%lld us  span=%.3f s over "
			"%lld frames%s\n", i,
			(long long)streams[i].firstTime, (long long)streams[i].lastTime,
			(streams[i].lastTime - streams[i].firstTime) / 1000000.0,
			(long long)streams[i].frames,
			streams[i].lastTime <= streams[i].firstTime
				? "   <-- NOT ADVANCING!" : "");
	}

	for (size_t i = 0; i < streams.size(); i++) {
		if (streams[i].file && streams[i].track)
			streams[i].file->ReleaseTrack(streams[i].track);
		delete streams[i].bitmap;
		delete streams[i].file;
	}
	return 0;
}
