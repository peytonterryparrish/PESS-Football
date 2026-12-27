// Proper Football - the 3D stadium (v0.9.8, textured v0.10.0): the ground round the 2D pitch modelled in world metres
// (A-frame boards, walls, tiered stands with real seat rows, roofs, tunnel, dugouts, floodlight pylons, a big screen, and
// the streets outside) and drawn through the pitch's own parallel projection as painter-ordered, pixel-art-textured
// triangles, so it lines up exactly with the grass and the players. The owner's 2D pixel fans sit on its seats, row by
// row (front views on the far side and the covered end, back views where the camera sees a stand from behind).
// -pfoldstadium keeps the v0.9.7 painted plate.
#pragma once

#include "CoreMinimal.h"
#include "PFCore.h"
#include "UObject/ObjectPtr.h"

class UCanvas;
class UTexture2D;
class FReferenceCollector;

// what the crowd is doing this frame (FPFMatch's CrowdMood / CrowdTeam / CrowdT), and what the big screen shows
struct FPFCrowdView
{
	int32 Mood = 0, Team = 0;
	float T = 0.f;
	bool bGoal = false;
	float Clock = 0.f;
	FLinearColor Light = FLinearColor::White;
	FString Screen1, Screen2;   // e.g. "CRA 1-0 MHF", "23:41"
	// v0.10.3 (fable_iss_advice_v3 P1.2, P2.16): the crowd never stands still
	float Heat = 0.f;           // 0 calm, 0.5 mid, 1 loud (FPFMatch::CrowdHeat)
	float Time = 0.f;           // real seconds (Clock is match minutes)
	float MoodLen = 2.f;        // how long this Mood lasts from its start (T counts down from it)
	float GoalX = 0.f;          // the end the goal went in at (-1 / +1), 0 none
	FVector2D BallG = FVector2D::ZeroVector;   // the ball on the ground (the stand nearest it gets up when it is loud)
	bool bOld = false;          // -pfoldatmos: the v0.10.2 crowd
	// v0.19: the wave (fans19): where it has got to round the ground, 0..1, -1 none; rain (weather19): umbrellas
	float Wave = -1.f;
	bool bRain = false;
};

class FPFStadium3D
{
public:
	// Pv: the drawing projection (heights already scaled by HeightScale). FanSheetRel: the home club's supporter sheet.
	void Build(const FPFProjection& Pv, const FString& FanSheetRel, const FLinearColor& HomeShirt, const FLinearColor& HomeTrim, const FString& Stage, uint32 Seed);
	// v0.17 candidate (-pffans2): a second sheet whose fans 5 and 8 (the away end's supporters) replace the home sheet's;
	// set before the first Build
	void SetAwaySheet(const FString& Rel) { AwaySheetRel = Rel; }
	// v0.19: the host town (GameData/UI/c98/venues.json id; empty: none) picks which ground and which city round it
	// (PFGrounds19.cpp, PFCity19.cpp; switches grounds19 / city19, off: the one ground and the streets of v0.10), and the
	// weather dresses the materials (switch weather19: snow on roofs, boards and steps, wet concrete). Set before the first Build
	enum EGround : uint8 { GClassic, GBowl, GConcrete, GEnglish, GSeaside, GCityGround };
	void SetPlace(const FString& InVenue, int32 InWeather);
	const FString& PlaceId() const { return Venue; }
	bool IsReady() const { return Sheet != nullptr; }
	bool BuiltFor(const FPFProjection& Pv) const { return Sheet != nullptr && BuiltAz.Equals(Pv.Az, 1e-4); }

	// back to front: the ground outside the grass (before the pitch), the stands (after the pitch, before the players),
	// the near side (after the players: it is nearer the camera than anyone on the pitch)
	void DrawGround(UCanvas* C, const FVector2D& TL, float Zoom) const;
	void DrawStands(UCanvas* C, const FVector2D& TL, float Zoom, float FanScale, const FPFCrowdView& Crowd) const;
	void DrawNear(UCanvas* C, const FVector2D& TL, float Zoom, float FanScale, const FPFCrowdView& Crowd) const;

	// v0.28 (PFView28.h): the same ground built for a view from somewhere else: no town and no stand on the side the camera is on, every piece
	// kept in metres and sorted by how far away it is. ModelH: the way the view looks (the model is turned so that is never south);
	// Eye: where it looks from (Persp), for which faces show
	struct FViewDraw { FVector2D Ax, Ay; float Az = 0.f; FVector2D At, C; float Persp = 0.f; };   // screen pixels a metre; the ground point At is at C
	void BuildView(int32 Key, const FVector2D& ModelH, bool bPersp, const FVector& Eye, const FPFProjection& Pv, const FString& FanSheetRel, const FLinearColor& HomeShirt, const FLinearColor& HomeTrim, const FString& Stage, uint32 Seed);
	int32 ViewKey() const { return Vw.Key; }
	struct FSlice { TObjectPtr<class UTextureRenderTarget2D> Rt[2]; int32 Back = 0, At = 0, W = 0, H = 0, Key = 0; bool bShow = false; FViewDraw D[2]; double Last = 0.; FViewDraw Prev; bool bPrev = false; };   // one pair of pictures for all the views
	bool DrawSliced(UCanvas* C, FSlice& Sl, const FViewDraw& D, float FanScale, const FPFCrowdView& Crowd);   // v0.30: the stands of a camera that stands still, a part a frame
	bool DrawMoving33(UCanvas* C, FSlice& Sl, const FViewDraw& D, float FanScale, const FPFCrowdView& Crowd);   // v0.32: the same for a camera that follows the play
	void DrawView(UCanvas* C, int32 Part, const FViewDraw& D, float FanScale, const FPFCrowdView& Crowd);

	// the lowest ground y (metres) the bottom of the view may show: the back of the near stand
	static constexpr float NearViewLimitY = -47.5f;
	// the pitch material's "is this grass" texture: solid grass, so the turf runs to the boards all round
	UTexture2D* GrassMask() const { return Green; }
	void AddReferencedObjects(FReferenceCollector& Collector);

	// test hooks for stadium captures (with -pfshots): -pfstadtour=S moves the camera round 16 ground points, S real
	// seconds each; -pfstadzooms=a,b,.. runs the whole tour once per zoom (CamZoom values, 0.5 = the whole ground);
	// -pfstadzoom=Z holds one zoom. TourCam returns true while touring (the camera is not clamped to the play area).
	static float TourZoom(float GameZoom, float ScreenH);
	static bool TourCam(FVector2D& Cam, const FPFProjection& Proj);

	// v0.17 (-pffans2, the crowd watches the game): what the last Build did about which way the crowd and the seats face,
	// read back by the round test (PFBallTest.cpp). A stand is seen from behind when its fans face along the view direction.
	struct FCrowdAudit
	{
		bool bFans2 = false, bBaked = false;     // a Fans2 sheet; its own back views (rows 8-15) used as drawn
		int32 BakedDiff = 0;                     // texels of the built back rows that are not the sheet's rows 8-15
		int32 FaceCells = 0, FaceLeft = 0;       // back cells where his face shows in front (bAuditSheet), and those it is still in
		int32 SeatedCells = 0, BelowSeat = 0;    // seated back cells, and those with anything under the seat (knees, feet)
		int32 StandFans[4] = {}, WrongView[4] = {};   // fans per stand (0 far, 1 near, 2 west, 3 east); those not drawn the way the camera sees them
		int32 Seats = 0, SeatWrongSide = 0, SeatHidden = 0, SeatWrongMat = 0;   // backrests on his pitch side, culled, or the wrong face's art
		bool bSeenFromBehind[4] = {};            // per stand, from the view direction
		float FaceErr[4] = {};                   // v0.19: per stand, degrees between the way he is drawn facing and the pitch
		int32 OffSeat = 0, BackFixed = 0;        // v0.19: seated fans whose hips are not over their own seat's pan; back cells cleaned of front art
	};
	const FCrowdAudit& Audit() const { return CrowdAudit; }
	static bool bAuditSheet;                     // the round test sets it: the next BuildSheet also measures every back cell

	// the pixel-art materials (PFStadium3DArt.cpp)
	static constexpr int32 NBoards = 12, NPhoto = 10;
	enum EMat : int32 { MWhite, MTread, MRiser, MAisle, MSeatBack, MSeatPan, MBrick, MWallGreen, MRoof, MFascia, MSteel, MLattice, MLamp, MTunnel,
		MTarmac, MPaving, MRunoff, MPerspex, MGate, MWindow, MBoardBack, MCoping, MSlate, MHouse, MTree, MCar, MScreen, MFlag, MBanner,
		MSeatRear, MPhoto0, MBoard0 = MPhoto0 + NPhoto, MOld = MBoard0 + NBoards,
		// v0.19, painted only with a v0.19 switch on (PFCityArt19.cpp)
		MFacA = MOld, MFacAShop, MFacAShop2, MMansard, MFacB, MFacBShop, MFacD, MFacDDoor, MTileRoof, MZinc, MGravel, MStone, MChurchWin, MRose, MClock, MSpireSlate,
		MWater, MSand, MTurf, MPine, MPlaneTree, MCypress, MHedge, MCobble, MTramSide, MTramFront, MBusSide, MCarSide, MCarFront, MHull, MContainer, MRails, MLitWin, MLitShop,
		MSmokeA, MBird, MTricolore, MWalkers, MRibs, MPanel, MGlass, MTerraceStep, MRailing, MRoofWhite, MBrickPale, MStall, MUmbrella, MCrew0, MCrewLast = MCrew0 + 11, MCraneLat, MPalm,
		MNum };
	static const TCHAR* BoardWord(int32 I);

private:
	friend struct FPFStadKit; friend struct FPFCity19; friend struct FPFGrounds19;
	enum EKind : uint8 { KFace, KFan, KScreen, KSprite, KLive, KGlow };
	// one convex piece (a quad, or a triangle when N == 3) in atlas pixels with texel UVs; or a supporter, the big
	// screen's live face or a standing sprite (Idx into Fans / Screens / Sprites)
	struct FOp { FVector2f P[4]; FVector2f UV[4]; FVector2f Lo, Hi; FLinearColor Col; int32 Idx = -1; uint8 N = 4; uint8 Kind = KFace;
		uint8 Frames = 1; uint8 Fps = 3; float OnAt = -1.f; int32 Wi = -1; };   // v0.19: tiles stacked as frames (water); a window that is lit from this point of the match on (0..1)
	struct FTile { int32 X = 0, Y = 0, W = 1, H = 1; };
	// v0.10.3: G = his seat on the ground (metres), Row = 0 for the front row, Stand = 0 far, 1 near, 2 west end, 3 east end
	struct FFan { FVector2f Hip, Feet; uint8 Fi = 0; uint8 bBack = 0; uint8 Side = 0; uint8 bFlag = 0; uint32 Hash = 0; FVector2f G = FVector2f::ZeroVector; uint8 Row = 0; uint8 Stand = 0;
		uint8 View = 0; uint8 bFlip = 0; uint8 bUp = 0; uint8 bOpen = 0; };   // v0.19: View 0 front, 1 back, 2 turned to screen-left, 3 the same from behind to screen-right (bFlip: mirrored); bUp always on his feet (a terrace); bOpen no roof over him
	FLinearColor ScarfA = FLinearColor::White, ScarfB = FLinearColor::Black;   // v0.10.3: the home club's colours (scarves held up at a goal)
	struct FScreen { FVector2f O, U, V; };          // the face: O + U * (col / cols) + V * (row / rows), atlas pixels
	struct FSprite { FVector2f Feet; int32 Tile = 0; bool bFlip = false; uint32 Hash = 0; };
	// v0.19: something that moves in the town: a small model (its faces in atlas pixels from its own origin) or a little
	// drawing, going along a line for ever. Type: 0 a model from A to B, 1 a walker, 2 smoke from a chimney, 3 a flag on a
	// mast, 4 a flock of birds, 5 a boat bobbing at its mooring, 6 a flare behind a goal (lit at that end's goals), 7 a crane's hook
	struct FLive { uint8 Type = 0; FVector2f A, B; float Len = 1.f, Speed = 1.f, Phase = 0.f; int32 Proto = -1; int32 Tile = -1; FLinearColor Col = FLinearColor::White; uint32 Hash = 0; float Scale = 1.f; bool bPingPong = false; };
	TArray<FLive> Live;
	TArray<TArray<FOp>> Protos;
	// a light's glow over the roofs at night and in the evening: added after the town and before the stands (atlas px)
	struct FGlow { FVector2f At; float R = 60.f; FLinearColor Col; int32 Layer = 0; };
	TArray<FGlow> Glows;
	struct FChunk { FVector2f Lo, Hi; };     // the bounds of every 32 pieces, so a view skips the rest of the ground quickly
	TArray<FChunk> Chunks[3];
	FString Venue; int32 Weather = 0; EGround Ground = GClassic;
	bool bCity = false, bTurned = false; int32 AwaySlots = 2;
	TObjectPtr<UTexture2D> GlowTex = nullptr;
	struct FW4 { FVector3f P[4]; };          // v0.28: a piece's corners in metres (FOp::Wi), kept for a view only
	struct FVw { int32 Key = 0; bool bPersp = false; FVector2D H = FVector2D(0, 1); FVector Eye = FVector::ZeroVector; FViewDraw D; int32 I0 = 0, I1 = MAX_int32; TArray<FVector2f> Prof; } Vw;   // Prof: how far off (x) the stand opposite is at a height (y), metres
	TArray<FW4> WV;
	enum ELayer { LGround, LStands, LNear, LNum, LProto = LNum, LAll };
	TArray<FOp> Ops[LAll];
	TArray<FFan> Fans;
	TArray<FScreen> Screens;
	TArray<FSprite> Sprites;
	TObjectPtr<UTexture2D> Sheet = nullptr;
	TObjectPtr<UTexture2D> Green = nullptr;
	FVector2D BuiltAz = FVector2D::ZeroVector;
	int32 SheetW = 1, SheetH = 1, CellH = 80, FrontRows = 8;
	TArray<FTile> Tiles;                     // the materials' texel rectangles in the sheet (EMat order)
	float AtlasPerSpritePx = 0.4f;
	FString AwaySheetRel;
	bool bRearSeats = false;                 // v0.17 (-pffans2): seats seen from behind show their shell's back (MSeatRear)
	FCrowdAudit CrowdAudit;
	void AuditBackCells(const TArray<FColor>& Px);
	bool AnyNew() const;                     // any v0.19 look that needs the new materials
	void PaintMaterials19(TArray<FColor>& Px, const TFunctionRef<struct FPFPaint(int32, int32, int32)>& Alloc, const FColor& Seat, const FColor& SeatTrim, bool bNight, bool bSunset);
	void DressWeather(TArray<FColor>& Px);   // weather19: snow lies on / rain darkens the material tiles
	void BuildGround19(struct FPFStadKit& K, bool bNearSide);
	void AddFlares(struct FPFStadKit& K);
	void CityGround(struct FPFStadKit& K);   // flat: streets, squares, water
	void CityFar(struct FPFStadKit& K);      // north and east of the ground (before the stands)
	void CityWest(struct FPFStadKit& K);     // after the west end
	void CityNear(struct FPFStadKit& K);     // after the near side
	int32 CityProtos[4] = { -1, -1, -1, -1 };   // the cars and the bus, made by CityFar, driven on the other sides too
	int32 AddProto(struct FPFStadKit& K, const TFunctionRef<void()>& Make);
	void AddLive(int32 InLayer, const FLive& L, float PadL, float PadT, float PadR, float PadB);
	void MakeChunks();

	bool BuildSheet(const FString& FanSheetRel, const FColor& Seat, const FColor& SeatTrim, bool bNight, bool bSunset);
	void PaintMaterials(TArray<FColor>& Px, const FColor& Seat, const FColor& SeatTrim, bool bNight, bool bSunset);
	FLinearColor WeatherLight() const;       // weather19: how the sky dims the stands and the fans
	FPFCrowdView Live19(const FPFCrowdView& In) const;
	void DrawLive(const FLive& L, const FVector2f& T0, float Zoom, float FanScale, const FPFCrowdView& Crowd, float Now, TArray<struct FCanvasUVTri>& Tris) const;
	void DrawGlow(UCanvas* C, const FGlow& G, const FVector2f& T0, float Zoom) const;
	struct FRun32 { int32 I0, I1; class FBatchedElements* Be; const class FTexture* Tx; };   // Tx is fetched on the game thread: a worker is given none
	void DrawLayer(UCanvas* C, int32 Layer, const FVector2D& TL, float Zoom, float FanScale, const FPFCrowdView& Crowd, const FRun32* Run = nullptr) const;
	bool DrawFast32(UCanvas* C, int32 Layer, float FanScale, const FPFCrowdView& Crowd) const;   // v0.32: a view's pieces worked out on many cores
};
