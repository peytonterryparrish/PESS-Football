// Proper Football v0.17 candidate - the keeper's dives redrawn along the goal line (-pfgkdive2; off until the owner approves).
//
// Owner, on the dives and the draw-time tilt (-pfgkside=tilt): "just need to be redrawn to fit this angles". This camera
// shows the goal line as a 40.6-degree slope, so the approved dives (drawn flying flat to the side) slid up or down it and
// read as a fall back into the net (gkreel.md). Tools/coupe/gkdive2.py draws every dive (gk_dive_high, gk_dive_low) and
// the get-ups after them again from the owner's 256 px drawings, the body lying along the goal line, for both sets
// (keeper = the front set, keeper_back = from behind) and for each side of the screen separately (the line climbs to the
// upper left, so a dive to screen-right is not a mirror of a dive to screen-left).
//   GameData/Sprites/W98A/<role>_gkdive2.{json,png}: the approved set (same frames, same atlas rows) with the redrawn
//   frames added below; "<dir>/<take>_fNN_dl" is frame NN of the dive to screen-left, "_dr" to screen-right, each drawn
//   as it is. <role>_gkdive2_{head,uv,parts}.png are its kit maps.
// With the switch, PFSprites loads that set for a keeper, and FPFMatch::Draw (the approved dive branch) draws the
// redrawn frame of the dive's side with no mirror. Positions, timing and saves are the game's as before. Without the
// switch nothing here runs and no file is read.
// v0.17 heads_keepers: with -pfgkhold too, the keeper's -pfgkhold set (keeper_gkhold_<v>, keeper_back_gkhold_<v>) becomes
// keeper_gkhold_<v>_gkdive2: the same redrawn dives built on that set (gkdive2.py --role keeper_gkhold_<v>), so the walk
// with the ball and the new dives are both there. A candidate without its _gkdive2 set keeps its approved dives.
#include "PFSprites.h"
#include "PFCore.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"

namespace PFGkDive2
{
	bool On()
	{
		static const bool b = PF::Ship(TEXT("gkdive2"));   // v0.17 ship state: on (-pfnogkdive2: the approved dives)
		return b;
	}

	void Role(FString& Role)
	{
		if (!On() || !(Role == TEXT("keeper") || Role == TEXT("keeper_back") || Role.StartsWith(TEXT("keeper_gkhold_")) || Role.StartsWith(TEXT("keeper_back_gkhold_")))) return;
		const FString R = Role + TEXT("_gkdive2");
		if (!FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), *R))))
		{
			UE_LOG(LogPF, Warning, TEXT("PF gkdive2: no GameData/Sprites/W98A/%s.json, the approved %s set is used"), *R, *Role);
			return;
		}
		UE_LOG(LogPF, Log, TEXT("PF gkdive2: %s"), *R);
		Role = R;
	}
}
