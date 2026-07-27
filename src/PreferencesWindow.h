#ifndef TESLA_PREFERENCES_WINDOW_H
#define TESLA_PREFERENCES_WINDOW_H

#include <Messenger.h>
#include <Window.h>

class BButton;
class BFilePanel;
class BMenu;
class BMenuField;
class BTextControl;
class Settings;


// Preferences dialog: default startup folder, snapshot / export
// destinations, export quality and a button to clear the map tile cache.
// Mutates the shared Settings on Apply and notifies the main window.
class PreferencesWindow : public BWindow {
public:
							PreferencesWindow(BMessenger target,
								Settings* settings);
	virtual					~PreferencesWindow();

	virtual void			MessageReceived(BMessage* msg);

private:
			void			_Commit();
			void			_Browse(BTextControl* into);
			void			_ClearTileCache();

private:
			Settings*		fSettings;
			BMessenger		fTarget;
			BTextControl*	fPathCtrl;
			BTextControl*	fSnapshotCtrl;
			BTextControl*	fExportCtrl;
			BMenu*			fQualityMenu;
			BMenuField*		fQualityField;
			BFilePanel*		fBrowsePanel;
			BTextControl*	fBrowseTarget;	// field the browse panel fills
};

#endif
