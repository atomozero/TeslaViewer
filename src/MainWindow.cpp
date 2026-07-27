#include "MainWindow.h"

#include "AboutWindow.h"
#include "CameraMappingWindow.h"
#include "ClickableStringView.h"
#include "EventListItem.h"
#include "HeaderView.h"
#include "MapWindow.h"
#include "Messages.h"
#include "PlaybackController.h"
#include "PreferencesWindow.h"
#include "TimelineSlider.h"
#include "VideoView.h"

#include <set>

#include <Alert.h>
#include <Application.h>
#include <Bitmap.h>
#include <Catalog.h>
#include <BitmapStream.h>
#include <Box.h>
#include <Button.h>
#include <CardLayout.h>
#include <Directory.h>
#include <Entry.h>
#include <File.h>
#include <FilePanel.h>
#include <FindDirectory.h>
#include <GridLayout.h>
#include <GridLayoutBuilder.h>
#include <GroupLayout.h>
#include <LayoutBuilder.h>
#include <LayoutItem.h>
#include <ListView.h>
#include <Menu.h>
#include <MenuBar.h>
#include <OS.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <Notification.h>
#include <Path.h>
#include <Roster.h>
#include <ScrollView.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <TextControl.h>
#include <TranslatorFormats.h>
#include <TranslatorRoster.h>
#include <Window.h>

#include <ctime>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MainWindow"


MainWindow::MainWindow(const char* root)
	:
	BWindow(BRect(40, 40, 1200, 740), B_TRANSLATE("Tesla Sentry Viewer"),
		B_TITLED_WINDOW, B_QUIT_ON_WINDOW_CLOSE | B_AUTO_UPDATE_SIZE_LIMITS),
	fFolderPanel(NULL),
	fExportPanel(NULL),
	fSearchDebounce(NULL),
	fExportEvent(-1),
	fExportClip(-1),
	fExportWholeEvent(false),
	fMenuBar(NULL),
	fHeader(NULL),
	fStatusLeft(NULL),
	fStatusRight(NULL),
	fCurrentEvent(-1),
	fCurrentClip(-1),
	fGridContainer(NULL),
	fEventList(NULL),
	fSearchText(NULL),
	fDateMenu(NULL),
	fDateField(NULL),
	fPlayBtn(NULL),
	fAlarmBtn(NULL),
	fExportBtn(NULL),
	fSeek(NULL),
	fSpeedField(NULL),
	fSpeedMenu(NULL),
	fInfoTime(NULL),
	fInfoLoc(NULL),
	fInfoReason(NULL),
	fTimeLabel(NULL),
	fLoopItem(NULL),
	fMapWindow(NULL),
	fController(NULL),
	fPlaying(false),
	fLoop(false),
	fSpeed(1.0f),
	fSeeking(false),
	fScanning(false),
	fScanGen(0),
	fFocusedCam(-1)
{
	for (int i = 0; i < CAM_COUNT; i++) {
		fCamView[i] = NULL;
		fCamItem[i] = NULL;
	}

	fSettings.Load();
	// Constructor arg overrides saved setting if explicitly provided.
	if (root != NULL && *root != '\0')
		fRoot = root;
	else
		fRoot = fSettings.path;
	fSpeed = fSettings.speed;
	if (fSettings.frameValid) {
		MoveTo(fSettings.frame.LeftTop());
		ResizeTo(fSettings.frame.Width(), fSettings.frame.Height());
	}

	_BuildUI();
	fController = new PlaybackController(this);
	_Rescan();
}


MainWindow::~MainWindow()
{
	delete fController;
	delete fFolderPanel;
	delete fExportPanel;
	delete fSearchDebounce;
}


bool
MainWindow::QuitRequested()
{
	_SaveSettings();
	be_app->PostMessage(B_QUIT_REQUESTED);
	return true;
}


void
MainWindow::FrameMoved(BPoint /*origin*/)
{
	fSettings.frame = Frame();
	fSettings.frameValid = true;
}


void
MainWindow::FrameResized(float /*w*/, float /*h*/)
{
	fSettings.frame = Frame();
	fSettings.frameValid = true;
}


void
MainWindow::_SaveSettings()
{
	fSettings.path = fRoot;
	fSettings.speed = fSpeed;
	if (!fSettings.frameValid) fSettings.frame = Frame();
	fSettings.Save();
}


void
MainWindow::_UpdateStatus()
{
	if (fHeader == NULL) return;

	int32 total = (int32)fEvents.size();
	int32 shown = (int32)fFilteredIndices.size();

	if (fScanning) {
		fHeader->SetStatus(B_TRANSLATE("Scanning\xE2\x80\xA6"));
		if (fStatusLeft != NULL)
			fStatusLeft->SetText(B_TRANSLATE("Scanning\xE2\x80\xA6"));
	} else if (total == 0) {
		fHeader->SetStatus(B_TRANSLATE("No events found"), false, false);
		if (fStatusLeft != NULL)
			fStatusLeft->SetText(B_TRANSLATE("No events found"));
	} else {
		BString head;
		head.SetToFormat(B_TRANSLATE("%d events"), (int)total);
		fHeader->SetStatus(head.String(), true, false);

		if (fStatusLeft != NULL) {
			BString left;
			if (shown < total) {
				left.SetToFormat(B_TRANSLATE("Showing %d of %d events"),
					(int)shown, (int)total);
			} else {
				left = head;
			}
			fStatusLeft->SetText(left.String());
		}
	}

	if (fStatusRight != NULL) {
		fStatusRight->SetText(fRoot.IsEmpty()
			? B_TRANSLATE("(no folder)") : fRoot.String());
	}
}


void
MainWindow::_BuildUI()
{
	// --- menu bar -------------------------------------------------
	fMenuBar = new BMenuBar("menuBar");
	BMenu* fileMenu = new BMenu(B_TRANSLATE("File"));
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Open folder..."),
		new BMessage(kMsgOpenFolderDialog), 'O'));
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Rescan"),
		new BMessage(kMsgRescan), 'R'));
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Camera mapping..."),
		new BMessage(kMsgOpenCameraMap)));
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Settings..."),
		new BMessage(kMsgOpenPrefs)));
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Map of events..."),
		new BMessage(kMsgOpenMap), 'M'));
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Open event folder in Tracker"),
		new BMessage(kMsgOpenEventFolder)));
	fileMenu->AddSeparatorItem();
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Snapshot"),
		new BMessage(kMsgSnapshot)));
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Export 4-up..."),
		new BMessage(kMsgExport)));
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Export whole event..."),
		new BMessage(kMsgExportEvent)));
	fileMenu->AddSeparatorItem();
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Keyboard shortcuts..."),
		new BMessage(kMsgShortcuts)));
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("About TeslaViewer..."),
		new BMessage(kMsgAbout)));
	fileMenu->AddSeparatorItem();
	fileMenu->AddItem(new BMenuItem(B_TRANSLATE("Quit"),
		new BMessage(B_QUIT_REQUESTED), 'Q'));
	fMenuBar->AddItem(fileMenu);

	// --- playback menu --------------------------------------------
	BMenu* playMenu = new BMenu(B_TRANSLATE("Playback"));
	playMenu->AddItem(new BMenuItem(B_TRANSLATE("Previous event"),
		new BMessage(kMsgPrevEvent), '['));
	playMenu->AddItem(new BMenuItem(B_TRANSLATE("Next event"),
		new BMessage(kMsgNextEvent), ']'));
	playMenu->AddSeparatorItem();
	fLoopItem = new BMenuItem(B_TRANSLATE("Loop event"),
		new BMessage(kMsgToggleLoop), 'L');
	playMenu->AddItem(fLoopItem);
	playMenu->AddSeparatorItem();
	playMenu->AddItem(new BMenuItem(B_TRANSLATE("Delete event..."),
		new BMessage(kMsgDeleteEvent)));
	fMenuBar->AddItem(playMenu);

	// --- sidebar: search + date filter + event list ---------------
	fSearchText = new BTextControl("searchText", "", "",
		new BMessage(kMsgSearchChanged));
	fSearchText->SetModificationMessage(new BMessage(kMsgSearchChanged));

	fDateMenu = new BMenu(B_TRANSLATE("Period"));
	fDateMenu->SetRadioMode(true);
	fDateMenu->SetLabelFromMarked(true);
	struct { const char* label; int32 days; } periods[] = {
		{B_TRANSLATE_MARK("All time"),      0},
		{B_TRANSLATE_MARK("Last 7 days"),   7},
		{B_TRANSLATE_MARK("Last 30 days"),  30},
		{B_TRANSLATE_MARK("Last 365 days"), 365},
	};
	for (size_t i = 0; i < sizeof(periods) / sizeof(periods[0]); i++) {
		BMessage* m = new BMessage(kMsgDateFilterChanged);
		m->AddInt32("days", periods[i].days);
		BMenuItem* it = new BMenuItem(B_TRANSLATE(periods[i].label), m);
		if (i == 0) it->SetMarked(true);
		fDateMenu->AddItem(it);
	}
	fDateField = new BMenuField("dateField", B_TRANSLATE("Period:"), fDateMenu);

	fEventList = new BListView("eventList", B_SINGLE_SELECTION_LIST);
	fEventList->SetSelectionMessage(new BMessage(kMsgEventSelected));
	BScrollView* listScroll = new BScrollView("eventScroll", fEventList,
		0, false, true);
	listScroll->SetExplicitMinSize(BSize(300, 200));

	BButton* rescanBtn = new BButton("rescan", B_TRANSLATE("Rescan"),
		new BMessage(kMsgRescan));

	BBox* sideBox = new BBox("sideBox");
	sideBox->SetLabel(B_TRANSLATE("Events"));
	BLayoutBuilder::Group<>(sideBox, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_SMALL_INSETS, B_USE_BIG_INSETS,
			B_USE_SMALL_INSETS, B_USE_SMALL_INSETS)
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(new BStringView("searchLabel", B_TRANSLATE("Search:")))
			.Add(fSearchText)
		.End()
		.Add(fDateField)
		.Add(listScroll)
		.Add(rescanBtn);

	// --- video grid (2x2) -----------------------------------------
	fCamView[CAM_FRONT] = new VideoView("camFront", "Front");
	fCamView[CAM_BACK]  = new VideoView("camBack",  "Back");
	fCamView[CAM_LEFT]  = new VideoView("camLeft",  "Left repeater");
	fCamView[CAM_RIGHT] = new VideoView("camRight", "Right repeater");
	for (int i = 0; i < CAM_COUNT; i++)
		fCamView[i]->SetGridIndex(i);

	BGridLayout* gridLayout = new BGridLayout(B_USE_SMALL_SPACING,
		B_USE_SMALL_SPACING);
	fGridContainer = new BView("camGrid", 0, gridLayout);
	fCamItem[CAM_FRONT] = gridLayout->AddView(fCamView[CAM_FRONT], 0, 0);
	fCamItem[CAM_BACK]  = gridLayout->AddView(fCamView[CAM_BACK],  1, 0);
	fCamItem[CAM_LEFT]  = gridLayout->AddView(fCamView[CAM_LEFT],  0, 1);
	fCamItem[CAM_RIGHT] = gridLayout->AddView(fCamView[CAM_RIGHT], 1, 1);

	// --- info bar -------------------------------------------------
	fInfoTime   = new BStringView("infoTime",   B_TRANSLATE("No event selected"));
	fInfoLoc    = new ClickableStringView("infoLoc", "");
	fInfoReason = new BStringView("infoReason", "");
	BFont bold(be_bold_font);
	fInfoTime->SetFont(&bold);

	// --- transport bar --------------------------------------------
	fPlayBtn = new BButton("playBtn", B_TRANSLATE("Play"),
		new BMessage(kMsgPlayPause));
	fAlarmBtn = new BButton("alarmBtn", B_TRANSLATE("Go to alarm"),
		new BMessage(kMsgGoToAlarm));
	fExportBtn = new BButton("exportBtn", B_TRANSLATE("Export 4-up..."),
		new BMessage(kMsgExport));

	BButton* snapshotBtn = new BButton("snapshotBtn", B_TRANSLATE("Snapshot"),
		new BMessage(kMsgSnapshot));

	fSeek = new TimelineSlider("seek", new BMessage(kMsgSeek));

	fTimeLabel = new BStringView("timeLabel", "00:00 / 00:00");

	fSpeedMenu = new BMenu(B_TRANSLATE("Speed"));
	fSpeedMenu->SetRadioMode(true);
	fSpeedMenu->SetLabelFromMarked(true);
	const float speeds[] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f};
	for (size_t i = 0; i < sizeof(speeds) / sizeof(speeds[0]); i++) {
		char buf[16];
		snprintf(buf, sizeof(buf), "%gx", speeds[i]);
		BMessage* m = new BMessage(kMsgSpeedChanged);
		m->AddFloat("speed", speeds[i]);
		BMenuItem* it = new BMenuItem(buf, m);
		if (speeds[i] == fSpeed) it->SetMarked(true);
		fSpeedMenu->AddItem(it);
	}
	fSpeedField = new BMenuField("speedField", B_TRANSLATE("Speed:"), fSpeedMenu);

	BView* transport = BLayoutBuilder::Group<>(B_HORIZONTAL, B_USE_SMALL_SPACING)
		.Add(fPlayBtn)
		.Add(fAlarmBtn)
		.Add(fTimeLabel)
		.AddGlue()
		.Add(fSpeedField)
		.Add(snapshotBtn)
		.Add(fExportBtn)
		.View();

	// --- right pane -----------------------------------------------
	// The seek slider sits on its own row so it spans the full width of the
	// two side-by-side cameras, above the transport buttons.
	BView* rightPane = BLayoutBuilder::Group<>(B_VERTICAL, B_USE_SMALL_SPACING)
		.Add(fInfoTime)
		.Add(fInfoLoc)
		.Add(fInfoReason)
		.AddStrut(4)
		.Add(fGridContainer)
		.Add(fSeek)
		.Add(transport)
		.View();

	// --- hero header (LocalSend style) ----------------------------
	fHeader = new HeaderView(B_TRANSLATE("Tesla Sentry Viewer"));

	// --- bottom status bar ----------------------------------------
	fStatusLeft = new BStringView("statusLeft", "");
	fStatusRight = new BStringView("statusRight", "");
	BFont smallFont(be_plain_font);
	smallFont.SetSize(be_plain_font->Size() - 1);
	rgb_color muted = tint_color(ui_color(B_PANEL_TEXT_COLOR), 0.6);
	fStatusLeft->SetFont(&smallFont);
	fStatusRight->SetFont(&smallFont);
	fStatusLeft->SetHighColor(muted);
	fStatusRight->SetHighColor(muted);
	fStatusRight->SetAlignment(B_ALIGN_RIGHT);

	// --- root layout ----------------------------------------------
	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(fMenuBar)
		.Add(fHeader)
		.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_WINDOW_INSETS)
			.Add(sideBox, 0.25f)
			.Add(rightPane, 0.75f)
		.End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.AddGroup(B_HORIZONTAL, B_USE_DEFAULT_SPACING)
			.SetInsets(B_USE_WINDOW_INSETS, B_USE_HALF_ITEM_SPACING,
				B_USE_WINDOW_INSETS, B_USE_HALF_ITEM_SPACING)
			.Add(fStatusLeft)
			.AddGlue()
			.Add(fStatusRight)
		.End();

	_UpdateStatus();
}


// Data handed to the background scan thread.
struct ScanJob {
	BMessenger	target;
	BString		root;
	int32		gen;
};


static int32
ScanThread(void* data)
{
	ScanJob* job = static_cast<ScanJob*>(data);
	std::vector<Event>* result = new std::vector<Event>();
	EventScanner::Scan(job->root.String(), *result);

	BMessage done(kMsgScanDone);
	done.AddPointer("result", result);
	done.AddInt32("gen", job->gen);
	job->target.SendMessage(&done);

	delete job;
	return 0;
}


void
MainWindow::_Rescan()
{
	// Scan on a worker thread so a large USB drive with many events never
	// freezes the UI. A generation counter drops results from a previous
	// scan if the user has since changed folder or rescanned.
	fScanGen++;
	fScanning = true;

	if (fPlaying) _TogglePlay();
	fCurrentEvent = -1;
	fCurrentClip = -1;
	for (int i = 0; i < CAM_COUNT; i++)
		fCamView[i]->Unload();
	while (fEventList->CountItems() > 0)
		delete fEventList->RemoveItem((int32)0);
	fFilteredIndices.clear();
	fEvents.clear();
	fInfoTime->SetText(B_TRANSLATE("Scanning..."));
	fInfoLoc->SetText("");
	fInfoReason->SetText("");
	_UpdateStatus();

	ScanJob* job = new ScanJob;
	job->target = BMessenger(this);
	job->root = fRoot;
	job->gen = fScanGen;

	thread_id t = spawn_thread(ScanThread, "event scan",
		B_NORMAL_PRIORITY, job);
	if (t < B_OK) {
		// Fall back to a synchronous scan if the thread can't be created.
		delete job;
		fScanning = false;
		EventScanner::Scan(fRoot.String(), fEvents);
		_RebuildEventList();
		return;
	}
	resume_thread(t);
}


void
MainWindow::_OnScanDone(BMessage* msg)
{
	void* ptr = NULL;
	int32 gen = -1;
	msg->FindPointer("result", &ptr);
	msg->FindInt32("gen", &gen);
	std::vector<Event>* result = static_cast<std::vector<Event>*>(ptr);

	if (gen != fScanGen) {
		// A newer scan superseded this one; discard the stale result.
		delete result;
		return;
	}

	fScanning = false;
	if (result != NULL) {
		fEvents.swap(*result);
		delete result;
	}
	_RebuildEventList();

	// Debug hook for CPU measurement: TV_AUTOPLAY=1 loops playback as soon
	// as the first event is loaded, so the app can be driven headlessly.
	if (getenv("TV_AUTOPLAY") != NULL && fCurrentEvent >= 0 && !fPlaying) {
		fLoop = true;
		if (fLoopItem != NULL) fLoopItem->SetMarked(true);
		PostMessage(kMsgPlayPause);
	}
}


void
MainWindow::_RebuildEventList()
{
	while (fEventList->CountItems() > 0)
		delete fEventList->RemoveItem((int32)0);
	fFilteredIndices.clear();

	BString needle;
	if (fSearchText != NULL) needle = fSearchText->Text();
	needle.ToLower();

	int64 cutoff = 0;
	if (fDateMenu != NULL) {
		BMenuItem* m = fDateMenu->FindMarked();
		if (m != NULL && m->Message() != NULL) {
			int32 days = 0;
			m->Message()->FindInt32("days", &days);
			if (days > 0)
				cutoff = (int64)time(NULL) - (int64)days * 86400LL;
		}
	}

	for (size_t i = 0; i < fEvents.size(); i++) {
		const Event& ev = fEvents[i];

		if (needle.Length() > 0) {
			BString hay;
			hay << ev.city << " " << ev.street << " "
				<< ev.reason << " " << ev.folderName;
			hay.ToLower();
			if (hay.FindFirst(needle) < 0) continue;
		}

		if (cutoff > 0 && !ev.timestamp.IsEmpty()) {
			int64 ts = ParseTeslaTimestamp(ev.timestamp.String());
			if (ts > 0 && ts < cutoff) continue;
		}

		BString line1 = ev.timestamp.IsEmpty()
			? ev.folderName : ev.timestamp;
		BString line2;
		if (!ev.city.IsEmpty()) line2 << ev.city;
		if (!ev.street.IsEmpty()) {
			if (!line2.IsEmpty()) line2 << ", ";
			line2 << ev.street;
		}
		BPath thumb(ev.folderPath.String(), "thumb.png");
		fEventList->AddItem(new EventListItem(thumb.Path(),
			line1.String(), line2.String()));
		fFilteredIndices.push_back((int32)i);
	}

	_UpdateStatus();

	if (fFilteredIndices.empty()) {
		fInfoTime->SetText(fEvents.empty()
			? B_TRANSLATE("No events found")
			: B_TRANSLATE("No events match the filter"));
		fInfoLoc->SetText("");
		fInfoReason->SetText("");
		return;
	}

	fEventList->Select(0);
	_LoadEvent(fFilteredIndices[0]);
}


void
MainWindow::_LoadEvent(int32 index)
{
	if (index < 0 || (size_t)index >= fEvents.size())
		return;
	fCurrentEvent = index;

	Event& ev = fEvents[index];
	_UpdateInfo();

	// Configure slider markers from clip boundaries + alarm.
	bigtime_t total = _EventDuration();
	std::vector<double> bounds;
	if (total > 0) {
		for (size_t i = 1; i < ev.clips.size(); i++) {
			double n = (double)ev.ClipStartMicros(i) / (double)total;
			bounds.push_back(n);
		}
	}
	fSeek->SetClipBoundaries(bounds);

	bigtime_t alarm = ev.AlarmGlobalMicros();
	if (alarm >= 0 && total > 0)
		fSeek->SetAlarmPosition((double)alarm / (double)total);
	else
		fSeek->SetAlarmPosition(-1.0);

	// Pick the clip closest to (but not after) the alarm; load it.
	int32 best = 0;
	if (alarm >= 0) {
		bigtime_t local;
		int32 c = ev.FindClipForGlobalTime(alarm, local);
		if (c >= 0) best = c;
	}
	_LoadClipInternal(best);

	fSeek->SetEnabled(total > 0);
	_UpdateSliderFromPosition();
	_UpdateTimeLabel();
}


void
MainWindow::_LoadClipInternal(int32 clipIndex)
{
	if (fCurrentEvent < 0) return;
	Event& ev = fEvents[fCurrentEvent];
	if (clipIndex < 0 || (size_t)clipIndex >= ev.clips.size()) return;
	fCurrentClip = clipIndex;

	const Clip& c = ev.clips[clipIndex];
	for (int i = 0; i < CAM_COUNT; i++)
		fCamView[i]->LoadClip(c.path[i].String());

	int triggerGrid = fSettings.CameraToGrid(ev.camera);
	for (int i = 0; i < CAM_COUNT; i++)
		fCamView[i]->SetActive(triggerGrid == i);
}


void
MainWindow::GoToAlarm()
{
	if (fCurrentEvent < 0) return;
	bigtime_t alarm = fEvents[fCurrentEvent].AlarmGlobalMicros();
	if (alarm < 0) return;

	bigtime_t local;
	int32 c = fEvents[fCurrentEvent].FindClipForGlobalTime(alarm, local);
	if (c < 0) return;
	if (c != fCurrentClip)
		_LoadClipInternal(c);
	for (int i = 0; i < CAM_COUNT; i++)
		fCamView[i]->SeekToMicros(local);
	_UpdateSliderFromPosition();
	_UpdateTimeLabel();
}


void
MainWindow::_SeekGlobal(bigtime_t global)
{
	if (fCurrentEvent < 0) return;
	bigtime_t dur = _EventDuration();
	if (global < 0) global = 0;
	if (dur > 0 && global > dur) global = dur;

	bigtime_t local = 0;
	int32 c = fEvents[fCurrentEvent].FindClipForGlobalTime(global, local);
	if (c < 0) return;
	if (c != fCurrentClip)
		_LoadClipInternal(c);
	for (int i = 0; i < CAM_COUNT; i++)
		fCamView[i]->SeekToMicros(local);
	_UpdateSliderFromPosition();
	_UpdateTimeLabel();
}


void
MainWindow::_SelectRelativeEvent(int32 delta)
{
	if (fFilteredIndices.empty()) return;

	int32 cur = -1;
	for (size_t i = 0; i < fFilteredIndices.size(); i++) {
		if (fFilteredIndices[i] == fCurrentEvent) {
			cur = (int32)i;
			break;
		}
	}
	if (cur < 0) cur = 0;

	int32 next = cur + delta;
	if (next < 0) next = 0;
	if ((size_t)next >= fFilteredIndices.size())
		next = (int32)fFilteredIndices.size() - 1;
	if (next == cur) return;

	if (fPlaying) _TogglePlay();
	fEventList->Select(next);
	fEventList->ScrollToSelection();
	_LoadEvent(fFilteredIndices[next]);
}


void
MainWindow::_ToggleLoop()
{
	fLoop = !fLoop;
	if (fLoopItem != NULL)
		fLoopItem->SetMarked(fLoop);
}


void
MainWindow::_StepFrame(int32 dir)
{
	if (fCurrentEvent < 0) return;
	if (fPlaying) _TogglePlay();	// stepping only makes sense while paused

	float fps = fCamView[CAM_FRONT]->FrameRate();
	if (fps <= 0) fps = 30.0f;
	bigtime_t frame = (bigtime_t)(1000000.0f / fps);
	_SeekGlobal(_CurrentGlobalPosition() + (bigtime_t)dir * frame);
}


void
MainWindow::_OpenEventFolder()
{
	if (fCurrentEvent < 0) return;
	entry_ref ref;
	if (get_ref_for_path(fEvents[fCurrentEvent].folderPath.String(), &ref)
			== B_OK)
		be_roster->Launch(&ref);
}


// Recursively remove a directory and everything under it.
static status_t
DeleteRecursive(const char* path)
{
	BEntry entry(path);
	if (entry.InitCheck() != B_OK)
		return B_ERROR;
	if (entry.IsDirectory()) {
		BDirectory dir(&entry);
		BEntry child;
		while (dir.GetNextEntry(&child) == B_OK) {
			BPath p;
			if (child.GetPath(&p) == B_OK)
				DeleteRecursive(p.Path());
		}
	}
	return entry.Remove();
}


void
MainWindow::_DeleteCurrentEvent()
{
	if (fCurrentEvent < 0 || (size_t)fCurrentEvent >= fEvents.size())
		return;

	BString folder = fEvents[fCurrentEvent].folderPath;
	BString msg = B_TRANSLATE("Permanently delete this event and all its "
		"clips?\n\n");
	msg << folder;

	BAlert* a = new BAlert(B_TRANSLATE("Delete event"), msg.String(),
		B_TRANSLATE("Cancel"), B_TRANSLATE("Delete"), NULL,
		B_WIDTH_AS_USUAL, B_WARNING_ALERT);
	a->SetShortcut(0, B_ESCAPE);
	if (a->Go() != 1)
		return;	// user chose Cancel

	if (fPlaying) _TogglePlay();
	// Release the open media files inside the folder before deleting it.
	for (int i = 0; i < CAM_COUNT; i++)
		fCamView[i]->Unload();

	if (DeleteRecursive(folder.String()) != B_OK) {
		(new BAlert(B_TRANSLATE("Delete event"),
			B_TRANSLATE("Could not delete the event folder "
				"(is the drive read-only?)."),
			B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT))->Go();
		return;
	}

	fEvents.erase(fEvents.begin() + fCurrentEvent);
	fCurrentEvent = -1;
	fCurrentClip = -1;
	_RebuildEventList();
}


void
MainWindow::_ShowShortcuts()
{
	(new BAlert(B_TRANSLATE("Keyboard shortcuts"),
		B_TRANSLATE(
		"Space\tPlay / pause\n"
		"A / Up\tGo to the alarm instant\n"
		"F\tToggle fullscreen on the focused camera\n"
		"1 - 4\tSet the active camera\n"
		"Left / Right\tSeek 5 seconds back / forward\n"
		", / .\tStep one frame back / forward (paused)\n"
		"[ / ]\tPrevious / next event\n"
		"L\tToggle loop\n"
		"S\tSnapshot the active camera\n"),
		B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
		B_INFO_ALERT))->Go();
}


void
MainWindow::ToggleFullscreen(int32 cameraIndex)
{
	if (cameraIndex < 0 || cameraIndex >= CAM_COUNT) return;

	bool goingFullscreen = fFocusedCam != cameraIndex;
	for (int i = 0; i < CAM_COUNT; i++) {
		if (fCamItem[i] == NULL) continue;
		fCamItem[i]->SetVisible(!goingFullscreen || i == cameraIndex);
	}
	fFocusedCam = goingFullscreen ? cameraIndex : -1;
	fGridContainer->InvalidateLayout(true);
}


void
MainWindow::_TogglePlay()
{
	if (fPlaying) {
		fController->Stop();
		fPlaying = false;
		fPlayBtn->SetLabel(B_TRANSLATE("Play"));
	} else {
		float fps = fCamView[CAM_FRONT]->FrameRate();
		if (fps <= 0) fps = 30.0f;
		fController->Start(fps, fSpeed);
		fPlaying = true;
		fPlayBtn->SetLabel(B_TRANSLATE("Pause"));
	}
}


void
MainWindow::_OnTick()
{
	// Advance every camera by exactly one frame per tick. Playback speed is
	// applied by the tick rate (see PlaybackController), which keeps the four
	// same-rate cameras frame-locked and, crucially, bounds decoding to the
	// real frame rate instead of chasing the clips' unreliable timestamps.
	bool anyAlive = false;
	for (int i = 0; i < CAM_COUNT; i++) {
		if (fCamView[i]->AdvanceFrame())
			anyAlive = true;
	}

	static int dbgTicks = 0;
	if (getenv("TV_AUTOPLAY") && dbgTicks < 5) {
		fprintf(stderr, "TICK %d: anyAlive=%d clip=%d frontPos=%lld\n",
			dbgTicks++, anyAlive, (int)fCurrentClip,
			(long long)fCamView[CAM_FRONT]->Position());
	}

	if (!anyAlive) {
		// End of the current clip: move to the next one, loop, or stop.
		if (fCurrentEvent >= 0
			&& (size_t)(fCurrentClip + 1)
				< fEvents[fCurrentEvent].clips.size()) {
			_LoadClipInternal(fCurrentClip + 1);
		} else if (fLoop) {
			_SeekGlobal(0);
		} else if (fPlaying) {
			_TogglePlay();
		}
	}

	if (!fSeeking)
		_UpdateSliderFromPosition();
	_UpdateTimeLabel();
}


void
MainWindow::_OnSeekGlobal()
{
	if (fCurrentEvent < 0) return;
	fSeeking = true;
	bigtime_t total = _EventDuration();
	if (total <= 0) { fSeeking = false; return; }

	bigtime_t global = (bigtime_t)((double)fSeek->Value()
		* (double)total / 1000.0);

	bigtime_t local;
	int32 c = fEvents[fCurrentEvent].FindClipForGlobalTime(global, local);
	if (c < 0) { fSeeking = false; return; }

	if (c != fCurrentClip)
		_LoadClipInternal(c);

	for (int i = 0; i < CAM_COUNT; i++)
		fCamView[i]->SeekToMicros(local);

	_UpdateTimeLabel();
	fSeeking = false;
}


void
MainWindow::_OnSpeed()
{
	BMenuItem* m = fSpeedMenu->FindMarked();
	if (m == NULL) return;
	BMessage* msg = m->Message();
	if (msg == NULL) return;
	float s = 1.0f;
	msg->FindFloat("speed", &s);
	fSpeed = s;
	fSettings.speed = s;
	fController->SetSpeed(s);
}


void
MainWindow::_OpenFolderDialog()
{
	if (fFolderPanel == NULL) {
		BMessenger m(this);
		fFolderPanel = new BFilePanel(B_OPEN_PANEL, &m, NULL,
			B_DIRECTORY_NODE, false, NULL, NULL, true, true);
	}
	entry_ref ref;
	BEntry entry(fRoot.String(), true);
	if (entry.InitCheck() == B_OK && entry.GetRef(&ref) == B_OK)
		fFolderPanel->SetPanelDirectory(&ref);
	fFolderPanel->Show();
}


void
MainWindow::_SetRoot(const char* path)
{
	if (path == NULL || *path == '\0') return;
	if (fPlaying) _TogglePlay();
	fRoot = path;
	fSettings.path = path;
	fSettings.Save();
	_Rescan();
}


void
MainWindow::_UpdateInfo()
{
	if (fCurrentEvent < 0) return;
	const Event& ev = fEvents[fCurrentEvent];

	BString line1;
	line1 << ev.timestamp;
	if (line1.IsEmpty()) line1 = ev.folderName;
	fInfoTime->SetText(line1.String());

	BString line2;
	if (!ev.city.IsEmpty()) line2 << ev.city;
	if (!ev.street.IsEmpty()) {
		if (!line2.IsEmpty()) line2 << ", ";
		line2 << ev.street;
	}
	if (!ev.estLat.IsEmpty() && !ev.estLon.IsEmpty()) {
		if (!line2.IsEmpty()) line2 << "  -  ";
		line2 << "GPS " << ev.estLat << ", " << ev.estLon;

		BMessage* click = new BMessage(kMsgOpenMap);
		click->AddDouble("centerLat", atof(ev.estLat.String()));
		click->AddDouble("centerLon", atof(ev.estLon.String()));
		fInfoLoc->SetClickMessage(click);
	} else {
		fInfoLoc->SetClickMessage(NULL);
	}
	fInfoLoc->SetText(line2.String());

	BString line3 = B_TRANSLATE("Reason: ");
	line3 << (ev.reason.IsEmpty()
		? B_TRANSLATE("(unknown)") : ev.reason.String());
	if (ev.camera >= 0) {
		int g = fSettings.CameraToGrid(ev.camera);
		const char* name = (g >= 0 && g < CAM_COUNT)
			? CameraName((CameraId)g) : B_TRANSLATE("(unknown)");
		line3 << "    " << B_TRANSLATE("Trigger camera: ") << name;
		line3 << " (id " << ev.camera << ")";
	}
	fInfoReason->SetText(line3.String());
}


static void
FormatTime(bigtime_t us, char* buf, size_t n)
{
	int64 secs = us / 1000000LL;
	int m = (int)(secs / 60);
	int s = (int)(secs % 60);
	snprintf(buf, n, "%02d:%02d", m, s);
}


void
MainWindow::_UpdateTimeLabel()
{
	bigtime_t pos = _CurrentGlobalPosition();
	bigtime_t dur = _EventDuration();
	char a[16], b[16], out[128];
	FormatTime(pos, a, sizeof(a));
	FormatTime(dur, b, sizeof(b));
	BString clock = _CurrentWallClock();
	BString tail;
	if (fCurrentEvent >= 0 && fEvents[fCurrentEvent].clips.size() > 1) {
		tail.SetToFormat("    clip %d/%d",
			(int)fCurrentClip + 1,
			(int)fEvents[fCurrentEvent].clips.size());
	}
	if (clock.Length() > 0) {
		snprintf(out, sizeof(out), "%s / %s    [%s]%s",
			a, b, clock.String(), tail.String());
	} else {
		snprintf(out, sizeof(out), "%s / %s%s", a, b, tail.String());
	}
	fTimeLabel->SetText(out);
}


BString
MainWindow::_CurrentWallClock() const
{
	if (fCurrentEvent < 0 || fCurrentClip < 0) return BString();
	const Event& ev = fEvents[fCurrentEvent];
	if ((size_t)fCurrentClip >= ev.clips.size()) return BString();

	int64 base = ParseTeslaTimestamp(ev.clips[fCurrentClip].time.String());
	if (base < 0) return BString();

	bigtime_t offset = fCamView[CAM_FRONT]->Position();
	time_t now = (time_t)(base + offset / 1000000LL);

	struct tm lt;
	if (localtime_r(&now, &lt) == NULL) return BString();
	char buf[16];
	snprintf(buf, sizeof(buf), "%02d:%02d:%02d",
		lt.tm_hour, lt.tm_min, lt.tm_sec);
	return BString(buf);
}


int32
MainWindow::_SnapshotCamera() const
{
	if (fFocusedCam >= 0) return fFocusedCam;
	if (fCurrentEvent >= 0) {
		int g = TriggerCameraToGrid(fEvents[fCurrentEvent].camera);
		if (g >= 0) return g;
	}
	return CAM_FRONT;
}


void
MainWindow::_SaveSnapshot()
{
	int32 cam = _SnapshotCamera();
	BBitmap* src = fCamView[cam]->CurrentFrame();
	if (src == NULL || !src->IsValid() || fCurrentEvent < 0) {
		(new BAlert(B_TRANSLATE("Snapshot"),
			B_TRANSLATE("No frame available."), B_TRANSLATE("OK")))->Go();
		return;
	}

	// Build path: <event folder>/snapshot_<cam>_<wallclock>.png
	BString wall = _CurrentWallClock();
	wall.ReplaceAll(":", "-");
	if (wall.Length() == 0) wall = "frame";

	BString camName(CameraName((CameraId)cam));
	camName.ReplaceAll(" ", "_");

	BString fileName;
	fileName << "snapshot_" << camName << "_" << wall << ".png";

	// Prefer the user's snapshot folder if set, then the event folder, then
	// the Desktop (Tesla USB drives are frequently mounted read-only).
	std::vector<BString> dirs;
	if (!fSettings.snapshotDir.IsEmpty())
		dirs.push_back(fSettings.snapshotDir);
	dirs.push_back(fEvents[fCurrentEvent].folderPath);
	BPath desktop;
	if (find_directory(B_DESKTOP_DIRECTORY, &desktop) == B_OK)
		dirs.push_back(BString(desktop.Path()));

	status_t s = B_ERROR;
	BString savedPath;
	for (size_t d = 0; d < dirs.size() && s != B_OK; d++) {
		BString path;
		path << dirs[d] << "/" << fileName;

		// Clone the bitmap so BBitmapStream owns its own copy; the live
		// bitmap stays attached to VideoView for ongoing decode.
		BBitmap* copy = new BBitmap(src);
		if (copy == NULL || !copy->IsValid()) {
			delete copy;
			continue;
		}

		BBitmapStream stream(copy);
		BFile outFile(path.String(),
			B_CREATE_FILE | B_WRITE_ONLY | B_ERASE_FILE);
		if (outFile.InitCheck() == B_OK) {
			BTranslatorRoster* roster = BTranslatorRoster::Default();
			s = roster->Translate(&stream, NULL, NULL, &outFile,
				B_PNG_FORMAT);
			if (s == B_OK) savedPath = path;
		}
		BBitmap* released = NULL;
		stream.DetachBitmap(&released);
		delete released;
	}

	if (s == B_OK) {
		BNotification note(B_INFORMATION_NOTIFICATION);
		note.SetGroup("TeslaViewer");
		note.SetTitle(B_TRANSLATE("Snapshot saved"));
		note.SetContent(savedPath.String());
		note.Send();
	} else {
		(new BAlert(B_TRANSLATE("Snapshot"),
			B_TRANSLATE("Could not save the snapshot "
				"(destination not writable)."),
			B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT))->Go();
	}
}


void
MainWindow::_UpdateSliderFromPosition()
{
	bigtime_t dur = _EventDuration();
	if (dur <= 0) return;
	bigtime_t pos = _CurrentGlobalPosition();
	fSeek->SetValue((int32)((double)pos * 1000.0 / (double)dur));
}


bigtime_t
MainWindow::_CurrentGlobalPosition() const
{
	if (fCurrentEvent < 0 || fCurrentClip < 0) return 0;
	const Event& ev = fEvents[fCurrentEvent];
	bigtime_t clipStart = ev.ClipStartMicros((size_t)fCurrentClip);
	return clipStart + fCamView[CAM_FRONT]->Position();
}


bigtime_t
MainWindow::_EventDuration() const
{
	if (fCurrentEvent < 0) return 0;
	const Event& ev = fEvents[fCurrentEvent];
	if (ev.clips.empty()) return 0;
	size_t last = ev.clips.size() - 1;
	return ev.ClipStartMicros(last) + ev.ClipNominalDurationMicros(last);
}


void
MainWindow::_SetActiveCamera(int32 cam)
{
	if (cam < 0 || cam >= CAM_COUNT) return;
	for (int i = 0; i < CAM_COUNT; i++)
		fCamView[i]->SetActive(i == cam);
}


int32
MainWindow::_ActiveCamera() const
{
	for (int i = 0; i < CAM_COUNT; i++) {
		if (fCamView[i] != NULL && fCamView[i]->IsActive())
			return i;
	}
	return CAM_FRONT;
}


bool
MainWindow::_OnKeyDown(BMessage* msg)
{
	const char* bytes = NULL;
	int32 modifiers = 0;
	msg->FindString("bytes", &bytes);
	msg->FindInt32("modifiers", &modifiers);

	if (bytes == NULL || *bytes == '\0') return false;

	// Don't steal shortcuts that involve modifier keys (Alt, Ctrl,
	// Cmd) - those belong to menus or the system.
	if ((modifiers & (B_COMMAND_KEY | B_CONTROL_KEY | B_OPTION_KEY)) != 0)
		return false;

	uint8 key = (uint8)bytes[0];

	switch (key) {
		case ' ':
			_TogglePlay();
			return true;

		case 'a': case 'A':
			GoToAlarm();
			return true;

		case 'f': case 'F':
			ToggleFullscreen(fFocusedCam >= 0 ? fFocusedCam : _ActiveCamera());
			return true;

		case '1': case '2': case '3': case '4':
			_SetActiveCamera(key - '1');
			return true;

		case 's': case 'S':
			_SaveSnapshot();
			return true;

		case '[':
			_SelectRelativeEvent(-1);
			return true;

		case ']':
			_SelectRelativeEvent(1);
			return true;

		case 'l': case 'L':
			_ToggleLoop();
			return true;

		case ',':
			_StepFrame(-1);
			return true;

		case '.':
			_StepFrame(1);
			return true;

		case B_LEFT_ARROW:
		case B_RIGHT_ARROW:
		{
			bigtime_t step = 5000000LL; // 5s
			bigtime_t pos = _CurrentGlobalPosition();
			pos += (key == B_RIGHT_ARROW ? step : -step);
			if (pos < 0) pos = 0;
			bigtime_t dur = _EventDuration();
			if (dur > 0 && pos > dur) pos = dur;
			bigtime_t local;
			int32 c = fEvents[fCurrentEvent]
				.FindClipForGlobalTime(pos, local);
			if (c >= 0) {
				if (c != fCurrentClip) _LoadClipInternal(c);
				for (int i = 0; i < CAM_COUNT; i++)
					fCamView[i]->SeekToMicros(local);
				_UpdateSliderFromPosition();
				_UpdateTimeLabel();
			}
			return true;
		}

		case B_UP_ARROW:
			GoToAlarm();
			return true;

		default:
			return false;
	}
}


void
MainWindow::DispatchMessage(BMessage* msg, BHandler* h)
{
	if (msg->what == B_KEY_DOWN && _OnKeyDown(msg))
		return;
	BWindow::DispatchMessage(msg, h);
}


// Returns true if the ffmpeg binary is on PATH.
static bool
HasFfmpeg()
{
	return system("which ffmpeg >/dev/null 2>&1") == 0;
}


// Data handed to the background export thread. Owns its strings so the
// thread stays valid after _StartExport() returns.
struct ExportJob {
	BMessenger	target;
	BString		cmd;
	BString		outPath;
	BString		logPath;
};


static int32
ExportThread(void* data)
{
	ExportJob* job = static_cast<ExportJob*>(data);
	int rc = system(job->cmd.String());

	BMessage done(kMsgExportDone);
	done.AddBool("ok", rc == 0);
	done.AddString("out", job->outPath);
	done.AddString("log", job->logPath);
	job->target.SendMessage(&done);

	delete job;
	return 0;
}


BString
MainWindow::_BuildExportCommand(const Event& ev, int32 clipIndex,
	const char* out, const char* logPath) const
{
	// libx264 is not available on Haiku's stock ffmpeg; mpeg4 is always
	// present, plays in any .mp4 player and is decoded by Haiku's Media
	// Kit. We redirect stderr to a log so failures are diagnosable.
	BString cmd;
	cmd << "ffmpeg -y";

	if (clipIndex >= 0) {
		// Single 1-minute clip: scale the 4 cameras and mosaic them.
		const Clip& c = ev.clips[clipIndex];
		cmd << " -i '" << c.path[CAM_FRONT] << "'";
		cmd << " -i '" << c.path[CAM_BACK]  << "'";
		cmd << " -i '" << c.path[CAM_LEFT]  << "'";
		cmd << " -i '" << c.path[CAM_RIGHT] << "'";
		cmd << " -filter_complex "
			   "'[0:v]scale=640:480[a];"
			   "[1:v]scale=640:480[b];"
			   "[2:v]scale=640:480[c];"
			   "[3:v]scale=640:480[d];"
			   "[a][b]hstack[t];"
			   "[c][d]hstack[bo];"
			   "[t][bo]vstack[v]'";
	} else {
		// Whole event: feed every clip of every camera, concat each
		// camera's clips into one continuous stream, then mosaic. Input
		// index for clip ci, camera cam is (ci * CAM_COUNT + cam).
		size_t n = ev.clips.size();
		for (size_t ci = 0; ci < n; ci++) {
			for (int cam = 0; cam < CAM_COUNT; cam++)
				cmd << " -i '" << ev.clips[ci].path[cam] << "'";
		}

		const char* concatOut[CAM_COUNT] = { "cf", "cb", "cl", "cr" };
		BString fc = "'";
		for (int cam = 0; cam < CAM_COUNT; cam++) {
			for (size_t ci = 0; ci < n; ci++)
				fc << "[" << (int)(ci * CAM_COUNT + cam) << ":v]";
			fc << "concat=n=" << (int)n << ":v=1:a=0["
				<< concatOut[cam] << "];";
		}
		fc << "[cf]scale=640:480[a];[cb]scale=640:480[b];";
		fc << "[cl]scale=640:480[c];[cr]scale=640:480[d];";
		fc << "[a][b]hstack[t];[c][d]hstack[bo];[t][bo]vstack[v]'";
		cmd << " -filter_complex " << fc;
	}

	int quality = fSettings.exportQuality > 0 ? fSettings.exportQuality : 5;
	cmd << " -map '[v]' -c:v mpeg4 -q:v " << quality << " ";
	cmd << "'" << out << "'";
	cmd << " >'" << logPath << "' 2>&1";
	return cmd;
}


void
MainWindow::_ExportCurrentClip()
{
	if (fCurrentEvent < 0 || fCurrentClip < 0) return;
	const Clip& c = fEvents[fCurrentEvent].clips[fCurrentClip];
	for (int i = 0; i < CAM_COUNT; i++) {
		if (c.path[i].IsEmpty()) {
			(new BAlert(B_TRANSLATE("Export"),
				B_TRANSLATE("This clip is missing one of the 4 cameras; "
					"cannot export."),
				B_TRANSLATE("OK")))->Go();
			return;
		}
	}

	if (!HasFfmpeg()) {
		(new BAlert(B_TRANSLATE("Export"),
			B_TRANSLATE("ffmpeg was not found on your system.\n\n"
			"Install the 'ffmpeg6' package from HaikuDepot to enable "
			"the 4-up MP4 export."),
			B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT))->Go();
		return;
	}

	// Ask the user where to save. Default to the Desktop so we never rely
	// on the (often read-only) Tesla USB drive being writable.
	fExportEvent = fCurrentEvent;
	fExportClip = fCurrentClip;
	fExportWholeEvent = false;

	if (fExportPanel == NULL) {
		BMessenger me(this);
		fExportPanel = new BFilePanel(B_SAVE_PANEL, &me, NULL, 0, false,
			new BMessage(kMsgExportSave));
	}
	BString exDir = fSettings.exportDir;
	if (exDir.IsEmpty()) {
		BPath desktop;
		if (find_directory(B_DESKTOP_DIRECTORY, &desktop) == B_OK)
			exDir = desktop.Path();
	}
	if (!exDir.IsEmpty()) {
		entry_ref ref;
		if (get_ref_for_path(exDir.String(), &ref) == B_OK)
			fExportPanel->SetPanelDirectory(&ref);
	}
	BString defName;
	defName << "4up_" << c.time << ".mp4";
	fExportPanel->SetSaveText(defName.String());
	fExportPanel->Show();
}


void
MainWindow::_ExportEvent()
{
	if (fCurrentEvent < 0) return;
	const Event& ev = fEvents[fCurrentEvent];
	if (ev.clips.empty()) return;

	// Every clip must have all four cameras for the concat mosaic to line
	// up; bail with a clear message otherwise.
	for (size_t ci = 0; ci < ev.clips.size(); ci++) {
		for (int i = 0; i < CAM_COUNT; i++) {
			if (ev.clips[ci].path[i].IsEmpty()) {
				(new BAlert(B_TRANSLATE("Export"),
					B_TRANSLATE("Some clips in this event are missing a "
						"camera; cannot export the whole event."),
					B_TRANSLATE("OK")))->Go();
				return;
			}
		}
	}

	if (!HasFfmpeg()) {
		(new BAlert(B_TRANSLATE("Export"),
			B_TRANSLATE("ffmpeg was not found on your system.\n\n"
			"Install the 'ffmpeg6' package from HaikuDepot to enable "
			"the 4-up MP4 export."),
			B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
			B_WARNING_ALERT))->Go();
		return;
	}

	fExportEvent = fCurrentEvent;
	fExportClip = -1;
	fExportWholeEvent = true;

	if (fExportPanel == NULL) {
		BMessenger me(this);
		fExportPanel = new BFilePanel(B_SAVE_PANEL, &me, NULL, 0, false,
			new BMessage(kMsgExportSave));
	}
	BString exDir = fSettings.exportDir;
	if (exDir.IsEmpty()) {
		BPath desktop;
		if (find_directory(B_DESKTOP_DIRECTORY, &desktop) == B_OK)
			exDir = desktop.Path();
	}
	if (!exDir.IsEmpty()) {
		entry_ref ref;
		if (get_ref_for_path(exDir.String(), &ref) == B_OK)
			fExportPanel->SetPanelDirectory(&ref);
	}
	BString defName;
	defName << "4up_event_" << ev.folderName << ".mp4";
	fExportPanel->SetSaveText(defName.String());
	fExportPanel->Show();
}


void
MainWindow::_StartExport(const char* outPath)
{
	if (fExportEvent < 0 || (size_t)fExportEvent >= fEvents.size())
		return;
	const Event& ev = fEvents[fExportEvent];
	int32 clipIndex = fExportWholeEvent ? -1 : fExportClip;
	if (!fExportWholeEvent
		&& (clipIndex < 0 || (size_t)clipIndex >= ev.clips.size()))
		return;

	BString out(outPath);
	BString logPath(outPath);
	logPath << ".log";

	BString cmd = _BuildExportCommand(ev, clipIndex, out.String(),
		logPath.String());

	ExportJob* job = new ExportJob;
	job->target = BMessenger(this);
	job->cmd = cmd;
	job->outPath = out;
	job->logPath = logPath;

	thread_id t = spawn_thread(ExportThread, "ffmpeg export",
		B_LOW_PRIORITY, job);
	if (t < B_OK) {
		delete job;
		(new BAlert(B_TRANSLATE("Export"),
			B_TRANSLATE("Could not start the export thread."),
			B_TRANSLATE("OK")))->Go();
		return;
	}
	resume_thread(t);

	BString info = B_TRANSLATE("Exporting in the background to:\n");
	info << out << "\n\n"
		<< B_TRANSLATE("You will be notified when it finishes.");
	(new BAlert(B_TRANSLATE("Export"), info.String(),
		B_TRANSLATE("OK")))->Go();
}


void
MainWindow::MessageReceived(BMessage* msg)
{
	switch (msg->what) {
		case kMsgPlaybackTick:
			_OnTick();
			break;

		case kMsgPlayPause:
			_TogglePlay();
			break;

		case kMsgSeek:
			_OnSeekGlobal();
			break;

		case kMsgSpeedChanged:
			_OnSpeed();
			break;

		case kMsgGoToAlarm:
			GoToAlarm();
			break;

		case kMsgPrevEvent:
			_SelectRelativeEvent(-1);
			break;

		case kMsgNextEvent:
			_SelectRelativeEvent(1);
			break;

		case kMsgToggleLoop:
			_ToggleLoop();
			break;

		case kMsgOpenEventFolder:
			_OpenEventFolder();
			break;

		case kMsgDeleteEvent:
			_DeleteCurrentEvent();
			break;

		case kMsgShortcuts:
			_ShowShortcuts();
			break;

		case kMsgVideoClick:
		{
			int32 grid = -1;
			if (msg->FindInt32("grid", &grid) == B_OK)
				ToggleFullscreen(grid);
			break;
		}

		case kMsgExport:
			_ExportCurrentClip();
			break;

		case kMsgExportEvent:
			_ExportEvent();
			break;

		case kMsgExportSave:
		{
			entry_ref dir;
			const char* name = NULL;
			if (msg->FindRef("directory", &dir) == B_OK
				&& msg->FindString("name", &name) == B_OK) {
				BPath p(&dir);
				p.Append(name);
				_StartExport(p.Path());
			}
			break;
		}

		case kMsgExportDone:
		{
			bool ok = false;
			const char* out = NULL;
			const char* log = NULL;
			msg->FindBool("ok", &ok);
			msg->FindString("out", &out);
			msg->FindString("log", &log);
			BString info;
			if (ok) {
				info << B_TRANSLATE("Export complete:\n") << (out ? out : "");
			} else {
				info << B_TRANSLATE("Export failed.\n\nSee the ffmpeg log:\n")
					<< (log ? log : "");
			}
			(new BAlert(B_TRANSLATE("Export"), info.String(),
				B_TRANSLATE("OK"), NULL, NULL, B_WIDTH_AS_USUAL,
				ok ? B_INFO_ALERT : B_WARNING_ALERT))->Go();
			break;
		}

		case kMsgSnapshot:
			_SaveSnapshot();
			break;

		case kMsgEventSelected:
		{
			int32 eventIdx = -1;
			if (msg->FindInt32("eventIndex", &eventIdx) == B_OK
				&& eventIdx >= 0
				&& (size_t)eventIdx < fEvents.size()) {
				if (fPlaying) _TogglePlay();
				// Sync list selection if the event is currently shown
				for (size_t i = 0; i < fFilteredIndices.size(); i++) {
					if (fFilteredIndices[i] == eventIdx) {
						fEventList->Select((int32)i);
						break;
					}
				}
				Activate(true);
				_LoadEvent(eventIdx);
				break;
			}
			int32 sel = fEventList->CurrentSelection();
			if (sel >= 0 && (size_t)sel < fFilteredIndices.size()) {
				if (fPlaying) _TogglePlay();
				_LoadEvent(fFilteredIndices[sel]);
			}
			break;
		}

		case kMsgSearchChanged:
		{
			// Coalesce rapid typing: (re)arm a one-shot timer and only
			// rebuild the list once the user pauses.
			delete fSearchDebounce;
			BMessage apply(kMsgSearchApply);
			fSearchDebounce = new BMessageRunner(BMessenger(this),
				&apply, 250000, 1);
			break;
		}

		case kMsgSearchApply:
			delete fSearchDebounce;
			fSearchDebounce = NULL;
			if (fScanning) break;	// list is rebuilt when the scan finishes
			if (fPlaying) _TogglePlay();
			_RebuildEventList();
			break;

		case kMsgDateFilterChanged:
			if (fScanning) break;
			if (fPlaying) _TogglePlay();
			_RebuildEventList();
			break;

		case kMsgRescan:
			if (fPlaying) _TogglePlay();
			_Rescan();
			break;

		case kMsgScanDone:
			_OnScanDone(msg);
			break;

		case kMsgOpenFolderDialog:
			_OpenFolderDialog();
			break;

		case kMsgOpenPrefs:
		{
			PreferencesWindow* w = new PreferencesWindow(
				BMessenger(this), &fSettings);
			w->Show();
			break;
		}

		case kMsgPrefsChanged:
			// Snapshot/export destinations and quality are read on demand;
			// nothing to refresh live here.
			break;

		case kMsgOpenCameraMap:
		{
			std::set<int32> ids;
			for (const auto& e : fEvents)
				if (e.camera >= 0) ids.insert(e.camera);
			std::vector<int32> idVec(ids.begin(), ids.end());
			CameraMappingWindow* w = new CameraMappingWindow(
				BMessenger(this), &fSettings, idVec);
			w->Show();
			break;
		}

		case kMsgOpenMap:
		{
			if (fMapWindow == NULL) {
				fMapWindow = new MapWindow(&fEvents,
					BMessenger(this));
				fMapWindow->SetCloseNotificationTarget(
					BMessenger(this));
				fMapWindow->Show();
			} else {
				fMapWindow->Activate(true);
			}
			double lat = 0, lon = 0;
			if (msg->FindDouble("centerLat", &lat) == B_OK
				&& msg->FindDouble("centerLon", &lon) == B_OK) {
				fMapWindow->CenterOn(lat, lon, 16);
			}
			break;
		}

		case kMsgMapClosed:
			fMapWindow = NULL;
			break;

		case kMsgAbout:
		{
			(new AboutWindow())->Show();
			break;
		}

		case kMsgCameraMapChanged:
			if (fCurrentEvent >= 0) {
				_UpdateInfo();
				int triggerGrid = fSettings.CameraToGrid(
					fEvents[fCurrentEvent].camera);
				for (int i = 0; i < CAM_COUNT; i++)
					fCamView[i]->SetActive(triggerGrid == i);
			}
			break;

		case B_REFS_RECEIVED:
		{
			entry_ref ref;
			if (msg->FindRef("refs", 0, &ref) == B_OK) {
				BEntry entry(&ref);
				BPath p;
				if (entry.GetPath(&p) == B_OK)
					_SetRoot(p.Path());
			}
			break;
		}

		default:
			BWindow::MessageReceived(msg);
	}
}
