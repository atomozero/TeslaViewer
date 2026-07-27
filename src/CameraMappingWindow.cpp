#include "CameraMappingWindow.h"

#include "Event.h"
#include "HeaderView.h"
#include "Messages.h"
#include "Settings.h"

#include <Button.h>
#include <Catalog.h>
#include <GroupLayout.h>
#include <LayoutBuilder.h>
#include <Menu.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <Message.h>
#include <SeparatorView.h>
#include <StringView.h>

#include <cstdio>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "CameraMappingWindow"


static const uint32 kMsgOK     = 'OK_M';
static const uint32 kMsgCancel = 'CncM';


CameraMappingWindow::CameraMappingWindow(BMessenger target,
		Settings* settings, const std::vector<int32>& detectedIds)
	:
	BWindow(BRect(200, 200, 540, 440), B_TRANSLATE("Camera mapping"),
		B_TITLED_WINDOW,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE
		| B_AUTO_UPDATE_SIZE_LIMITS),
	fSettings(settings),
	fTarget(target),
	fIds(detectedIds)
{
	HeaderView* hero = new HeaderView(B_TRANSLATE("Camera mapping"),
		64, 40, 18);
	hero->SetSubtitle(B_TRANSLATE("Match each Tesla camera id to a tile"));
	hero->SetShowDot(false);

	// Build the form into its own view, then stack it under the hero banner.
	BView* body = new BView("body", 0);
	BLayoutBuilder::Group<> root(body, B_VERTICAL, B_USE_DEFAULT_SPACING);
	root.SetInsets(B_USE_WINDOW_INSETS);

	BStringView* hint = new BStringView("hint",
		B_TRANSLATE("Pick which physical camera each Tesla id maps to."));
	root.Add(hint);

	if (fIds.empty()) {
		root.Add(new BStringView("none",
			B_TRANSLATE("No events loaded. Rescan first.")));
	}

	for (size_t i = 0; i < fIds.size(); i++) {
		BMenu* menu = new BMenu("cam");
		menu->SetRadioMode(true);
		menu->SetLabelFromMarked(true);

		const char* names[] = {B_TRANSLATE_MARK("Unknown"),
			B_TRANSLATE_MARK("Front"), B_TRANSLATE_MARK("Back"),
			B_TRANSLATE_MARK("Left repeater"),
			B_TRANSLATE_MARK("Right repeater")};
		int32 values[]  = {-1, CAM_FRONT, CAM_BACK, CAM_LEFT, CAM_RIGHT};
		int32 current = fSettings->CameraToGrid(fIds[i]);
		for (size_t k = 0; k < sizeof(values) / sizeof(values[0]); k++) {
			BMessage* m = new BMessage('iSel');
			m->AddInt32("grid", values[k]);
			BMenuItem* it = new BMenuItem(B_TRANSLATE(names[k]), m);
			if (values[k] == current) it->SetMarked(true);
			menu->AddItem(it);
		}

		char label[32];
		snprintf(label, sizeof(label), B_TRANSLATE("Camera id %d:"),
			(int)fIds[i]);
		BMenuField* field = new BMenuField("cam", label, menu);
		fMenus.push_back(menu);
		root.Add(field);
	}

	root.AddGlue();
	root.Add(new BSeparatorView(B_HORIZONTAL));
	root.AddGroup(B_HORIZONTAL)
		.AddGlue()
		.Add(new BButton("cancel", B_TRANSLATE("Cancel"),
			new BMessage(kMsgCancel)))
		.Add(new BButton("ok", B_TRANSLATE("Apply"), new BMessage(kMsgOK)))
	.End();

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(hero)
		.Add(body);
}


void
CameraMappingWindow::_Commit()
{
	for (size_t i = 0; i < fIds.size() && i < fMenus.size(); i++) {
		BMenuItem* marked = fMenus[i]->FindMarked();
		if (marked == NULL) continue;
		BMessage* m = marked->Message();
		if (m == NULL) continue;
		int32 grid = -1;
		m->FindInt32("grid", &grid);
		fSettings->SetCameraMapping(fIds[i], grid);
	}
	fSettings->Save();
	fTarget.SendMessage(kMsgCameraMapChanged);
}


void
CameraMappingWindow::MessageReceived(BMessage* msg)
{
	switch (msg->what) {
		case kMsgOK:
			_Commit();
			Quit();
			break;
		case kMsgCancel:
			Quit();
			break;
		default:
			BWindow::MessageReceived(msg);
	}
}
