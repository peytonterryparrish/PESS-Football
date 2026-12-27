// v0.12 MY NATION and the sticker album: one side built from every nation, stickers in eight tiers, packs bought with the
// francs you win on the pitch (no real money anywhere). Single player. Saved in Saved/pf_mynation.txt.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PFWorld.h"
#include "PFEdit.h"
#include "PFSprites.h"
#include "PFNation.generated.h"

class UCanvas;
class UPFFlow;
struct FPFPadState;

FLinearColor PFHex(uint32 H, float A = 1.f);                       // an sRGB 0xRRGGBB colour for the canvas
FLinearColor PFKitCol(const FLinearColor& Kit, float A = 1.f);     // a kit colour (sRGB codes 0..1) for the canvas

enum class EPFNScreen : uint8 { Hub, Opponent, Team, Pick, Packs, Open, Album, Page, Zoom, Club, Message, Store, Tactics };

UCLASS()
class PROPERFOOTBALL_API UPFNation : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	static constexpr int32 NumTiers = 8;
	enum { NumPacks = 7, PackNationIdx = 5, PackPromoIdx = 6 };   // v0.15: ROOKIE CLASSIC GOLD PRESTIGE ICON, a nation's own; v0.15.1 the PROMO
	// v0.15.1 (owner: "flag parade are the promo packs to pull special cards. refresh per week, buy up to 5 packs per week"):
	// each calendar week (from Monday) one World Cup group is the promo; its three best men a nation have PROMO cards
	enum { PromoPerWeek = 5, PromoMen = 3, PromoBoost = 4 };
	static int32 WeekNow();                     // weeks since Monday 8 June 1998, local time
	int32 PromoGroup() const { return ((WeekNow() % 8) + 8) % 8; }   // 0..7 = groups A..H
	FString PromoGroupName() const { return FString::Printf(TEXT("GROUP %c"), TCHAR('A' + PromoGroup())); }
	TArray<int32> PromoNations() const;         // the nations of this week's group
	bool IsPromoMan(int32 Person) const;
	int32 PromoLeft();                          // promo packs you can still buy this week
	bool IsSpecial(int32 Key) const { return Special.Contains(Key); }
	static const int32 PackPrice[NumPacks];
	static const TCHAR* PackName[NumPacks];
	static const TCHAR* PackLine[NumPacks];
	FString PackArt0(int32 Pack) const; FString PackArt(int32 Pack) const; FString PackArtAt(int32 Pack, const TCHAR* Size) const;   // v0.19.5: drawn for the size it is shown at
	FLinearColor PackTint(int32 Pack) const;
	FString PackTitle(int32 Pack) const;
	int32 PackNation = 8;                       // the nation of the national pack being bought
	static const TCHAR* TierName(int32 T);      // BLANC BRONZE ARGENT OR PLATINE SAPHIR RUBIS LÉGENDE
	static int32 TierBoost(int32 T);            // points added to every attribute of that version
	// v0.18 (owner: "base players shouldn't be that high"): a card's rating comes from a table (PFNation.cpp): every base
	// version 55..64, the prints climbing to a LEGEND 79..97; his stats all move by the same amount (-pfnoratings18: v0.17)
	static int32 CardOvr(int32 OwnOvr, int32 Tier, bool bPromo = false);
	static FPFStats CardStats(const FPFStats& Own, bool bKeeper, int32 Tier, bool bPromo = false);
	// v0.18 opp18: a national eleven playing an album team (My Nation, the International Cup) on a table that matches the cards
	static bool OppScaled();
	static int32 OppOvr(int32 SquadOvr);
	static FPFStats OppStats(const FPFStats& Own, bool bKeeper);
	static void ScaleOpponents(struct FPFTeamSetup& T);

	static UPFNation* Get(const UObject* Ctx);
	void Enter(bool bAlbum);
	void Tick(float Dt, const FPFPadState& Pad);
	void Draw(UCanvas* C);
	// W is the sticker's width in design units (its height is 4/3 of that)
	void DrawSticker(UCanvas* C, int32 Person, int32 Tier, float X, float Y, float W, float A = 1.f, float Squash = 1.f, int32 Rated = 0);   // Rated 1: the price dot; 2 (v0.16, pulled from a pack): his rating printed on the picture; 3 (v0.18.4): one of your own, his rating in the medal (as 0 on the v0.18 sticker)
	void DrawFace(UCanvas* C, const FString& Key, float X, float Y, float W, float H, float A);   // his head, cut from his portrait
	// v0.19 (owner: "the overalls, and their age and position and their nationality flags need to be better placed on the
	// card ... It needs to fit better on the stickers and their heads ... All has to work geometrically"): ten sticker
	// layouts for the owner's board, -pfsticker=1..10 (PFSticker19.cpp); 0 (the default) is the v0.18 sticker
	static int32 StickerStyle();
	static void SetStickerStyle(int32 S);
	void StickerTest();                         // -pfstickertest: every layout's boxes against every man's head (his portrait's pixels)
	static FLinearColor GroundOf(const FPFClub& N);   // the colour behind a nation's men on their stickers (kit codes)
	int32 FindPerson(const FString& Key);       // "<nation>_<place>" -> person, -1 none
	void DrawSlot(UCanvas* C, int32 Person, float X, float Y, float W);     // the album's place for him: his best version, or the empty slot
	float AlbumShare() const;                   // players found / 704
	int32 NumPeople() { Load(); return People.Num(); }
	int64 Francs = 0;
	void TestFill();                            // -pfmenushots: a stocked, never saved album
	void SelfTest();                            // -pfnationtest: opens packs, checks the odds and the save
	bool TeamTest(float T, struct FPFPadState& Pad);   // v0.14 -pfteamtest: synthetic pad and mouse on the 3D team screen (never saved); false when done
	// v0.15 the International Cup (PFCup, bIntl) plays your eleven: the match, then the francs, the record and the ages
	bool MySetup(struct FPFMatchSetup& S, int32 OppNation, FString& Why);
	FString AfterMyMatch(int32 For, int32 Against, bool bQuit, int64 Reward);   // returns the retirements, if any
	int32 KitIndex();                           // the nation whose kit you wear (your place in the cup's draw)
	FString MyName() const { return TeamName(); }
	int32 MyOvr() { Load(); return TeamOvr(); }
	void SaveNow() { Save(); }
	// v0.26 team26 (PFTeam26.cpp holds the saves)
	TArray<int32> On26;   // the eleven that took the field (MySetup): they are the ones a match older, whatever is changed meanwhile
	void TacticsForm26(const FString& Form) { Load(); if (Formation != Form) { Formation = Form; Fix(true); Save(); RackFor = -2; ChemShown = -1; } }   // changed from the pause menu
	bool bTurnAll26 = false; int32 New26 = 0, Best26 = -1, Gain26 = 0; void OpenSum26();   // packs: turn them all; what the five were worth
	void Keep26(); void Place26(); FString OldName26; TArray<int32> Undo26; FString Undo26Form; float PurseShown = -1.f;
	// v0.15 (owner): a man packed for the first time is 18, a year older every 10 matches he plays for you, and retires at 35
	enum { FirstAge = 18, RetireAge = 35, MatchesAYear = 10 };
	int32 AgeOf(int32 Person) const { const int32* N = Played.Find(Person); return FirstAge + (N ? *N : 0) / MatchesAYear; }
	bool LastYear(int32 Person) const { return AgeOf(Person) >= RetireAge - 1; }

	EPFNScreen Screen = EPFNScreen::Hub;
	int32 Sel = 0, PickSlot = 0, PageNation = 0, ZoomPerson = 0, ZoomTier = 0, Scroll = 0;
	int32 OpenCards[5] = {}; bool OpenNew[5] = {}, OpenSpecial[5] = {};
	int32 Shown = 0; float OpenT = 0.f, FlipT = 0.f; void OpenSounds26(float Was, float Now); void CardSound26(int32 i);

	friend class UPFCup;    // v0.32: who takes the penalties, the champions' pictures
	friend class UPFFlow;   // v0.15: the menu captures stand him in the card store
private:
	struct FPerson { int32 Nation = 0, Idx = 0, Ovr = 50; FPFSquadPlayer P; FString Portrait; PFEdit::FSticker St; };
	int32 EditVer = 0;
	TArray<FPerson> People;
	TMap<int32, int32> Own;                     // key (person * 8 + tier) -> copies
	TMap<int32, int32> Played;                  // v0.15: person -> matches played for you (his age)
	TMap<int32, int32> Special;                 // v0.15.1: key -> PROMO copies (his card at that tier, PromoBoost better)
	int32 PromoWk = -1, PromoBought = 0;        // v0.15.1: the week the promo count is for, packs bought in it
	void PromoRefresh();
	bool bGrant15 = false;                      // v0.15: the owner's 1,000,000 test francs were given
	int32 XI[11];
	FString Formation = TEXT("4-4-2"), KitNation = TEXT("france");
	int32 NameIdx = 0, Won = 0, Drawn = 0, Lost = 0, Opponent = 0;
	FString CustomName;                         // v0.16 (owner: "allow us to add a custom name for our team"): typed; empty = the NameIdx preset
	bool bLoaded = false, bStarted = false, bNoSave = false, bFromMain = false, bUnread26 = false;
	FString Msg, Msg2; EPFNScreen MsgNext = EPFNScreen::Hub;
	EPFNScreen PageBack = EPFNScreen::Album;
	TArray<int32> Cand;
	PF::FRng Rng;

	UPFFlow* F() const;
	void DrawSticker19(UCanvas* C, int32 Person, int32 Tier, float X, float Y, float W, float A, float Sq, int32 Rated, bool bGrey, int32 Style);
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
	void AutoPick(); void Fix(bool bForm = false);
	void Candidates(int32 Slot);
	void SlotPos(int32 Slot, float& X, float& Y) const;
	// v0.14 team management in 3D (PFSquad3D): where a place's sticker stands (its foot, width, depth); the sticker in the hand
	bool Slot3D(int32 Slot, float& X, float& Yb, float& Wc, float& Depth) const;
	FVector SlotGround(int32 Slot) const;                       // v0.18: where his sticker stands on the grass (metres)
	static float PlateW(const FString& Name, float* OutTw = nullptr);   // v0.18: his name plate's width (design units), 198 at most
	int32 HoverSlot() const;
	int32 Held = -1, RackSel = -1, RackHeld = -1, RackHeldKey = -1, RackFor = -2; bool bHeldMouse = false; FString RackForm; TArray<int32> Rack; TArray<FBox2D> RackBox;
	FString TeamName() const;
	int32 TeamOvr() const;
	// v0.16 CHEMISTRY (owner: "chemistry lines ... red, yellow and green ... the more players you have from the same nation,
	// the stronger the link, which adds to their overall, which makes them play better in matches"): links join neighbouring
	// places; green the same nation, yellow the same confederation, red neither. A man's chemistry 0..3, the team's 0..33;
	// in a match every stat of his is ChemStat higher a point (MySetup), the album's cards keep their own numbers
	enum { ChemMax = 3, ChemStat = 2 };
	static const TArray<FIntPoint>& ChemLinks(const FString& Form);   // neighbouring places of each formation (FormationSlots order)
	static int32 Confed(int32 Nation);                                // 0 UEFA 1 CONMEBOL 2 CAF 3 AFC 4 CONCACAF, -1 unknown
	int32 LinkCol(int32 KeyA, int32 KeyB) const;                      // 2 green, 1 yellow, 0 red, -1 an empty place
	int32 Chem(const int32 InXI[11], int32 Out[11]) const;            // each place's chemistry; returns the team's
	static void ChemBoost(FPFStats& S, int32 Points, bool bKeeper);    // what his chemistry adds in a match
	void ChemTest();                                                  // -pfchemtest (headless) and -pfteamtest: links, sample elevens, the match boost
	int32 ChemShown = -1;                                             // the team chemistry last shown (the crowd cheers when it rises)
	float ChemUpT = -10.f;
	void PlayMatch();
	void DrawStats(UCanvas* C, int32 Key, float X, float Y, float W, float Step = 38.f);
	// v0.15 the CARD STORE (PFStore.cpp): a side-scrolling pixel shop; your man walks to a shelf and buys
	void OpenTactics(EPFNScreen From); EPFNScreen TacFrom = EPFNScreen::Hub;   // v0.19
	void StoreEnter(); void StoreTick(float Dt, const FPFPadState& Pad); void StoreDraw(UCanvas* C); void StoreLoad();
	struct FStoreLayer { FString Tex; float Par = 1.f, X = 0.f, Y = 0.f, Px = 1.f; };   // Px: picture pixels a shop pixel (2 = one a screen pixel)
	static bool Shop29(); static FString Shop29Tex(const FString& Old); void Shop29Room(UCanvas* C); void Shop29Front(UCanvas* C); bool Shop29Fx(UCanvas* C, const FString& Name, float X, float Y, float T, float A); void Shop29Shadow(UCanvas* C, float X, float Y, float W, float A); void Shop29Stand(UCanvas* C, float L, float T, float W, float H);   // v0.29 the photographed shop (PFStore29.cpp)
	// v0.19.5 the store's new look (PFStore19.cpp)
	static bool StoreFxOn(); bool StoreFx(UCanvas* C, const TCHAR* Name, float X, float Y, float T, float A = 1.f, float Grow = 1.f); void StoreFxWarm();
	struct FClerkTake { FString Tex; int32 N = 1, W = 1, H = 1; float Dt = 0.1f; };
	TMap<FString, FClerkTake> Clerk; FString ClerkTake; float ClerkT = 0.f, ClerkIdle = 0.f, ClerkX = 0.f, ClerkY = 0.f; bool bClerkOpen = false;
	void ClerkLoad(); bool ClerkPlay(const TCHAR* Take); void ClerkTick(float Dt); void ClerkDraw(UCanvas* C);
	float TurnT = -1.f; float OpenLen() const; float OpenReady() const; float OpenFly(int32 i) const; void OpenDrawPack(UCanvas* C); void OpenDrawBurst(UCanvas* C); void OpenDrawFx(UCanvas* C, bool bFront);
	struct FStoreAmb { TArray<FString> Frames; float Dt = 0.15f, X = 0.f, Y = 0.f, Par = 1.f; };
	TArray<FStoreLayer> StoreLayers; TArray<FStoreAmb> StoreAmb; TArray<FBox2D> StorePack, StoreNat; TArray<FString> KeeperIdle, KeeperTalk;
	FBox2D StorePromo = FBox2D(FVector2D(282, 222), FVector2D(352, 320));   // v0.15.1 the promo stand in the shop window (store.json "promo")
	bool bStoreLoaded = false, bStoreArt = false, bWallPick = false, bCounterMenu = false;
	float StoreW = 2880.f, StoreFloor = 470.f, StoreX0 = 60.f, StoreX1 = 2820.f, CounterX = 2500.f, KeeperX = 2560.f, KeeperY = 300.f, KeeperDt = 0.18f;
	float StoreX = 300.f, StoreCam = 0.f, StoreTarget = -1.f, StoreWalk = 0.f, TalkT = 0.f, StoreT = 0.f; int32 StoreFace = 1, StoreNear = -1, CounterSel = 0;
	FString TalkLine;
	TSharedPtr<FPFSpriteSet> Walker; FString WalkerKit;
	// v0.21.2 (switch shopman22): he is drawn big, in proportion to the shopkeeper (PFStore22.cpp)
	bool Me31(UCanvas* C, float X, float Y, int32 Dir, bool bWalking, float Walk, float Up);   // v0.31 (PFStore29.cpp)
	int32 ManReach = 0; bool ShopMan() const; bool ShopManReach(float Up, float& HandX, float& Jump); bool ShopManDraw(UCanvas* C, float Fx, float Fy, int32 Dir, bool bWalking, float Walk, float Tap);
	// v0.16 (owner: "when you go to click a pack, make him jump up, and with his arm up and his finger, tap the pack"):
	// after a buy at a shelf, the promo stand or the wall he jumps (celebrate_04 seen from behind: one arm up, finger out)
	// and taps it, then the pack opens. TapT < 0 = not tapping; TapWhat = 0..4 a shelf, 5 the wall, 7 the promo stand
	float TapT = -1.f, TapX = 0.f, TapLift = 0.f, TapDrop = 0.f, TapWalkT = 0.f; int32 TapWhat = -1; bool bTapHit = false;
	// v0.16 (owner: "make it alive, cars driving by, people walking down the street"): the street through the shop window
	// (GameData/UI/store/street/street.json, drawn from Tools/wc98/ui/street_life.py): cars, a bus, bikes and walkers
	struct FStreetKind { FString Tex; int32 N = 1, W = 1, H = 1; float Speed = 20.f, Stride = 2.6f, Wheel = 0.1f, Weight = 1.f, Px = 1.f, X = 0.f, Y = 0.f; };   // Px as above; X, Y: where one who stays stands
	TArray<FStreetKind> StreetStay;
	struct FStreetLane { float Y = 400.f, Speed = 60.f; int32 Dir = 1, Slots = 6, Kind = 0; };   // Kind 0 walkers, 1 bikes, 2 cars
	TArray<FStreetKind> StreetCars, StreetBikes, StreetWalk; TArray<FStreetLane> StreetLanes;
	float StreetFarY = 0.f, StreetPar = 0.5f, StreetL0 = -220.f, StreetL1 = 2140.f; bool bStreet = false;
};
