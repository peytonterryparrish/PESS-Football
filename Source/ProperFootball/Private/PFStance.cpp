// Proper Football v0.18 match-keepers - the stance a man waits in at a restart.
//
// Owner: "On kickoff, a player should never be standing in an idle stance holding his leg; both feet on the ground." Each
// man stood in his own idle take (FindAnim by his index): of the owner's approved idles left after the picks, idle_03 is a
// quad stretch (one foot held up behind him in every view and frame) and idle_02 has a hand on his head. Waiting for a
// restart (the kick-off, a free kick, a corner, a throw-in, a goal kick, a penalty, the ball gone out) a man standing still
// now stands in the plain stance, idle_01: both feet planted in every frame (counted from the drawings: two runs of columns
// on the lowest rows in the front, back and three-quarter views; the side views draw the feet over each other). In open
// play each man keeps his own idle. Ship state on; -pfnosetstance: as v0.17.
#include "PFMoves.h"
#include "PFSprites.h"
#include "PFCore.h"

bool PFStance::On()
{
	static const bool b = PF::Ship(TEXT("setstance"));
	return b;
}

// Owner: "Let's make the movement free form, so you can move in all and any directions." Since v0.11.4 the stick was rounded
// to every 30 degrees (12 ways; two keys or a d-pad corner kept their exact 45). Now the pad's man goes along the stick's
// own angle; the speed already follows its tilt (Wish = the direction times the tilt) and he already faces the stick at
// once, his drawing the nearest of its 8 drawn views (held 12 degrees past half-way, Draw), the ball at his feet along the
// way he goes (MoveBall), and passes and shots already aimed along the stick's own angle. A small steady turn (the stick
// swept round) keeps his pace: only a change of over 23 degrees in a tick costs speed (MovePlayers). The keys give 8 ways
// as they always did (they make only those). Ship state on; -pfnofreemove: 12-way.
bool PFFreeMove::On()
{
	static const bool b = PF::Ship(TEXT("freemove"));
	return b;
}

FName PFStance::Planted(const FPFSpriteSet& S)
{
	// the approved idles drawn with both feet planted throughout, the plain stance first (idle_02, a hand on his head, also
	// stands on both feet: the next choice); never idle_03 (the stretch, a foot held up)
	static const FName Pref[] = { FName(TEXT("idle_01")), FName(TEXT("idle_02")) };
	const TArray<FName>* Pool = S.AnimTakes.Find(TEXT("idle"));
	for (const FName& N : Pref)
		if (S.Anims.Contains(N) && (!Pool || Pool->Contains(N))) return N;
	return NAME_None;
}
