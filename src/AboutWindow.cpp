#include "AboutWindow.h"

#include "ClickableStringView.h"
#include "HeaderView.h"

#include <AppFileInfo.h>
#include <Application.h>
#include <Button.h>
#include <Catalog.h>
#include <File.h>
#include <LayoutBuilder.h>
#include <Message.h>
#include <Roster.h>
#include <SeparatorView.h>
#include <String.h>
#include <StringView.h>


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "AboutWindow"


static const uint32 kMsgClose    = 'clse';
static const uint32 kMsgOpenLink = 'olnk';

static const char* kProjectUrl = "https://github.com/atomozero/TeslaViewer";


// Builds the "Version X.Y.Z  ·  for Haiku" subtitle from the app_version
// resource so the About box always reflects the built binary, with no
// hard-coded version number to keep in sync at each release.
static BString
AppVersionText()
{
	BString text;
	app_info info;
	version_info vi;
	if (be_app != NULL && be_app->GetAppInfo(&info) == B_OK) {
		BFile file(&info.ref, B_READ_ONLY);
		BAppFileInfo appInfo(&file);
		if (appInfo.GetVersionInfo(&vi, B_APP_VERSION_KIND) == B_OK) {
			text.SetToFormat("%s %" B_PRIu32 ".%" B_PRIu32 ".%" B_PRIu32,
				B_TRANSLATE("Version"), vi.major, vi.middle, vi.minor);
		}
	}
	if (text.IsEmpty())
		text = B_TRANSLATE("Version");
	text << "  \xC2\xB7  " << B_TRANSLATE("for Haiku");
	return text;
}


AboutWindow::AboutWindow()
	:
	BWindow(BRect(0, 0, 440, 320), B_TRANSLATE("About TeslaViewer"),
		B_TITLED_WINDOW,
		B_NOT_RESIZABLE | B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS)
{
	// Hero banner: bigger icon, app name and version, no status dot.
	HeaderView* hero = new HeaderView("TeslaViewer", 96, 64, 22);
	hero->SetSubtitle(AppVersionText().String());
	hero->SetShowDot(false);

	BStringView* tagline = new BStringView("tagline",
		B_TRANSLATE("Native viewer for Tesla Sentry and Dashcam clips."));
	BStringView* features = new BStringView("features",
		B_TRANSLATE("4 cameras in sync \xC2\xB7 GPS map \xC2\xB7 alarm marker "
			"\xC2\xB7 snapshots \xC2\xB7 4-up MP4 export"));
	BFont small(be_plain_font);
	small.SetSize(be_plain_font->Size() - 1);
	features->SetFont(&small);
	features->SetHighColor(tint_color(ui_color(B_PANEL_TEXT_COLOR), 0.7));

	BStringView* author = new BStringView("author",
		B_TRANSLATE("by atomozero"));
	BFont bold(be_bold_font);
	author->SetFont(&bold);

	ClickableStringView* link = new ClickableStringView("link", kProjectUrl);
	link->SetClickMessage(new BMessage(kMsgOpenLink));

	BStringView* license = new BStringView("license",
		B_TRANSLATE("MIT License \xC2\xB7 May contain traces of peanuts "
			"and LLM."));
	license->SetFont(&small);
	license->SetHighColor(tint_color(ui_color(B_PANEL_TEXT_COLOR), 0.6));

	BButton* ok = new BButton("ok", B_TRANSLATE("OK"),
		new BMessage(kMsgClose));
	ok->MakeDefault(true);

	BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
		.Add(hero)
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING)
			.SetInsets(B_USE_WINDOW_INSETS)
			.Add(tagline)
			.Add(features)
			.AddStrut(B_USE_SMALL_SPACING)
			.Add(author)
			.Add(link)
			.AddStrut(B_USE_SMALL_SPACING)
			.Add(license)
			.AddStrut(B_USE_DEFAULT_SPACING)
			.Add(new BSeparatorView(B_HORIZONTAL))
			.AddGroup(B_HORIZONTAL, 0)
				.AddGlue()
				.Add(ok)
			.End()
		.End();

	// Escape dismisses the window just like OK.
	AddShortcut(B_ESCAPE, 0, new BMessage(kMsgClose));
	CenterOnScreen();
}


void
AboutWindow::MessageReceived(BMessage* msg)
{
	switch (msg->what) {
		case kMsgClose:
			Quit();
			break;

		case kMsgOpenLink:
		{
			// Hand the URL to whichever app is registered for http links.
			const char* arg = kProjectUrl;
			be_roster->Launch("application/x-vnd.Be.URL.https",
				1, const_cast<char**>(&arg));
			break;
		}

		default:
			BWindow::MessageReceived(msg);
	}
}
