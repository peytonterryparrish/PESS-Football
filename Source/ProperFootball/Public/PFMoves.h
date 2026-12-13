// Proper Football v0.17 - the owner's animation picks and the keeper's new moves (PFAnimPicks.cpp, PFGkMoves.cpp).
#pragma once

#include "CoreMinimal.h"

struct FPFSpriteSet;

// v0.17 (owner's marks on the animation board, default on): which of the approved takes the game may draw.
// GameData/Sprites/W98A/picks.json, per set kind ("outfield", "keeper"):
//   drop       takes marked NO: every take drawn from the same drawing ("src") leaves its action's pool too
//   fallback   an action left with no take plays another action's takes ("pass_long" -> "through_ball")
//   hold_last  takes that stop on their last frame (no loop: the owner's frozen celebrations)
//   own        a take that leaves its pool for an action of its own ("volley_01" -> "bicycle")
//   prefer     an action's pool in this order, others dropped (the keeper's get-ups that line up with his dives)
// A plain action name drawn from a dropped drawing ("shot" = shot_00, the "idle" still = idle_00) draws the first take
// left in its pool instead, so nothing anywhere falls back to a dropped drawing.
namespace PFAnimPicks
{
	void Apply(FPFSpriteSet& S);
	// -pfanimtest: the picks took (no pool, plain action or still draws a dropped drawing; held takes hold; an owned take
	// plays only for its own action); the number of problems, and what they were
	int32 Check(const FPFSpriteSet& S, FString& Why);
}

// v0.17 candidate (-pfgkmoves; off until the lead turns it on at release): the seven keeper moments that had no drawing
// (a low catch standing, beaten with the ball in the net, gathering a ground ball, kicking from the hands, rolling it out,
// diving at a forward's feet, throwing it out). Drawn with PixelLab (Tools/wc98/gk_moves.py) and packed onto the keeper
// sets (Tools/coupe/gk_moves_atlas.py): GameData/Sprites/W98A/<role>_moves2.{json,png} is <role> with the new takes added
// below, plus its kit maps. Without the switch nothing here runs and no file is read.
namespace PFGkMoves
{
	bool On();
	// PFSprites Load: a keeper role (after -pfgkhold / -pfgkdive2) becomes its moves2 set when it exists, with the glove
	// anchors of its new frames; true if it changed
	bool Role(FString& Role, TMap<FName, FVector2D>& Hands);
	// the candidate (a, b, c) a move plays: picks.json "keeper_moves", or -pfgkmv=b / -pfgkmv=gk_throw:b,gk_punt:c
	TCHAR Variant(const FString& Move);
	// "gk_throw" -> this set's gkm_throw_NN (the picked candidate; bFlip its mirror image); none without the switch or take.
	// Drawn facing south-west in the front sets and north-east in the back sets: the mirror faces the other side.
	FName Take(const FPFSpriteSet& S, const FString& Move, bool bFlip);
	bool Out22On();   // v0.21.4 (switch gkout22)
	FName Out22(const FPFSpriteSet& S, FName Clip, bool bShort);   // the throw, the roll out and the kick from his hands drawn for the match camera, none in a set without them
}

// v0.18 match-keepers (owner: "On kickoff, a player should never be standing in an idle stance holding his leg; both feet on
// the ground"; PFStance.cpp): waiting for a restart, a man standing still stands in the approved plain stance (both feet
// planted), not his own idle (one of them a stretch holding his leg). Ship state on; -pfnosetstance: as v0.17
namespace PFStance
{
	bool On();
	FName Planted(const FPFSpriteSet& S);   // the idle take drawn with both feet planted throughout; none if the set has none
}

// v0.18 match-keepers (owner: "Let's make the movement free form, so you can move in all and any directions"; PFStance.cpp):
// the pad's man goes along the stick's own angle (not every 30 degrees) at the speed its tilt asks for; the keys still give
// 8 ways. Ship state on; -pfnofreemove: 12-way as v0.17
namespace PFFreeMove
{
	bool On();
}

// v0.18 match-keepers (owner: "I have a 90 overall player that can't score on a 60 overall goalkeeper"; PFGkSave.cpp): every
// shot on target (the pad's strike, the AI's, volleys, overhead kicks, headers at goal) is one contest of finisher against
// keeper, placement, pace, the strike, distance and angle. Ship state on; -pfnogksave: v0.17's two contests
namespace PFGkSave
{
	bool On();
	// the chance it beats him outright. Sq / Kq: finishing and keeping (0..1, stretched), Pf: placement for his reach (0 at him
	// .. 1 at the edge of his dive), Pace: how little time he has (0..1), Q: the strike (0..1), Dist: m, Ang: radians off the
	// line straight out from the goal's middle
	float BeatP(float Sq, float Kq, float Pf, float Pace, float Q, float Dist, float Ang, float Extra = 0.f);
	float ReadReach();   // a shot he wins the contest against goes within this share of his reach of him
}

// v0.18 candidate (-pfgkgetball, off until the owner approves the art; the engine hook for anim-new's gk_getball takes,
// PFGkCatch.cpp): after a diving catch he gets up holding the ball with a gk_getball take (picked as the get-ups are: the one
// that starts lying the way his dive ended), the get-up as long as the take needs. No take in the set: as without it
namespace PFGkGetBall
{
	bool On();
}

// v0.17 (owner: the keeper "not sliding everywhere or teleporting", default on; PFGkMotion.cpp): a hand-over between two of
// his takes starts where the last one left him, an in-place take holds his planted foot, a get-up starts the way his dive
// lies, his ready stance holds still, and his standing saves keep him where he stands. -pfoldgkmotion: as before.
bool GkOldMotion();
