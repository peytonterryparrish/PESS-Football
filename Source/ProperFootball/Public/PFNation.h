// v0.12 MY NATION and the sticker album: one side built from every nation, stickers in eight tiers, packs bought with the
// francs you win on the pitch (no real money anywhere). Single player. Saved in Saved/pf_mynation.txt.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PFWorld.h"
#include "PFEdit.h"
#include "PFNation.generated.h"

class UCanvas;
class UPFFlow;
struct FPFPadState;

FLinearColor PFHex(uint32 H, float A = 1.f);                       // an sRGB 0xRRGGBB colour for the canvas
FLinearColor PFKitCol(const FLinearColor& Kit, float A = 1.f);     // a kit colour (sRGB codes 0..1) for the canvas

enum class EPFNScreen : uint8 { Hub, Opponent, Team, Pick, Packs, Open, Album, Page, Zoom, Club, Message };

UCLASS()
class PROPERFOOTBALL_API UPFNation : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	static constexpr int32 NumTiers = 8;
	static const TCHAR* TierName(int32 T);      // BLANC BRONZE ARGENT OR PLATINE SAPHIR RUBIS LÉGENDE
	static int32 TierBoost(int32 T);            // points added to every attribute of that version

	static UPFNation* Get(const UObject* Ctx);
	void Enter(bool bAlbum);
	void Tick(float Dt, const FPFPadState& Pad);
	void Draw(UCanvas* C);
	// W is the sticker's width in design units (its height is 4/3 of that)
	void DrawSticker(UCanvas* C, int32 Person, int32 Tier, float X, float Y, float W, float A = 1.f, float Squash = 1.f, bool bRated = false);
	void DrawFace(UCanvas* C, const FString& Key, float X, float Y, float W, float H, float A);   // his head, cut from his portrait
	static FLinearColor GroundOf(const FPFClub& N);   // the colour behind a nation's men on their stickers (kit codes)
	int32 FindPerson(const FString& Key);       // "<nation>_<place>" -> person, -1 none
	void DrawSlot(UCanvas* C, int32 Person, float X, float Y, float W);     // the album's place for him: his best version, or the empty slot
	float AlbumShare() const;                   // players found / 704
	int32 NumPeople() { Load(); return People.Num(); }
	int64 Francs = 0;
	void TestFill();                            // -pfmenushots: a stocked, never saved album
	void SelfTest();                            // -pfnationtest: opens packs, checks the odds and the save
	bool TeamTest(float T, struct FPFPadState& Pad);   // v0.14 -pfteamtest: synthetic pad and mouse on the 3D team screen (never saved); false when done

	EPFNScreen Screen = EPFNScreen::Hub;
	int32 Sel = 0, PickSlot = 0, PageNation = 0, ZoomPerson = 0, ZoomTier = 0, Scroll = 0;
	int32 OpenCards[5] = {}; bool OpenNew[5] = {};
	int32 Shown = 0; float OpenT = 0.f, FlipT = 0.f;

private:
	struct FPerson { int32 Nation = 0, Idx = 0, Ovr = 50; FPFSquadPlayer P; FString Portrait; PFEdit::FSticker St; };
	int32 EditVer = 0;
	TArray<FPerson> People;
	TMap<int32, int32> Own;                     // key (person * 8 + tier) -> copies
	int32 XI[11];
	FString Formation = TEXT("4-4-2"), KitNation = TEXT("france");
	int32 NameIdx = 0, Won = 0, Drawn = 0, Lost = 0, Opponent = 0;
	bool bLoaded = false, bStarted = false, bNoSave = false, bFromMain = false;
	FString Msg, Msg2; EPFNScreen MsgNext = EPFNScreen::Hub;
	EPFNScreen PageBack = EPFNScreen::Album;
	TArray<int32> Cand;
	PF::FRng Rng;

	UPFFlow* F() const;
	void Load(); void ReadPeople(); void ReadSave(); void Save(); void Start();
	void Say(const FString& A, const FString& B, EPFNScreen Next) { Msg = A; Msg2 = B; MsgNext = Next; Screen = EPFNScreen::Message; }
	int32 Best(int32 Person) const;             // best tier owned, -1 none
	int32 Ovr(int32 Key) const;
	FPFStats StatsOf(int32 Key) const;
	bool Give(int32 Key) { int32& N = Own.FindOrAdd(Key); return ++N == 1; }
	int32 RollTier(int32 Pack, int32 MinTier);
	int32 RollCard(int32 Pack, int32 MinTier);
	bool BuyPack(int32 Pack, bool bFree);
	int64 SellDoubles(bool bDo);
	void AutoPick(); void Fix();
	void Candidates(int32 Slot);
	void SlotPos(int32 Slot, float& X, float& Y) const;
	// v0.14 team management in 3D (PFSquad3D): where a place's sticker stands (its foot, width, depth); the sticker in the hand
	bool Slot3D(int32 Slot, float& X, float& Yb, float& Wc, float& Depth) const;
	int32 HoverSlot() const;
	int32 Held = -1, RackSel = -1, RackHeld = -1, RackHeldKey = -1, RackFor = -2; bool bHeldMouse = false; FString RackForm; TArray<int32> Rack; TArray<FBox2D> RackBox;
	FString TeamName() const;
	int32 TeamOvr() const;
	void PlayMatch();
	void DrawStats(UCanvas* C, int32 Key, float X, float Y, float W);
};
