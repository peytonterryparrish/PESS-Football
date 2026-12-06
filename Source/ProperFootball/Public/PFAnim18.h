// Proper Football v0.18 anim-new candidates (PFAnim18.cpp; each off until the owner picks one on the approval board).
#pragma once

#include "CoreMinimal.h"

struct FPFSpriteSet;

// Three new moves drawn with PixelLab and packed onto twins of the sets the game loads (Tools/coupe/anim18_atlas.py:
// GameData/Sprites/W98A/<role>_drib18 / <role>_gk18 = the role's atlas as it is, the new drawings in rows below, its own
// kit, look and head maps). Without a switch nothing here changes anything and no file is read.
//   -pfdribble2=a|b|c   the dribble with his arms across his chest (owner: "not flailing to the left and to the right"):
//                       the outfield set becomes player_drib18 and "dribble" plays its dribble2_<v> (same 12 frames and
//                       timing as today's dribble, the legs as drawn in it, so the ball stays in step)
//   -pfgkthrow2=a|b|c   the keeper's overarm throw (owner: "more realistic and masculine looking"): gkm_throw2_NN
//   -pfgkgetball=a|b|c  the keeper gets up holding the ball after a diving catch: gk_getball_NN (the match-keepers hook's
//                       family), the take of the candidate whose first frame lies the way his dive ends
// A switch with no letter (-pfgkgetball) plays candidate a.
namespace PFAnim18
{
	TCHAR Dribble2();
	TCHAR GkThrow2();
	TCHAR GkGetBall();
	// PFSprites Load: the role becomes its twin when a switch wants it and the twin exists (the twin's glove anchors added
	// to Hands); true if it changed. "player" -> player_drib18; a keeper set (after -pfgkmoves) -> <role>_gk18
	bool Role(FString& Role, TMap<FName, FVector2D>& Hands);
	// "dribble" -> this set's dribble2_<v> with -pfdribble2, else none
	FName DribbleTake(const FPFSpriteSet& S);
	// the throw (not the roll-out) -> this set's gkm_throw2_NN of the candidate (bFlip: its mirror image), else none
	FName ThrowTake(const FPFSpriteSet& S, bool bFlip);
	// the get-up with the ball: this set's gk_getball takes of the candidate (two ends, each with its mirror), else null
	// (bHigh: after a high dive; with no letter given the owner's pick for this end and height)
	const TArray<FName>* GetBallPool(const FPFSpriteSet& S, bool bHigh);
	// seconds the get-up with the ball takes (today's held get-up is 0.42 s: too quick for a whole rise with the ball)
	constexpr float GetBallRise = 0.80f;
}
