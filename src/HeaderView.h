#ifndef TESLA_HEADERVIEW_H
#define TESLA_HEADERVIEW_H

#include <String.h>
#include <View.h>

class BBitmap;


// Rasterizes the application's vector icon (BEOS:ICON) into a fresh
// size x size B_RGBA32 bitmap. Caller owns the returned bitmap (may be NULL).
BBitmap* LoadAppIcon(float size);


// A LocalSend-style hero header: a subtle vertical gradient with the app
// icon on the left, a bold title, a colour-coded status line and a status
// dot on the right. Reused both at the top of the main window and, in a
// taller variant, as the banner of the About window.
class HeaderView : public BView {
public:
							HeaderView(const char* title,
								float height = 70, float iconSize = 32,
								float titleSize = 16);
	virtual					~HeaderView();

	virtual	void			Draw(BRect updateRect);

			void			SetTitle(const char* title);
			void			SetSubtitle(const char* subtitle);
			// good -> green, error -> red, otherwise a muted neutral tone.
			void			SetStatus(const char* status, bool good = false,
								bool error = false);
			void			SetShowDot(bool show);

private:
			BBitmap*		fIcon;
			float			fHeight;
			float			fIconSize;
			float			fTitleSize;
			BString			fTitle;
			BString			fSubtitle;
			BString			fStatus;
			bool			fStatusGood;
			bool			fStatusError;
			bool			fShowDot;
};

#endif
