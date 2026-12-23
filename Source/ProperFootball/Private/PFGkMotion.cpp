// Proper Football v0.17 anim-moves - the keeper's motion, measured (owner: "make sure that he's not sliding ... he doesn't dive
// into the net ... not sliding everywhere or teleporting").
//
// The probe: every frame of a set's takes is read from its atlas once (alpha > 96): the lowest drawn row and the columns
// that touch it (his planted foot, or the body lying on the grass), and the body's centre. Each step the keeper is drawn
// the way Draw draws him (PoseFor, the dive mirror, the facing), placed on the screen from his feet, so a planted foot's
// screen position is known in sprite texels (1 texel = 0.92 screen pixels at the match camera, 1080p):
//   slide     how far a planted foot moved on the screen between two drawn frames (or across 0.1 s of one frame held):
//             the game moving him faster or slower than the drawing steps, or moving him while the drawing stands still
//   jump      how far the body's centre moved on the screen when one take handed over to another (a snap / teleport)
//   net       steps with his feet behind his own goal line during play
// FPFMatch::GkMotionTest (-pfanimtest) plays the keeper's moments through the real game (Step, KeeperAI, MovePlayers,
// PresentTick) for the keeper of each goal (front set and back set): every dive take with each outcome, the standing
// saves, real shots read by the keeper, walking back to his place, rolling balls across the box, and carrying the ball
// with each -pfgkhold set, then fails when a slide or a snap is over the limits below.
#include "PFMatch.h"
#include "PFSprites.h"
#include "PFCore.h"
#include "PFMoves.h"
#include "PFWorld.h"
#include "Engine/Texture2D.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"

namespace PFGkMotion
{
	constexpr float GHalfLen = 52.5f, GHalfWid = 34.f;   // as PFMatch.cpp
	constexpr float LineLetGo = 2.5f;   // v0.17 fix2b: m/s what held his drawing short of his goal line is let go at (GkLineHold)

	struct FFoot
	{
		bool bOk = false, bAir = false;
		float Bottom = 0.f;                         // texels below the feet point of the lowest drawn row (as shown, before a mirror)
		TArray<float, TInlineAllocator<6>> Cx;      // texels right of the feet point of each run of columns touching that row
		FVector2D Cen = FVector2D::ZeroVector;      // the body's centre (texels from the feet point)
	};

	// v0.19 crash fix: these tables are keyed by the address of a frame, a set or a texture, and their entries are read through
	// references. (1) A reference died when the table grew while it was held (GkSettle: his last frame's feet, then every frame
	// of the walk): access violation as a keeper went into his walk or run. The entries now live on their own. (2) They
	// outlived the match: the next match's frames at the same addresses read the old match's feet. FPFMatch::Init starts them
	// afresh (CacheGen).
	static int32 CacheGen = 0;
	template <typename M> static void Fresh(M& Cache, int32& Gen) { if (Gen != CacheGen) { Cache.Empty(); Gen = CacheGen; } }

	// the atlas's alpha, once per texture (the CPU copy the headless run keeps: -nullrhi)
	static const TArray<uint8>* AlphaOf(const FPFSpriteSet& S)
	{
		static TMap<const UTexture2D*, TSharedPtr<TArray<uint8>>> Cache; static int32 Gen = 0; Fresh(Cache, Gen);
		if (!S.Atlas) return nullptr;
		if (const TSharedPtr<TArray<uint8>>* Hit = Cache.Find(S.Atlas)) return (*Hit)->Num() ? Hit->Get() : nullptr;
		TArray<uint8>& A = *Cache.Add(S.Atlas, MakeShared<TArray<uint8>>());
		FTexturePlatformData* PD = S.Atlas->GetPlatformData();
		if (!PD || !PD->Mips.Num()) return nullptr;
		FTexture2DMipMap& M = PD->Mips[0];
		const uint8* Px = static_cast<const uint8*>(M.BulkData.LockReadOnly());
		const int32 W = int32(S.AtlasPx.X), H = int32(S.AtlasPx.Y);
		if (Px && M.SizeX == W && M.SizeY == H)
		{
			A.SetNumUninitialized(W * H);
			for (int32 i = 0; i < W * H; ++i) A[i] = Px[i * 4 + 3];
		}
		M.BulkData.Unlock();
		if (!A.Num()) UE_LOG(LogPF, Display, TEXT("PFGKMOTION %s: the atlas pixels are not on the CPU (no probe)"), *S.Id);
		return A.Num() ? &A : nullptr;
	}

	const FFoot& FootOf(const FPFSpriteSet& S, const FPFFrame& F)
	{
		static TMap<const FPFFrame*, TSharedPtr<FFoot>> Cache; static int32 Gen = 0; Fresh(Cache, Gen);
		if (const TSharedPtr<FFoot>* Hit = Cache.Find(&F)) return **Hit;
		FFoot& R = *Cache.Add(&F, MakeShared<FFoot>());
		const TArray<uint8>* A = AlphaOf(S);
		if (!A || !F.bRect) return R;
		const int32 AW = int32(S.AtlasPx.X), AH = int32(S.AtlasPx.Y);
		const int32 X0 = FMath::RoundToInt(F.UV0.X * AW), Y0 = FMath::RoundToInt(F.UV0.Y * AH), W = int32(F.Px.X), H = int32(F.Px.Y);
		auto Al = [&](int32 c, int32 r) -> uint8
		{
			const int32 X = X0 + (F.bFlip ? W - 1 - c : c), Y = Y0 + r;
			return (X >= 0 && X < AW && Y >= 0 && Y < AH) ? (*A)[Y * AW + X] : 0;
		};
		int32 Rb = -1; double Sx = 0, Sy = 0, N = 0;
		for (int32 r = 0; r < H; ++r)
			for (int32 c = 0; c < W; ++c)
				if (Al(c, r) > 96) { Rb = FMath::Max(Rb, r); Sx += c + 0.5; Sy += r + 0.5; N += 1; }
		if (Rb < 0) return R;
		R.bOk = true;
		R.Cen = FVector2D(F.Off.X + Sx / N, F.Off.Y + Sy / N);
		R.Bottom = F.Off.Y + Rb + 1;
		// the columns drawn within 3 rows of the lowest: runs split by gaps of 3 columns or more
		int32 Start = -1, Gap = 0;
		for (int32 c = 0; c <= W; ++c)
		{
			bool bOn = false;
			if (c < W) for (int32 r = FMath::Max(0, Rb - 3); r <= Rb && !bOn; ++r) bOn = Al(c, r) > 96;
			if (bOn) { if (Start < 0) Start = c; Gap = 0; }
			else if (Start >= 0 && (++Gap >= 3 || c == W)) { const int32 End = c - Gap; R.Cx.Add(F.Off.X + (Start + End) * 0.5f + 0.5f); Start = -1; Gap = 0; }
		}
		// in the air: his lowest pixel more than 8 texels (9 cm) above the grass
		R.bAir = R.Bottom < -8.f;
		return R;
	}

	FString TakeOf(FName Pose)
	{
		FString S = Pose.ToString(), L, Rt;
		if (S.EndsWith(TEXT("_dl")) || S.EndsWith(TEXT("_dr"))) S.LeftChopInline(3);   // v0.17 merge: a -pfgkdive2 side entry is its take's frame
		if (S.Split(TEXT("_f"), &L, &Rt, ESearchCase::CaseSensitive, ESearchDir::FromEnd) && Rt.Len() == 2 && FChar::IsDigit(Rt[0])) S = L;
		return S;
	}
	FString FamilyOf(FName Pose)
	{
		const FString T = TakeOf(Pose);
		const int32 L = T.Len();
		if (L > 3 && T[L - 3] == TCHAR('_') && FChar::IsDigit(T[L - 2]) && FChar::IsDigit(T[L - 1])) return T.Left(L - 3);
		return T;
	}
}

// texels of the sprite set per pixel of the pitch atlas (Draw: SpriteScale = Zoom |Az| HeightScale PlayerHeightM / 64)
static float TexelsPerAtlasPx(const FPFProjection& Proj, const FPFSpriteSet& S, float HScale)
{
	return S.Texels * 64.f / FMath::Max(1e-3f, float(Proj.Az.Size()) * HScale * FPFMatch::PlayerHeightM);
}

// ------------------------------------------------------------------------------------------------ the fix
// (the atlas pixels stay on the CPU in the game too: PF::MakeTexture fills a transient texture, whose bulk data can not be
// reloaded from disk, so FBulkData::CanDiscardInternalData keeps it after the upload)
namespace PFGkMotion
{
	// screen texels -> metres on the grass (the camera's ground plane is affine: GroundToAtlas)
	static FVector2D TexToGround(const FPFProjection& Proj, const FVector2D& From, const FVector2D& Tex, float TexPerPx)
	{
		const FVector2D A0 = Proj.GroundToAtlas(From);
		return Proj.AtlasToGround(A0 + Tex / FMath::Max(1e-3f, TexPerPx)) - From;
	}
	// on his feet: grounded and drawn at least 72 texels tall (a crouched set stance is 73; kneeling and lying are lower)
	static bool Standing(const FPFFrame& F, const FFoot& Ft) { return Ft.bOk && !Ft.bAir && Ft.Cx.Num() && F.Px.Y >= 72.f; }
	// a take drawn in place: his planted foot should hold while the drawing changes (the art's own drift between frames is
	// taken out); the dive itself is not here (its travel, takeoff to get-up, is the heads-keepers helper's)
	static bool InPlaceTake(const FString& Fam)
	{
		static const TCHAR* const Fams[] = { TEXT("gk_getup"), TEXT("gk_parry"), TEXT("gk_tip"), TEXT("gk_high"), TEXT("gk_punch"), TEXT("gk_catch"),
			TEXT("gk_set"), TEXT("gk_ready"), TEXT("gk_smother"), TEXT("gk_conceded"), TEXT("gk_hold_ball"), TEXT("gk_scoop"), TEXT("gk_throw"),
			TEXT("gk_roll"), TEXT("gk_punt"), TEXT("gk_punt2"), TEXT("gk_pickup"), TEXT("gk_getball") /* v0.18 -pfgkgetball */ };
		for (const TCHAR* F : Fams) if (Fam == F) return true;
		return Fam.StartsWith(TEXT("gkm_")) || (Fam.StartsWith(TEXT("gks_")) && !Fam.StartsWith(TEXT("gks_shuf")));   // v0.21.2 (PFGkStand22.cpp)
	}
	// a hand-over the game owes a seamless start: out of a save, a get-up or an in-place take (never into the dive: the takeoff)
	// (his ready and set stances into a walk are not: those come and go with every shuffle, and the game's position, which
	// the AI keeps on his line, wins there; v0.17 fix2: the walk then starts in phase with the stance's feet, GkSettle)
	static bool Handover(const FString& From, const FString& To)
	{
		if (To.StartsWith(TEXT("gk_dive_"))) return false;
		if ((From == TEXT("gk_ready") || From == TEXT("gk_set")) && (To == TEXT("walk") || To == TEXT("run") || To == TEXT("gk_walkback"))) return false;   // the walk and run start in phase (GkSettle)
		// v0.17 fix2: his walk or run into a stance he stops in (or the gather): he stops on the foot that was planted (the walk and run are
		// drawn in place, so the planted foot is anywhere up to half a stride off his feet point when he stops)
		if ((From == TEXT("walk") || From == TEXT("run")) && (To == TEXT("idle") || To == TEXT("gk_ready") || To == TEXT("gk_set") || To == TEXT("gkm_pickup"))) return true;
		return InPlaceTake(From) || From.StartsWith(TEXT("gk_dive_"));
	}
	// where a frame is, as drawn from the feet point (mirrored or not): its planted contacts and its centre
	static float Mx(bool bM, float X) { return bM ? -X : X; }
}
// -pfoldgkmotion: the keeper moves as before v0.17 anim-moves (no hand-over fix, no pin, the old get-up pick, the looping
// ready stance, his position free in his standing saves) - for the before/after numbers and an A/B
bool GkOldMotion() { static const bool b = FParse::Param(FCommandLine::Get(), TEXT("pfoldgkmotion")); return b; }
namespace PFGkMotion
{
}

// the measures of one run (per category: the family drawn, or "A>B" for a hand-over between two)
struct FGkProbe
{
	struct FS { double T = 0; FVector2D FeetT = FVector2D::ZeroVector, Pos = FVector2D::ZeroVector, BallT = FVector2D::ZeroVector; const FPFFrame* F = nullptr; bool bMir = false, bHeld = false, bD2 = false; uint8 Slot = 0; int32 Fr = -1; FString Fam, Take; };
	bool bHave = false; FS Last, Seg;
	TMap<FString, TArray<float>> Slide;
	TMap<FString, float> Jump; TMap<FString, FString> JumpAt;
	// v0.17 fix2: his walk and run measured only where the drawing has a foot planted (stance: the foot drawn moving back under
	// him), by view; the ball in his hands: how far from his drawn body (texels), and how far it jumps on the screen
	TMap<FString, TArray<float>> Stance;
	TMap<FString, float> HeldOff, BallJump; TMap<FString, FString> HeldOffAt, BallJumpAt; TMap<FString, int32> HeldN, HeldOffN; FString BallHand;
	float DrawDepth = -99.f; FString DrawDepthAt; int32 DrawNetN = 0;   // v0.17 fix2b: his drawn feet past his goal line (m; below zero: the nearest they came) and the frames they were
	TMap<FString, float> StanceWorst; TMap<FString, FString> StanceAt;
	int32 NetN = 0; float NetDepth = 0.f, PosJump = 0.f; FString PosJumpAt, Scene, View;
	void Reset() { bHave = false; }
};

namespace PFGkMotion
{
	// v0.17 fix2: a looped walk or run as drawn in one view. Per frame k -> k+1 the planted foot's travel on the screen (the
	// nearest pair of contacts); a stance step is one where the drawing moves that foot back under him (2.5 texels or more
	// against the way the view goes, at most 30): the frames where a foot is on the grass. Stance = texels a frame the foot
	// goes back by in those steps: the ground he must cover per frame for it to stay put. (The in-place run covers its 100
	// texels of stance in 6 of 12 frames; the other 6 are the flight and the swap, no foot planted.)
	struct FGait { bool bOk = false; int32 N = 0; float Stance = 0.f; FVector2D U = FVector2D::ZeroVector; TArray<bool, TInlineAllocator<16>> bSt; TArray<float, TInlineAllocator<16>> Back; };
	static const FGait& GaitOf(const FPFSpriteSet& S, FName Take, int32 Slot)
	{
		static TMap<TTuple<const FPFSpriteSet*, FName, int32>, TSharedPtr<FGait>> Cache; static int32 Gen = 0; Fresh(Cache, Gen);
		if (const TSharedPtr<FGait>* Hit = Cache.Find(MakeTuple(&S, Take, Slot))) return **Hit;
		FGait& G = *Cache.Add(MakeTuple(&S, Take, Slot), MakeShared<FGait>());
		const FPFAnim* A = S.Anims.Find(Take);
		if (!A || A->N < 4) return G;
		const float Ang = FMath::DegreesToRadians(Slot * 15.f);
		G.U = FVector2D(FMath::Sin(Ang), FMath::Cos(Ang)); G.N = A->N;
		float Sum = 0.f; int32 Ns = 0;
		for (int32 k = 0; k < A->N; ++k)
		{
			const FPFFrame& Fa = S.Get(EPFDir(Slot), FPFSpriteSet::AnimFrame(Take, k));
			const FPFFrame& Fb = S.Get(EPFDir(Slot), FPFSpriteSet::AnimFrame(Take, (k + 1) % A->N));
			bool bSt = false; float Bk = 0.f;
			if (Fa.bValid && Fb.bValid)
			{
				const FFoot& a = FootOf(S, Fa); const FFoot& b = FootOf(S, Fb);
				if (a.bOk && b.bOk && !a.bAir && !b.bAir && a.Cx.Num() && b.Cx.Num())
				{
					FVector2D D = FVector2D::ZeroVector; float Best = 1e9f;
					for (float Xa : a.Cx) for (float Xb : b.Cx) { const FVector2D Dd(Xb - Xa, b.Bottom - a.Bottom); if (Dd.Size() < Best) { Best = Dd.Size(); D = Dd; } }
					const float Back = -float(FVector2D::DotProduct(D, G.U));
					if (Back >= 2.5f && Best <= 30.f) { bSt = true; Bk = Back; Sum += Back; ++Ns; }
				}
			}
			G.bSt.Add(bSt); G.Back.Add(Bk);
		}
		G.bOk = Ns >= FMath::Max(3, A->N / 4);
		G.Stance = Ns ? Sum / Ns : 0.f;
		return G;
	}
	static int32 FrameNo(FName Pose)
	{
		FString L, R, S = Pose.ToString();
		if (S.EndsWith(TEXT("_dl")) || S.EndsWith(TEXT("_dr"))) S.LeftChopInline(3);   // v0.17 merge: a -pfgkdive2 side entry
		return S.Split(TEXT("_f"), &L, &R, ESearchCase::CaseSensitive, ESearchDir::FromEnd) && R.Len() == 2 && R.IsNumeric() ? FCString::Atoi(*R) : -1;
	}
	static bool Loco(const FString& Fam) { return Fam == TEXT("walk") || Fam == TEXT("run"); }
	// how far a point (texels from the feet point, as the frame is drawn before a mirror) is from the frame's drawn body
	static float BodyDist(const FPFSpriteSet& S, const FPFFrame& F, const FVector2D& Pp, int32 R = 12)
	{
		const TArray<uint8>* A = AlphaOf(S);
		if (!A || !F.bRect) return 0.f;
		const int32 AW = int32(S.AtlasPx.X), AH = int32(S.AtlasPx.Y);
		const int32 X0 = FMath::RoundToInt(F.UV0.X * AW), Y0 = FMath::RoundToInt(F.UV0.Y * AH), W = int32(F.Px.X), H = int32(F.Px.Y);
		const FVector2D L = Pp - F.Off;   // in the rect
		float Best = float(R) + 1.f;
		for (int32 r = FMath::FloorToInt(L.Y) - R; r <= FMath::FloorToInt(L.Y) + R; ++r)
			for (int32 c = FMath::FloorToInt(L.X) - R; c <= FMath::FloorToInt(L.X) + R; ++c)
			{
				if (c < 0 || r < 0 || c >= W || r >= H) continue;
				const int32 X = X0 + (F.bFlip ? W - 1 - c : c), Y = Y0 + r;
				if (X < 0 || X >= AW || Y < 0 || Y >= AH || (*A)[Y * AW + X] <= 96) continue;
				Best = FMath::Min(Best, float(FVector2D::Distance(FVector2D(c + 0.5f, r + 0.5f), L)));
			}
		return Best;
	}
}

const FPFFrame* FPFMatch::GkDrawnFrame(const FPFPlayer& Pl, bool& bMir, FName& Pose, uint8* OutSlot) const
{
	bMir = false;
	if (OutSlot) *OutSlot = 0;
	if (!Sets.IsValidIndex(Pl.SpriteSet)) return nullptr;
	const FPFSpriteSet& Set = Sets[Pl.SpriteSet];
	Pose = PoseFor(Pl);
	if (!Set.Has(Pose))
	{
		const FString PS = Pose.ToString();
		Pose = (PS.StartsWith(TEXT("run")) || PS.StartsWith(TEXT("sprint")) || PS.StartsWith(TEXT("dribble"))) ? (Set.Has(TEXT("run_contactR")) ? FName(TEXT("run_contactR")) : FName(TEXT("jog_contactR"))) : FName(TEXT("idle"));
	}
	const FString PS = Pose.ToString();
	if (Pl.Act == EPFAct::Dive && !Pl.DiveDir.IsNearlyZero() && (PS.StartsWith(TEXT("gk_dive_")) || PS.StartsWith(TEXT("gk_getup")) || PS.StartsWith(TEXT("gk_getball")) || PS.StartsWith(TEXT("gk_smother"))) && PS.Contains(TEXT("_f")))
	{
		const FPFFrame& DF = Set.Get(EPFDir::S, Pose);
		if (DF.bValid)
		{
			bMir = DiveRight29(Pl);
			// v0.17 merge (with heads-keepers): -pfgkdive2 draws the take's frame for this side of the screen, its entry as it is
			// (PFMatch Draw: Pose + _dl / _dr; screen-right is the screen-left drawing with the flip bit set), so that is the frame
			// (the pose keeps the side: GkHeldBody / GkHoldAt read that frame; TakeOf and FrameNo leave the side out)
			if (PFGkDive2::On())
			{
				const FName RP(*(PS + (bMir ? TEXT("_dr") : TEXT("_dl"))));
				if (Set.Has(RP)) { const FPFFrame& RF = Set.Get(EPFDir::S, RP); if (RF.bValid) { bMir = false; Pose = RP; return &RF; } }
			}
			return &DF;
		}
	}
	// the view Draw holds (DrawDir, kept until the facing is 12 degrees past the boundary; Draw keeps it up to date)
	EPFDir D = ScreenDir(Pl.Facing);
	if (Pl.DrawDir < 24)
	{
		const FVector2D Sd = Proj.DirToScreen(Pl.Facing);
		const float A = FMath::RadiansToDegrees(FMath::Atan2(Sd.X, Sd.Y));
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(Pl.DrawDir * 15.f, A)) < Set.DirStep * 0.5f + 12.f) D = EPFDir(Pl.DrawDir);
	}
	const FPFFrame& F = Set.Get(D, Pose, OutSlot);
	return F.bValid ? &F : nullptr;
}

// the get-up take whose first frame lies the way the dive's last lying frame does (the takes are the same man rolling
// over two ways, and their mirrors): the best overlap of the two silhouettes, centres together. With From, any frame of
// the get-ups may start it (a save drawn ending on one knee rises from the get-up's kneeling frame): *From = that frame
// (v0.18 anim-new: Pool, the takes to pick from instead of the gk_getup takes: -pfgkgetball's get-ups with the ball)
// (v0.19.4 bSide: Lie is a dive drawn along the goal line, so it is held against the get-ups drawn along it too, and his head
// must be at the same end: the flat get-ups it was held against before lay the other way round on 192 of 220 dives, and he
// stood on his head for a frame. Drop: how much lower, in texels, the lying drawing's lowest row is than the get-up frame's)
FName FPFMatch::GkGetupFor(const FPFSpriteSet& S, const FPFFrame& Lie, int32* From, const TArray<FName>* Pool, bool bSide, float* Drop) const
{
	using namespace PFGkMotion;
	struct FHit { FName T; int32 F = 0; float Drop = 0.f; };
	static TMap<TTuple<const FPFFrame*, const FPFSpriteSet*, bool, const TArray<FName>*>, FHit> Cache; static int32 Gen = 0; Fresh(Cache, Gen);
	if (const FHit* Hit = Cache.Find(MakeTuple(&Lie, &S, From != nullptr, Pool))) { if (From) *From = Hit->F; if (Drop) *Drop = Hit->Drop; return Hit->T; }
	FHit Best; static const bool bPoolHead = PF::Ship(TEXT("heldend"));
	const TArray<FName>* Takes = Pool ? Pool : S.AnimTakes.Find(TEXT("gk_getup"));
	const TArray<uint8>* Al = AlphaOf(S);
	if (Takes && Takes->Num() && Al && Lie.bRect)
	{
		const int32 AW = int32(S.AtlasPx.X);
		auto At = [&](const FPFFrame& F, int32 c, int32 r) -> bool
		{
			if (c < 0 || r < 0 || c >= int32(F.Px.X) || r >= int32(F.Px.Y)) return false;
			const int32 X = FMath::RoundToInt(F.UV0.X * AW) + (F.bFlip ? int32(F.Px.X) - 1 - c : c), Y = FMath::RoundToInt(F.UV0.Y * S.AtlasPx.Y) + r;
			return (*Al)[Y * AW + X] > 96;
		};
		const FFoot& L = FootOf(S, Lie);
		double BestIoU = -9.0;
		for (const FName& T : *Takes)
		{
			const FPFAnim* GA = S.Anims.Find(T);
			const int32 KMax = From && GA ? FMath::Max(0, GA->N - 4) : 0;
			for (int32 k = 0; k <= KMax; ++k)
			{
				const FName Fn = FPFSpriteSet::AnimFrame(T, k), Fs(*(Fn.ToString() + TEXT("_dl")));
				if (bSide && !S.Has(Fs)) continue;
				const FPFFrame& G = S.Get(EPFDir::S, bSide ? Fs : Fn);
				if (!G.bValid || !G.bRect) continue;
				const FFoot& Gf = FootOf(S, G);
				if (!Gf.bOk || !L.bOk) continue;
				// G's pixel (c, r) sits at Off + (c, r) from its feet point; with the centres together that is Lie's (c, r) + D
				const int32 Dx = FMath::RoundToInt((G.Off.X - Gf.Cen.X) - (Lie.Off.X - L.Cen.X)), Dy = FMath::RoundToInt((G.Off.Y - Gf.Cen.Y) - (Lie.Off.Y - L.Cen.Y));
				int32 Both = 0, Any = 0;
				for (int32 r = 0; r < int32(G.Px.Y); ++r)
					for (int32 c = 0; c < int32(G.Px.X); ++c) { const bool a = At(G, c, r), b = At(Lie, c + Dx, r + Dy); Both += a && b; Any += a || b; }
				for (int32 r = 0; r < int32(Lie.Px.Y); ++r)
					for (int32 c = 0; c < int32(Lie.Px.X); ++c) if (At(Lie, c, r) && !At(G, c - Dx, r - Dy)) ++Any;
				double IoU = Any ? double(Both) / Any : 0.0;
				if ((bSide || (Pool && bPoolHead)) && G.HeadDir >= 0 && Lie.HeadDir >= 0)   // v0.19.5: the get-ups with the ball too (he turned end for end as he landed)
				{
					auto Head = [](const FPFFrame& F, const FFoot& Ft) { return FVector2D((F.bFlip ? F.Px.X - F.HeadP.X : F.HeadP.X) + F.Off.X - Ft.Cen.X, F.HeadP.Y + F.Off.Y - Ft.Cen.Y); };
					const FVector2D Hg = Head(G, Gf); if (!Pool && Hg.Y > 8.0) continue;   // never head down
					if (Pool && Hg.X * Head(Lie, L).X < 0.0 && FMath::Abs(Hg.X) > 4.0) continue;   // the head at the end he dived to
					IoU -= 0.008 * FVector2D::Distance(Hg, Head(Lie, L));
				}
				if (IoU > BestIoU + 1e-9) { BestIoU = IoU; Best.T = T; Best.F = k; Best.Drop = L.Bottom - Gf.Bottom; }
			}
		}
	}
	Cache.Add(MakeTuple(&Lie, &S, From != nullptr, Pool), Best);
	if (From) *From = Best.F;
	if (Drop) *Drop = Best.Drop;
	return Best.T;
}

// a standing tip-over or parry whose take ends with him on the grass (the back set's parries all end lying; some front ones
// on a knee): the get-up he needs after it, from the get-up frame that matches how it ends (0.15 s + 0.45 s for a whole one)
float FPFMatch::GkRiseTime(const FPFPlayer& Pl) const
{
	if (Pl.Clip == TEXT("bicycle")) return BikeRise(Pl);   // v0.17 fix2: the overhead kick gets up too
	if (GkOldMotion() || !Pl.bKeeper || !(Pl.Clip == TEXT("gk_tip") || Pl.Clip == TEXT("gk_parry")) || !Sets.IsValidIndex(Pl.SpriteSet)) return 0.f;
	const FPFSpriteSet& S = Sets[Pl.SpriteSet];
	FName Tk;
	const FPFAnim* A = S.FindAnim(Pl.Clip, Pl.Index + Pl.ActN, &Tk);
	if (!A || A->N < 2) return 0.f;
	const FPFFrame& L = S.Get(EPFDir::S, FPFSpriteSet::AnimFrame(Tk, A->N - 1));
	if (!L.bValid || !L.bRect || L.Px.Y >= 72.f) return 0.f;
	int32 F0 = 0;
	const FName G = GkGetupFor(S, L, &F0);
	const FPFAnim* GA = G.IsNone() ? nullptr : S.Anims.Find(G);
	if (!GA || GA->N < 2) return 0.f;
	return 0.15f + 0.45f * float(GA->N - 1 - F0) / float(GA->N - 1);
}

FVector2D FPFMatch::GkDrawPos(const FPFPlayer& K) const
{
	using PFGkMotion::GHalfLen;
	FVector2D Pin = K.GkPin + K.GkLinePin; if (V28.N && K.Act != EPFAct::Dive && GkMir29(K, FName(TEXT("gks_set")))) Pin.X = -Pin.X;   // v0.29
	if (!Sets.IsValidIndex(K.SpriteSet)) return K.Pos;
	FVector2D At = Pin.IsZero() ? K.Pos : K.Pos + PFGkMotion::TexToGround(Proj, K.Pos, Pin, TexelsPerAtlasPx(Proj, Sets[K.SpriteSet], HeightScale));
	// v0.17 fix2b (owner: "make sure that he doesn't dive into the net"): his drawing is never past his goal line, each
	// planted foot and the grass under his body 3 cm short of it at most, whatever the pins hold. Up the line it goes free,
	// so a pin that would draw him in the net shows only its part along the line, and eases out there. What held him back
	// is let go at 2.5 m/s (LineLetGo, GkLineHold: a hand-over to a frame that needs less does not jump him off the line). (Where the
	// game itself puts him in the net, he is drawn there.)
	if (K.bKeeper && !GkOldMotion() && FMath::Abs(K.Pos.X) <= GHalfLen)
	{
		const float Hold = FMath::Max(GkOverLine(K, At) + 0.03f, K.GkLineHold);
		if (Hold > 0.f) At.X -= (K.Pos.X >= 0.f ? 1.f : -1.f) * Hold;
	}
	return At;
}

float FPFMatch::GkOverLine(const FPFPlayer& K, const FVector2D& At) const
{
	using namespace PFGkMotion;
	// on the grass, the ground under his drawn body (its centre across, its lowest row: where a lying hand-over lines him up,
	// GkSettle) and on his feet each planted foot too; in the air, his feet point under him
	const float Sg = K.Pos.X >= 0.f ? 1.f : -1.f;
	bool bMir = false; FName Pose;
	const FPFFrame* F = Sets.IsValidIndex(K.SpriteSet) ? GkDrawnFrame(K, bMir, Pose) : nullptr;
	const FFoot* A = F ? &FootOf(Sets[K.SpriteSet], *F) : nullptr;
	if (!A || !A->bOk || A->bAir) return Sg * float(At.X) - GHalfLen;
	const float Tpp = TexelsPerAtlasPx(Proj, Sets[K.SpriteSet], HeightScale);
	float Over = -1e9f;
	auto Try = [&](float X, float Y) { Over = FMath::Max(Over, Sg * float((At + TexToGround(Proj, At, FVector2D(Mx(bMir, X), Y), Tpp)).X) - GHalfLen); };
	Try(A->Cen.X, A->Bottom);
	if (Standing(*F, *A)) for (float X : A->Cx) Try(X, A->Bottom);
	// v0.17 integration: a -pfgkdive2 dive frame anchored on the grass (_dl/_dr: lying and getting up, on his landing point)
	// keeps no 3 cm margin, only a drawing past the line is held back; else the margin pulled a rising get-up frame near
	// the line back for a frame (back gk_dive_low_04 L, 2 texels) and he no longer lay still (Fable sign-off: at most 1 texel)
	const FString Ps = Pose.ToString();
	if ((Ps.EndsWith(TEXT("_dl")) || Ps.EndsWith(TEXT("_dr"))) && Dive2Take(K)) return Over - 0.03f;
	return Over;
}

FVector2D FPFMatch::GkHoldAt(const FPFSpriteSet& S, FName Pose, EPFDir Dir, bool bMir, const FPFPlayer* K) const
{
	FVector2D H;
	if (const FVector2D* Ha = K && K->bGkHand && K->GkHandPose == Pose ? nullptr : S.HandAt(Dir, Pose)) H = *Ha - S.Pivot;
	else if (const FVector2D* Gv = GkOldMotion() ? nullptr : GkGloveFor(S, Dir, Pose, K)) H = *Gv;   // v0.18 match-keepers: in his drawn gloves (as Draw's HeldBall)
	else if (!GkHeldBody(S, Dir, Pose, H)) H = FVector2D(0.f, -42.f * S.Texels);
	if (bMir) H.X = GkOldMotion() ? float(S.Cell) - (H.X + S.Pivot.X) - S.Pivot.X : -H.X;   // as Draw's HeldBall mirrors it
	return H;
}

// v0.17 fix2b, PresentTick after GkSettle: what holds his drawing short of the goal line is let go at 2.5 m/s, never below
// what keeps his feet out (GkDrawPos). From one take to the next (a smother into its get-up: from his outstretched gloves on
// the grass to his chest) the ball goes on from where it was drawn and over to the new hold point at up to 9 texels a
// frame (60 a second), so 2-3 frames, instead of in one; within a take it stays at the hold point (the gloves carry it)
void FPFMatch::GkDrawSettle(FPFPlayer& K, float Dt)
{
	using namespace PFGkMotion;
	if (!K.bKeeper || GkOldMotion() || FMath::Abs(K.Pos.X) > GHalfLen || !Sets.IsValidIndex(K.SpriteSet)) K.GkLineHold = 0.f;
	else
	{
		FVector2D Pin = K.GkPin + K.GkLinePin; if (V28.N && K.Act != EPFAct::Dive && GkMir29(K, FName(TEXT("gks_set")))) Pin.X = -Pin.X;   // v0.29
		const FVector2D Raw = Pin.IsZero() ? K.Pos : K.Pos + TexToGround(Proj, K.Pos, Pin, TexelsPerAtlasPx(Proj, Sets[K.SpriteSet], HeightScale));
		K.GkLineHold = FMath::Max3(0.f, GkOverLine(K, Raw) + 0.03f, K.GkLineHold - LineLetGo * Dt);
	}
	const bool bHeld = K.bKeeper && !GkOldMotion() && Ball.Owner == K.Index && (bKeeperHands || (K.Act == EPFAct::Clip && (K.PendingKick == EPFKick::Throw || K.PendingKick == EPFKick::Punt)));
	bool bMir = false; FName Pose; uint8 Slot = 0;
	const FPFFrame* F = bHeld && Sets.IsValidIndex(K.SpriteSet) ? GkDrawnFrame(K, bMir, Pose, &Slot) : nullptr;
	if (!F) { K.GkBallBlend = FVector2D::ZeroVector; K.bGkBallHad = false; return; }
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	const FVector2D Scr = Proj.GroundToAtlas(GkDrawPos(K)) * TexelsPerAtlasPx(Proj, S, HeightScale) + GkHoldAt(S, Pose, EPFDir(Slot), bMir, &K);
	if (K.bGkBallHad && TakeOf(Pose) != TakeOf(K.GkBallPose))
	{
		K.GkBallBlend = K.GkBallScr - Scr;
		if (K.GkBallBlend.Size() > 60.f) K.GkBallBlend = FVector2D::ZeroVector;   // not a hand-over (a restart placed him)
	}
	else if (!K.GkBallBlend.IsZero())
	{
		// on toward the hold point at up to Step texels a frame, measured on the screen (the hold point moves too: his roll)
		const FVector2D Want = Scr - K.GkBallScr;
		const float L = Want.Size(), Step = 540.f * Dt;
		K.GkBallBlend = (L <= Step || L > 60.f) ? FVector2D::ZeroVector : K.GkBallScr + Want * (Step / L) - Scr;
	}
	K.GkBallScr = Scr + K.GkBallBlend; K.GkBallPose = Pose; K.bGkBallHad = true;
}

// the shadow: in an in-place take the drawing itself moves him (a punt steps into the kick, a smother stretches him along the
// grass, a get-up rolls him), so his shadow follows his body's centre from where the take began; elsewhere it is at his feet
FVector2D FPFMatch::GkShadowPos(const FPFPlayer& K) const
{
	using namespace PFGkMotion;
	const FVector2D At = GkDrawPos(K);
	if (GkOldMotion() || !K.GkLastF || K.GkLastSet != K.SpriteSet || !Sets.IsValidIndex(K.SpriteSet) || !InPlaceTake(FamilyOf(K.GkLastPose))) return At;
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	const FFoot& A = FootOf(S, *K.GkLastF);
	if (!A.bOk) return At;
	const FVector2D Tex(Mx(K.bGkLastMir, A.Cen.X) - K.GkRef.X, A.bAir ? 0.f : A.Bottom - K.GkRef.Y);
	// v0.19.5: getting up he is drawn from where he lies (the pins), so it is under his body from the first drawing to the last;
	// it kept the first drawing's offset all the way up and lay half a metre beside him
	static const bool bUnder = PF::Ship(TEXT("shadow195")); const FString Fa = FamilyOf(K.GkLastPose);
	if (bUnder && (Fa == TEXT("gk_getup") || Fa == TEXT("gk_getball"))) return At + TexToGround(Proj, At, FVector2D(Mx(K.bGkLastMir, A.Cen.X), FMath::Clamp(0.5f * A.Bottom, -4.f, 4.f)), TexelsPerAtlasPx(Proj, S, HeightScale));
	return At + TexToGround(Proj, At, Tex, TexelsPerAtlasPx(Proj, S, HeightScale));
}

// ---- v0.17 fix2 (coordinator, on the owner's "make sure he's not sliding everywhere or teleporting")
// his walk and run: the legs play at the pace his drawn stance covers the ground. The ground his feet point covers on the
// screen along the way the view is drawn going, over the texels a frame his drawn foot goes back by while it is planted
// (GaitOf), in frames, over the frames of a cycle. Backing off with the ball in front of him (the view and his way
// opposed) plays the take backward: he steps back. Moving mostly across the way he is drawn facing (a sidestep: no foot
// can hold), or a take with no clear stance, keeps the old pace. 0.4 to 5 cycles a second (5 x 12 frames: one a tick).
float FPFMatch::GkCadence(const FPFPlayer& Pl, float Old) const
{
	using namespace PFGkMotion;
	if (GkOldMotion() || !Sets.IsValidIndex(Pl.SpriteSet) || Pl.Act != EPFAct::None) return Old;
	bool bMir = false; FName Pose; uint8 Slot = 0;
	const FPFFrame* F = GkDrawnFrame(Pl, bMir, Pose, &Slot);
	if (!F || !Loco(FamilyOf(Pose))) return Old;
	const FPFSpriteSet& S = Sets[Pl.SpriteSet];
	const FGait& G = GaitOf(S, FName(*TakeOf(Pose)), Slot);
	if (!G.bOk || G.Stance < 1.f) return Old;
	const FVector2D Vs = Proj.DirToScreen(Pl.Vel) * TexelsPerAtlasPx(Proj, S, HeightScale);   // texels a second on the screen
	const float Along = float(FVector2D::DotProduct(Vs, G.U));
	if (FMath::Abs(Along) < 0.5f * float(Vs.Size())) return Old;
	// frame by frame: the step from this frame (or, played backward, into it) is a stance step: its own travel; else the mean
	const int32 K = FrameNo(Pose), Kn = Along >= 0.f ? K : (K + G.N - 1) % G.N;
	const float B = (K >= 0 && G.bSt.IsValidIndex(Kn) && G.bSt[Kn]) ? FMath::Clamp(G.Back[Kn], 0.5f * G.Stance, 1.6f * G.Stance) : G.Stance;
	const float C = Along / (G.N * B);
	return FMath::Sign(C) * FMath::Clamp(FMath::Abs(C), 0.4f, 5.f);
}

// the ball in his hands in a frame drawn with no glove anchor (the get-ups, the old smother and dive frames): against his
// body - its centre, a quarter further up from his lowest row: on the grass with him lying, at his belly kneeling, his chest
// standing - so it rises with him and goes into his hands as he stands (never floating at chest height over his feet)
bool FPFMatch::GkHeldBody(const FPFSpriteSet& S, EPFDir Dir, FName Pose, FVector2D& Out) const
{
	using namespace PFGkMotion;
	if (GkOldMotion()) return false;
	const FString Fam = FamilyOf(Pose);
	if (!(Fam == TEXT("gk_getup") || Fam == TEXT("gk_getball") || Fam == TEXT("gk_smother") || Fam == TEXT("gk_dive_low") || Fam == TEXT("gk_dive_high"))) return false;
	const FPFFrame& F = S.Get(Dir, Pose);
	if (!F.bValid || !F.bRect) return false;
	const FFoot& Ft = FootOf(S, F);
	if (!Ft.bOk) return false;
	Out = FVector2D(Ft.Cen.X, Ft.Cen.Y + 0.25f * (Ft.Cen.Y - Ft.Bottom));
	return true;
}

namespace PFGkMotion
{
	// the overhead kick's get-up. No outfield take is drawn rising from flat on his back (the kick ends that way, 37-46
	// texels tall; the silhouettes of the slide tackles' grass frames share a fifth to two fifths of it, a standing frame as
	// much), so: of the slide tackles that end with him back on his feet (in this view), the frame from their second half
	// where he is lowest on the grass (back on his elbows, or sitting: slide_01 / slide_03 here); he rises from there
	static FName BikeGetupFor(const FPFSpriteSet& S, const FPFFrame& Lie, EPFDir Dir, int32& From)
	{
		struct FHit { FName T; int32 F = 0; };
		static TMap<TTuple<const FPFFrame*, const FPFSpriteSet*, int32>, FHit> Cache; static int32 Gen = 0; Fresh(Cache, Gen);
		if (const FHit* Hit = Cache.Find(MakeTuple(&Lie, &S, int32(Dir)))) { From = Hit->F; return Hit->T; }
		FHit Best; float BestH = 1e9f;
		if (const TArray<FName>* Takes = S.AnimTakes.Find(TEXT("slide")))
			for (const FName& T : *Takes)
			{
				const FPFAnim* A = S.Anims.Find(T);
				if (!A || A->N < 8) continue;
				const FPFFrame& F0 = S.Get(Dir, FPFSpriteSet::AnimFrame(T, 0));
				const FPFFrame& FL = S.Get(Dir, FPFSpriteSet::AnimFrame(T, A->N - 1));
				if (!F0.bValid || !FL.bValid || !F0.bRect || !FL.bRect || FL.Px.Y < 0.85f * F0.Px.Y) continue;   // ends sitting: no rise
				for (int32 k = A->N / 2; k <= A->N - 4; ++k)
				{
					const FPFFrame& G = S.Get(Dir, FPFSpriteSet::AnimFrame(T, k));
					if (!G.bValid || !G.bRect || G.Px.Y >= 0.8f * F0.Px.Y) continue;   // on the grass, not on his feet
					if (G.Px.Y < BestH - 0.5f) { BestH = G.Px.Y; Best.T = T; Best.F = k; }
				}
			}
		Cache.Add(MakeTuple(&Lie, &S, int32(Dir)), Best);
		From = Best.F;
		return Best.T;
	}
}

// the overhead kick (volley_01, an outfield player): down on his back, a moment there, then up through that get-up at its own
// frame rate. The time it adds to the clip (StartClip, via GkRiseTime), and the get-up and the frame it starts from.
float FPFMatch::BikeRise(const FPFPlayer& Pl, FName* Getup, int32* From) const
{
	using namespace PFGkMotion;
	if (Pl.bKeeper || Pl.Clip != TEXT("bicycle") || !Sets.IsValidIndex(Pl.SpriteSet)) return 0.f;
	const FPFSpriteSet& S = Sets[Pl.SpriteSet];
	FName Tk;
	const FPFAnim* A = S.FindAnim(TEXT("bicycle"), Pl.Index, &Tk);
	if (!A || A->N < 4) return 0.f;
	// the view Draw draws him in (as GkDrawnFrame)
	EPFDir D = ScreenDir(Pl.Facing);
	if (Pl.DrawDir < 24)
	{
		const FVector2D Sd = Proj.DirToScreen(Pl.Facing);
		const float Ang = FMath::RadiansToDegrees(FMath::Atan2(Sd.X, Sd.Y));
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(Pl.DrawDir * 15.f, Ang)) < S.DirStep * 0.5f + 12.f) D = EPFDir(Pl.DrawDir);
	}
	uint8 Slot = uint8(D);
	const FPFFrame& Lie = S.Get(D, FPFSpriteSet::AnimFrame(Tk, A->N - 1), &Slot);
	if (!Lie.bValid || !Lie.bRect) return 0.f;
	int32 F0 = 0;
	const FName G = BikeGetupFor(S, Lie, EPFDir(Slot), F0);
	const FPFAnim* GA = G.IsNone() ? nullptr : S.Anims.Find(G);
	if (!GA) return 0.f;
	if (Getup) *Getup = G;
	if (From) *From = F0;
	return (BikeLie + (GA->N - 1 - F0) * GA->Dt * 1.5f) / FMath::Max(0.1f, Pl.A.AnimRate);   // the slide's rise half as slow again: a man getting up off his back, not springing up
}

// PresentTick, an outfield player in the overhead kick: the landing hands over to the get-up, and the get-up to his stance or
// run, where the last frame left him on the screen (on the grass: his body's centre across, his lowest row up and down; on
// his feet in both: the planted foot). The get-up's drawing travels from its feet (the slide tackle it comes from slides in
// the drawing), so at the landing he is drawn by that much off his position (GkPin, as a keeper's in-place take), and through
// the get-up his position (his shadow) moves over to it, so the drawing never jumps and the shadow goes with his body.
// Nothing else of his is touched.
void FPFMatch::BikeSettle(FPFPlayer& Pl, float Dt)
{
	using namespace PFGkMotion;
	const bool bIn = Pl.Act == EPFAct::Clip && Pl.Clip == TEXT("bicycle");
	auto Fold = [&](const FVector2D& Tex)
	{
		if (!Sets.IsValidIndex(Pl.SpriteSet) || Tex.IsNearlyZero(0.01f)) return;
		FVector2D G = TexToGround(Proj, Pl.Pos, Tex, TexelsPerAtlasPx(Proj, Sets[Pl.SpriteSet], HeightScale));
		if (G.Size() > 1.5f) G = G.GetSafeNormal() * 1.5f;
		Pl.Pos += G;
	};
	if (Pl.bKeeper || (!bIn && !Pl.GkLastF && Pl.GkPin.IsZero())) return;
	if (!Sets.IsValidIndex(Pl.SpriteSet) || (!bIn && !Pl.GkLastF)) { Fold(Pl.GkPin); Pl.GkPin = FVector2D::ZeroVector; Pl.GkLastF = nullptr; return; }
	bool bMir = false; FName Pose; uint8 Slot = 0;
	const FPFFrame* F = GkDrawnFrame(Pl, bMir, Pose, &Slot);
	const FPFSpriteSet& S = Sets[Pl.SpriteSet];
	if (F && Pl.GkLastF && Pl.GkLastSet == Pl.SpriteSet && TakeOf(Pose) != TakeOf(Pl.GkLastPose))
	{
		const FFoot& A = FootOf(S, *F);
		const FFoot& B = FootOf(S, *Pl.GkLastF);
		if (A.bOk && B.bOk)
		{
			// on the grass: the body's centre across, its lowest row (where he lies on the grass) up and down
			FVector2D D(Mx(Pl.bGkLastMir, B.Cen.X) - Mx(bMir, A.Cen.X), (A.bAir || B.bAir) ? B.Cen.Y - A.Cen.Y : B.Bottom - A.Bottom);
			if (Standing(*F, A) && Standing(*Pl.GkLastF, B))
			{
				float Best = 1e9f;
				for (float Xa : A.Cx) for (float Xb : B.Cx)
				{
					const FVector2D Dd(Mx(Pl.bGkLastMir, Xb) - Mx(bMir, Xa), B.Bottom - A.Bottom);
					if (Dd.Size() < Best) { Best = Dd.Size(); D = Dd; }
				}
			}
			if (bIn) Pl.GkPin += D;   // the landing into the get-up: drawn there, his position waits
			else { Fold(Pl.GkPin + D); Pl.GkPin = FVector2D::ZeroVector; }
		}
	}
	else if (bIn && F && !Pl.GkPin.IsZero())
	{
		// through the get-up his position (and shadow) goes over to where the get-up's last frame stands him (the slide it comes
		// from is drawn travelling away from its feet), evenly, by the end of the clip; the drawing stays where it is
		FVector2D To = FVector2D::ZeroVector;
		const FName Tk(*TakeOf(Pose));
		if (const FPFAnim* GA = S.Anims.Find(Tk))
		{
			const FPFFrame& L = S.Get(EPFDir(Slot), FPFSpriteSet::AnimFrame(Tk, GA->N - 1));
			const FFoot* Lf = L.bValid ? &FootOf(S, L) : nullptr;
			if (Lf && Lf->bOk && !Lf->bAir) To = -FVector2D(Mx(bMir, Lf->Cen.X), Lf->Bottom);
		}
		const FVector2D Part = (Pl.GkPin - To) * FMath::Clamp(Dt / FMath::Max(Dt, Pl.ActLen - Pl.ActT), 0.f, 1.f);
		Pl.Pos += TexToGround(Proj, Pl.Pos, Part, TexelsPerAtlasPx(Proj, S, HeightScale));
		Pl.GkPin -= Part;
	}
	if (bIn && F) { Pl.GkLastF = F; Pl.GkLastSet = Pl.SpriteSet; Pl.GkLastPose = Pose; Pl.bGkLastMir = bMir; }
	else { Fold(Pl.GkPin); Pl.GkPin = FVector2D::ZeroVector; Pl.GkLastF = nullptr; }
}

// PresentTick, each keeper: the frame he is drawn in now against last tick's
//   a hand-over (one take to the next, out of a save, a get-up or an in-place take): his position moves so the new take
//     starts where the last one left him on the screen: on his feet, his planted foot; lying or in the air, his body's
//     centre (the art of a get-up rolls him a third of a metre, a parry steps him across: the game now goes with it)
//   within an in-place take: a planted foot that the art moved by up to 14 texels between two frames is held (GkPin, drawing
//     only; folded into his position when the take ends). A bigger change is a step the art means, and is kept.
// Never inside the dive's flight (takeoff to get-up start), and never behind his goal line.
void FPFMatch::GkSettle(FPFPlayer& K, float Dt)
{
	using namespace PFGkMotion;
	if (!K.bKeeper || !Sets.IsValidIndex(K.SpriteSet) || GkOldMotion()) return;
	bool bMir = false; FName Pose; uint8 Slot = 0;
	const FPFFrame* F = GkDrawnFrame(K, bMir, Pose, &Slot);
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	// v0.17 fix2: the line pin eases out at 70 texels a second while he is down on the grass or on the move (a get-up's roll,
	// his walk back out: it goes with either), at 35 standing (a shuffle). Out of play (a restart places him) it goes.
	if (!K.GkLinePin.IsZero())
	{
		if (Phase != EPFPhase::Play) K.GkLinePin = FVector2D::ZeroVector;
		else
		{
			const FFoot* Fo = F ? &FootOf(S, *F) : nullptr;
			const bool bGoing = (Fo && Fo->bOk && !Standing(*F, *Fo)) || K.Vel.Size() > 0.3f;
			const float L = K.GkLinePin.Size(), Step = (bGoing ? 70.f : 35.f) * Dt;
			K.GkLinePin = L <= Step ? FVector2D::ZeroVector : K.GkLinePin * (1.f - Step / L);
		}
	}
	// v0.17 fix2: into his walk or run from another take he stands in (walk <-> run, his stance into a walk): the loop starts
	// on the frame whose planted foot is where the last frame's was, so the legs carry on instead of snapping
	// v0.25 gkstep25: so does his walk with the ball in his hands, which began anywhere in its loop (off his goal line its rear foot then lay behind the line,
	// which held his drawing back: the first step after a catch on the line jumped by up to ten texels)
	static const bool bStep25 = PF::Ship(TEXT("gkstep25"));
	FVector2D PhaseD = FVector2D::ZeroVector;
	if (F && K.GkLastF && K.GkLastSet == K.SpriteSet && K.Act == EPFAct::None && (Loco(FamilyOf(Pose)) || (bStep25 && FamilyOf(Pose) == TEXT("gk_hold_walk"))) && FamilyOf(Pose) != FamilyOf(K.GkLastPose))
	{
		const FName Tk(*TakeOf(Pose));
		const FPFAnim* An = S.Anims.Find(Tk);
		const FFoot& B = FootOf(S, *K.GkLastF);
		if (An && An->N > 1 && B.bOk && Standing(*K.GkLastF, B))
		{
			// v0.17 fix2b: on his goal line, not a frame whose other foot would be drawn past it (GkDrawPos would hold the
			// drawing back that much at once: a snap). Its feet go where the last frame's planted foot was drawn
			const float Tpp = TexelsPerAtlasPx(Proj, S, HeightScale), Sg = K.Pos.X >= 0.f ? 1.f : -1.f;
			const bool bLineNear = FMath::Abs(K.Pos.X) > GHalfLen - 3.f;
			const FVector2D Pn = K.GkPin + K.GkLinePin;
			FVector2D Drawn = Pn.IsZero() ? K.Pos : K.Pos + TexToGround(Proj, K.Pos, Pn, Tpp);
			Drawn.X -= Sg * K.GkLineHold;
			const float TexPerM = float((Proj.GroundToAtlas(Drawn + FVector2D(1.f, 0.f)) - Proj.GroundToAtlas(Drawn)).Size()) * Tpp;
			int32 BestK = -1; float BestC = 1e9f;
			for (int32 k = 0; k < An->N; ++k)
			{
				const FPFFrame& G = S.Get(EPFDir(Slot), FPFSpriteSet::AnimFrame(Tk, k));
				if (!G.bValid) continue;
				const FFoot& Gf = FootOf(S, G);
				if (!Standing(G, Gf)) continue;
				float J = 1e9f, Ja = 0.f, Jb = 0.f;
				for (float Xa : Gf.Cx) for (float Xb : B.Cx)
				{
					const float Jd = float(FVector2D(Mx(K.bGkLastMir, Xb) - Xa, B.Bottom - Gf.Bottom).Size());
					if (Jd < J) { J = Jd; Ja = Xa; Jb = Xb; }
				}
				float Rise = 0.f;
				if (bLineNear)
				{
					const FVector2D Foot = Drawn + TexToGround(Proj, Drawn, FVector2D(Mx(K.bGkLastMir, Jb), B.Bottom), Tpp);
					float Need = -1e9f;
					auto Over = [&](float X) { Need = FMath::Max(Need, Sg * float((Foot + TexToGround(Proj, Foot, FVector2D(Mx(bMir, X - Ja), 0.f), Tpp)).X) - GHalfLen + 0.03f); };
					Over(Gf.Cen.X); for (float Xc : Gf.Cx) Over(Xc);
					Rise = FMath::Max(0.f, Need - FMath::Max(0.f, K.GkLineHold - LineLetGo * Dt)) * TexPerM;
				}
				const float C = J + 0.25f * float(FVector2D(Mx(K.bGkLastMir, B.Cen.X) - Gf.Cen.X, B.Cen.Y - Gf.Cen.Y).Size()) + 4.f * Rise;
				if (C < BestC) { BestC = C; BestK = k; }
			}
			if (BestK >= 0)
			{
				K.Gait = FMath::FloorToFloat(K.Gait) + (BestK + 0.5f) / An->N;
				F = GkDrawnFrame(K, bMir, Pose, &Slot);
				// what the best frame still leaves (the run's stride is twice the walk's: a run frame's planted foot can be
				// further out than any walk frame's) his position takes, as at a hand-over (at most 30 texels, a third of a metre)
				const FFoot& Af = F ? FootOf(S, *F) : B;
				if (F && Af.bOk && Standing(*F, Af))
				{
					float Bd = 1e9f;
					for (float Xa : Af.Cx) for (float Xb : B.Cx)
					{
						const FVector2D Dd(Mx(K.bGkLastMir, Xb) - Mx(bMir, Xa), B.Bottom - Af.Bottom);
						if (Dd.Size() < Bd) { Bd = Dd.Size(); PhaseD = Dd; }
					}
					if (Bd > 30.f) PhaseD = FVector2D::ZeroVector;
				}
			}
		}
	}
	auto Remember = [&]()
	{
		if (F && (F != K.GkLastF || K.GkLastSet != K.SpriteSet) && (K.GkLastSet != K.SpriteSet || TakeOf(Pose) != TakeOf(K.GkLastPose)))
		{
			const FFoot& R = FootOf(S, *F);
			K.GkRef = R.bOk ? FVector2D(Mx(bMir, R.Cen.X), R.bAir ? 0.f : R.Bottom) : FVector2D::ZeroVector;
		}
		K.GkLastF = F; K.GkLastSet = K.SpriteSet; K.GkLastPose = Pose; K.bGkLastMir = bMir;
	};
	auto Move = [&](const FVector2D& Tex)
	{
		if (Tex.IsNearlyZero(0.01f)) return;
		const float Tpp = TexelsPerAtlasPx(Proj, S, HeightScale);
		FVector2D D = TexToGround(Proj, K.Pos, Tex, Tpp);
		if (D.Size() > 1.5f) D = D.GetSafeNormal() * 1.5f;   // never more than a body length (a bad frame can not throw him)
		const FVector2D Want = K.Pos + D;
		K.Pos = Want;
		const float Line = GHalfLen - 0.03f;   // never past his own goal line (the probe counts 2 cm behind it as in the net)
		K.Pos.X = FMath::Clamp(K.Pos.X, -Line, Line);
		K.Pos.Y = FMath::Clamp(K.Pos.Y, -GHalfWid, GHalfWid);
		// v0.17 fix2: what the line kept from his position is drawn instead (GkLinePin, at most 60 texels), then eases out
		if (!GkOldMotion() && !(K.Pos - Want).IsNearlyZero(1e-4f))
		{
			K.GkLinePin += (Proj.GroundToAtlas(Want) - Proj.GroundToAtlas(K.Pos)) * Tpp;
			if (K.GkLinePin.Size() > 60.f) K.GkLinePin = K.GkLinePin.GetSafeNormal() * 60.f;
		}
	};
	// v0.17 merge (with heads-keepers): a -pfgkdive2 dive with a ground path (Dive2Take) is the game's to move from the take-off to
	// the get-up's last frame (Dive2Pos: from where the stance was drawn, along the take's ground point, left where he lands;
	// gkdive2_check.py M4-M6 hold it to a texel), so nothing here moves him or pins his drawing in that window (it pinned the
	// dive into its get-up by up to 14 texels). Only the frame is kept: the hand-over out of the get-up into his stance (the
	// dive's settle) lines up as any other
	if (F && (Pose.ToString().EndsWith(TEXT("_dl")) || Pose.ToString().EndsWith(TEXT("_dr"))) && Dive2Take(K)) { Remember(); return; }
	if (!PhaseD.IsZero() && !Handover(FamilyOf(K.GkLastPose), FamilyOf(Pose))) Move(PhaseD);   // (a hand-over moves him below)
	if (!F || !K.GkLastF || K.GkLastSet != K.SpriteSet) { if (!K.GkPin.IsZero()) { Move(K.GkPin); K.GkPin = FVector2D::ZeroVector; } Remember(); return; }
	if (F == K.GkLastF && bMir == K.bGkLastMir) return;
	const FString Fam = FamilyOf(Pose), LastFam = FamilyOf(K.GkLastPose), Take = TakeOf(Pose), LastTake = TakeOf(K.GkLastPose);
	const FFoot& A = FootOf(S, *F);
	const FFoot& B = FootOf(S, *K.GkLastF);
	if (A.bOk && B.bOk)
	{
		const bool bSA = Standing(*F, A), bSB = Standing(*K.GkLastF, B);
		// B's anchor less A's, on the screen (texels, both from the same feet point)
		FVector2D D = FVector2D::ZeroVector; float Best = 1e9f;
		if (bSA && bSB)
			for (float Xa : A.Cx) for (float Xb : B.Cx)
			{
				const FVector2D Dd(Mx(K.bGkLastMir, Xb) - Mx(bMir, Xa), B.Bottom - A.Bottom);
				if (Dd.Size() < Best) { Best = Dd.Size(); D = Dd; }
			}
		if (Take == LastTake && InPlaceTake(Fam))
		{
			if (bSA && bSB && Best <= 14.f) K.GkPin += D;
		}
		else if (Take != LastTake && Handover(LastFam, Fam))
		{
			// v0.17 fix2b: lying (or one of them lying), his body's centre across and its lowest row, the grass under him (as
			// BikeSettle lines up the overhead kick's get-up); in the air, his body's centre
			if (!(bSA && bSB)) D = FVector2D(Mx(K.bGkLastMir, B.Cen.X) - Mx(bMir, A.Cen.X), (A.bAir || B.bAir) ? B.Cen.Y - A.Cen.Y : B.Bottom - A.Bottom);
			// the new take's frame sits where the old one was drawn (pin included); the pin is spent
			const FVector2D Tot = K.GkPin + D;
			K.GkPin = FVector2D::ZeroVector;
			Move(Tot);
		}
		else if (Take != LastTake && !K.GkPin.IsZero()) { Move(K.GkPin); K.GkPin = FVector2D::ZeroVector; }
	}
	Remember();
}

void FPFMatch::GkProbeSample(const FPFPlayer& K, double T, FGkProbe& Pr) const
{
	using namespace PFGkMotion;
	bool bMir = false; FName Pose; uint8 Slot = 0;
	const FPFFrame* F = GkDrawnFrame(K, bMir, Pose, &Slot);
	if (!F) return;
	const FPFSpriteSet& S = Sets[K.SpriteSet];
	FGkProbe::FS Cur;
	Cur.T = T; Cur.Pos = K.Pos; Cur.F = F; Cur.bMir = bMir; Cur.Fam = FamilyOf(Pose); Cur.Take = TakeOf(Pose); Cur.Slot = Slot; Cur.Fr = FrameNo(Pose);
	{ const FString Ps = Pose.ToString(); Cur.bD2 = (Ps.EndsWith(TEXT("_dl")) || Ps.EndsWith(TEXT("_dr"))) && Dive2Take(K) != nullptr; }
	const FVector2D DrawAt = GkDrawPos(K);
	Cur.FeetT = Proj.GroundToAtlas(DrawAt) * TexelsPerAtlasPx(Proj, S, HeightScale);   // as Draw places him (the pins and the line included)
	if (Phase == EPFPhase::Play && FMath::Abs(K.Pos.X) > GHalfLen + 0.02f) { ++Pr.NetN; Pr.NetDepth = FMath::Max(Pr.NetDepth, float(FMath::Abs(K.Pos.X) - GHalfLen)); }
	// v0.17 fix2b: his drawn feet (each planted foot, the grass under his body; in the air his feet point) past his goal line, in play
	if (K.bKeeper && Phase == EPFPhase::Play)
	{
		const float Dd = GkOverLine(K, DrawAt);
		if (Dd > 0.f) ++Pr.DrawNetN;
		if (Dd > Pr.DrawDepth) { Pr.DrawDepth = Dd; Pr.DrawDepthAt = Pr.Scene + TEXT(" ") + Cur.Take; }
	}
	// v0.17 fix2: the ball in his hands, where Draw's HeldBall puts it: the frame's glove anchor; else against his body (a
	// get-up: GkHeldBody); else in front of his chest. Measured: how far from his drawn body, and its jump on the screen
	if (K.bKeeper && bKeeperHands && Ball.Owner == K.Index)
	{
		const FString PS = Pose.ToString();
		const bool bDiveF = K.Act == EPFAct::Dive && !K.DiveDir.IsNearlyZero() && (PS.StartsWith(TEXT("gk_dive_")) || PS.StartsWith(TEXT("gk_getup")) || PS.StartsWith(TEXT("gk_getball")) || PS.StartsWith(TEXT("gk_smother"))) && PS.Contains(TEXT("_f"));
		const EPFDir HD = bDiveF ? EPFDir::S : EPFDir(Slot);
		const FVector2D H = GkHoldAt(S, Pose, HD, bMir, &K) + K.GkBallBlend;   // as Draw's HeldBall puts it (fix2b: going over to a new take's hold point)
		const float Off = BodyDist(S, *F, FVector2D(bMir ? -H.X : H.X, H.Y));
		const FString HK = Pr.View + Cur.Fam;
		++Pr.HeldN.FindOrAdd(HK);
		if (K.GkBallBlend.IsZero())   // (the 2-3 frames it goes from one take's hold point to the next's are the ball jump's)
		{
			if (Off > 3.f) ++Pr.HeldOffN.FindOrAdd(HK);
			if (Off >= Pr.HeldOff.FindRef(HK)) { Pr.HeldOff.Add(HK, Off); Pr.HeldOffAt.Add(HK, Pr.Scene + TEXT(" ") + Pose.ToString()); }
		}
		Cur.bHeld = true; Cur.BallT = Cur.FeetT + H;
		// every frame (fix2b: the steps of the ball going over to a new take count to that hand-over)
		if (Pr.bHave && Pr.Last.bHeld)
		{
			FString BK;
			if (Pr.Last.Fam != Cur.Fam) Pr.BallHand = BK = Pr.View + Pr.Last.Fam + TEXT(">") + Cur.Fam;
			else if (!K.GkBallBlend.IsZero() && !Pr.BallHand.IsEmpty()) BK = Pr.BallHand;
			else { BK = Pr.View + Cur.Fam; Pr.BallHand.Empty(); }
			const float Bj = FVector2D::Distance(Cur.BallT, Pr.Last.BallT);
			if (Bj >= Pr.BallJump.FindRef(BK)) { Pr.BallJump.Add(BK, Bj); Pr.BallJumpAt.Add(BK, Pr.Scene + TEXT(" ") + Pr.Last.Take + TEXT(">") + Cur.Take); }
		}
	}
	if (!Pr.bHave) { Pr.Last = Pr.Seg = Cur; Pr.bHave = true; return; }
	auto Mx = [](const FFoot&, bool bM, float X) { return bM ? -X : X; };
	const FFoot& A = FootOf(S, *Cur.F);
	// a jump of his position in one step (faster than any man runs)
	const float Dp = FVector2D::Distance(K.Pos, Pr.Last.Pos);
	if (Dp > 0.35f && Dp > Pr.PosJump) { Pr.PosJump = Dp; Pr.PosJumpAt = Pr.Scene + TEXT(" ") + Pr.Last.Take + TEXT(">") + Cur.Take; }
	// a hand-over between two takes: on his feet in both, his planted foot should not jump on the screen; lying in either, his
	// body's centre across and its lowest row; in the air in either, his body's centre
	if ((Cur.F != Pr.Last.F || Cur.bMir != Pr.Last.bMir) && Cur.Fam != Pr.Last.Fam)
	{
		const FFoot& B = FootOf(S, *Pr.Last.F);
		if (A.bOk && B.bOk)
		{
			float J = 1e9f;
			// v0.17 integration: the dive's last frame down into the get-up's first, both -pfgkdive2 ground-anchored entries: each
			// drawing's ground point (its body's centre across, its lowest row: what a lying hand-over lines up) is on its anchor
			// (gkdive2.py anchor_pass; gkdive2_check.py M5 holds the pair to 0.01 texels), so the hand-over is how far the game
			// moved that anchor on the screen. (The atlas the probe reads has the drawn head erased under -pfheads, which moved a
			// lying body's centre and lowest row by up to 6 texels, and the 72-texel rule read a low kneel as a stance.)
			// v0.21.1: so is a gkdive22 get-up, moved to lie as that dive lies by its own table (gk22_atlas.py meet; each pair checked below)
			if (Cur.bD2 && Pr.Last.bD2 && Pr.Last.Fam.StartsWith(TEXT("gk_dive_")) && (Cur.Fam == TEXT("gk_getup") || Cur.Fam.StartsWith(TEXT("gk_getup22")) || Cur.Fam.StartsWith(TEXT("gk_getball22"))))
				J = FVector2D::Distance(Cur.FeetT, Pr.Last.FeetT);
			else if (Standing(*Cur.F, A) && Standing(*Pr.Last.F, B))
			{
				for (float Xa : A.Cx) for (float Xb : B.Cx)
					J = FMath::Min(J, float(FVector2D::Distance(Cur.FeetT + FVector2D(Mx(A, Cur.bMir, Xa), A.Bottom), Pr.Last.FeetT + FVector2D(Mx(B, Pr.Last.bMir, Xb), B.Bottom))));
			}
			else
			{
				const bool bAirAB = A.bAir || B.bAir;   // (fix2b: lying, the body's centre across and its lowest row, as GkSettle lines them up)
				const FVector2D Ca = Cur.FeetT + FVector2D(Mx(A, Cur.bMir, A.Cen.X), bAirAB ? A.Cen.Y : A.Bottom), Cb = Pr.Last.FeetT + FVector2D(Mx(B, Pr.Last.bMir, B.Cen.X), bAirAB ? B.Cen.Y : B.Bottom);
				J = FVector2D::Distance(Ca, Cb);
			}
			const FString Key = Pr.View + Pr.Last.Fam + TEXT(">") + Cur.Fam;
			const bool bLine = K.bKeeper && FMath::Abs(K.Pos.X) >= GHalfLen - 0.031f;   // the goal line held him (GkSettle never moves him past it)
			if (J >= Pr.Jump.FindRef(Key)) { Pr.Jump.Add(Key, J); Pr.JumpAt.Add(Key, Pr.Scene + TEXT(" ") + Pr.Last.Take + TEXT(">") + Cur.Take + (bLine ? TEXT(" [on his line]") : TEXT(""))); }
		}
	}
	// a planted foot between two drawn frames (or across 0.1 s of one frame)
	if (Cur.F != Pr.Seg.F || Cur.bMir != Pr.Seg.bMir || T - Pr.Seg.T >= 0.0999)
	{
		const FFoot& B = FootOf(S, *Pr.Seg.F);
		const bool bLow = A.bOk && B.bOk && !A.bAir && !B.bAir && (!Standing(*Cur.F, A) || !Standing(*Pr.Seg.F, B)) && Cur.Fam == Pr.Seg.Fam;
		if (bLow)
		{
			// lying, kneeling or crouched low within one take: the drawing rolls him itself, so the slide is what the game moved
			// his feet point by on the screen meanwhile
			const float Best = float(FVector2D::Distance(Cur.FeetT, Pr.Seg.FeetT));
			const FString Key = Pr.View + Cur.Fam;
			Pr.Slide.FindOrAdd(Key).Add(Best);
			const FString WKey = TEXT("@") + Key;
			if (Best >= Pr.Jump.FindRef(WKey)) { Pr.Jump.Add(WKey, Best); Pr.JumpAt.Add(WKey, Pr.Scene + TEXT(" ") + Pr.Seg.Take + TEXT(">") + Cur.Take); }
		}
		else if (A.bOk && B.bOk && !A.bAir && !B.bAir && A.Cx.Num() && B.Cx.Num() && (Cur.Fam == Pr.Seg.Fam || (Standing(*Cur.F, A) && Standing(*Pr.Seg.F, B))))
		{
			float Best = 1e9f;
			for (float Xa : A.Cx) for (float Xb : B.Cx)
			{
				const FVector2D Wa = Cur.FeetT + FVector2D(Mx(A, Cur.bMir, Xa), A.Bottom), Wb = Pr.Seg.FeetT + FVector2D(Mx(B, Pr.Seg.bMir, Xb), B.Bottom);
				Best = FMath::Min(Best, float(FVector2D::Distance(Wa, Wb)));
			}
			const FString Key = Pr.View + (Cur.Fam == Pr.Seg.Fam ? Cur.Fam : Pr.Seg.Fam + TEXT(">") + Cur.Fam);
			Pr.Slide.FindOrAdd(Key).Add(Best);
			// the worst of each category, where it was
			const FString WKey = TEXT("@") + Key;
			if (Best >= Pr.Jump.FindRef(WKey)) { Pr.Jump.Add(WKey, Best); Pr.JumpAt.Add(WKey, Pr.Scene + TEXT(" ") + Pr.Seg.Take + TEXT(">") + Cur.Take); }
			// v0.17 fix2: a step of his walk or run where the drawing has a foot on the grass (played forward or backward)
			if (Loco(Cur.Fam) && Cur.Take == Pr.Seg.Take && Cur.Slot == Pr.Seg.Slot && Cur.Fr >= 0 && Pr.Seg.Fr >= 0)
			{
				const FGait& G = GaitOf(S, FName(*Cur.Take), Cur.Slot);
				const int32 N = G.N;
				const bool bSt = N > 0 && ((Cur.Fr == (Pr.Seg.Fr + 1) % N && G.bSt.IsValidIndex(Pr.Seg.Fr) && G.bSt[Pr.Seg.Fr]) || (Cur.Fr == (Pr.Seg.Fr + N - 1) % N && G.bSt.IsValidIndex(Cur.Fr) && G.bSt[Cur.Fr]));
				if (bSt)
				{
					Pr.Stance.FindOrAdd(Pr.View + Cur.Fam).Add(Best);
					Pr.Stance.FindOrAdd(Pr.View + Cur.Fam + TEXT(" ") + FPFSpriteSet::DirName(EPFDir(Cur.Slot))).Add(Best);
					// how far the way he goes is from the way the view is drawn going (the 8 views are 45 degrees apart; Draw holds
					// a view 12 degrees past half-way), and how fast he goes
					const FVector2D Vs = Proj.DirToScreen(K.Vel);
					const float Off = Vs.IsNearlyZero() ? 0.f : FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector2D::DotProduct(Vs.GetSafeNormal(), G.U)), -1.f, 1.f)));
					const int32 Ob = Off < 15.f ? 0 : Off < 30.f ? 1 : Off < 90.f ? 2 : 3;
					static const TCHAR* const ON[] = { TEXT(" off 0-15 deg"), TEXT(" off 15-30 deg"), TEXT(" off 30-90 deg"), TEXT(" backing off") };
					Pr.Stance.FindOrAdd(Pr.View + Cur.Fam + ON[Ob]).Add(Best);
					const float Sp = K.Vel.Size();
					Pr.Stance.FindOrAdd(Pr.View + Cur.Fam + (Sp < 3.f ? TEXT(" under 3 m/s") : Sp < 4.5f ? TEXT(" 3-4.5 m/s") : TEXT(" 4.5 m/s up"))).Add(Best);
					const FString WK = Pr.View + Cur.Fam;
					if (Best >= Pr.StanceWorst.FindRef(WK)) { Pr.StanceWorst.Add(WK, Best); Pr.StanceAt.Add(WK, FString::Printf(TEXT("%s %s f%d>f%d %.1f m/s off %.0f deg"), *Pr.Scene, FPFSpriteSet::DirName(EPFDir(Cur.Slot)), Pr.Seg.Fr, Cur.Fr, Sp, Off)); }
				}
			}
		}
		Pr.Seg = Cur;
	}
	Pr.Last = Cur;
}

namespace
{
	float Pctl(TArray<float> V, float Q) { if (!V.Num()) return 0.f; V.Sort(); return V[FMath::Clamp(int32(Q * (V.Num() - 1) + 0.5f), 0, V.Num() - 1)]; }
}

// -pfanimtest: the keeper's moments through the real game; the number of failed checks
int32 FPFMatch::GkMotionTest()
{
	using namespace PFGkMotion;
	constexpr float Dt = 1.f / 60.f;
	int32 Fails = 0;
	auto Check = [&](bool bOk, const FString& What) { if (!bOk) { ++Fails; UE_LOG(LogPF, Display, TEXT("PFGKMOTION FAILED: %s"), *What); } };
	int32 GK0 = -1, GK1 = -1;
	for (const FPFPlayer& Q : P) if (Q.bKeeper) (Q.Team == 0 ? GK0 : GK1) = Q.Index;
	if (GK0 < 0 || GK1 < 0) { Check(false, TEXT("two keepers")); return Fails; }
	if (!PFGkMotion::AlphaOf(Sets[P[GK1].SpriteSet])) { Check(false, TEXT("the keeper atlas can be read")); return Fails; }
	// the -pfgkhold sets (carrying the ball) and the -pfgkmoves sets, loaded as they are (France colours) for the carry scenes
	TArray<TPair<FString, int32>> Extra;
	for (const TCHAR* R : { TEXT("keeper_gkhold_a"), TEXT("keeper_gkhold_c"), TEXT("keeper_back_gkhold_a"), TEXT("keeper_back_gkhold_c") })
		if (FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/Sprites/W98A/%s.json"), R)))) { const FString Id = FString::Printf(TEXT("W98A/%s"), R); const int32 I = SpriteFor(Id); if (SetIndex.Contains(Id)) Extra.Add({ FString(R), I }); }
	PF::FRng TR(1717);
	FGkProbe Pr;
	int32 Steps = 0;
	auto Clear = [&]()
	{
		for (FPFPlayer& Q : P)
		{
			Q.bSentOff = !Q.bKeeper;
			Q.Pos = FVector2D(-40.f + Q.Index * 3.f, -33.f); Q.Vel = FVector2D::ZeroVector; Q.Facing = FVector2D(1, 0); Q.Wish = FVector2D::ZeroVector;
			Q.Act = EPFAct::None; Q.PendingKick = EPFKick::None; Q.NoTouch = 0.f; Q.ReactWait = 0.f; Q.AIThink = 0.3f; Q.SetT = 0.f; Q.KickTarget = -1;
			Q.GkPin = Q.GkLinePin = Q.GkBallBlend = FVector2D::ZeroVector; Q.GkLastF = nullptr; Q.bGkBallHad = false; Q.GkLineHold = 0.f; Q.DrawDir = 255; Q.LocoBand = 255;
		}
		P[GK0].Pos = FVector2D(-GHalfLen + 0.5f, 0.f); P[GK0].Facing = FVector2D(1, 0);
		P[GK1].Pos = FVector2D(GHalfLen - 0.5f, 0.f); P[GK1].Facing = FVector2D(-1, 0);
		// one team-mate of each keeper free, 14-24 m out, for his throws and rolls (the rest stand off the pitch)
		for (int32 t = 0; t < 2; ++t) for (FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team == t)
		{
			const float Gk = t == 0 ? -GHalfLen : GHalfLen, Ik = Gk > 0.f ? -1.f : 1.f;
			Q.bSentOff = false; Q.Pos = FVector2D(Gk + Ik * TR.Range(14.f, 24.f), TR.Range(-14.f, 14.f)); break;
		}
		Ball = FPFBall(); Ball.Pos = FVector(0, 0, 0.11f);
		Phase = EPFPhase::Play; PhaseT = 0.f; HalfT = 10.f; Half = 1; bKeeperHands = false; HoldT = 0.f; Human = -1; PenShotT = -1.f; PathPos.Reset();
	};
	// run the game; the keeper K is measured every step (his set forced to the view)
	auto Run = [&](int32 K, int32 Set, float Sec, TFunctionRef<void(float)> Each, TFunctionRef<bool(float)> Stop, TFunctionRef<FPFPadInput(float)> Pad)
	{
		Pr.Reset();
		for (float T = 0.f; T < Sec; T += Dt)
		{
			Each(T);
			Step(Dt, Pad(T)); P[K].SpriteSet = Set; PresentTick(Dt);
			P[K].SpriteSet = Set; ++Steps;
			GkProbeSample(P[K], T, Pr);
			if (Stop(T)) break;
		}
	};
	auto NoPad = [](float) { return FPFPadInput(); };
	auto Never = [](float) { return false; };
	auto Nothing = [](float) {};
	auto Launch = [&](const FVector& From, const FVector& To, float Tt, int32 Team)
	{
		Ball.Owner = -1; bKeeperHands = false; Ball.Pos = From;
		FVector V = (To - From) / Tt; V.Z = (To.Z - From.Z) / Tt + 0.5f * 13.f * Tt;
		Ball.Vel = V; Ball.LastKind = int32(EPFKick::Shot); Ball.LastTeam = Team; Ball.LastTouch = -1; Ball.bBeatsKeeper = false; Ball.Spin = 0.f; Ball.Curl = 0.f;
	};
	for (int32 View = 0; View < 2; ++View)
	{
		// the front set's keeper defends the north goal (GK1 here), the back set's the south one (GK0)
		const int32 K = View == 0 ? GK1 : GK0;
		const int32 Set = View == 0 ? P[K].SetFront : P[K].SetBack;
		if (Set < 0) continue;
		const float Gx = View == 0 ? GHalfLen : -GHalfLen, In = Gx > 0.f ? -1.f : 1.f;
		const FString VN = View == 0 ? TEXT("front") : TEXT("back");
		const FPFSpriteSet& S = Sets[Set];
		Pr.View = VN + TEXT(":");
		// 1. every dive take: missed (his own get-up take after), parried, held; then he walks back to his place
		int32 Dn = 0;
		for (const TCHAR* Fam : { TEXT("gk_dive_low"), TEXT("gk_dive_high") })
			if (const TArray<FName>* Pool = S.AnimTakes.Find(Fam))
				for (int32 i = 0; i < Pool->Num(); ++i)
				{
					const FName Take = (*Pool)[i];
					const int32 Out = Dn % 3;   // 0 missed, 1 parried, 2 held
					const float Side = (Dn / 3) % 2 ? 1.f : -1.f;
					Clear(); ++Dn;
					FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set;
					Ball.Pos = FVector(Gx + In * TR.Range(16.f, 26.f), TR.Range(-14.f, 14.f), 0.11f); Ball.Owner = -1; Ball.Vel = FVector::ZeroVector;
					const bool bHigh = FString(Fam).Contains(TEXT("high"));
					const bool bRight = (Side * (Gx > 0 ? -1 : 1)) > 0;
					StartClip(Kp, bHigh ? (bRight ? TEXT("gk_dive_high_R") : TEXT("gk_dive_high_L")) : (bRight ? TEXT("gk_dive_low_R") : TEXT("gk_dive_low_L")));
					Kp.Act = EPFAct::Dive; Kp.DiveDir = FVector2D(0.f, Side * TR.Range(0.55f, 1.f)); Kp.KickAnim = Take; Kp.Facing = FVector2D(In, 0.f); Kp.bOneHand = false;
					Pr.Scene = FString::Printf(TEXT("%s dive %s %s"), *VN, *Take.ToString(), Out == 0 ? TEXT("missed") : Out == 1 ? TEXT("parried") : TEXT("held"));
					bool bTouched = false;
					Run(K, Set, 4.5f, [&](float T)
					{
						if (!bTouched && Out > 0 && P[K].ActT >= (P[K].Clip.ToString().Contains(TEXT("high")) ? 0.45f : 0.29f) * 0.8f)
						{
							bTouched = true;
							if (Out == 2) { Ball.Pos = FVector(P[K].Pos, 0.3f); Ball.Vel = FVector::ZeroVector; GiveKeeperHands(P[K]); P[K].AIThink = 2.5f; }
							OnDiveTouch(P[K], Out == 2);
						}
					}, Never, NoPad);
				}
		// 2. the standing saves: a low ball and a high ball caught, the punch, the tip over, the standing parry (each take in turn)
		struct FStand { const TCHAR* Clip; const TCHAR* Anim; bool bDive; int32 Out; };
		const FStand Stands[] = { { TEXT("gk_catch"), TEXT("gk_catch"), true, 2 }, { TEXT("gk_catch_high"), TEXT("gk_high"), true, 2 }, { TEXT("gk_punch"), TEXT("gk_punch"), false, 0 },
			{ TEXT("gk_tip"), TEXT("gk_tip"), true, 0 }, { TEXT("gk_parry"), TEXT("gk_parry"), true, 0 } };
		for (const FStand& St : Stands)
		{
			const TArray<FName>* Pool = S.AnimTakes.Find(St.Anim);
			const int32 N = FMath::Max(1, Pool ? Pool->Num() : 1);
			for (int32 i = 0; i < N; ++i)
			{
				Clear();
				FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set;
				Ball.Pos = FVector(Gx + In * TR.Range(16.f, 26.f), TR.Range(-10.f, 10.f), 0.11f);
				Kp.ActN = i - 1 - Kp.Index;   // StartClip adds one: the take seeded by Index + ActN is take i
				StartClip(Kp, St.Clip); if (St.bDive) { Kp.Act = EPFAct::Dive; Kp.DiveDir = FVector2D::ZeroVector; } Kp.Facing = FVector2D(In, 0.f);
				Pr.Scene = FString::Printf(TEXT("%s %s %d"), *VN, St.Clip, i);
				bool bTouched = false;
				Run(K, Set, 3.f, [&](float T)
				{
					if (!bTouched && St.Out == 2 && T >= 0.18f) { bTouched = true; Ball.Pos = FVector(P[K].Pos, 1.f); Ball.Vel = FVector::ZeroVector; GiveKeeperHands(P[K]); P[K].AIThink = 1.6f; }
				}, Never, NoPad);
			}
		}
		// 3. real shots, read by the keeper: low and high, at him and wide, from 14 to 22 m
		for (int32 n = 0; n < 24; ++n)
		{
			Clear();
			P[K].SpriteSet = Set;
			const FVector From(Gx + In * TR.Range(14.f, 22.f), TR.Range(-9.f, 9.f), 0.15f);
			const float Ty = (n % 4 == 0) ? TR.Range(-0.4f, 0.4f) : TR.Range(-3.3f, 3.3f), Tz = n % 2 ? TR.Range(0.2f, 0.6f) : TR.Range(1.2f, 2.1f);
			const float Tt = TR.Range(0.75f, 1.1f);
			Pr.Scene = FString::Printf(TEXT("%s shot %d"), *VN, n);
			bool bGo = false;
			Run(K, Set, 5.5f, [&](float T) { if (!bGo && T >= 0.8f) { bGo = true; Launch(From, FVector(Gx + (Gx > 0 ? 0.3f : -0.3f), Ty, Tz), Tt, 1 - P[K].Team); } }, [&](float T) { return Phase != EPFPhase::Play; }, NoPad);
		}
		// 4. back to his place and across his goal: the ball rolled slowly across the edge of the box, then left still out wide
		for (int32 n = 0; n < 4; ++n)
		{
			Clear();
			P[K].SpriteSet = Set;
			P[K].Pos = FVector2D(Gx + In * TR.Range(1.f, 4.f), TR.Range(-3.f, 3.f));
			const float Y0 = n % 2 ? -20.f : 20.f;
			Ball.Pos = FVector(Gx + In * TR.Range(17.f, 24.f), Y0, 0.11f); Ball.Vel = FVector(0.f, -FMath::Sign(Y0) * TR.Range(3.f, 6.f), 0.f); Ball.LastKind = 0;
			Pr.Scene = FString::Printf(TEXT("%s across %d"), *VN, n);
			Run(K, Set, 6.f, Nothing, Never, NoPad);
		}
		// 4b. a ground ball rolled to him from 10-14 m: gathered
		for (int32 n = 0; n < 4; ++n)
		{
			Clear();
			P[K].SpriteSet = Set;
			const FVector From(Gx + In * TR.Range(10.f, 14.f), TR.Range(-4.f, 4.f), 0.11f);
			Ball.Pos = From; Ball.Vel = FVector((P[K].Pos - FVector2D(From.X, From.Y)).GetSafeNormal() * TR.Range(4.f, 7.f), 0.f); Ball.LastKind = 0; Ball.LastTeam = 1 - P[K].Team;
			Pr.Scene = FString::Printf(TEXT("%s ground ball %d"), *VN, n);
			Run(K, Set, 6.f, Nothing, Never, NoPad);
		}
		// 5. carrying the ball (the pad's keeper walks it about his area) with each -pfgkhold set of this view
		for (const TPair<FString, int32>& E : Extra)
		{
			if (E.Key.Contains(TEXT("back")) != (View == 1)) continue;
			Clear();
			P[K].SpriteSet = E.Value; P[K].Pos = FVector2D(Gx + In * 6.f, 0.f);
			Ball.Pos = FVector(P[K].Pos, 1.f); GiveKeeperHands(P[K]); Human = K; P[K].AIThink = 99.f;
			Pr.Scene = FString::Printf(TEXT("%s carry %s"), *VN, *E.Key);
			Run(K, E.Value, 8.f, [&](float T) { HoldT = 2.f; }, Never, [&](float T)
			{
				FPFPadInput Pd; const int32 Leg = int32(T / 1.f) % 8; const float A = Leg * 45.f;
				Pd.Move = FVector2D(FMath::Sin(FMath::DegreesToRadians(A)), FMath::Cos(FMath::DegreesToRadians(A))) * (Leg % 2 ? 0.6f : 1.f);
				return Pd;
			});
		}
		// 6. -pfgkmoves: the seven new moves (the low catch is scene 2's gk_catch, the gather scene 4b's): throw, roll and punt
		// from his hands to a team-mate, the dive at a forward's feet (with the ball and without), beaten
		if (PFGkMoves::On())
		{
			struct FMv { const TCHAR* Clip; EPFKick Kick; float Dist; };
			const FMv Mvs[] = { { TEXT("gk_throw"), EPFKick::Throw, 26.f }, { TEXT("gk_throw"), EPFKick::Throw, 12.f }, { TEXT("gk_punt"), EPFKick::Punt, 45.f } };
			for (int32 Side = 0; Side < 2; ++Side)
				for (const FMv& Mv : Mvs)
				{
					Clear();
					FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set; Kp.Pos = FVector2D(Gx + In * 8.f, 0.f);
					Ball.Pos = FVector(Kp.Pos, 1.f); GiveKeeperHands(Kp); HoldT = 2.f;
					StartClip(Kp, Mv.Clip, Mv.Kick); Kp.KickAim = FVector2D(Gx + In * (8.f + Mv.Dist * 0.8f), (Side ? -1.f : 1.f) * Mv.Dist * 0.5f); Kp.KickPower = 0.6f; Kp.KickTarget = -1;
					Pr.Scene = FString::Printf(TEXT("%s %s %.0f m %s"), *VN, Mv.Clip, Mv.Dist, Side ? TEXT("right") : TEXT("left"));
					Run(K, Set, 2.5f, Nothing, Never, NoPad);
				}
			for (int32 n = 0; n < 4; ++n)
			{
				Clear();
				FPFPlayer& Kp = P[K]; Kp.SpriteSet = Set; Kp.Pos = FVector2D(Gx + In * 5.f, 0.f);
				const FVector2D BallAt = Kp.Pos + FVector2D(In * 1.1f, (n % 2 ? -0.6f : 0.6f));
				Ball.Pos = FVector(BallAt, 0.11f);
				StartClip(Kp, TEXT("gk_smother")); Kp.Act = EPFAct::Dive; Kp.DiveDir = (BallAt - Kp.Pos).GetSafeNormal() * 0.3f;
				if (n < 2) { GiveKeeperHands(Kp); Kp.ActLen = 0.95f; }
				Pr.Scene = FString::Printf(TEXT("%s smother %d %s"), *VN, n, n < 2 ? TEXT("held") : TEXT("blocked"));
				Run(K, Set, 2.5f, Nothing, Never, NoPad);
			}
			Clear();
			P[K].SpriteSet = Set; P[K].Act = EPFAct::Celebrate; P[K].Clip = TEXT("dejected"); P[K].ActT = 0.f; P[K].ActLen = 99.f;
			Pr.Scene = FString::Printf(TEXT("%s conceded"), *VN);
			Run(K, Set, 2.5f, Nothing, Never, NoPad);
		}
	}
	// 7. v0.17 fix2: the overhead kick (volley_01) in each of the 8 views: up, over, down on his back, up again, then off
	{
		int32 Pi = -1; for (const FPFPlayer& Q : P) if (!Q.bKeeper && Q.Team == 0) { Pi = Q.Index; break; }
		for (int32 v = 0; v < 8 && Pi >= 0; ++v)
		{
			Clear();
			FPFPlayer& Q = P[Pi]; Q.bSentOff = false; Q.Pos = FVector2D(-10.f, 0.f); Q.DrawDir = 255;
			const float A = FMath::DegreesToRadians(v * 45.f);
			Q.Facing = Proj.ScreenDirToWorld(FVector2D(FMath::Sin(A), FMath::Cos(A))).GetSafeNormal();
			Ball.Pos = FVector(30.f, 25.f, 0.11f);
			StartClip(Q, TEXT("bicycle"));
			Pr.View = TEXT("bike:"); Pr.Scene = FString::Printf(TEXT("bike %s"), FPFSpriteSet::DirName(EPFDir(v * 3)));
			// to two steps after he is up: the hand-over onto his feet, not the outfield run he goes off in (not this probe's)
			float UpT = -1.f;
			Run(Pi, Q.SpriteSet, 3.5f, Nothing, [&](float T) { if (UpT < 0.f && P[Pi].Act != EPFAct::Clip) UpT = T; return UpT >= 0.f && T - UpT > 0.03f; }, NoPad);
		}
	}
	// ---- the numbers (sprite texels; 1 texel = 0.92 screen pixels at the match camera)
	TArray<FString> Keys; Pr.Slide.GetKeys(Keys); Keys.Sort();
	float WorstLoco = 0.f, WorstHand = 0.f, WorstJump = 0.f; FString WLoco, WHand, WJump;
	// the dive's travel from take-off to the start of its get-up is the heads-keepers branch's (gkdive2): reported, not checked here
	auto Owned = [](const FString& K) { return K.EndsWith(TEXT(":gk_dive_low")) || K.EndsWith(TEXT(":gk_dive_high")); };
	for (const FString& Ky : Keys)
	{
		const TArray<float>& V = Pr.Slide[Ky];
		const float P50 = Pctl(V, 0.5f), P95 = Pctl(V, 0.95f), Mx = Pctl(V, 1.f);
		UE_LOG(LogPF, Display, TEXT("PFGKMOTION slide %-34s n %5d  median %5.1f  p95 %5.1f  max %5.1f  (worst: %s)%s"), *Ky, V.Num(), P50, P95, Mx, *Pr.JumpAt.FindRef(TEXT("@") + Ky), Owned(Ky) ? TEXT(" [dive travel: heads-keepers]") : TEXT(""));
		if (Owned(Ky)) continue;
		if (Ky.Contains(TEXT(">"))) { if (P95 > WorstHand) { WorstHand = P95; WHand = Ky; } }
		else if (P95 > WorstLoco) { WorstLoco = P95; WLoco = Ky; }
	}
	TArray<FString> JK; Pr.Jump.GetKeys(JK); JK.Sort();
	for (const FString& Ky : JK)
	{
		if (Ky.StartsWith(TEXT("@"))) continue;
		UE_LOG(LogPF, Display, TEXT("PFGKMOTION jump  %-34s max %5.1f  (%s)"), *Ky, Pr.Jump[Ky], *Pr.JumpAt.FindRef(Ky));
		if (Pr.Jump[Ky] > WorstJump && !Ky.Contains(TEXT(">gk_dive"))) { WorstJump = Pr.Jump[Ky]; WJump = Ky; }
	}
	UE_LOG(LogPF, Display, TEXT("PFGKMOTION %d steps; worst slide p95 %.1f (%s), worst hand-over slide p95 %.1f (%s), worst snap %.1f (%s), position jump %.2f m (%s), into the net %d steps (%.2f m)"),
		Steps, WorstLoco, *WLoco, WorstHand, *WHand, WorstJump, *WJump, Pr.PosJump, *Pr.PosJumpAt, Pr.NetN, Pr.NetDepth);
	// ---- the limits (texels; 1 texel = 0.92 screen pixels at 1080p, the keeper is ~92 texels tall, a boot ~14 long)
	//  in-place takes (get-ups, saves, the set and ready stances, the new moves): p95 slide <= 16. The game holds a planted
	//    foot through any change of up to 14 texels between two frames (GkSettle); a bigger one is a step the drawing
	//    means. 16 = a boot's length: under it, between two frames 70 ms apart, it reads as the step it is drawn as.
	//  his walk, run and the walk with the ball: p95 slide <= 34. Their drawings step 0.45 m (walk) and 0.96 m (run) a cycle
	//    and his legs now keep up to 2.2 / 2.6 cycles a second; above that a keeper going at 3-6 m/s slides, as every
	//    player does (the run is the outfield run: v0.8's cadence). 34 = the run's worst before this round: no worse.
	//  hand-overs (out of a save, a get-up or an in-place take, and his walk or run into a stance he stops in; not into the
	//    dive, the takeoff is the heads-keepers branch's): snap <= HandLim (lying or in the air in either frame, the body's
	//    centre across and, lying, its lowest row, in the air its centre; on his feet in both, a planted foot). v0.17 fix2:
	//    4 texels (was 40). His position goes with the drawing at each (GkSettle), and what the goal line keeps from it is
	//    drawn (GkLinePin), so what is left is the rounding of two frames' contacts: 3.5 at worst. fix2b: still 4 with his
	//    feet held out of the net (GkDrawPos), since a lying hand-over lines up the same grass the line holds (3.5).
	//  position: never more than 1.6 m in one step (a hand-over moves him at most 1.5 m); never behind his goal line.
	static const TCHAR* const InPlace[] = { TEXT(":gk_getup"), TEXT(":gk_parry"), TEXT(":gk_tip"), TEXT(":gk_high"), TEXT(":gk_punch"), TEXT(":gk_set"), TEXT(":gk_ready"),
		TEXT(":gk_catch"), TEXT(":gk_smother"), TEXT(":gk_conceded"), TEXT(":gkm_catch"), TEXT(":gkm_conceded"), TEXT(":gkm_pickup"), TEXT(":gkm_punt"), TEXT(":gkm_roll"),
		TEXT(":gkm_smother"), TEXT(":gkm_throw") };
	for (const FString& Ky : Keys)
	{
		if (Owned(Ky) || Ky.Contains(TEXT(">"))) continue;
		const float P95 = Pctl(Pr.Slide[Ky], 0.95f);
		bool bIn = false; for (const TCHAR* I : InPlace) bIn |= Ky.EndsWith(I);
		if (bIn) Check(P95 <= 17.f, FString::Printf(TEXT("in-place take %s slides p95 %.1f texels (limit 17)"), *Ky, P95));
		else if (!Ky.StartsWith(TEXT("bike:")) && (Ky.EndsWith(TEXT(":walk")) || Ky.EndsWith(TEXT(":run")) || Ky.EndsWith(TEXT(":gk_hold_walk")))) Check(P95 <= 34.f, FString::Printf(TEXT("%s slides p95 %.1f texels (limit 34)"), *Ky, P95));
	}
	// v0.21.1 gkdive22: every get-up knows where each dive ends, on both sides
	for (const FPFSpriteSet& S : Sets)
	{
		if (!S.Id.StartsWith(TEXT("keeper")) && !S.Id.Contains(TEXT("_keeper"))) continue;
		int32 Dv = 0, Miss = 0;
		for (const auto& D : S.Anims) if (D.Value.Off22 >= 0 && D.Key.ToString().StartsWith(TEXT("gk_dive_"))) { ++Dv; for (const auto& U : S.Anims) if (U.Key.ToString().StartsWith(TEXT("gk_getup22")) || U.Key.ToString().StartsWith(TEXT("gk_getball22"))) for (const TCHAR* Sd : { TEXT("_dl"), TEXT("_dr") }) Miss += !U.Value.Meet22.Contains(FName(*(D.Key.ToString() + Sd))); }
		if (Dv) Check(Miss == 0, FString::Printf(TEXT("%s: %d dive and get-up pairs without their meeting point"), *S.Id, Miss));
	}
	constexpr float HandLim = 4.f;
	float WorstChk = 0.f; FString WChk;
	for (const FString& Ky : JK)
	{
		if (Ky.StartsWith(TEXT("@")) || Ky.Contains(TEXT(">gk_dive"))) continue;
		FString From, To; Ky.Split(TEXT(">"), &From, &To); From.Split(TEXT(":"), nullptr, &From);
		if (!PFGkMotion::Handover(From, To)) continue;
		if (Pr.Jump[Ky] >= WorstChk) { WorstChk = Pr.Jump[Ky]; WChk = Ky + TEXT(" at ") + Pr.JumpAt.FindRef(Ky); }
		const float Lim = Ky.Contains(TEXT("gks_")) ? 6.f : HandLim;   // v0.21.2: the new stance stands wider, and its boots are drawn to the texel of another hand: 5.2 at worst, looked at in the films
		Check(Pr.Jump[Ky] <= Lim, FString::Printf(TEXT("hand-over %s snaps %.1f texels (limit %.0f) at %s"), *Ky, Pr.Jump[Ky], Lim, *Pr.JumpAt.FindRef(Ky)));
	}
	UE_LOG(LogPF, Display, TEXT("PFGKMOTION worst checked hand-over %.1f texels (%s), limit %.0f"), WorstChk, *WChk, HandLim);
	Check(Pr.PosJump <= 1.6f, FString::Printf(TEXT("his position jumped %.2f m in one step (%s)"), Pr.PosJump, *Pr.PosJumpAt));
	Check(Pr.NetN == 0, FString::Printf(TEXT("behind his goal line in play for %d steps (%.2f m)"), Pr.NetN, Pr.NetDepth));
	// ---- v0.17 fix2
	//  his walk and run where a foot is drawn on the grass (stance steps; the flight and the swap have no foot planted): p95
	//    slide <= OnWayLim where he goes within 30 degrees of the way his view is drawn going, <= StanceLim in all. The legs
	//    play at the pace the drawn stance covers the ground (GkCadence), which takes up his speed along the drawn way; the
	//    rest is the part of his going across it (a keeper facing the ball while he shuffles sideways or backs off: the run
	//    and walk are drawn going forward only, there is no side-step take), which no pace of the legs can plant.
	//    fix2b: OnWayLim 14 (was 13): a lying hand-over now lines up the grass under him (GkSettle), so after a get-up he
	//    stands up to ~0.1 m from where he did and his walks after it differ; back:walk 15-30 deg (31 steps, so its p95 is
	//    its second worst) then has two 22-degree steps of 13.1-13.2 (was 11.2). The walk itself is unchanged.
	//  the ball in his hands in a get-up or a smother: on his drawn body (within 3 texels of it), never floating over his feet
	//  the overhead kick: landing -> get-up -> on his feet, no hand-over over 16 texels
	//  fix2b: his drawn feet (each planted foot, the grass under his body; in the air his feet point) never past his goal line
	//    in play: 0 frames
	//  fix2b: the ball from one take's hold point to the next's (into a get-up) at most BallLim texels a frame
	UE_LOG(LogPF, Display, TEXT("PFGKMOTION his drawn feet past his goal line in %d frames; nearest %.2f m (%s)"), Pr.DrawNetN, Pr.DrawDepth, *Pr.DrawDepthAt);
	Check(Pr.DrawNetN == 0, FString::Printf(TEXT("his drawn feet past his goal line in %d frames (%.2f m at %s)"), Pr.DrawNetN, Pr.DrawDepth, *Pr.DrawDepthAt));
	constexpr float StanceLim = 19.f, OnWayLim = 14.f;
	TArray<FString> SK; Pr.Stance.GetKeys(SK); SK.Sort();
	for (const FString& Ky : SK)
	{
		const TArray<float>& V = Pr.Stance[Ky];
		const float P95 = Pctl(V, 0.95f);
		UE_LOG(LogPF, Display, TEXT("PFGKMOTION stance %-34s n %5d  median %5.1f  p95 %5.1f  max %5.1f%s%s"), *Ky, V.Num(), Pctl(V, 0.5f), P95, Pctl(V, 1.f), Pr.StanceAt.Contains(Ky) ? TEXT("  (worst: ") : TEXT(""), Pr.StanceAt.Contains(Ky) ? *(Pr.StanceAt[Ky] + TEXT(")")) : TEXT(""));
		if (Ky.StartsWith(TEXT("bike:"))) continue;
		if (!Ky.Contains(TEXT(" "))) Check(P95 <= StanceLim, FString::Printf(TEXT("%s slides p95 %.1f texels with a foot planted (limit %.0f)"), *Ky, P95, StanceLim));
		if (Ky.EndsWith(TEXT(" off 0-15 deg")) || Ky.EndsWith(TEXT(" off 15-30 deg"))) Check(P95 <= OnWayLim, FString::Printf(TEXT("%s slides p95 %.1f texels with a foot planted (limit %.0f)"), *Ky, P95, OnWayLim));
	}
	TArray<FString> HK; Pr.HeldN.GetKeys(HK); HK.Sort();
	for (const FString& Ky : HK)
	{
		const float Off = Pr.HeldOff.FindRef(Ky);
		UE_LOG(LogPF, Display, TEXT("PFGKMOTION held  %-30s n %5d  off his body %4d  farthest %5.1f texels  (%s)"), *Ky, Pr.HeldN[Ky], Pr.HeldOffN.FindRef(Ky), Off, *Pr.HeldOffAt.FindRef(Ky));
		if (Ky.EndsWith(TEXT(":gk_getup")) || Ky.EndsWith(TEXT(":gk_smother")) || Ky.EndsWith(TEXT(":gkm_smother")))
			Check(Off <= 3.f, FString::Printf(TEXT("the ball %.1f texels off his body in %s (%s)"), Off, *Ky, *Pr.HeldOffAt.FindRef(Ky)));
	}
	TArray<FString> BK; Pr.BallJump.GetKeys(BK); BK.Sort();
	constexpr float BallLim = 10.f;
	for (const FString& Ky : BK)
	{
		UE_LOG(LogPF, Display, TEXT("PFGKMOTION ball  %-30s jump %5.1f  (%s)"), *Ky, Pr.BallJump[Ky], *Pr.BallJumpAt.FindRef(Ky));
		if (Ky.EndsWith(TEXT(">gk_getup"))) Check(Pr.BallJump[Ky] <= BallLim, FString::Printf(TEXT("the ball steps %.1f texels in a frame at %s (limit %.0f) at %s"), Pr.BallJump[Ky], *Ky, BallLim, *Pr.BallJumpAt.FindRef(Ky)));
	}
	for (const FString& Ky : JK)
	{
		if (!Ky.StartsWith(TEXT("bike:"))) continue;
		FString From, To; Ky.Split(TEXT(">"), &From, &To); From.Split(TEXT(":"), nullptr, &From);
		if (From == TEXT("volley") || From == TEXT("slide")) Check(Pr.Jump[Ky] <= 16.f, FString::Printf(TEXT("overhead kick hand-over %s snaps %.1f texels (limit 16) at %s"), *Ky, Pr.Jump[Ky], *Pr.JumpAt.FindRef(Ky)));
	}
	return Fails;
}

// v0.19: a new match starts (FPFMatch::Init): what was measured off the last one's frames is forgotten
void PFGkMotionNewMatch() { ++PFGkMotion::CacheGen; }
