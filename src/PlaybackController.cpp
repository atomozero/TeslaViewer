#include "PlaybackController.h"

#include "Messages.h"

#include <Handler.h>
#include <Message.h>
#include <MessageRunner.h>
#include <Messenger.h>


PlaybackController::PlaybackController(BHandler* target)
	:
	fTarget(target),
	fRunner(NULL),
	fFps(30.0f),
	fSpeed(1.0f),
	fRunning(false)
{
}


PlaybackController::~PlaybackController()
{
	delete fRunner;
}


void
PlaybackController::Start(float fps, float speed)
{
	if (fps > 0) fFps = fps;
	if (speed > 0) fSpeed = speed;
	fRunning = true;
	_Reschedule();
}


void
PlaybackController::Stop()
{
	fRunning = false;
	delete fRunner;
	fRunner = NULL;
}


void
PlaybackController::SetSpeed(float speed)
{
	if (speed <= 0) return;
	fSpeed = speed;
	if (fRunning) _Reschedule();
}


void
PlaybackController::_Reschedule()
{
	delete fRunner;
	fRunner = NULL;
	if (!fRunning) return;

	// Tick at the display frame rate only. Playback speed is applied by the
	// window's playback clock (which decides how far to advance each tick),
	// so the tick interval no longer depends on speed. This keeps a steady
	// redraw cadence and lets the clock drop/repeat frames as needed.
	bigtime_t interval = (bigtime_t)(1000000.0f / fFps);
	if (interval < 8000) interval = 8000;    // cap at ~120 Hz
	if (interval > 40000) interval = 40000;  // floor at ~25 Hz

	BMessage tick(kMsgPlaybackTick);
	BMessenger m(fTarget);
	fRunner = new BMessageRunner(m, &tick, interval);
}
