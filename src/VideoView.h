#ifndef TESLA_VIDEOVIEW_H
#define TESLA_VIDEOVIEW_H

#include <View.h>
#include <String.h>
#include <Locker.h>
#include <OS.h>

class BBitmap;
class BMediaFile;
class BMediaTrack;


class VideoView : public BView {
public:
							VideoView(const char* name, const char* label);
	virtual					~VideoView();

	virtual void			Draw(BRect updateRect);
	virtual void			MessageReceived(BMessage* msg);
	virtual void			MouseDown(BPoint where);

			void			SetGridIndex(int32 i) { fGridIndex = i; }
			int32			GridIndex() const { return fGridIndex; }

	// Loads a new clip. Returns true on success. If path is empty the
	// view shows a "no signal" placeholder.
			bool			LoadClip(const char* path);
			void			Unload();

	// Request that the background decoder advance the displayed frame up to
	// the given local time in microseconds. Non-blocking: the decode runs
	// on the view's own thread and the view is invalidated when ready.
			void			AdvanceToTime(bigtime_t localTarget);

	// Seek to the given time in microseconds, then read one frame so we
	// have something to display. Synchronous (runs on the caller thread).
			bool			SeekToMicros(bigtime_t t);

			bigtime_t		Duration() const { return fDuration; }
			bigtime_t		Position() const;
			float			FrameRate() const { return fFrameRate; }

	// Returns a newly allocated copy of the currently displayed frame
	// (caller owns it), taken under lock so it can't tear against the
	// decoder. NULL if there is no valid frame.
			BBitmap*		CloneCurrentFrame() const;

			void			SetActive(bool active);
			bool			IsActive() const { return fActive; }

private:
			bool			_OpenTrack(const char* path);
			void			_CloseTrack();
			void			_DrawPlaceholder(BRect r);
			status_t		_ReadOneFrame(BBitmap* dst, bigtime_t& outTime);
			void			_DecodeLoop();
	static	int32			_DecodeEntry(void* self);

private:
			BString			fLabel;
			BString			fPath;
			BMediaFile*		fFile;
			BMediaTrack*	fTrack;
			BBitmap*		fFrontBitmap;	// displayed (fFrontLock)
			BBitmap*		fBackBitmap;	// decode target (fTrackLock)
			uint8*			fStaging;
			size_t			fStagingSize;
			int32			fDecodedBytesPerRow;
			int32			fWidth;
			int32			fHeight;
			float			fFrameRate;
			bigtime_t		fDuration;
			bigtime_t		fPosition;		// displayed frame time (fFrontLock)
			bigtime_t		fDecodePos;		// last frame read (fTrackLock)
			bigtime_t		fRequestTime;	// decode target (fFrontLock)
			bool			fActive;
			int32			fGridIndex;

			bool			fQuit;			// (fFrontLock)
			thread_id		fDecodeThread;
			sem_id			fWakeSem;
	mutable	BLocker			fTrackLock;		// track + back buffer + decode pos
	mutable	BLocker			fFrontLock;		// front buffer + position + request
};

#endif
