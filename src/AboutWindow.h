#ifndef TESLA_ABOUTWINDOW_H
#define TESLA_ABOUTWINDOW_H

#include <Window.h>


// A small custom About window styled after LocalSend: a gradient hero banner
// with the app icon and version, a short feature blurb, a clickable project
// link and an OK button.
class AboutWindow : public BWindow {
public:
							AboutWindow();

	virtual	void			MessageReceived(BMessage* msg);
};

#endif
