#include "PreferencesWindow.h"

#include "HeaderView.h"
#include "Messages.h"
#include "Settings.h"

#include <Alert.h>
#include <Button.h>
#include <Catalog.h>
#include <Directory.h>
#include <Entry.h>
#include <FilePanel.h>
#include <FindDirectory.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Message.h>
#include <Path.h>
#include <SeparatorView.h>
#include <TextControl.h>

#include <cstdio>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "PreferencesWindow"


static const uint32 kMsgApply      = 'papy';
static const uint32 kMsgCancel     = 'cncl';
static const uint32 kMsgClearCache = 'clrc';
static const uint32 kMsgBrowsePath = 'brPa';
static const uint32 kMsgBrowseSnap = 'brSn';
static const uint32 kMsgBrowseExp  = 'brEx';
static const uint32 kMsgQuality    = 'qval';


static void
DeleteRecursive(const char* path)
{
	BEntry entry(path);
	if (entry.InitCheck() != B_OK)
		return;
	if (entry.IsDirectory()) {
		BDirectory dir(&entry);
		BEntry child;
		while (dir.GetNextEntry(&child) == B_OK) {
			BPath p;
			if (child.GetPath(&p) == B_OK)
				DeleteRecursive(p.Path());
		}
	}
	entry.Remove();
}


PreferencesWindow::PreferencesWindow(BMessenger target, Settings* settings)
	:
	BWindow(BRect(220, 220, 640, 460), B_TRANSLATE("Preferences"),
		B_TITLED_WINDOW,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS),
	fSettings(settings),
	fTarget(target),
	fBrowsePanel(NULL),
	fBrowseTarget(NULL)
{
	fPathCtrl = new BTextControl("path",
		B_TRANSLATE("Default folder:"), fSettings->path.String(), NULL);
	fSnapshotCtrl = new BTextControl("snap",
		B_TRANSLATE("Snapshot folder:"), fSettings->snapshotDir.String(),
		NULL);
	fExportCtrl = new BTextControl("export",
		B_TRANSLATE("Export folder:"), fSettings->exportDir.String(), NULL);

	fQualityMenu = new BMenu(B_TRANSLATE("Quality"));
	fQualityMenu->SetRadioMode(true);
	fQualityMenu->SetLabelFromMarked(true);
	struct { const char* label; int32 q; } presets[] = {
		{B_TRANSLATE_MARK("High"),   3},
		{B_TRANSLATE_MARK("Medium"), 5},
		{B_TRANSLATE_MARK("Low"),    8},
	};
	for (size_t i = 0; i < sizeof(presets) / sizeof(presets[0]); i++) {
		BMessage* m = new BMessage(kMsgQuality);
		m->AddInt32("q", presets[i].q);
		BMenuItem* it = new BMenuItem(B_TRANSLATE(presets[i].label), m);
		if (presets[i].q == fSettings->exportQuality) it->SetMarked(true);
		fQualityMenu->AddItem(it);
	}
	if (fQualityMenu->FindMarked() == NULL)
		fQualityMenu->ItemAt(1)->SetMarked(true);	// default Medium
	fQualityField = new BMenuField("quality",
		B_TRANSLATE("Export quality:"), fQualityMenu);

	HeaderView* hero = new HeaderView(B_TRANSLATE("Preferences"), 64, 40, 18);
	hero->SetSubtitle(B_TRANSLATE("Default folder, snapshot & export, "
		"quality and cache"));
	hero->SetShowDot(false);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(hero)
		.AddGroup(B_VERTICAL, B_USE_DEFAULT_SPACING)
			.SetInsets(B_USE_WINDOW_INSETS)
			.AddGroup(B_HORIZONTAL)
				.Add(fPathCtrl)
				.Add(new BButton("bp", B_TRANSLATE("Browse..."),
					new BMessage(kMsgBrowsePath)))
			.End()
			.AddGroup(B_HORIZONTAL)
				.Add(fSnapshotCtrl)
				.Add(new BButton("bs", B_TRANSLATE("Browse..."),
					new BMessage(kMsgBrowseSnap)))
			.End()
			.AddGroup(B_HORIZONTAL)
				.Add(fExportCtrl)
				.Add(new BButton("be", B_TRANSLATE("Browse..."),
					new BMessage(kMsgBrowseExp)))
			.End()
			.Add(fQualityField)
			.AddGroup(B_HORIZONTAL)
				.Add(new BButton("clear", B_TRANSLATE("Clear map tile cache"),
					new BMessage(kMsgClearCache)))
				.AddGlue()
			.End()
			.AddGlue()
			.Add(new BSeparatorView(B_HORIZONTAL))
			.AddGroup(B_HORIZONTAL)
				.AddGlue()
				.Add(new BButton("cancel", B_TRANSLATE("Cancel"),
					new BMessage(kMsgCancel)))
				.Add(new BButton("apply", B_TRANSLATE("Apply"),
					new BMessage(kMsgApply)))
			.End()
		.End();
}


PreferencesWindow::~PreferencesWindow()
{
	delete fBrowsePanel;
}


void
PreferencesWindow::_Browse(BTextControl* into)
{
	fBrowseTarget = into;
	if (fBrowsePanel == NULL) {
		BMessenger me(this);
		fBrowsePanel = new BFilePanel(B_OPEN_PANEL, &me, NULL,
			B_DIRECTORY_NODE, false, NULL, NULL, true, true);
	}
	// Start from the folder currently in the field, if any.
	if (into->Text() != NULL && *into->Text() != '\0') {
		entry_ref ref;
		if (get_ref_for_path(into->Text(), &ref) == B_OK)
			fBrowsePanel->SetPanelDirectory(&ref);
	}
	fBrowsePanel->Show();
}


void
PreferencesWindow::_ClearTileCache()
{
	BPath p;
	if (find_directory(B_USER_CACHE_DIRECTORY, &p) != B_OK)
		return;
	p.Append("TeslaViewer");
	p.Append("tiles");
	DeleteRecursive(p.Path());
	(new BAlert(B_TRANSLATE("Preferences"),
		B_TRANSLATE("Map tile cache cleared."),
		B_TRANSLATE("OK")))->Go();
}


void
PreferencesWindow::_Commit()
{
	if (fPathCtrl->Text() != NULL && *fPathCtrl->Text() != '\0')
		fSettings->path = fPathCtrl->Text();
	fSettings->snapshotDir = fSnapshotCtrl->Text();
	fSettings->exportDir = fExportCtrl->Text();

	BMenuItem* marked = fQualityMenu->FindMarked();
	if (marked != NULL && marked->Message() != NULL) {
		int32 q = fSettings->exportQuality;
		marked->Message()->FindInt32("q", &q);
		fSettings->exportQuality = q;
	}

	fSettings->Save();
	fTarget.SendMessage(kMsgPrefsChanged);
}


void
PreferencesWindow::MessageReceived(BMessage* msg)
{
	switch (msg->what) {
		case kMsgApply:
			_Commit();
			Quit();
			break;
		case kMsgCancel:
			Quit();
			break;
		case kMsgClearCache:
			_ClearTileCache();
			break;
		case kMsgBrowsePath:
			_Browse(fPathCtrl);
			break;
		case kMsgBrowseSnap:
			_Browse(fSnapshotCtrl);
			break;
		case kMsgBrowseExp:
			_Browse(fExportCtrl);
			break;
		case B_REFS_RECEIVED:
		{
			entry_ref ref;
			if (fBrowseTarget != NULL
				&& msg->FindRef("refs", 0, &ref) == B_OK) {
				BEntry entry(&ref);
				BPath p;
				if (entry.GetPath(&p) == B_OK)
					fBrowseTarget->SetText(p.Path());
			}
			break;
		}
		default:
			BWindow::MessageReceived(msg);
	}
}
