// Proper Football - the game flow: every screen (title, menus, match, career) is drawn on the HUD canvas with
// pixel fonts and the owner's UI sprites, and driven by the pad. Controller-first: every screen works with A/B + stick.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PFMatch.h"
#include "PFCore.h"
#include "PFFlow.generated.h"

class UCanvas;
class UTexture2D;
class UMaterialInterface;
class APFMatchActor;
struct FPFPadState;
struct FPFClub;

// bitmap font built from the UI pack's glyph sprites (Tools/pipeline/build_data.py)
struct FPFFont
{
	TObjectPtr<UTexture2D> Tex = nullptr;
	int32 Line = 30;
	int32 Space = 8;
	FVector2D Sheet = FVector2D(1, 1);
	int32 Pixel = 0;      // v0.11: a pixel font: screen pixels per texel = round(scale * Pixel) (crisp at any resolution)
	bool bSmooth = false; // v0.11: drawn at any scale with bilinear filtering (the gold title glyphs)
	struct FGlyph { int32 X, Y, W, H, InkX, Adv; int32 InkL = 0, InkR = -1; };   // InkL..InkR (v0.18.4, smooth fonts): the columns of its cell that are seen
	TMap<int32, FGlyph> Glyphs;
	bool Load(const FString& Name);
	float Measure(const FString& S, float Scale) const;
};

enum class EPFAlign : uint8 { Left, Center, Right };
enum class EPFFont : uint8 { Pix, Gold, Body, Score };   // v0.11 menus: 5x7 pixel alphabet, gold title glyphs, the old body / score fonts

// v0.11: a 9-slice frame of the menu kit (GameData/UI/nov28/kit.json), margins in texels
struct FPFNine
{
	float L = 0, T = 0, R = 0, B = 0;
	bool bTile = false;          // edges repeat a plain segment (dithered bevels) instead of stretching
	float SegA = 0, SegB = 0;    // that segment (texels along the edge)
	FVector4f Orn = FVector4f(0, 0, 0, 0), OrnB = FVector4f(0, 0, 0, 0);   // centred top / bottom ornaments (x, y, w, h texels)
};

struct FPFMenuItem
{
	FString Label;
	TFunction<FString()> Value;              // optional right-hand value (cycled with left/right)
	TFunction<void(int32)> OnChange;         // -1 / +1
	TFunction<void()> OnSelect;
	bool bEnabled = true;
	float Slider = -1.f;                     // v0.11: 0..1 draws a slider instead of the value text
	FString Icon;                            // v0.11: a menu-kit icon (GameData/UI/nov28/<Icon>.png) left of the label
};

// v0.11.1: a match camera preset (UPFFlow::ApplyCamera)
struct FPFCamPreset
{
	const TCHAR* Name;
	float Zoom;        // FPFMatch::CamZoom (screen px per atlas px at 1080p; 2.99 = the v0.11.0 default)
	float Lead;        // metres of look-ahead toward the goal being attacked
	float BiasY;       // + = ball lower on screen
	float Speed;       // follow spring rate multiplier
	bool bLock;        // pinned to the ball (no dead zone, a stiff spring)
	float Dead;        // dead zone, a fraction of the half screen the ball may drift before the camera moves
};
// v0.11.3 (owner: "a ton of bugs with the cameras and changing the cameras. Like they all look the same"): every preset
// now differs at a glance - seven clearly separate zooms, a long look-ahead, two strong tilts of where the ball sits,
// a very steady one for anyone who feels motion sick, and a tight lock. BROADCAST (the first) is the default.
// v0.15 (owner: "a new super close-up camera like ISS Deluxe"): a thirteenth, closest preset
static constexpr int32 NumCameras = 13;
inline const FPFCamPreset* CamPresets()
{
	static const FPFCamPreset C[NumCameras] = {
		{ TEXT("BROADCAST"),             2.99f, 0.f,  0.00f, 1.00f, false, 0.06f },
		{ TEXT("MINI ZOOMED IN"),        3.45f, 0.f,  0.00f, 1.00f, false, 0.06f },
		{ TEXT("ZOOMED IN"),             4.05f, 0.f,  0.00f, 1.10f, false, 0.05f },
		{ TEXT("CLOSE-UP"),              4.80f, 0.f,  0.00f, 1.20f, false, 0.04f },
		{ TEXT("MINI ZOOMED OUT"),       2.60f, 0.f,  0.00f, 1.00f, false, 0.07f },
		{ TEXT("ZOOMED OUT"),            2.20f, 0.f,  0.00f, 0.90f, false, 0.08f },
		{ TEXT("TACTICAL"),              1.65f, 4.f,  0.00f, 0.80f, false, 0.10f },
		{ TEXT("LOOK AHEAD"),            2.80f, 11.f, 0.00f, 0.90f, false, 0.06f },
		{ TEXT("HIGH VIEW (BALL LOW)"),  2.80f, 0.f,  0.38f, 1.00f, false, 0.06f },
		{ TEXT("LOW VIEW (BALL HIGH)"),  2.80f, 0.f, -0.32f, 1.00f, false, 0.06f },
		{ TEXT("STEADY (LESS MOTION)"),  2.60f, 0.f,  0.00f, 0.65f, false, 0.20f },   // v0.11.3: 0.20 (0.32 + the aim clamp rode the edge clamp)
		{ TEXT("LOCKED ON BALL"),        3.30f, 0.f,  0.00f, 1.00f, true,  0.00f },
		{ TEXT("SUPER CLOSE-UP"),        6.30f, 1.5f, 0.00f, 1.45f, false, 0.03f },
	};
	return C;
}

// v0.28 (owner: "the matches are a touch too long"): the four lengths of a half, real seconds of open play; the saved choice is its place in
// the list, so whoever had chosen one keeps it. -pfnolen28: as v0.27
namespace PFLen28
{
	inline bool On() { static const bool b = PF::Ship(TEXT("len28")); return b; }
	inline float Secs(int32 i) { static const float N[4] = { 85.f, 140.f, 220.f, 275.f }, O[4] = { 90.f, 150.f, 240.f, 300.f }; i = FMath::Clamp(i, 0, 3); return On() ? N[i] : O[i]; }
	inline const TCHAR* Name(int32 i) { static const TCHAR* const N[4] = { TEXT("1 MIN 25"), TEXT("2 MIN 20"), TEXT("3 MIN 40"), TEXT("4 MIN 35") }; static const TCHAR* const O[4] = { TEXT("1.5 MIN"), TEXT("2.5 MIN"), TEXT("4 MIN"), TEXT("5 MIN") }; i = FMath::Clamp(i, 0, 3); return On() ? N[i] : O[i]; }
}
// v0.28 FEEL: what the pause menu's row can put on (FPFMatch::Feel28)
struct FPFFeelPick { const TCHAR* Name; uint32 Bits; const TCHAR* Say; };
namespace PFFeelPick { constexpr int32 Num = 10; const FPFFeelPick& Get(int32 i); }

UENUM()
enum class EPFScreen : uint8 { Title, Main, Friendly, Match, Result, Career, Options, PreMatch, Nation, Cup, Editor, Room, Modes };

// v0.13: a host town and its painted scenes (GameData/UI/c98/venues.json)
struct FPFVenue { FString Id, Town; TArray<FString> Scene[4]; };   // day, evening, floodlights, overcast
// v0.13: a place on screen the mouse can point at (design units): pointing puts *Sel on Idx, a click presses Key
// v0.19: what the TACTICS screen is changing
struct FPFTacEdit
{
	bool bOpen = false, bMen = false, bNation = false; FPFTactics NatT; FString Key, Title, Nation, Form = TEXT("4-4-2"); FPFTactics T; FPFOrders O[11]; FString Names[11], Faces[11]; int32 Nos[11] = {};
	FPFKit Kit, KeeperKit; int32 Row = 0, Man = 9;
	TFunction<void(FPFTacEdit&)> OnForm, OnClose;   // the formation changed (the names move); closed
};
struct FPFHot { FBox2D B; int32* Sel; int32 Idx; TCHAR Key; };

UCLASS()
class PROPERFOOTBALL_API UPFFlow : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	static UPFFlow* Get(const UObject* Ctx);
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	void Begin(UWorld* World);
	void Tick(float Dt, const FPFPadState& Pad);
	void Draw(UCanvas* C, UMaterialInterface* SpriteMat);
	void FrameNote();   // v0.25.1
	void Warm25();      // v0.25.1 preload25: what the match will show and play, got ready on the kick-off screen
	TArray<FName> WarmSnd;

	// ---- drawing helpers (also used by the career screens)
	float U = 1;   // UI scale: 1 at 1080p
	void Text(UCanvas* C, const FString& S, float X, float Y, float Scale = 1, FLinearColor Col = FLinearColor::White, EPFAlign Align = EPFAlign::Left, bool bSquad = false);
	void Tex(UCanvas* C, const FString& Path, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);
	void Box(UCanvas* C, float X, float Y, float W, float H, FLinearColor Col);
	// v0.19.4 the small match display (PFHud19.cpp; candidate, off)
	void DrawOpening(UCanvas* C, const FPFMatch& M); static bool Hud19(); void HudScore19(UCanvas* C, const FPFMatch& M, float A, const FString& Clock, const FString& Under); void HudPlate19(UCanvas* C, const FPFMatch& M, int32 Idx, bool bLeft, float A); void HudCross19(UCanvas* C, const FPFMatch& M);
	UTexture2D* GetTex(const FString& Path);
	// v0.11 ISS Deluxe menu kit (PFMenuKit.cpp). Design space: a 1920x1080 grid centred on the screen (any 16:9 size;
	// other aspects are letter/pillar-boxed for the layout, the backdrop fills the screen). All D* calls take design units.
	float MU = 1, OX = 0, OY = 0;
	void BeginLayout(UCanvas* C);
	FVector2D DP(float X, float Y) const { return FVector2D(FMath::RoundToFloat(OX + X * MU), FMath::RoundToFloat(OY + Y * MU)); }
	void TextFont(UCanvas* C, const FPFFont& F, const FString& S, float X, float Y, float ScaleU, FLinearColor Col, EPFAlign Align, float Xk = 1.f);   // Xk (0.19.5): letters narrower than tall
	FString AuditShot;
	static TArray<FString>* UiRec;   // v0.19.5 -pfuiaudit: every text, box and picture of one frame, for Tools' overlap check
	float QScale(const FPFFont& F, float ScaleU) const;
	const FPFFont& FontOf(EPFFont F) const;
	void DText(UCanvas* C, const FString& S, float X, float Y, float Size, FLinearColor Col = FLinearColor::White, EPFAlign Align = EPFAlign::Left, EPFFont F = EPFFont::Pix);
	void DTextV(UCanvas* C, const FString& S, float X, float Y, float H, float Size, FLinearColor Col = FLinearColor::White, EPFAlign Align = EPFAlign::Left, EPFFont F = EPFFont::Pix);   // centred in the band Y..Y+H
	void DTextFit(UCanvas* C, const FString& S, float X, float Y, float H, float MaxW, float Size, FLinearColor Col = FLinearColor::White, EPFAlign Align = EPFAlign::Left, EPFFont F = EPFFont::Pix);
	int32 DTextWrap(UCanvas* C, const FString& S, float X, float Y, float MaxW, float Size, FLinearColor Col = FLinearColor::White, EPFAlign Align = EPFAlign::Left, int32 MaxLines = 6, float LineGap = 1.5f);
	float DMeasure(const FString& S, float Size, EPFFont F = EPFFont::Pix) const;
	float DLineH(float Size, EPFFont F = EPFFont::Pix) const;
	void DBox(UCanvas* C, float X, float Y, float W, float H, FLinearColor Col);
	void DTex(UCanvas* C, const FString& Name, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);
	void DTexFit(UCanvas* C, const FString& Name, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);   // keeps aspect, centred
	void TexUV(UCanvas* C, UTexture2D* T, float X, float Y, float W, float H, float U0, float V0, float U1, float V1, FLinearColor Tint);
	void DNine(UCanvas* C, const FString& Name, float X, float Y, float W, float H, float S = 0.5f, FLinearColor Tint = FLinearColor::White);
	void DPanel(UCanvas* C, const FString& Style, float X, float Y, float W, float H, const FString& Title = FString(), float A = 1.f);   // royal gold cyan silver crimson
	void DSelector(UCanvas* C, float X, float Y, float W, float H, bool bArrow = true);   // pulsing cyan P1 selector + gold pointer
	void DHeader(UCanvas* C, const FString& Title, const FString& Right1 = FString(), const FString& Right2 = FString(), const FString& Badge = FString());
	void DHints(UCanvas* C, const TArray<FString>& Hints);   // "A:SELECT", "B:BACK", "LR:CHANGE", "UD:MOVE", "X:..", "Y:..", "ST:.."
	void DBar(UCanvas* C, float X, float Y, float W, float H, float Frac, FLinearColor Col, bool bTicks = true);
	void DStars(UCanvas* C, int32 N, float X, float Y, float H);
	void DPos(UCanvas* C, int32 Role, float X, float Y, float H);   // GK purple / DF green / MF gold / FW red tag
	void DTicker(UCanvas* C, float Y, const FString& Label, const FString& Line);
	void DrawMenu(UCanvas* C, const FString& Title, TArray<FPFMenuItem>& Items, int32 Sel, float X, float Y, float W, float RowH = 54.f, float Gap = 8.f);
	void DrawBackground(UCanvas* C, float Dim = 0.f);   // v0.11: the menu backdrop (public: the career screens stand on it)
	const FPFNine* Nine(const FString& Name);
	TMap<FString, FPFNine> Nines;
	bool bKitLoaded = false;
	FPFFont FontPix, FontGold;
	// v0.12 COUPE 98 (PFCoupe.cpp): the French 1998 menus. C* calls take design units; text sizes are in em pixels at 1080p.
	FPFFont FontDisp, FontCond;
	void CTx(UCanvas* C, const FString& S, float X, float Y, float Px, FLinearColor Col, EPFAlign Al = EPFAlign::Left, bool bDisp = false, float MaxW = 0.f, float Shadow = 0.f);
	void CTxV(UCanvas* C, const FString& S, float X, float Y, float H, float Px, FLinearColor Col, EPFAlign Al = EPFAlign::Left, bool bDisp = false, float MaxW = 0.f, float Shadow = 0.f);   // capitals centred in Y..Y+H
	float CMeasure(const FString& S, float Px, bool bDisp = false) const;
	int32 CWrap(UCanvas* C, const FString& S, float X, float Y, float W, float Px, FLinearColor Col);
	void CPan(UCanvas* C, const TCHAR* Style, float X, float Y, float W, float H, float A = 1.f);
	void CFlag(UCanvas* C, const FString& Nation, float X, float Y, float W, float H, bool bWave, float A = 1.f);
	void CFlagPx(UCanvas* C, const FString& Nation, float X, float Y, float W, float H, float A = 1.f, bool bGrey = false, float Edge = 3.f);   // v0.18 the album's flags: hard pixels from a small master
	void CTier(UCanvas* C, int32 N, float X, float Y, float H);
	void CBack(UCanvas* C, bool bAlbum = false, bool bSky = true);
	// ---- v0.13 the 1998 kit (GameData/UI/c98, cut from the owner's sheets by Tools/wc98/ui/build_ui98.py)
	FPFFont FontPx, FontPxW;
	void CPx(UCanvas* C, const FString& S, float X, float Y, float Size, EPFAlign Al = EPFAlign::Left, bool bWhite = false, float MaxW = 0.f, float A = 1.f);   // gold (or white) pixel capitals, 17 x Size high, Y = their top
	float CPxW(const FString& S, float Size) const;
	void CWin(UCanvas* C, float X, float Y, float W, float H, const FString& Title = FString(), bool bHero = false, float A = 1.f);
	void CNine(UCanvas* C, const TCHAR* Part, float X, float Y, float W, float H, float A = 1.f, float S = 3.f);
	void CPart(UCanvas* C, const TCHAR* Part, float X, float Y, float S = 3.f, FLinearColor Tint = FLinearColor::White);   // a px part, S units a pixel
	void CIcon(UCanvas* C, const TCHAR* Icon, float X, float Y, float W, float H, float A = 1.f);                          // an ic picture fitted into the box
	void MenuBack27(UCanvas* C, bool bTitle, float Scrim); void MenuAir27(UCanvas* C, bool bTitle); float MenuIn27(int32 i) const;   // v0.27 menu27 (PFMenu27.cpp)
	static void LifeFiles(const FString& Scene, TArray<FString>& Out); void LifeDraw(UCanvas* C, const FString& Scene, float X, float Y, float K); void FilmDraw(UCanvas* C, const TCHAR* Where, float Wash); bool FilmShoot(const FPFMatch& M);   // v0.21.4 (PFLife22.cpp)
	// v0.29 the photo pack (PFPhoto29.cpp)
	static bool Photo29(); static FString PhotoOf29(const FString& Sc); void Glow29(UCanvas* C, const TCHAR* Tex, float X, float Y, float W, float H, FLinearColor Col, bool bAdd); bool PhotoDraw29(UCanvas* C, const FString& Spec, float Scrim, float Way = -1.f);
	bool PhotoTour29(UCanvas* C, bool bTitle, float Scrim); bool Nine29(UCanvas* C, const TCHAR* Part, float X, float Y, float W, float H, float A);
	void CBg(UCanvas* C, const FString& Scene, float Scrim = 0.f);    // a painted scene; "" = the workshop grid, "album" = the album desk
	void CKitPic(UCanvas* C, const FPFKit& K, float X, float Y, float H, float A = 1.f, bool bShirt = false);
	// ---- v0.17 candidate, -pfui2 only (PFUI2.cpp): the owner's second 1998 drop, cut by Tools/ui2/build_ui2.py into GameData/UI/c98/ui2
	static bool UI2();
	FString U2(const TCHAR* Old, const TCHAR* New) const { return UI2() ? FString(New) : FString(Old); }   // a scene, the new one under -pfui2
	UTexture2D* NearestAt(const FString& Path, int32 W, int32 H);     // a picture taken down (or up) to W x H screen pixels, nearest pixel
	bool CKitMock(UCanvas* C, const FString& Nation, const FPFKit& K, float X, float Y, float H, float A = 1.f, int32 Frame = 0);   // the nation's 2D kit (shirt, shorts, socks) in CKitPic's box; false: not this nation's own first kit. Frame 1 plain, 2 lit
	void CKitArt(UCanvas* C, const FString& Nation, const FPFKit& K, float X, float Y, float H, float A = 1.f, int32 Frame = 0);   // the mock-up under -pfui2, else the match's own kit (kitcards), else CKitPic
	// ---- v0.18 kitcards (ship state, -pfnokitcards; PFUI2.cpp): every nation's own unedited kit on the menus is the owner's
	static bool KitCards();
	int32 OwnKit(const FString& Nation, const FPFKit& K) const;   // 0 not the nation's own unedited kit, 1 its first kit, 2 its second
	bool CKitStrip(UCanvas* C, const FString& Nation, const FPFKit& K, float X, float Y, float H, float A = 1.f, int32 Frame = 0);   // the match man (the front) in the nation's own strip, in CKitPic's box; false: not its own kit
	bool CCrest(UCanvas* C, const FString& Nation, float X, float Y, float S, float A = 1.f);
	void CBall2(UCanvas* C, bool bGold, float X, float Y, float S, FLinearColor Tint = FLinearColor::White);
	void CPlate(UCanvas* C, const TCHAR* Plate, float X, float Y, float W, float H, float A = 1.f);   // a ui2 frame plate, 9-sliced at 3 units a pixel
	void CShirtBack(UCanvas* C, const FPFKit& K, const FString& Name, int32 No, float X, float Y, float W);
	bool CTacShirt(UCanvas* C, const FString& Nation, const FPFKit& K, bool bKeeper, int32 No, float Cx, float Bottom, float W);   // v0.21.1 (switch tacshirts22): the owner's shirt from behind, for the tactics board
	void CMeter(UCanvas* C, float X, float Y, float W, float H, float F, uint32 Col);
	void CTag(UCanvas* C, int32 Role, float X, float Y, float H);     // GK DF MF FW
	void CRibbon(UCanvas* C, const FString& S, int32 Tint, float Cx, float Y, float W, float A = 1.f, float Size = 3.f);   // 0 gold 1 red 2 blue 3 grey; 90 units high
	void CRow(UCanvas* C, float X, float Y, float W, float H, bool bSel, float A = 1.f);
	void CList(UCanvas* C, TArray<FPFMenuItem>& Items, int32* S, float X, float Y, float W, float RowH, float Gap, int32 Shown);   // long lists scroll
	void CWeather(UCanvas* C, int32 Wx);
	void CStadiumLine(UCanvas* C, const FPFMatch& M);
	void Hot(float X, float Y, float W, float H, int32* S, int32 Idx, TCHAR Key = 'A') { Hots.Add({ FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H)), S, Idx, Key }); }
	TArray<FPFHot> Hots;
	float TeamTestT = -1.f;   // v0.14 -pfteamtest
	void PutTex(const FString& K, UTexture2D* T) { TexCache.Add(K, T); }   // v0.14: a picture made in code, drawn by name
	bool HasTex(const FString& K) const { return TexCache.Contains(K); }
	FVector2D MouseU = FVector2D(-1, -1); float MouseShow = 0.f; bool bPadLast = false;
	const TArray<FPFVenue>& Venues();
	FString VenueScene(int32 Venue, int32 Light, int32 Wx);           // Light: 0 day 1 evening 2 floodlights
	FString MatchScene(const FPFMatchSetup& S);
	FString PlaceLine(const FPFMatchSetup& S);
	int32 FriendlyVenue = 0, FriendlyWx = 0, KitPickH = 0, KitPickA = 0;   // Kit: 0 automatic, 1 first, 2 second
	// text entry: a keyboard on screen (pad, mouse) that also takes real typing
	bool bTyping = false; FString TypeText, TypeTitle; int32 TypeMax = 24, TypeSel = 0; TFunction<void(const FString&)> TypeDone;
	void AskText(const FString& Title, const FString& Now, int32 Max, TFunction<void(const FString&)> Done);
	void TickTyping(const FPFPadState& Pad); void DrawTyping(UCanvas* C);
	void DropPictures() { TArray<FString> K; TexCache.GetKeys(K); for (const FString& P : K) if (P.Contains(TEXT("/Images/")) || P.Contains(TEXT("/figures/")) || P.Contains(TEXT("/busts/"))) TexCache.Remove(P); }
	void CTickMain(const FPFPadState& Pad);
	TArray<FString> BgUse;                                            // the painted scenes in memory, newest last (the oldest go)
	void CHead(UCanvas* C, const FString& Title, const FString& Sub, const FString& Right = FString(), const FString& Right2 = FString());
	void CHints(UCanvas* C, const TArray<FString>& Hints);
	void CMenu(UCanvas* C, TArray<FPFMenuItem>& Items, int32 S, float X, float Y, float W, float RowH, float Gap);
	void CNationGrid(UCanvas* C, int32 S, int32 HomeIdx, int32 AwayIdx, float X, float Y, float CW, float CH, TFunctionRef<float(int32)> Progress);
	bool CGridMove(int32& S, const FPFPadState& Pad);
	void CTeamCard(UCanvas* C, const FPFClub& N, const FString& Side, float X, float Y, float W, float H, bool bActive, bool bAway, bool bOppTable = false);   // v0.18 bOppTable: the lines as an album team meets them (opp18)
	void BadgeFit(UCanvas* C, const FString& Path, float X, float Y, float W, float H, FLinearColor Tint = FLinearColor::White);   // screen pixels; keeps a flag's shape
	TArray<FPFMenuItem> CItems(EPFScreen S);
	int32 PNStage = 0;                  // Play Now: 0 home nation, 1 away nation, 2 settings
	TFunction<void()> AfterResult;      // where the result screen goes (null: main menu)
	// v0.11 -pfmenushots: every menu screen in turn, one screenshot each (Saved/Screenshots/.../menu_<nn>_<name>.png), then quit
	int32 MenuShot = -1;
	float MenuShotT = 0.f;
	void MenuShotsTick(float Dt);
	bool MenuInput(TArray<FPFMenuItem>& Items, int32& Sel, const FPFPadState& Pad);

	void Go(EPFScreen S);
	void PlaySfx(FName Name, float Volume = 1.f);
	// v0.26 audio26 (PFAudio26.cpp): sounds that begin on the hit, by how hard and where; the dribbler's touches; the packs
	UPROPERTY() TObjectPtr<UAudioComponent> Rain26; void RainLoop26(const FPFMatch* M);   // the rain on the ground, in a wet match
	static bool Audio26(); bool Play26(FName Cue, float Vol = 1.f, float Pan = 0.f); void MatchSfx26(FName Cue, const FPFMatch& M); void Touches26(const FPFMatch& M); float BallPan26(const FPFMatch& M) const; static void WarmNames26(TArray<FName>& Out);
	UPROPERTY() TObjectPtr<class USoundAttenuation> Side26; TMap<FName, double> Last26; TMap<FName, int32> Pick26; int32 TouchMan26 = -1, TouchStep26 = 0; float Hush26 = 1.f, NetDue26 = 0.f;
	void SetMusic(FName Name);   // NAME_None stops it
	UPROPERTY() TMap<FName, TObjectPtr<class USoundBase>> Sounds;
	UPROPERTY() TObjectPtr<class UAudioComponent> Music;
	FName MusicName;
	// v0.10.3 (fable_iss_advice_v3 P1.1, P2.8): the crowd bed follows the match's heat - the loop at three levels with a
	// brighter roar cross-faded in when it is loud - and a chant layer (our own synthesised loops) in the calm spells
	UPROPERTY() TObjectPtr<class UAudioComponent> CrowdHi;
	UPROPERTY() TObjectPtr<class UAudioComponent> Chant;
	float HeatMix = 0.f, CalmT = 0.f, ChantT = 0.f, ChantGap = 12.f;
	EPFPhase PrevMatchPhase = EPFPhase::PreKick;
	class USoundBase* FindSound(FName Name);
	void CrowdMix(float Dt, const FPFMatch& M);
	void StopCrowdLayers();
	void StartFriendly();
	FPFMatchSetup NationMatch(const FPFClub& H, const FPFClub& A, int32 Side);   // v0.13: shared by Play Now and the cup
	void RunCareerTest(int32 Seasons);
	void RunMatchTest(int32 N);
	void RunFeelTest();
	void StartMatch(const FPFMatchSetup& S, TFunction<void(const FPFMatch&)> OnDone);

	EPFScreen Screen = EPFScreen::Title;
	UPROPERTY() TObjectPtr<APFMatchActor> MatchActor;
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> TexCache;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> Keep;
	FPFFont FontScore, FontSquad;
	FString BgPath;
	float Time = 0;
	int32 Sel = 0;
	bool bPause = false, bQuitAsk = false; const TCHAR* PauseWhy = nullptr; const TCHAR* AwayNow();   // v0.21.5: leaving asks once; the match waits by itself when the pad drops out or another window comes to the front
	int32 PauseSel = 0;
	bool bCtl = false; int32 MenuLife = 1; void CDrawControls(UCanvas* C);   // v0.21.2: the page of the controls (options, pause); MENU MOVEMENT
	int32 FriendlyHome = 0, FriendlyAway = 1, FriendlySide = 0, FriendlyStage = 0, FriendlyLen = 1, CameraOpt = 0;
	bool PreKits24() const; bool KitOk24(const FPFMatchSetup& S, int32 Side, bool bSecond) const; void KitSwap24(FPFMatchSetup& S, int32 Side, bool bSecond); void KitToggle24(); void KitTest24(); TMap<FString, int32> KitOwn;   // v0.23.2 kitpick24: your first or second kit on the kick-off screen, remembered for each side you play as
	bool PreTactics() const;   // v0.19.4: the kick-off screen may open the tactics (a side of mine in an ordinary match)
	int32 RateOpt = 0;    // v0.19.4 NUMBERS over the men in a match: 0 all (the owner's wish of v0.11.4), 1 the man on the ball, the pad's man and those within 12 m, 2 none
	int32 SpeedOpt = 1;   // v0.10 GAME SPEED: 0 slow, 1 normal (FPFMatch::NormalSpeed), 2 fast (the v0.9.9 pace)   // v0.9.2: WIDE (owner's pick)
	int32 SizeOpt = 0;   // v0.9.5 PLAYER SIZE; v0.9.6 removed the option (always the v0.9.1 size), kept only so old option files still load
	TFunction<void(const FPFMatch&)> MatchDone;
	FPFMatch* LastMatch = nullptr;
	TWeakObjectPtr<UWorld> WorldRef;
	bool bManageView = false;      // career "manage it": fast dots, real sprites for highlights
	float PreMatchT = 0;
	EPFScreen PreMatchFrom = EPFScreen::Main; int32 PreMatchSel = 0;   // v0.18 (owner: "allow us to back out"): where B on the kick-off screen goes
	float CamToastT = 0.f;      // v0.11.1: seconds left on the camera preset toast
	float ScreenT = 0;          // v0.9.4: seconds on the current screen (the result screen ignores presses for a moment)
	bool bDotsNow = false;      // v0.9.4: the manage view drew dots this frame (no sprite positions for the ratings)
	int32 MusicVol = 7, SfxVol = 8;     // 0..10, saved in Saved/pf_options.txt
	void LoadOptions();
	void SaveOptions();
	void ApplyCamera();
	int32 View28 = 0, ViewWas = 0, Feel28Opt = 0;   // v0.28: a view from somewhere else (1 .. 15, 0 off), the one the camera is set for now, the FEEL row
	static bool Logo31(); bool DrawLogo31(UCanvas* C, const TCHAR* Tex, float X, float Y, float W, float A = 1.f);   // v0.31: the owner's BONJOUR FOOTBALL 98
	int32 Voice31 = 0; FName VoiceNext31 = NAME_None; double VoiceAt31 = 0., VoiceBusy31 = 0.; bool Say31(const TCHAR* Line, int32 N, float Wait, bool bOver); void Voice31Tick(const FPFMatch& M);   // v0.31 (PFVoice31.cpp)
	int32 Help31 = 0, HelpGiven31 = 0; bool bHelp31 = false;   // v0.31: orders given so far (kept): the instructions leave once they are known, H brings them back
	// v0.33 THE TROPHY ROOM (PFTrophy33.cpp)
	int32 RoomShelf = 0; float RoomT = 0.f; static bool Room33(); void RoomGive33(const TCHAR* Id); void RoomMatch33(const FPFMatch& M); void RoomNews33(UCanvas* C); void RoomOpen33(); int32 RoomGot33(); void RoomTick33(const FPFPadState& Pad); void RoomDraw33(UCanvas* C); void RoomPeek33(UCanvas* C, float X, float Y, float W); void RoomTest33(int32 What);
	int32 Board29 = 0; void BoardStep29(int32 D);   // v0.29: which of the mouse game's whole-pitch cameras
	bool bMouse28 = false; void MouseTick28(const FPFPadState& Pad, float Dt, FPFMatch& M); void MouseDraw28(UCanvas* C, const FPFMatch& M);   // FROM ABOVE, WITH THE MOUSE (PFMouse28.cpp)
	void DrawTick34(const FPFPadState& Pad, float Dt, FPFMatch& M); void DrawLines34(UCanvas* C, const FPFMatch& M); void HudRetro34(UCanvas* C, const FPFMatch& M, const FString& Clock, const FString& Plus); void PlateRetro34(UCanvas* C, const FPFMatch& M, int32 Idx, bool bLeft); float Wheel34 = 1.f; bool bWas34 = false;   // v0.34 (PFDraw34.cpp)
	void ViewStep(int32 D); void ViewCheck(); FString ViewName() const;
	int32 ShotsLeft = 0, ShotIndex = 0;
	float ShotGap = 3.f, NextShot = 4.f, QuitAt = -1.f;

private:
public:
	// v0.19 the TACTICS screen (PFTacticsUI.cpp)
	FPFTacEdit Tac; bool bTacNoSave = false;
	static bool TacLoad(const FString& Key, FString& Form, FPFTactics& T, FPFOrders O[11]); void TacSave(const FString& Key, const FString& Form, const FPFTactics& T, const FPFOrders O[11]);
	void TacApply(FPFMatchSetup& S); void TacTick(const FPFPadState& Pad); void TacDraw(UCanvas* C); void TacOpenMatch(); void TacTest(); void TacStyle();
	void TacOpen(const FString& Key, const FString& Title, const FPFTeamSetup& T, TFunction<void(FPFTacEdit&)> OnForm, TFunction<void(FPFTacEdit&)> OnClose);
private:
	void CDrawTitle(UCanvas* C); void CDrawMain(UCanvas* C); void CDrawFriendly(UCanvas* C); void CDrawOptions(UCanvas* C); void CDrawPreMatch(UCanvas* C); void CDrawPause(UCanvas* C);
	void CTickFriendly(const FPFPadState& Pad);
	void DrawMatchHUD(UCanvas* C, const FPFMatch& M);
	void DrawMatchStats(UCanvas* C, const FPFMatch& M, const FString& Title, float A);   // v0.10.3: half-time and full-time table
	void DrawDots(UCanvas* C, const FPFMatch& M);
	void PickBackground(const FString& Collection = TEXT(""));
};
