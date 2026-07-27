#include "VideoView.h"

#include <Autolock.h>
#include <Bitmap.h>
#include <Entry.h>
#include <Font.h>
#include <MediaFile.h>
#include <MediaTrack.h>
#include <MediaDefs.h>
#include <Window.h>

#include <algorithm>
#include <cstdio>
#include <cstring>


VideoView::VideoView(const char* name, const char* label)
	:
	BView(name, B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
	fLabel(label),
	fFile(NULL),
	fTrack(NULL),
	fFrontBitmap(NULL),
	fBackBitmap(NULL),
	fStaging(NULL),
	fStagingSize(0),
	fDecodedBytesPerRow(0),
	fWidth(0),
	fHeight(0),
	fFrameRate(30.0f),
	fDuration(0),
	fPosition(0),
	fDecodePos(0),
	fRequestTime(0),
	fActive(false),
	fGridIndex(-1),
	fQuit(false),
	fDecodeThread(-1),
	fWakeSem(-1),
	fTrackLock("video track lock"),
	fFrontLock("video front lock")
{
	SetViewColor(0, 0, 0);
	SetLowColor(0, 0, 0);
	SetExplicitMinSize(BSize(160, 120));
}


VideoView::~VideoView()
{
	_CloseTrack();
}


void
VideoView::_CloseTrack()
{
	// Stop and join the decode thread first so nothing touches the track or
	// bitmaps while we tear them down.
	if (fDecodeThread >= 0) {
		fFrontLock.Lock();
		fQuit = true;
		fFrontLock.Unlock();
		if (fWakeSem >= 0)
			release_sem(fWakeSem);
		status_t ret;
		wait_for_thread(fDecodeThread, &ret);
		fDecodeThread = -1;
	}
	if (fWakeSem >= 0) {
		delete_sem(fWakeSem);
		fWakeSem = -1;
	}

	// The decode thread is gone; only this (window) thread touches state now.
	if (fFile != NULL && fTrack != NULL)
		fFile->ReleaseTrack(fTrack);
	fTrack = NULL;
	delete fFile;
	fFile = NULL;
	delete fFrontBitmap;
	fFrontBitmap = NULL;
	delete fBackBitmap;
	fBackBitmap = NULL;
	delete[] fStaging;
	fStaging = NULL;
	fStagingSize = 0;
	fDecodedBytesPerRow = 0;
	fWidth = fHeight = 0;
	fDuration = 0;
	fPosition = fDecodePos = fRequestTime = 0;
	fQuit = false;
	fPath = "";
}


bool
VideoView::_OpenTrack(const char* path)
{
	entry_ref ref;
	if (get_ref_for_path(path, &ref) != B_OK)
		return false;

	fFile = new BMediaFile(&ref);
	if (fFile->InitCheck() != B_OK)
		return false;

	for (int32 i = 0; i < fFile->CountTracks(); i++) {
		BMediaTrack* t = fFile->TrackAt(i);
		media_format f = {};
		if (t->EncodedFormat(&f) == B_OK && f.IsVideo()) {
			fTrack = t;
			break;
		}
		fFile->ReleaseTrack(t);
	}
	if (fTrack == NULL)
		return false;

	media_format decoded = {};
	decoded.type = B_MEDIA_RAW_VIDEO;
	decoded.u.raw_video = media_raw_video_format::wildcard;
	decoded.u.raw_video.display.format = B_RGB32;

	if (fTrack->DecodedFormat(&decoded) != B_OK)
		return false;

	fWidth     = decoded.u.raw_video.display.line_width;
	fHeight    = decoded.u.raw_video.display.line_count;
	fFrameRate = decoded.u.raw_video.field_rate > 0
				? decoded.u.raw_video.field_rate : 30.0f;
	fDuration  = fTrack->Duration();
	fDecodedBytesPerRow = decoded.u.raw_video.display.bytes_per_row;
	if (fDecodedBytesPerRow <= 0)
		fDecodedBytesPerRow = fWidth * 4;

	BRect b(0, 0, fWidth - 1, fHeight - 1);
	fFrontBitmap = new BBitmap(b, B_RGB32);
	fBackBitmap = new BBitmap(b, B_RGB32);
	if (!fFrontBitmap->IsValid() || !fBackBitmap->IsValid())
		return false;

	// If the decoder writes a different stride than the BBitmap expects we
	// can't decode straight into bitmap memory - use a staging buffer.
	if (fDecodedBytesPerRow != fFrontBitmap->BytesPerRow()) {
		fStagingSize = (size_t)fDecodedBytesPerRow * (size_t)fHeight;
		fStaging = new uint8[fStagingSize];
	}

	return true;
}


status_t
VideoView::_ReadOneFrame(BBitmap* dst, bigtime_t& outTime)
{
	int64 framesRead = 0;
	media_header header;
	void* target = fStaging != NULL ? (void*)fStaging : dst->Bits();
	status_t s = fTrack->ReadFrames(target, &framesRead, &header);
	if (s != B_OK || framesRead == 0)
		return s != B_OK ? s : B_ERROR;

	if (fStaging != NULL) {
		// Copy line by line from decoded stride to bitmap stride.
		int32 dstStride = dst->BytesPerRow();
		int32 copyBytes = std::min(dstStride, fDecodedBytesPerRow);
		uint8* d = (uint8*)dst->Bits();
		uint8* s2 = fStaging;
		for (int32 y = 0; y < fHeight; y++) {
			memcpy(d, s2, copyBytes);
			d  += dstStride;
			s2 += fDecodedBytesPerRow;
		}
	}
	outTime = header.start_time;
	return B_OK;
}


// Background decode loop: wake on the semaphore, decode forward until the
// requested time is reached into the back buffer, then swap it in as the
// displayed frame. All track access is serialized by fTrackLock; the buffer
// swap and the displayed position are guarded by the short-held fFrontLock.
void
VideoView::_DecodeLoop()
{
	while (true) {
		if (acquire_sem(fWakeSem) != B_OK)
			break;

		fFrontLock.Lock();
		bool quit = fQuit;
		bigtime_t target = fRequestTime;
		fFrontLock.Unlock();
		if (quit)
			break;

		fTrackLock.Lock();
		if (fTrack == NULL || fBackBitmap == NULL) {
			fTrackLock.Unlock();
			continue;
		}
		bool advanced = false;
		for (int guard = 0; fDecodePos < target && guard < 240; guard++) {
			bigtime_t t = 0;
			if (_ReadOneFrame(fBackBitmap, t) != B_OK)
				break;	// end-of-stream: keep the last decoded frame
			fDecodePos = t;
			advanced = true;
		}
		if (advanced) {
			fFrontLock.Lock();
			std::swap(fFrontBitmap, fBackBitmap);
			fPosition = fDecodePos;
			fFrontLock.Unlock();
		}
		fTrackLock.Unlock();

		// Use a timeout, never a plain LockLooper(): when the window thread
		// is tearing this clip down it holds the looper lock and joins this
		// thread, so an unbounded lock here would deadlock. On timeout we
		// just skip the redraw and loop back to notice the quit request.
		if (advanced && LockLooperWithTimeout(50000) == B_OK) {
			Invalidate();
			UnlockLooper();
		}
	}
}


int32
VideoView::_DecodeEntry(void* self)
{
	static_cast<VideoView*>(self)->_DecodeLoop();
	return 0;
}


bool
VideoView::LoadClip(const char* path)
{
	_CloseTrack();
	if (path == NULL || *path == '\0') {
		Invalidate();
		return false;
	}

	fTrackLock.Lock();
	fPath = path;
	if (!_OpenTrack(path)) {
		fTrackLock.Unlock();
		_CloseTrack();
		Invalidate();
		return false;
	}
	bigtime_t t = 0;
	if (_ReadOneFrame(fFrontBitmap, t) == B_OK)
		fDecodePos = t;
	fTrackLock.Unlock();

	fFrontLock.Lock();
	fPosition = fDecodePos;
	fRequestTime = fDecodePos;
	fQuit = false;
	fFrontLock.Unlock();

	fWakeSem = create_sem(0, "video wake");
	if (fWakeSem >= 0) {
		fDecodeThread = spawn_thread(_DecodeEntry, "video decode",
			B_NORMAL_PRIORITY, this);
		if (fDecodeThread >= 0)
			resume_thread(fDecodeThread);
	}

	Invalidate();
	return true;
}


void
VideoView::Unload()
{
	_CloseTrack();
	Invalidate();
}


void
VideoView::AdvanceToTime(bigtime_t localTarget)
{
	fFrontLock.Lock();
	if (localTarget > fRequestTime)
		fRequestTime = localTarget;
	fFrontLock.Unlock();
	if (fWakeSem >= 0)
		release_sem(fWakeSem);
}


bool
VideoView::SeekToMicros(bigtime_t t)
{
	BAutolock _(fTrackLock);
	if (fTrack == NULL || fBackBitmap == NULL)
		return false;
	if (t < 0) t = 0;
	if (fDuration > 0 && t > fDuration) t = fDuration;

	bigtime_t target = t;
	if (fTrack->SeekToTime(&target) != B_OK)
		return false;
	fDecodePos = target;

	bigtime_t got = 0;
	if (_ReadOneFrame(fBackBitmap, got) == B_OK)
		fDecodePos = got;

	fFrontLock.Lock();
	std::swap(fFrontBitmap, fBackBitmap);
	fPosition = fDecodePos;
	fRequestTime = fDecodePos;	// don't let the decoder run past the seek
	fFrontLock.Unlock();

	Invalidate();
	return true;
}


bigtime_t
VideoView::Position() const
{
	BAutolock _(fFrontLock);
	return fPosition;
}


BBitmap*
VideoView::CloneCurrentFrame() const
{
	BAutolock _(fFrontLock);
	if (fFrontBitmap == NULL || !fFrontBitmap->IsValid())
		return NULL;
	return new BBitmap(fFrontBitmap);
}


void
VideoView::SetActive(bool active)
{
	if (fActive == active) return;
	fActive = active;
	Invalidate();
}


void
VideoView::_DrawPlaceholder(BRect r)
{
	SetHighColor(20, 20, 20);
	FillRect(r);
	SetHighColor(120, 120, 120);
	BString msg = fLabel;
	if (fPath.Length() == 0)
		msg << " - no clip";
	float w = StringWidth(msg.String());
	font_height fh;
	GetFontHeight(&fh);
	float x = r.left + (r.Width() - w) / 2;
	float y = r.top + (r.Height() + fh.ascent) / 2;
	DrawString(msg.String(), BPoint(x, y));
}


void
VideoView::Draw(BRect updateRect)
{
	BRect b = Bounds();

	fFrontLock.Lock();
	BBitmap* bmp = fFrontBitmap;
	if (bmp == NULL || !bmp->IsValid()) {
		fFrontLock.Unlock();
		_DrawPlaceholder(b);
		return;
	}

	// Fit the frame inside the view preserving aspect.
	float srcW = fWidth;
	float srcH = fHeight;
	float scale = std::min(b.Width() / srcW, b.Height() / srcH);
	float dW = srcW * scale;
	float dH = srcH * scale;
	float dx = b.left + (b.Width() - dW) / 2;
	float dy = b.top + (b.Height() - dH) / 2;
	BRect dst(dx, dy, dx + dW, dy + dH);

	SetHighColor(0, 0, 0);
	FillRect(b);
	DrawBitmap(bmp, bmp->Bounds(), dst);
	fFrontLock.Unlock();

	// Label
	SetHighColor(255, 255, 255);
	SetLowColor(0, 0, 0);
	SetDrawingMode(B_OP_OVER);
	DrawString(fLabel.String(), BPoint(b.left + 6, b.top + 14));

	// Active highlight
	if (fActive) {
		SetHighColor(255, 80, 80);
		SetPenSize(3);
		StrokeRect(b.InsetByCopy(2, 2));
		SetPenSize(1);
	}
}


void
VideoView::MessageReceived(BMessage* msg)
{
	BView::MessageReceived(msg);
}


void
VideoView::MouseDown(BPoint /*where*/)
{
	BMessage m('vdcl');	// VideoView click
	m.AddInt32("grid", fGridIndex);
	Window()->PostMessage(&m);
}
