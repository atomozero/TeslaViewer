#include "HeaderView.h"

#include <Application.h>
#include <Bitmap.h>
#include <File.h>
#include <IconUtils.h>
#include <Resources.h>
#include <Roster.h>


BBitmap*
LoadAppIcon(float size)
{
	BBitmap* icon = new BBitmap(BRect(0, 0, size - 1, size - 1), B_RGBA32);
	app_info info;
	if (be_app != NULL && be_app->GetAppInfo(&info) == B_OK) {
		BFile file(&info.ref, B_READ_ONLY);
		BResources res(&file);
		size_t len;
		const void* data = res.LoadResource('VICN', "BEOS:ICON", &len);
		if (data != NULL
			&& BIconUtils::GetVectorIcon(static_cast<const uint8*>(data),
				len, icon) == B_OK) {
			return icon;
		}
	}
	// No usable icon: hand back an empty (transparent) bitmap rather than
	// NULL so callers don't have to special-case it.
	return icon;
}


HeaderView::HeaderView(const char* title, float height, float iconSize,
	float titleSize)
	:
	BView("header", B_WILL_DRAW | B_FULL_UPDATE_ON_RESIZE),
	fIcon(NULL),
	fHeight(height),
	fIconSize(iconSize),
	fTitleSize(titleSize),
	fTitle(title),
	fStatusGood(false),
	fStatusError(false),
	fShowDot(true)
{
	SetViewUIColor(B_PANEL_BACKGROUND_COLOR);
	SetExplicitMinSize(BSize(320, fHeight));
	SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, fHeight));
	fIcon = LoadAppIcon(fIconSize);
}


HeaderView::~HeaderView()
{
	delete fIcon;
}


void
HeaderView::SetTitle(const char* title)
{
	fTitle = title;
	Invalidate();
}


void
HeaderView::SetSubtitle(const char* subtitle)
{
	fSubtitle = subtitle;
	Invalidate();
}


void
HeaderView::SetStatus(const char* status, bool good, bool error)
{
	fStatus = status;
	fStatusGood = good;
	fStatusError = error;
	Invalidate();
}


void
HeaderView::SetShowDot(bool show)
{
	fShowDot = show;
	Invalidate();
}


void
HeaderView::Draw(BRect /*updateRect*/)
{
	BRect bounds = Bounds();

	// Subtle vertical gradient, lighter at the top.
	rgb_color top = tint_color(ui_color(B_PANEL_BACKGROUND_COLOR), 0.95);
	rgb_color bottom = ui_color(B_PANEL_BACKGROUND_COLOR);
	float span = bounds.Height() > 0 ? bounds.Height() : 1;
	for (float y = bounds.top; y <= bounds.bottom; y++) {
		float t = (y - bounds.top) / span;
		rgb_color c;
		c.red   = (uint8)(top.red   + t * (bottom.red   - top.red));
		c.green = (uint8)(top.green + t * (bottom.green - top.green));
		c.blue  = (uint8)(top.blue  + t * (bottom.blue  - top.blue));
		c.alpha = 255;
		SetHighColor(c);
		StrokeLine(BPoint(bounds.left, y), BPoint(bounds.right, y));
	}

	const float pad = 16;

	// App icon, vertically centred.
	float textX = pad;
	if (fIcon != NULL && fIcon->IsValid()) {
		float iconY = bounds.top + (bounds.Height() - fIconSize) / 2;
		SetDrawingMode(B_OP_ALPHA);
		DrawBitmap(fIcon, BPoint(pad, iconY));
		SetDrawingMode(B_OP_COPY);
		textX = pad + fIconSize + 14;
	}

	// Measure the text block (title + optional subtitle + optional status)
	// so it can be centred vertically as a whole.
	BFont titleFont(be_bold_font);
	titleFont.SetSize(fTitleSize);
	font_height th;
	titleFont.GetHeight(&th);
	float titleH = th.ascent + th.descent;

	float subSize = fTitleSize - 4 < 11 ? 11 : fTitleSize - 4;
	BFont subFont(be_plain_font);
	subFont.SetSize(subSize);
	font_height suh;
	subFont.GetHeight(&suh);
	float subH = suh.ascent + suh.descent;

	BFont statusFont(be_plain_font);
	statusFont.SetSize(11);
	font_height sfh;
	statusFont.GetHeight(&sfh);
	float statusH = sfh.ascent + sfh.descent;

	const float gap = 4;
	bool hasSub = fSubtitle.Length() > 0;
	bool hasStatus = fStatus.Length() > 0;
	float blockH = titleH;
	if (hasSub) blockH += gap + subH;
	if (hasStatus) blockH += gap + statusH;

	float lineTop = bounds.top + (bounds.Height() - blockH) / 2;

	// Title.
	SetHighColor(ui_color(B_PANEL_TEXT_COLOR));
	SetFont(&titleFont);
	DrawString(fTitle.String(), BPoint(textX, lineTop + th.ascent));
	float cursorY = lineTop + titleH;

	// Subtitle (muted).
	if (hasSub) {
		SetHighColor(tint_color(ui_color(B_PANEL_TEXT_COLOR), 0.7));
		SetFont(&subFont);
		DrawString(fSubtitle.String(),
			BPoint(textX, cursorY + gap + suh.ascent));
		cursorY += gap + subH;
	}

	// Status line + matching dot.
	rgb_color statusColor;
	if (fStatusGood)
		statusColor = (rgb_color){60, 180, 100, 255};
	else if (fStatusError)
		statusColor = (rgb_color){220, 60, 60, 255};
	else
		statusColor = tint_color(ui_color(B_PANEL_TEXT_COLOR), 0.7);

	if (hasStatus) {
		SetHighColor(statusColor);
		SetFont(&statusFont);
		DrawString(fStatus.String(),
			BPoint(textX, cursorY + gap + sfh.ascent));
	}

	if (fShowDot) {
		SetHighColor(statusColor);
		float dotR = 5;
		FillEllipse(BPoint(bounds.right - 18,
			bounds.top + bounds.Height() / 2), dotR, dotR);
	}

	// Bottom separator, slightly brighter than the panel.
	SetHighColor(tint_color(ui_color(B_PANEL_BACKGROUND_COLOR), 1.15));
	StrokeLine(BPoint(bounds.left, bounds.bottom),
		BPoint(bounds.right, bounds.bottom));
}
