#include "EventListItem.h"

#include <Bitmap.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <ListView.h>
#include <TranslationUtils.h>
#include <View.h>


static const float kThumbHeight = 56.0f;
static const float kThumbWidth  = 96.0f;
static const float kPad         = 6.0f;


EventListItem::EventListItem(const char* thumbPath,
		const char* line1, const char* line2)
	:
	fThumb(NULL),
	fThumbPath(thumbPath ? thumbPath : ""),
	fThumbTried(false),
	fLine1(line1 ? line1 : ""),
	fLine2(line2 ? line2 : "")
{
}


EventListItem::~EventListItem()
{
	delete fThumb;
}


// Decode the thumbnail on first draw so a list of hundreds of events (and
// the rebuilds triggered while typing in the search box) don't each pay
// the cost of reading every PNG off disk up front; off-screen items are
// never loaded.
void
EventListItem::_EnsureThumb()
{
	if (fThumbTried)
		return;
	fThumbTried = true;
	if (fThumbPath.Length() > 0)
		fThumb = BTranslationUtils::GetBitmapFile(fThumbPath.String());
}


void
EventListItem::Update(BView* owner, const BFont* font)
{
	BListItem::Update(owner, font);
	SetHeight(kThumbHeight + 2 * kPad);
}


void
EventListItem::DrawItem(BView* owner, BRect frame, bool /*complete*/)
{
	// Zebra striping: even rows keep the list background (white by default),
	// odd rows a slightly darker tint (grey). All items share a fixed height,
	// so the row index is simply the item's top divided by that height.
	const float itemHeight = kThumbHeight + 2 * kPad;
	int32 row = (int32)(frame.top / itemHeight + 0.5f);
	bool oddRow = (row % 2) != 0;

	rgb_color bg, fgPrimary, fgSecondary;
	if (IsSelected()) {
		bg = ui_color(B_LIST_SELECTED_BACKGROUND_COLOR);
		fgPrimary = ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR);
		fgSecondary = tint_color(fgPrimary, B_LIGHTEN_1_TINT);
	} else {
		rgb_color base = ui_color(B_LIST_BACKGROUND_COLOR);
		bg = oddRow ? tint_color(base, 1.08) : base;
		fgPrimary = ui_color(B_LIST_ITEM_TEXT_COLOR);
		fgSecondary = tint_color(fgPrimary, B_LIGHTEN_2_TINT);
	}

	owner->SetLowColor(bg);
	owner->FillRect(frame, B_SOLID_LOW);

	BRect imgRect(frame.left + kPad, frame.top + kPad,
		frame.left + kPad + kThumbWidth, frame.top + kPad + kThumbHeight);

	_EnsureThumb();
	if (fThumb != NULL && fThumb->IsValid()) {
		owner->SetDrawingMode(B_OP_COPY);
		owner->DrawBitmap(fThumb, fThumb->Bounds(), imgRect);
	} else {
		owner->SetHighColor(40, 40, 40);
		owner->FillRect(imgRect);
	}

	owner->SetDrawingMode(B_OP_OVER);

	font_height fh;
	owner->GetFontHeight(&fh);
	float textX = imgRect.right + kPad + 2;
	float lineH = fh.ascent + fh.descent + 2;

	owner->SetHighColor(fgPrimary);
	owner->DrawString(fLine1.String(),
		BPoint(textX, frame.top + kPad + fh.ascent + 2));
	owner->SetHighColor(fgSecondary);
	owner->DrawString(fLine2.String(),
		BPoint(textX, frame.top + kPad + fh.ascent + 2 + lineH));
}
