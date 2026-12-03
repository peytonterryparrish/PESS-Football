// v0.13 the edit layer: every nation, player and sticker can be changed, in the game's own editor or by hand. One JSON format
// ("coupe98-mod") for all of it, read from two places and laid over the shipped data in this order:
//   1. Mods/coupe98.json   (pictures in Mods/Images)          hand-made mods, beside the older Mods files
//   2. Saved/Coupe98/edits.json (pictures in .../Images)      what the in-game editor writes; outside the packaged game, so it survives updates
// Exports go to Saved/Coupe98/Shared as one file with the pictures inside; imports are read from the same folder. See MODDING.md.
#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

struct FPFClub;
struct FPFSquadFile;

namespace PFEdit
{
	struct FSticker { FString Caption, Picture, Back; int32 Frame = -1; };   // Frame: 0..7 = always that tier's print, -1 = the version's own

	FString Dir();                              // the editor's folder (-pfedits=<dir> overrides, for tests)
	int32 Version();                            // goes up with every change: whoever caches names or pictures reloads
	void ApplyNation(FPFClub& N);
	void ApplySquad(const FString& Id, FPFSquadFile& S);
	FString Portrait(const FString& Id, int32 Place);   // a player's own picture (absolute path) or empty
	FSticker Sticker(const FString& Id, int32 Place);

	// ---- editing (Path: "nations/france", "nations/france/kits/home", "nations/france/players/10", "stickers/france_10")
	void Set(const FString& Path, const TCHAR* Key, const FString& V);
	void Set(const FString& Path, const TCHAR* Key, int32 V);
	bool Has(const FString& Path);              // changed in the editor
	bool KitEdited(const FString& Id, bool bAway);      // the nation's home / away colours differ from the shipped ones
	void Reset(const FString& Path);
	void ResetAll();                            // keeps a copy of the old file beside it
	bool Save();
	int32 Count();                              // how many nations, players and stickers are changed

	// ---- pictures: only files inside the Images folder (or a mod's), by plain file name
	TArray<FString> Pictures();                 // file names in the editor's Images folder that really are pictures
	FString PicturePath(const FString& File);   // absolute, or empty if it is missing or no valid picture
	bool ValidPicture(const FString& Abs, FString& Why);

	// ---- sharing
	FString Export(FString& Why);               // writes Shared/coupe98_mod_<n>.json, returns the file name ("" = failed)
	TArray<FString> Shared();
	bool Import(const FString& File, FString& Why);   // replaces the current edits (a copy is kept)
	void OpenFolder();
	void SelfTest();                            // -pfedittest -pfedits=<empty folder>: edit, save, reload, export, reset, import, bad files
}
