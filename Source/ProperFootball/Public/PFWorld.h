// Proper Football - the football world: clubs (from the owner's packs), players, squads, name generation.
#pragma once

#include "CoreMinimal.h"
#include "PFMatch.h"

struct FPFKitSet { FPFKit Home, Away, Keeper1, Keeper2; };

struct FPFClub
{
	FString Id, Slug, Name, Short;   // Slug: the art key (fans, stadium plate); never shown
	int32 Tier = 1;               // prestige 1..5
	int32 League = 4;             // v0.11: 1 Premier Division .. 4 League Two (sets the career's starting division)
	FPFKitSet Kits;
	FString Badge, BadgeSmall, JerseyHome, JerseyAway;
	FString Stadium;              // stadium art slug
	FString City, StadiumName;    // v0.11: shown in career (moddable)
	// v0.12 nations (GameData/Nations/nations.json)
	FString Group, Formation;     // "A".."H"; the squad file's formation
	int32 Rating = 70;            // how strong the first eleven is
	FString Crest;                // v0.13: an optional crest picture (edits)
	int32 FirstSticker = 1;       // album number of shirt 1 (22 a nation)
};

// v0.11: the four leagues (GameData/Leagues/leagues.json, moddable)
struct FPFLeague { FString Id, Name, Short, Emblem; };

// v0.11: one player of a club's starting squad (GameData/Squads/<id>.json or Mods/Squads/<id>.json), validated
struct FPFSquadPlayer
{
	FString Name;
	FString Shirt;                // v0.13: what is printed on his back; empty = his surname
	EPFRole Role = EPFRole::MID;
	int32 Age = 24;
	int32 Number = 0;             // 0 = give him a free shirt
	FString Nationality;          // a region name (PFRegionName), "" = England
	int32 Potential = -1;         // -1 = the game decides from age
	FPFStats Stats;               // complete: missing fields are rolled from "overall" (or the club's level)
};
struct FPFSquadFile { FString Formation; TArray<FPFSquadPlayer> Players; FString Source; bool bShape = false; };   // bShape: the formation is the one it really used in 1998 (PFTactics::ShapeOf)

namespace PFWorld
{
	// v0.11 modding: the user's Mods folder (packaged: next to the game's exe; editor/uncooked runs: <project>/Mods;
	// -pfmods=<dir> overrides). Mods/clubs.json, Mods/leagues.json, Mods/Badges/<id>.png, Mods/Leagues/L<n>.png and
	// Mods/Squads/<id>.json override the shipped data per club id. See MODDING.md.
	FString ModsDir();
	const TArray<FPFClub>& Clubs();   // shipped clubs with the user's mods merged in (by id)
	const FPFClub* FindClub(const FString& Id);
	// v0.12: the 32 nations of the 1998 summer, in group order (A1..A4, B1..)
	const TArray<FPFClub>& Nations();
	const FPFClub* FindNation(const FString& Id);
	// v0.13: a figure (menu figure, bust or match atlas cell, BGRA) of <nation> in an edited kit: cloth of the shipped colours takes
	// the new ones. Kind: "player" / "away" / "keeper". Does nothing when that kit is as shipped.
	void RecolourFigure(TArray<uint8>& Px, int32 W, int32 H, const FString& Nation, const FString& Kind);
	void ReloadNations();                                         // v0.13: after an edit (PFEdit)
	FString FlagPath(const FString& Id);
	FString ShirtName(const FString& Name, const FString& Shirt); // "J. Bloggs" -> "BLOGGS"
	// v0.19.5 long names: FitName makes the first parts initials until it has at most Max letters ("W.X. PONTEVECCHIO");
	// TwoLines breaks one at the space or hyphen nearest its middle (false: there is none)
	FString FitName(const FString& Name, int32 Max);
	bool TwoLines(const FString& Name, FString& A, FString& B);
	bool ParseHex(const FString& In, FLinearColor& Out);
	bool ParseRole(const FString& In, EPFRole& R);
	void MergeKit(FPFKit& K, const TSharedPtr<class FJsonObject>& O, const FString& Ctx);
	static constexpr int32 NumStats = 12;
	const TCHAR* StatName(int32 i);                               // pace, accel .. keeping (the squad files' keys)
	uint8& StatRef(FPFStats& S, int32 i);
	bool LoadNationSquad(const FString& Id, FPFSquadFile& Out);   // Mods/Nations/<id>.json if valid, else the shipped squad
	FPFTeamSetup NationTeam(const FPFClub& N);                    // his first eleven in their home kit
	void DressKeepers(FPFMatchSetup& S);   // v0.20: after the shirts are chosen: no keeper in the other side's colour
	void DressTeams(FPFMatchSetup& S, const FPFKitSet& H, const FPFKitSet& A);   // kit clashes: change shirts, keepers
	const TArray<FPFLeague>& Leagues();   // 4 entries
	// a club's starting squad: the mod file if valid, else the shipped one; false when neither gives 11+ players with a keeper.
	// BaseOvr is the level used for players given without stats.
	bool LoadSquad(const FString& ClubId, int32 BaseOvr, FPFSquadFile& Out);
	FLinearColor Hex(const FString& H);
	// Generated names: English-inspired, fictional.
	FString RandomName(PF::FRng& R, bool bFull = false);
	// Sprite base ids actually built (GameData/Sprites/*.json).
	const TArray<FString>& OutfieldSprites();
	const TArray<FString>& KeeperSprites();
	// A quick friendly squad for a club (career uses PFCareer's persistent players).
	FPFTeamSetup FriendlyTeam(const FPFClub& C, bool bAwayKit, uint64 Seed);
	// Stats around a target overall with a wide spread (so talent shows).
	FPFStats RollStats(PF::FRng& R, int32 Overall, EPFRole Role);
	TArray<FVector2D> FormationSlots(const FString& Formation);   // 11 slots, GK first
	TArray<EPFRole> FormationRoles(const FString& Formation);
	bool KitsClash(const FPFKit& A, const FPFKit& B);
	// v0.9: the away side's outfield kit against the home kit: home kit, else away kit, else a plain change kit in the
	// colour furthest from the home kit (1.2% of pairings clash with both of the away club's kits). bAwayKit is set
	// when it isn't the home kit.
	FPFKit AwayKitFor(const FPFKit& HomeKit, const FPFKitSet& AwayKits, bool& bAwayKit);
}
