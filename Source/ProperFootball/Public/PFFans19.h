// COUPE 98 v0.19 - the supporters at the two ends (and the corners) turned to watch the pitch, and the people round it.
//
// The owner's supporter sheets have a front and a back view. The far stand (the pitch is in front of it, 25 degrees off the
// camera) and the near side (seen from behind) are right with those two, but the east end looks to screen-left and the west
// end to screen-right, about 65 degrees away from what was drawn there: everybody at the ends faced the camera, or away
// from it, beside seats that faced the goal. Their third and fourth views are made here from their own front and back art:
// every row of a figure is an ellipse (head, chest, limbs) turned about his spine, the front cell on one half of it and the
// back cell on the other, and a seated man gets his thighs and shins drawn toward the way he faces. No new art file.
// -pfoldends keeps the old way (before / after captures).
#pragma once

#include "CoreMinimal.h"

class UTexture2D;

namespace PFFans19
{
	constexpr int32 CW = 64, CH = 80;
	// F / B: his front and back cell (64 x 80) in images of stride Sf / Sb; Out: cleared and drawn. Deg: 0 faces the camera,
	// 90 side on, 180 away; bLeft: he faces screen-left
	void Turn(const FColor* F, int32 Sf, const FColor* B, int32 Sb, FColor* Out, int32 So, float Deg, bool bLeft, bool bSeated);
	// front art left on a back view (hands clasped on his belly, the ends of a scarf hanging down his chest): replaced by the
	// back of his own jacket and trousers from the arms-up row, which is clean. Sheet: the cells at stride S, rows 8..15 back views
	// Cleaned (optional): bit r set for each fan whose back row r was repaired
	int32 CleanBacks(TArray<FColor>& Px, int32 Stride, int32 FrontRows, uint32* Cleaned = nullptr);
	// a walking figure from a turned standing cell: frame 0..3
	void Walk(const FColor* In, int32 Si, FColor* Out, int32 So, int32 Frame);

	bool OldEnds();      // -pfoldends
	bool On();           // NewLook "fans19"
	// the people round the pitch (switch fans19): 0 photographer, 1 ball boy, 2 steward, 3 TV camera; made from the supporters'
	// own art so they have its light: a bib, a camera, a ball. View: 0 front, 1 back, 2 faces screen-left, 3 faces screen-right
	void CrewCell(const TArray<FColor>& Sheet, int32 Sw, int32 Fan, int32 Kind, int32 View, FColor* Out, int32 So);
	UTexture2D* CrewTexture(const FString& SheetRel, int32 Fan, int32 Kind, int32 View);
	// the match's own sideline crew (FPFMatch::Crew): 0..2 the TV cameras, 3..6 the ball boys, each facing the pitch
	UTexture2D* CrewFor(int32 I);
}
