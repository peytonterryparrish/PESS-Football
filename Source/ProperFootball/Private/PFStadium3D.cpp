// Proper Football - the 3D stadium (see PFStadium3D.h; the pixel-art materials are painted in PFStadium3DArt.cpp).
//
// One ground for every match: the grass and its markings, the goals and everyone on the pitch stay 2D; everything round
// them is a model in world metres (x along the pitch, y across, z up) drawn through the same parallel projection as the
// pitch (FPFProjection with heights scaled by HeightScale, exactly as the players and goals are drawn). The camera sits
// south and a little west of the pitch, looking down: the far (north) stand and the east end face it, the near (south)
// paddock and the west end are seen from behind.
//
//   pitch edge  A-frame advertising boards in 6 m units with gaps, photographers behind each goal
//   far stand   two tiers (20 + 12 rows), fascia, roof on columns with a lamp gantry, players' tunnel, vomitories,
//               aisles every 14 seats, banners on the wall, a brick end screen up to the roof
//   east end    18 rows under a roof with the big screen on it (score and clock, live), the away fans in its north half
//   west end    18 rows, an open kop seen from behind, finished with a brick side wall and coping that follow the rake
//   near side   the backs of the boards, dugouts and a shallow 8-row paddock seen from behind, kept low so it never
//               hides play
//   outside     floodlight pylons behind the far corners, a paved concourse, streets with terraced houses, trees and a
//               car park
//
// Every face is culled against the view direction, lit flat from one sun and textured in texels locked to the world
// (48 per metre along x, 32 along y and z, so a texel is about one sprite pixel on screen in every direction); faces,
// fans and sprites are emitted in painter's order by construction (rows back to front for the stands facing the camera,
// front to back for those seen from behind; along a row from the far end), so one nearest-sampled triangle list per
// layer draws the whole ground. The projected geometry is cached in atlas pixels; a frame only offsets, scales and culls.
#include "PFStadium3D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "PFStadiumKit.h"
#include "PFFans19.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "BatchedElements.h"
#include "Async/ParallelFor.h"
#include "Misc/FileHelper.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Modules/ModuleManager.h"
#include "UnrealClient.h"
#include "HAL/PlatformMisc.h"


namespace
{
	FLinearColor Lin(int32 R, int32 G, int32 B) { return FLinearColor::FromSRGBColor(FColor(uint8(R), uint8(G), uint8(B))); }

	// a stand's local frame: world = U * u + W * w + Z * z (w grows away from the pitch)
	using FFr = FPFFr; using FRow = FPFRow;   // v0.19: PFStadiumKit.h
	const FFr FarF{ FVector(1, 0, 0), FVector(0, 1, 0) };
	const FFr NearF{ FVector(1, 0, 0), FVector(0, -1, 0) };
	const FFr EastF{ FVector(0, 1, 0), FVector(1, 0, 0) };
	const FFr WestF{ FVector(0, 1, 0), FVector(-1, 0, 0) };
	const FVector NToPitch(0, -1, 0), NOut(0, 1, 0), NUp(0, 0, 1), NUNeg(-1, 0, 0), NUPos(1, 0, 0);

	FString GTourStage = TEXT("Daylight");   // for the tour's screenshot names

	// texels per metre along a world direction: x is drawn wider on screen than y and z
	float Dens(const FVector& D) { return FMath::Abs(D.X) > 0.7f ? 48.f : 32.f; }

	// convex polygon clip against s or t >= / <= a value (Sutherland-Hodgman)
	void Clip(TArray<FVector2D>& P, int32 Axis, double V, bool bKeepGreater)
	{
		if (P.Num() < 3) return;
		TArray<FVector2D> O;
		for (int32 i = 0; i < P.Num(); ++i)
		{
			const FVector2D A = P[i], B = P[(i + 1) % P.Num()];
			const double Da = (Axis ? A.Y : A.X) - V, Db = (Axis ? B.Y : B.X) - V;
			const bool Ia = bKeepGreater ? Da >= 0 : Da <= 0, Ib = bKeepGreater ? Db >= 0 : Db <= 0;
			if (Ia) O.Add(A);
			if (Ia != Ib) { const double T = Da / (Da - Db); O.Add(A + (B - A) * T); }
		}
		P = MoveTemp(O);
	}
}

const FVector FPFStadKit::NToPitch(0, -1, 0), FPFStadKit::NOut(0, 1, 0), FPFStadKit::NUp(0, 0, 1), FPFStadKit::NUNeg(-1, 0, 0), FPFStadKit::NUPos(1, 0, 0);

// ------------------------------------------------------------------------------------------------ the sheet
// The home club's supporter sheet (GameData/Fans/<slug>.png: 20 fans x 8 rows of 64 x 80 cells - seated, standing, three
// cheer and three "no!" frames) plus the same 8 rows seen from behind, derived here: the head becomes the back of the
// head (hair, hat or bald crown), and a seated fan loses what is below the hips (his legs go away from the camera, under
// the seat). The stadium's materials are painted beside and below them (PaintMaterials).
//
// v0.17 (-pffans2, the owner: "make sure they're watching the actual game"): a Fans2 sheet has 16 rows, its own back
// views painted from behind in rows 8-15 (Tools/coupe/fans2.py backs: the back of the head and of the jacket, no face,
// hands or knees), and they are used as they are; deriving them from the front art left those fans' faces, scarves and
// hands on, so the near stand and the west end looked turned round. -pfoldbacks puts the old way back (before / after
// captures).
bool FPFStadium3D::bAuditSheet = false;

namespace
{
	bool Skinish(const FColor& C)
	{
		const int32 Mx = FMath::Max3(C.R, C.G, C.B), Mn = FMath::Min3(C.R, C.G, C.B);
		const float S = float(Mx - Mn) / FMath::Max(Mx, 1);
		return C.R > C.G && C.G >= C.B && C.R - C.B > 35 && Mx > 70 && S > 0.18f && S < 0.8f;
	}
	int32 Diff3(const FColor& A, const FColor& B) { return FMath::Abs(A.R - B.R) + FMath::Abs(A.G - B.G) + FMath::Abs(A.B - B.B); }
}

// the back cells against their front cells (the same test as Tools/coupe/fans2.py check): his idle face (the skin in the
// middle of his head, 5 to 12 rows under its top), found in the frame by matching his idle head, must be at least 3 parts
// in 4 gone from the back cell where most of it shows in front; a seated fan from behind has nothing under his seat
void FPFStadium3D::AuditBackCells(const TArray<FColor>& Px)
{
	FCrowdAudit& A = CrowdAudit;
	for (int32 r = 0; r < FrontRows; ++r)
		for (int32 f = 0; f < 20; ++f)
		{
			auto At = [&](int32 Row, int32 x, int32 y) -> const FColor& { return Px[(Row * CellH + y) * SheetW + f * 64 + x]; };
			const int32 Ir = r == 0 ? 0 : 1, Br = FrontRows + r;
			auto Op = [&](int32 Row, int32 x, int32 y) { return x >= 0 && x < 64 && y >= 0 && y < CellH && At(Row, x, y).A >= 128; };
			if (r == 0)
			{
				++A.SeatedCells;
				bool bBelow = false;
				for (int32 y = 66; y < CellH && !bBelow; ++y) for (int32 x = 0; x < 64; ++x) if (Op(Br, x, y)) { bBelow = true; break; }
				A.BelowSeat += bBelow;
			}
			int32 Top = -1;
			for (int32 y = 0; y < CellH && Top < 0; ++y) for (int32 x = 0; x < 64; ++x) if (Op(Ir, x, y)) { Top = y; break; }
			if (Top < 0) continue;
			int32 X0 = 64, X1 = -1;
			for (int32 y = Top + 1; y < FMath::Min(Top + 8, CellH); ++y) for (int32 x = 0; x < 64; ++x) if (Op(Ir, x, y)) { X0 = FMath::Min(X0, x); X1 = FMath::Max(X1, x); }
			if (X1 < X0) continue;
			TArray<FIntPoint, TInlineAllocator<256>> Box, Face;
			const float Mid = (X0 + X1) * 0.5f, Hw = FMath::Max(2.f, (X1 - X0) * 0.32f);
			for (int32 y = Top; y < FMath::Min(Top + 13, CellH); ++y)
				for (int32 x = FMath::Max(0, X0 - 1); x <= FMath::Min(63, X1 + 1); ++x)
				{
					if (!Op(Ir, x, y)) continue;
					Box.Add(FIntPoint(x, y));
					const bool bEdge = !Op(Ir, x - 1, y) || !Op(Ir, x + 1, y) || !Op(Ir, x, y - 1) || !Op(Ir, x, y + 1);
					if (y >= Top + 5 && !bEdge && FMath::Abs(x - Mid) <= Hw && Skinish(At(Ir, x, y))) Face.Add(FIntPoint(x, y));
				}
			if (Face.Num() == 0) continue;
			int32 Dx = 0, Dy = 0;
			if (r > 1)
			{
				double Best = 1e30;
				for (int32 dy = -8; dy <= 4; ++dy)
					for (int32 dx = -4; dx <= 4; ++dx)
					{
						int32 Ok = 0; double D = 0;
						for (const FIntPoint& P : Box)
						{
							const int32 x = P.X + dx, y = P.Y + dy;
							if (x < 0 || x >= 64 || y < 0 || y >= CellH) continue;
							++Ok; D += Op(r, x, y) ? Diff3(At(r, x, y), At(Ir, P.X, P.Y)) : 400;
						}
						if (Ok < Box.Num() * 0.8) continue;
						const double Sc = D / Ok + 1.5 * (FMath::Abs(dx) + FMath::Abs(dy));
						if (Sc < Best) { Best = Sc; Dx = dx; Dy = dy; }
					}
			}
			int32 N = 0, Changed = 0;
			for (const FIntPoint& P : Face)
			{
				const int32 x = P.X + Dx, y = P.Y + Dy;
				if (!Op(r, x, y) || Diff3(At(r, x, y), At(Ir, P.X, P.Y)) >= 48) continue;
				++N;
				Changed += !Op(Br, x, y) || Diff3(At(Br, x, y), At(r, x, y)) > 24;
			}
			if (N < FMath::Max(12.f, 0.4f * Face.Num())) continue;
			++A.FaceCells;
			if (Changed < 0.75f * N) ++A.FaceLeft;
		}
}

bool FPFStadium3D::BuildSheet(const FString& Rel, const FColor& Seat, const FColor& SeatTrim, bool bNight, bool bSunset)
{
	TArray<uint8> Bytes;
	FString Use = Rel;
	if (!FFileHelper::LoadFileToArray(Bytes, *PF::DataPath(Use))) { Use = TEXT("GameData/Fans/fans.png"); if (!FFileHelper::LoadFileToArray(Bytes, *PF::DataPath(Use))) return false; }
	IImageWrapperModule& IWM = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	TSharedPtr<IImageWrapper> Wr = IWM.CreateImageWrapper(EImageFormat::PNG);
	TArray<uint8> Raw;
	if (!Wr.IsValid() || !Wr->SetCompressed(Bytes.GetData(), Bytes.Num()) || !Wr->GetRaw(ERGBFormat::BGRA, 8, Raw)) return false;
	const int32 SW = Wr->GetWidth(), SH = Wr->GetHeight();
	const bool bFans2Sheet = Use.Contains(TEXT("GameData/Fans2/"));
	static const bool bOldBacks = FParse::Param(FCommandLine::Get(), TEXT("pfoldbacks"));
	const int32 SrcCH = (SH % 80 == 0 && SH / 80 >= 2) ? 80 : 64;
	FrontRows = FMath::Clamp(SH / SrcCH, 1, 8);
	CellH = 80;
	SheetW = 4096;   // v0.19: the right half: the supporters turned to the pitch, and the new materials (was 2048)
	SheetH = 2048;
	// a Fans2 sheet with its back views: 8 front rows + 8 back rows of 80, copied as they are
	const bool bBaked = bFans2Sheet && !bOldBacks && SrcCH == 80 && FrontRows == 8 && SH / SrcCH >= 16;
	const int32 CopyRows = bBaked ? FrontRows * 2 : FrontRows;
	bRearSeats = bFans2Sheet && !bOldBacks;
	CrowdAudit = FCrowdAudit();
	CrowdAudit.bFans2 = bFans2Sheet; CrowdAudit.bBaked = bBaked;
	TArray<FColor> Px; Px.SetNumZeroed(SheetW * SheetH);
	const FColor* Src = reinterpret_cast<const FColor*>(Raw.GetData());
	for (int32 r = 0; r < CopyRows; ++r)
		for (int32 y = 0; y < SrcCH; ++y)
			for (int32 x = 0; x < FMath::Min(SW, 64 * 20); ++x)
				Px[(r * CellH + (CellH - SrcCH) + y) * SheetW + x] = Src[(r * SrcCH + y) * SW + x];
	// v0.17 candidate (-pffans2): the away nation's own supporters in the away end's two fan slots (5 and 8)
	TArray<uint8> AR;
	const FColor* As = nullptr;
	if (!AwaySheetRel.IsEmpty())
	{
		TArray<uint8> AB;
		TSharedPtr<IImageWrapper> Aw = IWM.CreateImageWrapper(EImageFormat::PNG);
		if (FFileHelper::LoadFileToArray(AB, *PF::DataPath(AwaySheetRel)) && Aw.IsValid() && Aw->SetCompressed(AB.GetData(), AB.Num()) && Aw->GetRaw(ERGBFormat::BGRA, 8, AR)
			&& Aw->GetWidth() == SW && Aw->GetHeight() == SH)
		{
			As = reinterpret_cast<const FColor*>(AR.GetData());
			// v0.19 (switch fans19): six of the away nation's supporters instead of two (slots 11, 14, 2 and 17 as well)
			static const int32 Slots[6] = { 5, 8, 11, 14, 2, 17 };
			AwaySlots = PFFans19::On() ? 6 : 2;
			for (int32 k = 0; k < AwaySlots; ++k)
				for (int32 r = 0, f = Slots[k]; r < CopyRows; ++r)   // their back views too
					for (int32 y = 0; y < SrcCH; ++y)
						for (int32 x = f * 64; x < FMath::Min(SW, f * 64 + 64); ++x)
							Px[(r * CellH + (CellH - SrcCH) + y) * SheetW + x] = As[(r * SrcCH + y) * SW + x];
			UE_LOG(LogPF, Log, TEXT("PF stadium3d: away end fans from %s"), *AwaySheetRel);
		}
	}
	for (int32 r = 0; r < FrontRows && !bBaked; ++r)
		for (int32 f = 0; f < 20; ++f)
		{
			const int32 X0 = f * 64, Y0 = (FrontRows + r) * CellH, S0 = r * CellH;
			auto At = [&](int32 x, int32 y) -> FColor& { return Px[(Y0 + y) * SheetW + X0 + FMath::Clamp(x, 0, 63)]; };
			for (int32 y = 0; y < CellH; ++y) for (int32 x = 0; x < 64; ++x) At(x, y) = Px[(S0 + y) * SheetW + X0 + x];
			if (r == 0) for (int32 y = 66; y < CellH; ++y) for (int32 x = 0; x < 64; ++x) At(x, y) = FColor(0, 0, 0, 0);   // seated: no legs
			int32 Top = -1, Sh = -1;
			for (int32 y = 0; y < CellH && Sh < 0; ++y)
			{
				int32 N = 0; for (int32 x = 24; x < 40; ++x) N += At(x, y).A > 128;
				if (N > 0 && Top < 0) Top = y;
				if (Top >= 0 && N >= 14) Sh = y;
			}
			if (Top < 0 || Sh < 0 || Sh - Top > 18) continue;
			FColor Hair(60, 40, 30, 255); int32 Best = 1 << 30;
			TArray<TPair<int32, FColor>, TInlineAllocator<64>> Crown;
			for (int32 y = Top; y < FMath::Min(Top + 3, Sh); ++y)
				for (int32 x = 24; x < 40; ++x)
				{
					const FColor& Cc = At(x, y);
					const int32 L = Cc.R * 3 + Cc.G * 6 + Cc.B;
					if (Cc.A > 128 && L < Best) { Best = L; Hair = Cc; }
					if (Cc.A > 128) Crown.Add(TPair<int32, FColor>(L, Cc));
				}
			// v0.17 candidate (-pffans2): those fans have a dark rim round the figure, so the darkest crown pixel is the rim;
			// their hair is the crown's upper shades (two thirds of the way up from the darkest)
			if (bFans2Sheet && Crown.Num()) { Crown.Sort([](const TPair<int32, FColor>& A, const TPair<int32, FColor>& B) { return A.Key < B.Key; }); Hair = Crown[Crown.Num() * 2 / 3].Value; }
			for (int32 y = Top; y < Sh - 1; ++y)
				for (int32 x = 22; x < 42; ++x)
				{
					FColor& Cc = At(x, y);
					if (Cc.A <= 128) continue;
					const bool bEdge = At(x - 1, y).A <= 128 || At(x + 1, y).A <= 128 || (y > 0 && At(x, y - 1).A <= 128);
					const float K = bEdge ? 0.72f : (x >= 32 ? 0.9f : 1.f);
					Cc = FColor(uint8(Hair.R * K), uint8(Hair.G * K), uint8(Hair.B * K), 255);
				}
		}
	// v0.19: from behind, a man with his hands clasped or a scarf down his chest showed both through his back
	uint32 Cleaned[20] = {};
	if (bBaked && !PFFans19::OldEnds()) CrowdAudit.BackFixed = PFFans19::CleanBacks(Px, SheetW, FrontRows, Cleaned);
	// v0.19: the ends' supporters turned to the pitch: 8 rows looking to screen-left (64 degrees off the camera: the east
	// end), 8 rows from behind looking to screen-right (122, the west end's own angle is 115)
	bTurned = !PFFans19::OldEnds() && FrontRows >= 2;
	if (bTurned)
		for (int32 r = 0; r < FrontRows; ++r)
			for (int32 f = 0; f < 20; ++f)
			{
				const FColor *Fc = &Px[r * CellH * SheetW + f * 64], *Bc = &Px[(FrontRows + r) * CellH * SheetW + f * 64];
				PFFans19::Turn(Fc, SheetW, Bc, SheetW, &Px[r * CellH * SheetW + 2048 + f * 64], SheetW, 64.f, true, r == 0);
				PFFans19::Turn(Fc, SheetW, Bc, SheetW, &Px[(8 + r) * CellH * SheetW + 2048 + f * 64], SheetW, 122.f, false, r == 0);
			}
	PaintMaterials(Px, Seat, SeatTrim, bNight, bSunset);
	if (bAuditSheet)
	{
		// the round test: the back views drawn are the sheet's own (home, or the away sheet's in the away end's two slots),
		// texel for texel, and none of them shows a face
		if (bBaked)
			for (int32 r = FrontRows; r < CopyRows; ++r)
				for (int32 y = 0; y < CellH; ++y)
					for (int32 x = 0; x < 64 * 20; ++x)
					{
						const FColor* S = (As && (x / 64 == 5 || x / 64 == 8 || (AwaySlots == 6 && (x / 64 == 11 || x / 64 == 14 || x / 64 == 2 || x / 64 == 17)))) ? As : Src;
						const FColor &P = Px[(r * CellH + y) * SheetW + x], &Q = S[(r * CellH + y) * SW + x];
						// v0.19: a cleaned back may differ inside the jacket only; its outline, and every other cell, texel for texel
						const bool bMay = (Cleaned[x / 64] >> (r - FrontRows) & 1) && (x % 64) >= 21 && (x % 64) < 43 && P.A == Q.A;
						CrowdAudit.BakedDiff += P != Q && !bMay;
					}
		AuditBackCells(Px);
	}

	// dev hook: -pfsheetdump writes the finished sheet (raw BGRA, SheetW x SheetH) for a look at the tiles
	if (FString Dump; FParse::Value(FCommandLine::Get(), TEXT("pfsheetdump="), Dump)) FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(Px.GetData()), Px.Num() * 4), *Dump);

	UTexture2D* T = UTexture2D::CreateTransient(SheetW, SheetH, PF_B8G8R8A8);
	if (!T) return false;
	T->Filter = TF_Nearest; T->SRGB = true; T->NeverStream = true; T->LODGroup = TEXTUREGROUP_Pixels2D;
	T->AddressX = TA_Clamp; T->AddressY = TA_Clamp;
	FMemory::Memcpy(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), Px.GetData(), Px.Num() * 4);
	T->GetPlatformData()->Mips[0].BulkData.Unlock();
	T->UpdateResource();
	Sheet = T;

	UTexture2D* G = UTexture2D::CreateTransient(1, 1, PF_B8G8R8A8);
	if (G)
	{
		const FColor Gc(60, 160, 60, 255);
		FMemory::Memcpy(G->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), &Gc, 4);
		G->GetPlatformData()->Mips[0].BulkData.Unlock();
		G->Filter = TF_Nearest; G->NeverStream = true; G->UpdateResource();
	}
	Green = G;
	UE_LOG(LogPF, Log, TEXT("PF stadium3d sheet %s: %d front rows + back views (%s), %d materials"), *Use, FrontRows, bBaked ? TEXT("the sheet's own") : TEXT("derived"), Tiles.Num());
	return true;
}

void FPFStadium3D::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(Sheet);
	Collector.AddReferencedObject(Green);
	Collector.AddReferencedObject(GlowTex);
}

// ------------------------------------------------------------------------------------------------ the model
void FPFStadium3D::Build(const FPFProjection& Pv, const FString& FanSheetRel, const FLinearColor& HomeShirt, const FLinearColor& HomeTrim, const FString& Stage, uint32 Seed)
{
	const bool bNight = Stage.StartsWith(TEXT("Floodlit")), bSunset = Stage == TEXT("Sunset");
	// the seats and fascia take the home colour (kit colours are sRGB codes in 0..1); a white or pale kit seats its
	// fans in its trim, or a slate blue
	auto Code = [](const FLinearColor& C) { return FColor(uint8(FMath::Clamp(C.R, 0.f, 1.f) * 255), uint8(FMath::Clamp(C.G, 0.f, 1.f) * 255), uint8(FMath::Clamp(C.B, 0.f, 1.f) * 255), 255); };
	auto Luma = [](const FColor& C) { return (C.R * 0.3f + C.G * 0.59f + C.B * 0.11f) / 255.f; };
	FColor Seat = Code(HomeShirt), Trim = Code(HomeTrim);
	ScarfA = FLinearColor(Code(HomeShirt)); ScarfB = FLinearColor(Code(HomeTrim));   // v0.10.3: the scarves held up at a goal
	if (Luma(Seat) > 0.7f) Seat = (Luma(Trim) < 0.55f && Luma(Trim) > 0.08f) ? Trim : FColor(64, 76, 104);
	if (Luma(Seat) < 0.08f) Seat = FColor(58, 60, 70);
	{ const float L = Luma(Seat) * 255.f; Seat = FColor(uint8(FMath::Lerp(L, float(Seat.R), 0.85f)), uint8(FMath::Lerp(L, float(Seat.G), 0.85f)), uint8(FMath::Lerp(L, float(Seat.B), 0.85f)), 255); }
	if (FMath::Abs(Luma(Trim) - Luma(Seat)) < 0.15f) Trim = Luma(Seat) > 0.5f ? FColor(30, 30, 36) : FColor(236, 236, 230);
	GTourStage = Stage;
	if (!Sheet && !BuildSheet(FanSheetRel, Seat, Trim, bNight, bSunset)) { UE_LOG(LogPF, Warning, TEXT("PF stadium3d: no fan sheet")); return; }
	for (TArray<FOp>& L : Ops) L.Reset();
	const bool bVw = Vw.Key != 0; WV.Reset();   // v0.28
	Fans.Reset(); Screens.Reset(); Sprites.Reset(); Live.Reset(); Protos.Reset(); Glows.Reset();
	{
		FCrowdAudit& A = CrowdAudit;
		A.Seats = A.SeatWrongSide = A.SeatHidden = A.SeatWrongMat = 0;
		for (int32 s = 0; s < 4; ++s) { A.StandFans[s] = A.WrongView[s] = 0; A.bSeenFromBehind[s] = false; A.FaceErr[s] = 0.f; }
		A.OffSeat = 0;
	}
	BuiltAz = Pv.Az;
	AtlasPerSpritePx = Pv.Az.Size() * 1.82f / 64.f;
	PF::FRng Rng(Seed ^ 0x5EA75u);

	// the view direction (into the scene): Ax*vx + Ay*vy - Az = 0 with vz = -1
	const double Det = Pv.Ax.X * Pv.Ay.Y - Pv.Ay.X * Pv.Ax.Y;
	const FVector V((Pv.Az.X * Pv.Ay.Y - Pv.Ay.X * Pv.Az.Y) / Det, (Pv.Ax.X * Pv.Az.Y - Pv.Az.X * Pv.Ax.Y) / Det, -1.0);
	FVector Vc = V; bool bEyeOff = false; auto Eyes = [&](const FVector& W) { if (bVw && Vw.bPersp && !bEyeOff) Vc = W - Vw.Eye; };   // v0.28: near by, which faces show depends on where they stand
	auto KeepW = [&](FOp& Op, const TArray<FVector, TInlineAllocator<4>>& W) { if (!bVw) return; FW4 F; for (int32 i = 0; i < 4; ++i) F.P[i] = FVector3f(W[FMath::Min(i, W.Num() - 1)]); Op.Wi = WV.Add(F); };
	const FVector Sun = FVector(-0.35, -0.5, 0.8).GetSafeNormal();   // from the upper left, like the players' shadows
	// the ground under its floodlights at night, the town round it in the dark; a warm low sun in the evening
	const FLinearColor StandTint = (bNight ? FLinearColor(0.70f, 0.72f, 0.86f) : bSunset ? FLinearColor(1.0f, 0.86f, 0.74f) : FLinearColor::White) * WeatherLight();
	const FLinearColor TownTint = bNight ? FLinearColor(0.26f, 0.28f, 0.40f) : StandTint;
	const FLinearColor ConcourseTint = bNight ? FLinearColor(0.42f, 0.44f, 0.56f) : StandTint;
	FLinearColor Tint = StandTint;
	const FLinearColor One = FLinearColor::White;

	int32 Layer = LStands;
	enum { FitS = 1, FitT = 2, FlipS = 4, Unlit = 8, FlipT = 16 };
	const bool bFans19 = PFFans19::On();
	auto AwayFan = [this](int32 Fi) { return Fi == 5 || Fi == 8 || (AwaySlots == 6 && (Fi == 11 || Fi == 14 || Fi == 2 || Fi == 17)); };
	auto HomePick = [&]() -> uint8 { uint8 Fp; do Fp = uint8(Rng.Int(20)); while (AwayFan(Fp)); return Fp; };
	auto PushPiece = [&](const FFr& F, const FVector* L, const FVector2D* Uv, int32 N, const FLinearColor& Col)
	{
		for (int32 i = 1; i + 1 < N; i += 2)
		{
			FOp Op; Op.Kind = KFace; Op.N = i + 2 < N ? 4 : 3;
			const int32 Ix[4] = { 0, i, i + 1, i + 2 < N ? i + 2 : i + 1 };
			Op.Lo = FVector2f(1e9f, 1e9f); Op.Hi = FVector2f(-1e9f, -1e9f);
			for (int32 k = 0; k < 4; ++k)
			{
				const FVector2D A = Pv.ToAtlas(F.At(L[Ix[k]]));
				Op.P[k] = FVector2f(A);
				Op.UV[k] = FVector2f(float(Uv[Ix[k]].X / SheetW), float(Uv[Ix[k]].Y / SheetH));
				Op.Lo = FVector2f(FMath::Min(Op.Lo.X, float(A.X)), FMath::Min(Op.Lo.Y, float(A.Y)));
				Op.Hi = FVector2f(FMath::Max(Op.Hi.X, float(A.X)), FMath::Max(Op.Hi.Y, float(A.Y)));
			}
			if (bVw) KeepW(Op, { F.At(L[Ix[0]]), F.At(L[Ix[1]]), F.At(L[Ix[2]]), F.At(L[Ix[3]]) });
			Op.Col = Col; Op.Col.A = 1.f;
			Ops[Layer].Add(Op);
		}
	};
	auto Light = [&](const FFr& F, const FVector& NL, const FLinearColor& Mul, float Shade, int32 Fl, bool& bVisible) -> FLinearColor
	{
		const FVector Nw = F.Dir(NL).GetSafeNormal();
		bVisible = FVector::DotProduct(Nw, Vc) < -1e-3;
		if (Fl & Unlit) return Mul;
		const float L = (0.6f + 0.4f * FMath::Max(0.f, float(FVector::DotProduct(Nw, Sun)))) * Shade;
		return Mul * Tint * L;
	};
	// a textured planar polygon: local point = Base + Sd * s + Td * t for (s, t) in Poly; the material tiles in texels
	// locked to s and t (so neighbouring faces line up), or is stretched over the polygon (FitS / FitT)
	auto TPoly = [&](const FFr& F, const FVector& Base, const FVector& Sd, const FVector& Td, const TArray<FVector2D>& Poly, const FVector& NL, int32 M, const FLinearColor& Mul, float Shade, int32 Fl)
	{
		if (bVw && Poly.Num()) { FVector2D Mid(0, 0); for (const FVector2D& P : Poly) Mid += P / double(Poly.Num()); Eyes(F.At(Base + Sd * Mid.X + Td * Mid.Y)); }
		bool bVis; const FLinearColor Col = Light(F, NL, Mul, Shade, Fl, bVis);
		if (!bVis || Poly.Num() < 3) return;
		if (M == MWhite) Fl |= FitS | FitT;   // a flat colour never needs tiling
		const FTile& T = Tiles[M];
		const double Ds = Dens(F.Dir(Sd)), Dt = Dens(F.Dir(Td));
		FVector2D Mn(1e18, 1e18), Mx(-1e18, -1e18);
		for (const FVector2D& P : Poly) { Mn = FVector2D(FMath::Min(Mn.X, P.X), FMath::Min(Mn.Y, P.Y)); Mx = FVector2D(FMath::Max(Mx.X, P.X), FMath::Max(Mx.Y, P.Y)); }
		const double Ps = T.W / Ds, Pt = T.H / Dt;
		const int32 S0 = (Fl & FitS) ? 0 : FMath::FloorToInt(Mn.X / Ps + 1e-6), S1 = (Fl & FitS) ? 0 : FMath::CeilToInt(Mx.X / Ps - 1e-6) - 1;
		const int32 T0 = (Fl & FitT) ? 0 : FMath::FloorToInt(Mn.Y / Pt + 1e-6), T1 = (Fl & FitT) ? 0 : FMath::CeilToInt(Mx.Y / Pt - 1e-6) - 1;
		for (int32 a = S0; a <= FMath::Max(S0, S1); ++a)
			for (int32 b = T0; b <= FMath::Max(T0, T1); ++b)
			{
				TArray<FVector2D> C = Poly;
				if (!(Fl & FitS)) { Clip(C, 0, a * Ps, true); Clip(C, 0, (a + 1) * Ps, false); }
				if (!(Fl & FitT)) { Clip(C, 1, b * Pt, true); Clip(C, 1, (b + 1) * Pt, false); }
				if (C.Num() < 3) continue;
				FVector L[16]; FVector2D Uv[16];
				const int32 N = FMath::Min(C.Num(), 16);
				for (int32 i = 0; i < N; ++i)
				{
					const FVector2D& P = C[i];
					L[i] = Base + Sd * P.X + Td * P.Y;
					double U = (Fl & FitS) ? (Mx.X > Mn.X ? (P.X - Mn.X) / (Mx.X - Mn.X) * T.W : 0.0) : (P.X - a * Ps) * Ds;
					double W = (Fl & FitT) ? (Mx.Y > Mn.Y ? (P.Y - Mn.Y) / (Mx.Y - Mn.Y) * T.H : 0.0) : (P.Y - b * Pt) * Dt;
					if (Fl & FlipS) U = T.W - U;
					if (Fl & FlipT) W = T.H - W;
					Uv[i] = FVector2D(T.X + FMath::Clamp(U, 0.0, double(T.W)), T.Y + FMath::Clamp(W, 0.0, double(T.H)));
				}
				PushPiece(F, L, Uv, N, Col);
			}
	};
	auto RectP = [](double s0, double s1, double t0, double t1) { return TArray<FVector2D>{ FVector2D(s0, t0), FVector2D(s1, t0), FVector2D(s1, t1), FVector2D(s0, t1) }; };
	// a vertical face across u at w (z0..z1); texture rows count down from the top (bGlobalT: from world z, so courses
	// of brick line up across faces)
	auto VT = [&](const FFr& F, float w, float u0, float u1, float z0, float z1, const FVector& N, int32 M, int32 Fl = 0, const FLinearColor& Mul = FLinearColor::White, float Shade = 1.f, bool bGlobalT = false)
	{
		if (bGlobalT) TPoly(F, FVector(0, w, 0), FVector(1, 0, 0), FVector(0, 0, -1), RectP(u0, u1, -z1, -z0), N, M, Mul, Shade, Fl);
		else TPoly(F, FVector(0, w, z1), FVector(1, 0, 0), FVector(0, 0, -1), RectP(u0, u1, 0, z1 - z0), N, M, Mul, Shade, Fl);
	};
	// a horizontal face at z (u0..u1, w0..w1); texture rows from w0 (bGlobalT: from w = 0)
	auto HT = [&](const FFr& F, float z, float u0, float u1, float w0, float w1, int32 M, int32 Fl = 0, const FLinearColor& Mul = FLinearColor::White, float Shade = 1.f, bool bGlobalT = false)
	{
		if (bGlobalT) TPoly(F, FVector(0, 0, z), FVector(1, 0, 0), FVector(0, 1, 0), RectP(u0, u1, w0, w1), NUp, M, Mul, Shade, Fl);
		else TPoly(F, FVector(0, w0, z), FVector(1, 0, 0), FVector(0, 1, 0), RectP(u0, u1, 0, w1 - w0), NUp, M, Mul, Shade, Fl);
	};
	// an end face at u (w0..w1, z0..z1), texture locked to the world
	auto ET = [&](const FFr& F, float u, float w0, float w1, float z0, float z1, const FVector& N, int32 M, int32 Fl = 0, const FLinearColor& Mul = FLinearColor::White, float Shade = 1.f)
	{ TPoly(F, FVector(u, 0, 0), FVector(0, 1, 0), FVector(0, 0, -1), RectP(w0, w1, -z1, -z0), N, M, Mul, Shade, Fl); };
	auto Box = [&](const FFr& F, float u0, float u1, float w0, float w1, float z0, float z1, int32 MFront, int32 MSide, int32 MTop, int32 FlF, int32 FlS, int32 FlT, const FLinearColor& Mul = FLinearColor::White)
	{
		// the faces that can be seen are drawn back to front: rear, far end, near end, front, top
		VT(F, w1, u0, u1, z0, z1, NOut, MSide, FlS, Mul);
		ET(F, u1, w0, w1, z0, z1, NUPos, MSide, FlS, Mul);
		ET(F, u0, w0, w1, z0, z1, NUNeg, MSide, FlS, Mul);
		VT(F, w0, u0, u1, z0, z1, NToPitch, MFront, FlF, Mul);
		HT(F, z1, u0, u1, w0, w1, MTop, FlT, Mul);
	};
	auto Solid = [&](const FFr& F, const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& N, const FLinearColor& Col, float Shade = 1.f, int32 Fl = 0)
	{
		if (bVw) Eyes(F.At((A + B + C + D) * 0.25));
		bool bVis; const FLinearColor Cc = Light(F, N, Col, Shade, Fl, bVis);
		if (!bVis) return;
		const FTile& T = Tiles[MWhite];
		const FVector L[4] = { A, B, C, D };
		const FVector2D U(T.X + 4, T.Y + 4), Uv[4] = { U, U, U, U };
		PushPiece(F, L, Uv, 4, Cc);
	};
	auto AddSprite = [&](const FVector& World, int32 Tile, bool bFlip)
	{
		FSprite Sp; Sp.Feet = FVector2f(Pv.ToAtlas(World)); Sp.Tile = Tile; Sp.bFlip = bFlip; Sp.Hash = Rng.Next();
		FOp Op; Op.Kind = KSprite; Op.Idx = Sprites.Add(Sp);
		const float S = AtlasPerSpritePx;
		Op.Lo = FVector2f(Sp.Feet.X - 34.f * S, Sp.Feet.Y - 66.f * S); Op.Hi = FVector2f(Sp.Feet.X + 34.f * S, Sp.Feet.Y + 2.f);
		Op.Col = FLinearColor::White;   // lit by the crowd's light, like the fans
		if (bVw) KeepW(Op, { World });
		Ops[Layer].Add(Op);
	};

	// v0.19 (switch fans19): the press and the stewards in their own light. N is drawn either way, so the grounds stay as they were
	auto PhotoTile = [&](int32 N, bool bEast) { return PFFans19::On() && Tiles[MCrew0].H == 80 ? MCrew0 + (N % 3) * 2 + (bEast ? 0 : 1) : MPhoto0 + N; };
	auto Stewards = [&](bool bEast, float Side)   // two by the corner on one side of the goal, watching the crowd
	{
		if (!PFFans19::On() || Tiles[MCrew0].H != 80) return;
		for (int32 k = 0; k < 2; ++k) AddSprite(FVector(bEast ? 57.2f : -57.2f, Side > 0.f ? 29.f - k * 9.f : -20.f - k * 9.f, 0.f), MCrew0 + 6 + ((k + (Side > 0.f)) % 3) * 2 + (bEast ? 1 : 0), false);
	};

	// ---- A-frame advertising boards: 6 m units with 1.6 m gaps, each a printed face leaning back toward the pitch's
	// outside, a plain back face, the two meeting at the top
	int32 BoardN = int32(Seed % uint32(NBoards));
	auto Boards = [&](const FFr& F, float U0, float U1, float W)
	{
		// v0.28: the camera moves and this is built once: the boards on its own side always show their backs (seen past them, the print read mirrored)
		const bool bOwn = bVw && FVector::DotProduct(F.Dir(FVector(0, -1, 0)), V) > 0.3 * V.Size(); if (bOwn) { bEyeOff = true; Vc = V; } ON_SCOPE_EXIT { bEyeOff = false; };
		const FVector Right = FVector::CrossProduct(F.W, FVector(0, 0, 1));
		const bool bFlip = FVector::DotProduct(Right, F.U) < 0;   // the text reads along -u in this frame
		const float H = 0.9f, Lean = 0.32f, Unit = 6.f, Gap = 1.6f;
		const int32 N = FMath::Max(1, FMath::FloorToInt((U1 - U0 + Gap) / (Unit + Gap)));
		const float Used = N * Unit + (N - 1) * Gap, Start = (U0 + U1) * 0.5f - Used * 0.5f;
		for (int32 i = N - 1; i >= 0; --i)
		{
			const float A = Start + i * (Unit + Gap), B = A + Unit;
			const int32 M = MBoard0 + (BoardN++ % NBoards);
			// back face (leans the other way), then the ends (thin triangles), then the printed face
			const FVector Nb = FVector(0, Lean, H).GetSafeNormal() * FVector(1, 1, 1);
			TPoly(F, FVector(0, W + Lean * 2.f, 0), FVector(1, 0, 0), FVector(0, -Lean, H).GetSafeNormal(), RectP(A, B, 0, FVector(0, Lean, H).Size()), FVector(0, H, Lean).GetSafeNormal(), MBoardBack, One, 1.f, FitS | FitT);
			for (float Ue : { B, A })
			{
				const FVector Ne = Ue == A ? NUNeg : NUPos;
				if (bVw) Eyes(F.At(FVector(Ue, W, 0.5f)));
				bool bVis; const FLinearColor Cc = Light(F, Ne, Lin(60, 62, 66), 1.f, 0, bVis);
				if (!bVis) continue;
				const FVector L[3] = { FVector(Ue, W, 0), FVector(Ue, W + Lean * 2.f, 0), FVector(Ue, W + Lean, H) };
				const FTile& T = Tiles[MWhite]; const FVector2D U(T.X + 4, T.Y + 4), Uv[3] = { U, U, U };
				PushPiece(F, L, Uv, 3, Cc);
			}
			TPoly(F, FVector(0, W + Lean, H), FVector(1, 0, 0), FVector(0, -Lean, -H).GetSafeNormal(), RectP(A, B, 0, FVector(0, Lean, H).Size()), FVector(0, -H, Lean).GetSafeNormal(), M, One, 1.f, FitS | FitT | (bFlip ? FlipS : 0));
			(void)Nb;
		}
	};

	// ---- a tiered stand: rows of steps with seats in blocks of 14 (0.5 m each) between 1.1 m aisles
	using FStand = FPFStand;   // v0.19: PFStadiumKit.h
	auto BuildStand = [&](const FStand& S0)
	{
		FStand S = S0; const FFr& F = *S.F;
		const FVector V28 = bVw && Vw.bPersp ? F.At(FVector((S.U0 + S.U1) * 0.5f, 52.f, 3.f)) - Vw.Eye : V;   // v0.28: the way this stand is seen
		if (bVw) S.bBack = FVector::DotProduct(F.Dir(NToPitch), V28) > 0.0;
		struct FSeg { float A, B; bool bAisle; };
		TArray<FSeg> Segs; TArray<float> Seats;
		{
			float U = S.U0 + 0.3f;
			int32 InBlock = 0; float BlockStart = S.U0;
			while (U + 0.5f <= S.U1 - 0.3f)
			{
				Seats.Add(U + 0.25f); U += 0.5f;
				if (++InBlock == 14 && U + 1.1f + 0.5f < S.U1 - 0.3f) { Segs.Add({ BlockStart, U, false }); Segs.Add({ U, U + 1.1f, true }); U += 1.1f; BlockStart = U; InBlock = 0; }
			}
			Segs.Add({ BlockStart, S.U1, false });
		}
		const int32 NR = S.Rows.Num();
		// v0.17: the fans and their seats face the pitch (-w); the camera, looking along V, sees their backs when that
		// is the way it looks (the near paddock and the west end)
		const bool bFromBehind = FVector::DotProduct(F.Dir(NToPitch), V28) > 0.0;
		const int32 SI = S.Ix >= 0 ? S.Ix : S.F == &FarF ? 0 : S.F == &NearF ? 1 : S.F == &WestF ? 2 : 3;   // the audit's stand (by frame)
		// v0.19: which of his four views faces the pitch: the angle between the way he sits and the camera (0: he faces it)
		const FVector Fd = F.Dir(NToPitch);
		const float Turn = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float((Fd.X * -V28.X + Fd.Y * -V28.Y) / FMath::Sqrt(V28.X * V28.X + V28.Y * V28.Y)), -1.f, 1.f)));
		const bool bLeft = Pv.Ax.X * Fd.X + Pv.Ay.X * Fd.Y < 0.0;
		uint8 View = bFromBehind ? 1 : 0; bool bMir = false; float DrawnDeg = bFromBehind ? 180.f : 0.f;
		if (bTurned && Turn > 45.f && Turn < 135.f) { View = Turn < 90.f ? 2 : 3; bMir = View == 2 ? !bLeft : bLeft; DrawnDeg = View == 2 ? 64.f : 122.f; }
		CrowdAudit.FaceErr[SI] = FMath::Max(CrowdAudit.FaceErr[SI], FMath::Abs(DrawnDeg - Turn));
		const int32 RearMat = bRearSeats ? MSeatRear : MSeatBack;
		for (int32 i = 0; i < NR; ++i)
		{
			const int32 k = S.bBack ? i : NR - 1 - i;
			const FRow& R = S.Rows[k];
			const float Lit = R.Shade;
			// v0.19.5 (fans19; play test: "two bare grey slabs break the crowd"): the ways in are built: where the row is cut by one
			TArray<FVector2f, TInlineAllocator<6>> Ways;
			if (bFans19 && S.DarkAt)
				for (float U = S.U0, A = 0.f, bIn = 0.f; U <= S.U1 + 0.1f; U += 0.1f)
				{
					const bool bNow = U <= S.U1 && S.DarkAt(k, U);
					if (bNow && bIn == 0.f) { A = U; bIn = 1.f; }
					else if (!bNow && bIn > 0.f) { if (U - A > 0.8f) Ways.Add(FVector2f(A, U - 0.1f)); bIn = 0.f; }
				}
			TArray<FSeg, TInlineAllocator<64>> RowSegs;
			for (const FSeg& Sg : Segs)
			{
				FSeg G = Sg;
				for (const FVector2f& Wy : Ways) if (Wy.Y > G.A && Wy.X < G.B) { if (Wy.X > G.A + 0.02f) RowSegs.Add({ G.A, Wy.X, G.bAisle }); G.A = FMath::Min(Wy.Y, G.B); }
				if (G.B > G.A + 0.02f) RowSegs.Add(G);
			}
			auto WayIn = [&](const FVector2f& Wy)
			{
				const float Uc = (Wy.X + Wy.Y) * 0.5f;
				int32 k0 = k, k1 = k;
				while (k0 > 0 && S.DarkAt(k0 - 1, Uc)) --k0;
				while (k1 + 1 < NR && S.DarkAt(k1 + 1, Uc)) ++k1;
				const float Zf = S.Rows[k0].Z, Top = S.Rows[k1].Z + 0.55f, We = R.W + R.D;
				const FLinearColor Conc(0.80f, 0.79f, 0.76f), Dusk(0.50f, 0.50f, 0.54f);
				if (k == k1)
				{
					// the wall it comes out of, the doorway in it and the rail over it
					VT(F, We, Wy.X, Wy.Y, Zf, Top, NToPitch, MRiser, 0, Conc, Lit);
					VT(F, We, Wy.X + 0.30f, Wy.Y - 0.30f, Zf, FMath::Min(Zf + 2.0f, Top - 0.22f), NToPitch, MTunnel, FitS | FitT, One, Lit);
					VT(F, We, Wy.X, Wy.Y, Top + 0.30f, Top + 0.38f, NToPitch, MSteel, FitS | FitT, One, Lit);
				}
				HT(F, Zf, Wy.X, Wy.Y, R.W, We, S.bTerrace ? MTerraceStep : MTread, 0, k == k0 ? FLinearColor(0.78f, 0.78f, 0.80f) : Dusk, Lit);
				// a low wall each side, level with the knees of the row beside it
				Box(F, Wy.Y - 0.14f, Wy.Y, R.W, We, Zf, R.Z + 0.55f, MRiser, MRiser, MTread, 0, 0, 0, Conc);
				Box(F, Wy.X, Wy.X + 0.14f, R.W, We, Zf, R.Z + 0.55f, MRiser, MRiser, MTread, 0, 0, 0, Conc);
			};
			for (int32 w = Ways.Num() - 1; w >= 0 && !S.bBack; --w) WayIn(Ways[w]);
			for (int32 s = RowSegs.Num() - 1; s >= 0; --s)
			{
				FSeg G = RowSegs[s];
				if (S.RowU) { const FVector2f Ru = S.RowU(k); G.A = FMath::Max(G.A, Ru.X); G.B = FMath::Min(G.B, Ru.Y); if (s == 0) G.A = Ru.X; if (s == RowSegs.Num() - 1) G.B = Ru.Y; if (G.B - G.A < 0.02f) continue; }
				const float Mid = (G.A + G.B) * 0.5f;
				const bool bDark = !bFans19 && S.DarkAt && S.DarkAt(k, Mid);
				if (bDark)
				{
					// a vomitory: the passage's dark mouth in the riser, its floor going down into shadow
					VT(F, R.W, G.A, G.B, R.Z - R.Rise, R.Z, NToPitch, MTunnel, FitS | FitT, One, Lit);
					HT(F, R.Z, G.A, G.B, R.W, R.W + R.D, MWhite, 0, Lin(34, 34, 38), Lit);
					continue;
				}
				if (R.bFascia) VT(F, R.W, G.A, G.B, R.Z - R.Rise, R.Z, NToPitch, MFascia, FitT, One, Lit);
				else VT(F, R.W, G.A, G.B, R.Z - R.Rise, R.Z, NToPitch, MRiser, 0, One, Lit);
				HT(F, R.Z, G.A, G.B, R.W, R.W + R.D, G.bAisle ? MAisle : S.bTerrace ? MTerraceStep : MTread, 0, One, Lit);
			}
			if (S.bBack) for (const FVector2f& Wy : Ways) WayIn(Wy);
			const float Rf = float(k) / FMath::Max(1, NR - 1);
			for (int32 j = Seats.Num() - 1; j >= 0; --j)
			{
				const float U = Seats[j];
				if ((S.NoSeat && S.NoSeat(k, U)) || (S.DarkAt && S.DarkAt(k, U))) continue;
				if (S.RowU) { const FVector2f Ru = S.RowU(k); if (U < Ru.X + 0.35f || U > Ru.Y - 0.35f) continue; }
				const float Sa = U - 0.22f, Sb = U + 0.22f;
				const float Zp = R.Z + 0.42f, Zb = R.Z + 0.86f;
				// empty seats gather at the top corners
				const float Edge = FMath::Clamp((FMath::Abs(U - (S.U0 + S.U1) * 0.5f) / ((S.U1 - S.U0) * 0.5f) - 0.55f) / 0.45f, 0.f, 1.f);
				bool bFan = Rng.Unit() < 0.95f - 0.55f * Rf * Rf * Edge - 0.04f * Rf;
				// v0.19 (fans19): gaps as a real crowd leaves them, in small groups toward the back and the ends, not one by one
				if (bFans19 && bFan) bFan = PFArt::Value(U + 400.f, float(k * 3) + SI * 37.f, 5, 4000, 4000, int32(Seed % 977u)) > (0.12f + 0.34f * Rf * FMath::Max(Edge, 0.35f)) * (2.f - S.Fill) - (k < 3 ? 0.1f : 0.f);
				if (S.bTerrace)
				{
					// a standing terrace: a crush barrier every few steps, everybody on his feet
					if (k % 4 == 2 && (j % 9) < 6) { if (j % 9 == 0) VT(F, R.W + 0.06f, U - 0.03f, U + 0.03f, R.Z, R.Z + 1.05f, NToPitch, MSteel, FitS, One, Lit); VT(F, R.W + 0.05f, U - 0.26f, U + 0.26f, R.Z + 0.98f, R.Z + 1.08f, NToPitch, MSteel, FitS | FitT, FLinearColor(1.5f, 0.5f, 0.4f), Lit); }
				}
				else
				{
					// the round test (FCrowdAudit): his backrest is behind him (further from the pitch than where he sits), the
					// face of it the camera sees is the one drawn, in the art for that face (the moulded front, or the shell's back)
					FCrowdAudit& A = CrowdAudit;
					++A.Seats;
					const float BackW = S.bBack ? R.W + 0.70f : R.W + 0.66f, HipW = R.W + 0.44f;
					A.SeatWrongSide += !(BackW > HipW);
					A.SeatHidden += !(FVector::DotProduct(F.Dir(S.bBack ? NOut : NToPitch), V) < -1e-3);
					const int32 Drawn = S.bBack ? RearMat : MSeatBack, Want = bFromBehind ? MSeatRear : MSeatBack;
					A.SeatWrongMat += Drawn != Want;
				}
				if (!S.bTerrace)
				{
					if (!S.bBack) VT(F, R.W + 0.66f, Sa, Sb, Zp, Zb, NToPitch, MSeatBack, FitS | FitT, One, Lit);
					HT(F, Zp, Sa, Sb, R.W + 0.28f, R.W + 0.66f, MSeatPan, FitS | FitT, One, Lit);
				}
				if (bFan)
				{
					FFan Fa;
					Fa.Hip = FVector2f(Pv.ToAtlas(F.At(FVector(U, R.W + 0.44f, R.Z + 0.45f))));
					Fa.Feet = FVector2f(Pv.ToAtlas(F.At(FVector(U, R.W + 0.30f, R.Z))));
					Fa.Fi = S.Pick ? S.Pick(k, U) : uint8(Rng.Int(20));
					Fa.Side = AwayFan(Fa.Fi) ? 1 : 0;   // the club sheet's away-colour fans (Tools/pipeline/fans.py)
					Fa.bBack = S.bBack ? 1 : 0;
					Fa.View = S.bBack == bFromBehind ? View : (S.bBack ? 1 : 0); Fa.bFlip = bMir ? 1 : 0; Fa.bUp = S.bTerrace ? 1 : 0;
					if (S.bTerrace) Fa.Feet = FVector2f(Pv.ToAtlas(F.At(FVector(U + Rng.Range(-0.12f, 0.12f), R.W + Rng.Range(0.3f, 0.55f), R.Z))));
					Fa.bOpen = R.Shade > 0.95f ? 1 : 0;
					// the audit: a seated man's hips are over his own pan, at its height (not floating, not in the row in front)
					{
						const FVector2D Pan0 = Pv.ToAtlas(F.At(FVector(U, R.W + 0.28f, Zp))), Pan1 = Pv.ToAtlas(F.At(FVector(U, R.W + 0.66f, Zp)));
						const FVector2D H(Fa.Hip), D = Pan1 - Pan0; const double T = FMath::Clamp(FVector2D::DotProduct(H - Pan0, D) / D.SizeSquared(), 0.0, 1.0);
						CrowdAudit.OffSeat += !S.bTerrace && FVector2D::Distance(H, Pan0 + D * T) > 1.2;   // atlas pixels: 5 cm
					}
					Fa.bFlag = (!S.bBack && Rng.Unit() < S.FlagRate) ? 1 : 0;
					Fa.Hash = Rng.Next();
					{
						// v0.10.3: where he sits on the ground, his row, and which stand (fans' heat, flags and the goal ripple)
						const FVector Gw = F.At(FVector(U, R.W + 0.44f, 0.f));
						Fa.G = FVector2f(Gw.X, Gw.Y); Fa.Row = uint8(FMath::Min(k, 255));
						Fa.Stand = S.Ix >= 0 ? uint8(S.Ix) : FMath::Abs(Gw.X) > 54.f && FMath::Abs(Gw.Y) < 36.f ? (Gw.X < 0 ? 2 : 3) : (Gw.Y > 0 ? 0 : 1);
					}
					CrowdAudit.StandFans[SI]++;
					CrowdAudit.WrongView[SI] += (Fa.bBack != 0) != bFromBehind;
					CrowdAudit.bSeenFromBehind[SI] = bFromBehind;
					FOp Op; Op.Kind = KFan;
					Op.Idx = Fans.Add(Fa);
					const float Sp = AtlasPerSpritePx;
					Op.Lo = FVector2f(Fa.Hip.X - 34.f * Sp, FMath::Min(Fa.Hip.Y - 64.f * Sp, Fa.Feet.Y - 82.f * Sp) - (Fa.bFlag ? 40.f * Sp : 0.f));
					Op.Hi = FVector2f(Fa.Hip.X + 34.f * Sp + (Fa.bFlag ? 30.f * Sp : 0.f), FMath::Max(Fa.Hip.Y + 18.f * Sp, Fa.Feet.Y + 2.f));
					Op.Col = FLinearColor(Lit, Lit, Lit, 1.f);
					if (bVw) { const FVector Hw = F.At(FVector(U, R.W + 0.44f, R.Z + 0.45f)), Fw = F.At(FVector(U, R.W + 0.30f, R.Z)); KeepW(Op, { Hw, Fw, Fw, Fw }); }
					Ops[Layer].Add(Op);
				}
				if (S.bBack && !S.bTerrace)
				{
					// v0.17 (-pffans2): the back of the seat's shell, not its moulded front (that read as a seat facing the camera)
					VT(F, R.W + 0.70f, Sa, Sb, Zp, Zb, NOut, RearMat, FitS | FitT, bRearSeats ? One : One * 0.72f, Lit);
					HT(F, Zb, Sa, Sb, R.W + 0.66f, R.W + 0.70f, MSeatPan, FitS | FitT, One, Lit);
				}
			}
			if (S.After) S.After(k);
		}
	};
	// the side wall at a stand's near end (u0): brick up the rake, 1.1 m above the steps (to the roof where there is
	// one), a coping along the top, an exit door at its foot. Drawn after the rows: nearer than anything in them.
	auto Gable = [&](const FStand& S, float RoofFromW, float RoofZf, float RoofZb, float RoofWb, const FVector& Nside)
	{
		const FFr& F = *S.F;
		const int32 NR = S.Rows.Num();
		const float Th = 0.3f, U = S.U0;
		auto TopAt = [&](float W) -> float
		{
			if (RoofFromW > 0.f && W >= RoofFromW) return FMath::Lerp(RoofZf, RoofZb, FMath::Clamp((W - RoofFromW) / FMath::Max(0.1f, RoofWb - RoofFromW), 0.f, 1.f)) - 0.05f;
			// the rake line: each row's height plus 1.1 m, straight from row to row
			for (int32 k = 0; k < NR; ++k)
			{
				const FRow& R = S.Rows[k];
				if (W <= R.W + R.D + 1e-3f || k == NR - 1)
				{
					const float Zn = k + 1 < NR ? S.Rows[k + 1].Z : R.Z;
					return FMath::Lerp(R.Z, Zn, FMath::Clamp((W - R.W) / R.D, 0.f, 1.f)) + 1.1f;
				}
			}
			return 2.f;
		};
		const float W0 = S.Rows[0].W - 0.15f, W1 = S.Rows.Last().W + S.Rows.Last().D;
		// sample the top line every 0.4 m (and at the roof's front edge) into a polygon strip
		TArray<float> Ws;
		for (float W = W0; W < W1; W += 0.4f) Ws.Add(W);
		if (RoofFromW > 0.f) Ws.Add(RoofFromW - 0.01f), Ws.Add(RoofFromW);
		Ws.Add(W1);
		Ws.Sort();
		// brick wall: one polygon per strip (convex: a trapezoid), texture locked to the world
		for (int32 i = 0; i + 1 < Ws.Num(); ++i)
		{
			const float Wa = Ws[i], Wb = Ws[i + 1];
			if (Wb - Wa < 1e-3f) continue;
			const float Za = TopAt(Wa), Zb = TopAt(Wb);
			TArray<FVector2D> P = { FVector2D(Wa, 0), FVector2D(Wb, 0), FVector2D(Wb, -Zb), FVector2D(Wa, -Za) };
			// in (s = w, t = -z): reorder so t grows downward
			TArray<FVector2D> Q = { FVector2D(Wa, -Za), FVector2D(Wb, -Zb), FVector2D(Wb, 0), FVector2D(Wa, 0) };
			TPoly(F, FVector(U - Th, 0, 0), FVector(0, 1, 0), FVector(0, 0, -1), Q, Nside, MBrick, One, 0.95f, 0);
			// coping: a 0.18 m band under the top line on the face, and the wall's top
			TArray<FVector2D> Cb = { FVector2D(Wa, -Za), FVector2D(Wb, -Zb), FVector2D(Wb, -Zb + 0.18f), FVector2D(Wa, -Za + 0.18f) };
			TPoly(F, FVector(U - Th - 0.01f, 0, 0), FVector(0, 1, 0), FVector(0, 0, -1), Cb, Nside, MCoping, One, 0.95f, FitT);
			Solid(F, FVector(U - Th - 0.02f, Wa, Za), FVector(U, Wa, Za), FVector(U, Wb, Zb), FVector(U - Th - 0.02f, Wb, Zb), FVector(0, -(Zb - Za), Wb - Wa).GetSafeNormal(), Lin(196, 194, 186));
		}
		// the end of the wall at the pitch
		ET(F, U - Th, W0 - 0.01f, W0, 0.f, TopAt(W0), NToPitch, MCoping, FitS | FitT);
		// an exit door near the back
		const float Dw = W1 - 3.4f;
		TPoly(F, FVector(U - Th - 0.02f, 0, 0), FVector(0, 1, 0), FVector(0, 0, -1), RectP(Dw, Dw + 1.6f, -2.3f, 0.f), Nside, MGate, One, 1.f, FitS | FitT);
	};
	auto RowsFrom = [](TArray<FRow>& Out, float W0, float Z0, int32 N, float D, float Rise, float FirstRise)
	{
		for (int32 k = 0; k < N; ++k) { FRow R; R.W = W0 + D * k; R.D = D; R.Z = Z0 + Rise * k; R.Rise = k == 0 ? FirstRise : Rise; Out.Add(R); }
	};
	// a lattice floodlight pylon (see-through bracing), its lamp head facing the pitch
	auto Pylon = [&](float X, float Y)
	{
		const float H = 30.f, B = 1.1f, Tp = 0.5f, Seg = 2.f;
		const FFr& F = FarF;
		const FTile& T = Tiles[MLattice];
		auto Wd = [&](float Z) { return FMath::Lerp(B, Tp, Z / H); };
		for (int32 Face = 0; Face < 2; ++Face)
			for (float Z = 0.f; Z < H - 1e-3f; Z += Seg)
			{
				const float Z1 = FMath::Min(H, Z + Seg), A = Wd(Z), Bb = Wd(Z1);
				FVector L[4];
				if (Face == 0) { L[0] = FVector(X - A, Y + A, Z); L[1] = FVector(X - A, Y - A, Z); L[2] = FVector(X - Bb, Y - Bb, Z1); L[3] = FVector(X - Bb, Y + Bb, Z1); }
				else { L[0] = FVector(X - A, Y - A, Z); L[1] = FVector(X + A, Y - A, Z); L[2] = FVector(X + Bb, Y - Bb, Z1); L[3] = FVector(X - Bb, Y - Bb, Z1); }
				bool bVis; const FLinearColor Cc = Light(F, Face == 0 ? NUNeg : NToPitch, One, 1.f, 0, bVis);
				if (!bVis) continue;
				const FVector2D Uv[4] = { FVector2D(T.X, T.Y + T.H), FVector2D(T.X + T.W, T.Y + T.H), FVector2D(T.X + T.W, T.Y), FVector2D(T.X, T.Y) };
				PushPiece(F, L, Uv, 4, Cc);
			}
		// the head: a frame box with 6 x 4 lamps on its face, a service platform under it
		const float Hy = Y - 0.9f;
		Box(F, X - 3.4f, X + 3.4f, Hy - 0.15f, Y + 0.3f, H - 0.6f, H - 0.4f, MSteel, MSteel, MSteel, FitT, FitT, FitS | FitT);
		Box(F, X - 3.2f, X + 3.2f, Hy, Hy + 0.5f, H - 0.4f, H + 3.6f, MSteel, MSteel, MSteel, FitS | FitT, FitS | FitT, FitS | FitT);
		VT(F, Hy - 0.01f, X - 3.0f, X + 3.0f, H - 0.2f, H + 3.4f, NToPitch, MLamp, FitS | FitT | (bNight ? Unlit : 0));
	};
	// a gantry of lamps hung under a roof's front edge (they glow at night)
	auto RoofLamps = [&](const FFr& F, float U0, float U1, float W, float Z)
	{
		for (float U = U0 + 3.f; U < U1 - 2.f; U += 6.f)
		{
			Box(F, U - 0.95f, U + 0.95f, W, W + 0.35f, Z - 0.8f, Z, MSteel, MSteel, MSteel, FitS | FitT, FitS | FitT, FitS | FitT);
			VT(F, W - 0.01f, U - 0.85f, U + 0.85f, Z - 0.72f, Z - 0.08f, NToPitch, MLamp, FitS | FitT | (bNight ? Unlit : 0));
		}
	};
	// a corrugated roof falling to the back, its white-and-club fascia, its end, the lamps
	auto Roof = [&](const FFr& F, float U0, float U1, float Wf, float Wb, float Zf, float Zb)
	{
		const FVector Td = FVector(0, Wb - Wf, Zb - Zf).GetSafeNormal();
		const float Len = FVector(0, Wb - Wf, Zb - Zf).Size();
		const FVector N = FVector::CrossProduct(FVector(1, 0, 0), Td).GetSafeNormal();
		TPoly(F, FVector(0, Wf, Zf), FVector(1, 0, 0), Td, RectP(U0, U1, 0, Len), N.Z < 0 ? -N : N, MRoof, One, 1.f, 0);
		ET(F, U0, Wf, Wb, Zb - 0.9f, Zf, NUNeg, MFascia, FitS | FitT, One, 0.85f);
		VT(F, Wf, U0, U1, Zf - 1.0f, Zf, NToPitch, MFascia, FitT);
		RoofLamps(F, U0 + 0.5f, U1 - 0.5f, Wf - 0.4f, Zf - 1.0f);
	};
	// a hanging banner on a wall face (club stripes), and photographers behind a goal
	auto Banner = [&](const FFr& F, float U, float W, float Ztop, float Wd, float Ht)
	{ VT(F, W - 0.02f, U - Wd * 0.5f, U + Wd * 0.5f, Ztop - Ht, Ztop, NToPitch, MBanner, FitS | FitT); };

	// ---- houses: a terraced row along u whose visible face is at w (faces -w), bodies to +w; slate roofs, chimneys
	auto Terrace = [&](const FFr& F, float U0, float U1, float W, bool bNearCam)
	{
		const float Dp = 7.f, Hw = 6.f, Hr = 8.6f, Each = 5.f;
		const FVector Nf = NToPitch;
		// the roof slope that faces the camera: from the eaves (w, Hw) up to the ridge (w + Dp/2, Hr)
		const FVector Td = FVector(0, -Dp * 0.5f, -(Hr - Hw)).GetSafeNormal();
		const float Len = FVector(0, Dp * 0.5f, Hr - Hw).Size();
		const FVector Nr = FVector::CrossProduct(FVector(1, 0, 0), Td).GetSafeNormal();
		(void)bNearCam;
		TPoly(F, FVector(0, W + Dp * 0.5f, Hr), FVector(1, 0, 0), Td, RectP(U0, U1, 0, Len + 0.25f), Nr.Z < 0 ? -Nr : Nr, MSlate, One, 1.f, 0);
		for (float U = U0; U + Each <= U1 + 0.01f; U += Each)
		{
			const int32 Hh = int32(PFArt::Hash(int32(U * 7), int32(W), 5) % 4);
			const FLinearColor Mul = Hh == 0 ? One : Hh == 1 ? FLinearColor(0.92f, 0.9f, 0.88f) : Hh == 2 ? FLinearColor(1.04f, 0.98f, 0.94f) : FLinearColor(0.86f, 0.86f, 0.9f);
			VT(F, W, U, U + Each, 0.f, Hw, Nf, MHouse, FitS | FitT, Mul);
			// at night some of the windows are lit (the tile's three windows: upstairs left and right, downstairs left)
			if (bNight)
			{
				static const float Wx[3] = { 8.f, 40.f, 8.f }, Wy[3] = { 8.f, 8.f, 38.f };
				for (int32 w = 0; w < 3; ++w)
					if (PFArt::Hash(int32(U * 3), int32(W) + w * 17, 7) % 5 < 2)
						VT(F, W - 0.01f, U + Wx[w] / 64.f * Each, U + (Wx[w] + 14.f) / 64.f * Each, Hw - (Wy[w] + 16.f) / 64.f * Hw, Hw - Wy[w] / 64.f * Hw, Nf, MWindow, FitS | FitT | Unlit);
			}
			// a chimney stack on every other party wall
			if (int32((U - U0) / Each) % 2 == 0)
				Box(F, U - 0.4f, U + 0.4f, W + Dp * 0.5f - 0.35f, W + Dp * 0.5f + 0.35f, Hr - 0.3f, Hr + 1.2f, MBrick, MBrick, MCoping, 0, 0, FitS | FitT);
		}
		// the gable end that faces the camera's side
		TArray<FVector2D> G = { FVector2D(W, -Hw), FVector2D(W + Dp * 0.5f, -Hr), FVector2D(W + Dp, -Hw), FVector2D(W + Dp, 0), FVector2D(W, 0) };
		TPoly(F, FVector(U0, 0, 0), FVector(0, 1, 0), FVector(0, 0, -1), G, NUNeg, MBrick, One, 0.9f, 0);
	};
	auto Tree = [&](const FFr& F, float U, float W, float H)
	{ VT(F, W, U - H * 0.42f, U + H * 0.42f, 0.f, H, NToPitch, MTree, FitS | FitT); };
	auto Car = [&](float X, float Y, const FLinearColor& Body)
	{
		const FFr& F = FarF;
		Box(F, X - 2.1f, X + 2.1f, Y - 0.9f, Y + 0.9f, 0.f, 1.45f, MCar, MCar, MWhite, FitS | FitT, FitS | FitT, FitS | FitT, Body);
		HT(F, 1.451f, X - 0.9f, X + 1.0f, Y - 0.75f, Y + 0.75f, MWhite, 0, Lin(40, 50, 62));
	};

	// the kit: these tools, lent to the v0.19 grounds and towns (PFGrounds19.cpp, PFCity19.cpp)
	auto BigScreen = [&](const FFr& F, float Sw, float Wd, float ZFoot)
	{
		// the big screen: on legs, facing the pitch; its face is drawn live (score, clock)
		const float Hw = 4.2f, Zb = ZFoot + 0.6f, Zt = Zb + 4.6f;
		Box(F, Sw - 0.5f, Sw - 0.2f, Wd + 0.1f, Wd + 0.4f, ZFoot - 0.4f, Zb, MSteel, MSteel, MSteel, FitS, FitS, FitS | FitT);
		Box(F, Sw + 0.2f, Sw + 0.5f, Wd + 0.1f, Wd + 0.4f, ZFoot - 0.4f, Zb, MSteel, MSteel, MSteel, FitS, FitS, FitS | FitT);
		Box(F, Sw - Hw - 0.3f, Sw + Hw + 0.3f, Wd, Wd + 0.6f, Zb - 0.3f, Zt + 0.3f, MSteel, MSteel, MCoping, FitS | FitT, FitS | FitT, FitS | FitT);
		VT(F, Wd - 0.01f, Sw - Hw, Sw + Hw, Zb, Zt, NToPitch, MScreen, FitS | FitT | Unlit);
		// the live face: columns run along -u (the screen reads left to right for someone on the pitch)
		FScreen Sc;
		const FVector2D O = Pv.ToAtlas(F.At(FVector(Sw + Hw - 0.25f, Wd - 0.02f, Zt - 0.3f)));
		Sc.O = FVector2f(O);
		Sc.U = FVector2f(Pv.ToAtlas(F.At(FVector(Sw - Hw + 0.25f, Wd - 0.02f, Zt - 0.3f))) - O);
		Sc.V = FVector2f(Pv.ToAtlas(F.At(FVector(Sw + Hw - 0.25f, Wd - 0.02f, Zb + 0.3f))) - O);
		FOp Op; Op.Kind = KScreen; Op.Idx = Screens.Add(Sc);
		Op.Lo = FVector2f(1e9f, 1e9f); Op.Hi = FVector2f(-1e9f, -1e9f);
		for (const FVector2f& Pc : { Sc.O, Sc.O + Sc.U, Sc.O + Sc.V, Sc.O + Sc.U + Sc.V }) { Op.Lo = FVector2f(FMath::Min(Op.Lo.X, Pc.X), FMath::Min(Op.Lo.Y, Pc.Y)); Op.Hi = FVector2f(FMath::Max(Op.Hi.X, Pc.X), FMath::Max(Op.Hi.Y, Pc.Y)); }
		Op.Col = FLinearColor(1.f, 0.82f, 0.25f, 1.f);
		if (bVw) { const FVector Ow = F.At(FVector(Sw + Hw - 0.25f, Wd - 0.02f, Zt - 0.3f)); KeepW(Op, { Ow, F.At(FVector(Sw - Hw + 0.25f, Wd - 0.02f, Zt - 0.3f)), F.At(FVector(Sw + Hw - 0.25f, Wd - 0.02f, Zb + 0.3f)), Ow }); }
		Ops[Layer].Add(Op);
	};
	FPFStadKit K{ *this, Pv, Rng, bNight, bSunset, V, Tint, StandTint, TownTint, ConcourseTint, Layer, &FarF, &NearF, &EastF, &WestF,
		TPoly, Solid, AddSprite, Boards, BuildStand, Gable, Pylon, RoofLamps, Car, BigScreen };

	// ================================================================ ground (under the grass)
	Layer = LGround;
	auto OldGroundFlat = [&]()
	{
	Tint = TownTint;
	HT(FarF, 0.f, -600.f, 600.f, -500.f, 600.f, MWhite, 0, Lin(58, 62, 62), 1.f, true);   // the town beyond (flat, out of every game view)
	HT(FarF, 0.f, -170.f, 170.f, -120.f, 150.f, MTarmac, 0, One, 1.f, true);          // the streets round the ground
	Tint = ConcourseTint;
	HT(FarF, 0.f, -80.f, 80.f, -52.f, 68.f, MPaving, 0, One, 1.f, true);              // the concourse
	Tint = StandTint;
	// the run-off between the boards and the stands' walls (the grass covers the rest)
	HT(FarF, 0.f, -59.6f, 59.6f, 35.9f, 37.8f, MRunoff, 0, One, 1.f, true);
	HT(FarF, 0.f, -59.6f, 59.6f, -39.4f, -37.9f, MRunoff, 0, One, 1.f, true);
	HT(FarF, 0.f, 57.9f, 59.6f, -37.9f, 35.9f, MRunoff, 0, One, 1.f, true);
	HT(FarF, 0.f, -59.6f, -57.9f, -37.9f, 35.9f, MRunoff, 0, One, 1.f, true);
	// kerbs round the concourse, road markings, car park bays
	auto Strip = [&](float X0, float X1, float Y0, float Y1, const FLinearColor& C) { HT(FarF, 0.f, X0, X1, Y0, Y1, MWhite, 0, C); };
	const FLinearColor Kerb = Lin(170, 168, 160), Paint = Lin(220, 220, 210);
	Tint = ConcourseTint;
	Strip(-80.3f, 80.3f, 68.f, 68.3f, Kerb); Strip(-80.3f, 80.3f, -52.3f, -52.f, Kerb); Strip(-80.3f, -80.f, -52.f, 68.f, Kerb); Strip(80.f, 80.3f, -52.f, 68.f, Kerb);
	Tint = TownTint;
	for (float X = -168.f; X < 168.f; X += 6.f) { Strip(X, X + 3.f, 73.9f, 74.15f, Paint); Strip(X, X + 3.f, -79.15f, -78.9f, Paint); }
	for (float Y = -118.f; Y < 148.f; Y += 6.f) { Strip(87.9f, 88.15f, Y, Y + 3.f, Paint); Strip(-88.15f, -87.9f, Y, Y + 3.f, Paint); }
	for (float X = -60.f; X <= 60.f; X += 3.f) { Strip(X, X + 0.12f, -70.f, -64.f, Paint); }
	Strip(-60.f, 60.12f, -70.12f, -70.f, Paint);
	Tint = StandTint;
	};
	if (bCity && !bVw) CityGround(K); else OldGroundFlat();
	Tint = StandTint;

	// ================================================================ stands (after the grass, before the players)
	Layer = LStands;
	auto OldTownFar = [&]()
	{
	// the streets beyond the far stand and the east end are farther than anything in the ground, so they go first
	Tint = TownTint;
	for (float X = -78.f; X < 78.f; X += 26.f) Terrace(FarF, X, X + 25.f, 80.f, false);
	for (float X = -76.f; X < 78.f; X += 13.f) Tree(FarF, X, 70.5f, 6.5f + 1.5f * (int32(X) & 1));
	for (float Y = 60.f; Y > -110.f; Y -= 26.f) Terrace(EastF, Y - 25.f, Y, 92.f, false);
	for (float Y = 62.f; Y > -110.f; Y -= 12.f) Tree(FarF, 85.f, Y, 7.f);
	};
	if (bCity && !bVw) CityFar(K); else OldTownFar();
	Tint = StandTint;
	auto ClassicStands = [&]()
	{
	// far-right pylon first: the far stand is nearer the camera than it
	Tint = ConcourseTint;
	Pylon(77.f, 67.f);
	Tint = StandTint;
	// ---- far stand
	{
		FStand S; S.F = &FarF; S.U0 = -74.f; S.U1 = 74.f; S.bBack = false; S.FlagRate = 0.012f;   // corner to corner: the ends stop at its front
		RowsFrom(S.Rows, 37.6f, 1.1f, 20, 0.8f, 0.45f, 1.1f);
		const int32 Low = S.Rows.Num();
		RowsFrom(S.Rows, 37.6f + 16.f, S.Rows.Last().Z + 2.4f, 12, 0.8f, 0.5f, 2.4f);
		S.Rows[Low].bFascia = true;
		const float RoofW = S.Rows[Low + 3].W, RoofZ = S.Rows.Last().Z + 3.2f;
		for (FRow& R : S.Rows) if (R.W >= RoofW - 0.01f) R.Shade = 0.72f;
		const float BackW = S.Rows.Last().W + S.Rows.Last().D;
		// the rear wall's inside, up to the roof
		VT(FarF, BackW, S.U0, S.U1, S.Rows.Last().Z, RoofZ - 0.6f, NToPitch, MBrick, 0, One, 0.65f, true);
		S.NoSeat = [](int32 k, float U) { return k <= 2 && FMath::Abs(U) < 2.7f; };
		S.DarkAt = [](int32 k, float U) { if (k < 9 || k > 11) return false; for (float C : { -36.f, -12.f, 12.f, 36.f }) if (FMath::Abs(U - C) < 1.2f) return true; return false; };
		S.Pick = [&](int32, float) { return HomePick(); };
		S.After = [&, RoofW, RoofZ, Low](int32 k)
		{
			if (k == 0)
			{
				// the players' tunnel: a canopy over the first three rows, its mouth on the pitch wall
				Box(FarF, -2.4f, 2.4f, 37.3f, 40.0f, 0.f, 2.45f, MFascia, MFascia, MRoof, FitT, FitT, 0);
				VT(FarF, 37.29f, -1.7f, 1.7f, 0.f, 2.05f, NToPitch, MTunnel, FitS | FitT);
			}
			if (k == Low + 3)
				for (float U = -72.f; U <= 72.f; U += 18.f)   // roof columns on the front of the upper tier
					Box(FarF, U - 0.18f, U + 0.18f, RoofW - 0.36f, RoofW, 0.f, RoofZ - 0.5f, MSteel, MSteel, MSteel, FitS, FitS, FitS | FitT);
		};
		BuildStand(S);
		Gable(S, RoofW - 0.5f, RoofZ, RoofZ - 1.2f, BackW + 0.6f, NUNeg);
		Roof(FarF, S.U0 - 0.5f, S.U1 + 0.5f, RoofW - 0.5f, BackW + 0.6f, RoofZ, RoofZ - 1.2f);
		// the pitch wall, its coping, banners hung over it
		VT(FarF, 37.45f, S.U0, S.U1, 0.f, 1.1f, NToPitch, MWallGreen);
		HT(FarF, 1.1f, S.U0, S.U1, 37.45f, 37.6f, MCoping, FitT);
		for (float U : { -44.f, -27.f, 19.f, 33.f, 51.f }) Banner(FarF, U, 37.45f, 1.1f, 2.6f, 0.95f);
		Boards(FarF, -57.f, 57.f, 36.05f);
		// photographers and a TV camera behind the far touchline are the match's own crew (PFMatch)
	}
	Tint = ConcourseTint;
	Pylon(-77.f, 67.f);
	Tint = StandTint;
	// ---- east end: covered, seen from the front; the away supporters in its north half, the big screen on its roof
	{
		FStand S; S.F = &EastF; S.U0 = -39.f; S.U1 = 37.4f; S.bBack = false; S.FlagRate = 0.015f;
		RowsFrom(S.Rows, 59.4f, 1.1f, 18, 0.8f, 0.45f, 1.1f);
		const float RoofW = S.Rows[10].W, RoofZ = S.Rows.Last().Z + 2.9f;
		for (FRow& R : S.Rows) if (R.W >= RoofW - 0.01f) R.Shade = 0.74f;
		const float BackW = S.Rows.Last().W + S.Rows.Last().D;
		VT(EastF, BackW, S.U0, S.U1, S.Rows.Last().Z, RoofZ - 0.6f, NToPitch, MBrick, 0, One, 0.65f, true);
		S.DarkAt = [](int32 k, float U) { return k >= 6 && k <= 7 && (FMath::Abs(U + 18.f) < 1.0f || FMath::Abs(U - 4.f) < 1.0f); };
		S.Pick = [&](int32, float U) -> uint8
		{
			if (U > 8.f && AwaySlots == 6) { static const uint8 Away6[] = { 5, 8, 11, 14, 2, 17 }; return Away6[Rng.Int(6)]; }
			if (U > 8.f) { static const uint8 Away[] = { 5, 8, 5, 8, 5, 8, 11, 14 }; return Away[Rng.Int(8)]; }
			return HomePick();
		};
		S.After = [&, RoofW, RoofZ](int32 k)
		{
			if (k == 10) for (float U = -33.f; U <= 33.f; U += 16.5f) Box(EastF, U - 0.18f, U + 0.18f, RoofW - 0.36f, RoofW, 0.f, RoofZ - 0.5f, MSteel, MSteel, MSteel, FitS, FitS, FitS | FitT);
		};
		BuildStand(S);
		Gable(S, RoofW - 0.5f, RoofZ, RoofZ - 1.0f, BackW + 0.6f, NUNeg);
		Roof(EastF, S.U0 - 0.5f, S.U1 + 0.5f, RoofW - 0.5f, BackW + 0.6f, RoofZ, RoofZ - 1.0f);
		BigScreen(EastF, 0.f, RoofW + 1.2f, RoofZ);
		VT(EastF, 59.25f, S.U0, S.U1, 0.f, 1.1f, NToPitch, MWallGreen);
		HT(EastF, 1.1f, S.U0, S.U1, 59.25f, 59.4f, MCoping, FitT);
		for (float U : { -30.f, -10.f, 16.f, 28.f }) Banner(EastF, U, 59.25f, 1.1f, 2.6f, 0.95f);
		// the boards, then the photographers behind the east goal (on the pitch side of the boards: nearer)
		Boards(EastF, -37.f, 35.f, 58.05f);
		Stewards(true, 1.f);
		for (int32 i = 6; i >= 0; --i)
		{
			const float Y = (i < 3 ? -11.f : 5.f) + (i % 4) * 2.1f + Rng.Range(-0.3f, 0.3f);
			if (FMath::Abs(Y) < 4.5f) continue;
			AddSprite(FVector(57.0f + Rng.Range(-0.2f, 0.3f), Y, 0.f), PhotoTile(Rng.Int(NPhoto), true), true);
		}
		Stewards(true, -1.f);
	}
	// ---- west end: an open kop, seen from behind (backs of the boards, then the rows from the front, its side wall,
	// then its facade); photographers behind the west goal on the pitch side of the boards
	{
		Stewards(false, 1.f);
		for (int32 i = 0; i < 7; ++i)
		{
			const float Y = (i < 3 ? 11.f : -5.f) - (i % 4) * 2.1f + Rng.Range(-0.3f, 0.3f);
			if (FMath::Abs(Y) < 4.5f) continue;
			AddSprite(FVector(-57.0f - Rng.Range(-0.2f, 0.3f), Y, 0.f), PhotoTile(Rng.Int(NPhoto), false), false);
		}
		Stewards(false, -1.f);
		Boards(WestF, -37.f, 35.f, 58.05f);
		FStand S; S.F = &WestF; S.U0 = -39.f; S.U1 = 37.4f; S.bBack = true;
		RowsFrom(S.Rows, 59.4f, 1.1f, 18, 0.8f, 0.45f, 1.1f);
		S.DarkAt = [](int32 k, float U) { return k >= 6 && k <= 8 && (FMath::Abs(U + 18.f) < 1.2f || FMath::Abs(U - 4.f) < 1.2f); };
		S.Pick = [&](int32, float) { return HomePick(); };
		BuildStand(S);
		Gable(S, -1.f, 0.f, 0.f, 0.f, NUNeg);
		const float BackW = S.Rows.Last().W + S.Rows.Last().D, TopZ = S.Rows.Last().Z + 1.2f;
		HT(WestF, TopZ, S.U0 - 0.3f, S.U1, BackW - 0.3f, BackW, MCoping, FitT);
		VT(WestF, BackW, S.U0 - 0.3f, S.U1, 0.f, TopZ, NOut, MBrick, 0, One, 1.f, true);
		for (float U = S.U0 + 6.f; U < S.U1 - 4.f; U += 14.f) VT(WestF, BackW + 0.02f, U, U + 1.8f, 0.f, 2.6f, NOut, MGate, FitS | FitT);
		for (float U = S.U0 + 12.f; U < S.U1 - 4.f; U += 14.f) VT(WestF, BackW + 0.02f, U, U + 1.2f, 4.2f, 5.2f, NOut, MWindow, FitS | FitT);
		VT(WestF, BackW + 0.01f, S.U0 - 0.3f, S.U1, TopZ - 0.6f, TopZ - 0.1f, NOut, MFascia, FitT);
		for (float U = S.U0 + 3.f; U < S.U1 - 2.f; U += 10.f) VT(WestF, BackW + 0.03f, U, U + 0.12f, 0.f, TopZ - 0.65f, NOut, MSteel, FitS);
	}
	};
	if (Ground == GClassic) ClassicStands(); else BuildGround19(K, false);
	AddFlares(K);
	// the streets beyond the west end: nearer the camera than the stand, so after it
	auto OldTownWest = [&]()
	{
	Tint = TownTint;
	for (float Y = 60.f; Y > -110.f; Y -= 26.f) Terrace(EastF, Y - 25.f, Y, -106.f, false);   // faces -x: the frame is the east one
	for (float Y = 62.f; Y > -110.f; Y -= 12.f) Tree(FarF, -85.f, Y, 7.f);
	};
	if (bVw) {} else if (bCity) CityWest(K); else OldTownWest();
	Tint = StandTint;

	// ================================================================ near side (after the players)
	Layer = LNear;
	auto ClassicNear = [&]()
	{
		Boards(NearF, -57.f, 57.f, 38.05f);
		FStand S; S.F = &NearF; S.U0 = -74.f; S.U1 = 74.f; S.bBack = true;
		RowsFrom(S.Rows, 39.2f, 1.0f, 8, 0.85f, 0.28f, 1.0f);
		auto InDugout = [](float U) { const float A = FMath::Abs(U); return A > 4.2f && A < 13.8f; };
		S.NoSeat = [InDugout](int32 k, float U) { return k <= 1 && InDugout(U); };
		S.Pick = [&](int32, float) { return HomePick(); };
		S.After = [&](int32 k)
		{
			if (k != 1) return;
			// the dugouts: sunk into the front of the paddock, perspex roofs
			for (float Sg : { -1.f, 1.f })
			{
				const float A = Sg < 0 ? -13.8f : 4.2f, B = Sg < 0 ? -4.2f : 13.8f;
				Box(NearF, A, B, 38.6f, 40.95f, 0.f, 1.75f, MWallGreen, MWallGreen, MPerspex, FitT, FitT, FitS | FitT);
			}
		};
		BuildStand(S);
		Gable(S, -1.f, 0.f, 0.f, 0.f, NUNeg);
		const float BackW = S.Rows.Last().W + S.Rows.Last().D, TopZ = S.Rows.Last().Z + 1.1f;
		HT(NearF, TopZ, S.U0 - 0.3f, S.U1, BackW - 0.3f, BackW, MCoping, FitT);
		VT(NearF, BackW, S.U0 - 0.3f, S.U1, 0.f, TopZ, NOut, MBrick, 0, One, 1.f, true);
		// the paddock's back: a club-colour band under the coping, turnstile gates, windows and downpipes
		VT(NearF, BackW + 0.01f, S.U0 - 0.3f, S.U1, TopZ - 0.55f, TopZ - 0.1f, NOut, MFascia, FitT);
		for (float U = S.U0 + 8.f; U < S.U1 - 4.f; U += 16.f) VT(NearF, BackW + 0.02f, U, U + 1.8f, 0.f, 2.4f, NOut, MGate, FitS | FitT);
		for (float U = S.U0 + 13.f; U < S.U1 - 4.f; U += 16.f) VT(NearF, BackW + 0.02f, U, U + 1.2f, 1.2f, 2.2f, NOut, MWindow, FitS | FitT);
		for (float U = S.U0 + 4.f; U < S.U1 - 2.f; U += 12.f) VT(NearF, BackW + 0.03f, U, U + 0.12f, 0.f, TopZ - 0.6f, NOut, MSteel, FitS);
	};
	if (Ground == GClassic || Ground == GConcrete || Ground == GCityGround) ClassicNear(); else BuildGround19(K, true);
	// the car park and the street on the near side (nearer than the stand)
	auto OldTownNear = [&]()
	{
		Tint = TownTint;
		static const FLinearColor Cars[] = { Lin(180, 40, 40), Lin(40, 70, 150), Lin(220, 220, 210), Lin(60, 60, 66), Lin(40, 120, 70), Lin(200, 170, 60), Lin(120, 120, 128), Lin(140, 30, 50) };
		for (float X = 58.5f; X > -60.f; X -= 3.f)
			if (Rng.Unit() < 0.7f) Car(X, -67.f, Cars[Rng.Int(8)]);
		for (float X = 70.f; X > -80.f; X -= 11.f) Tree(FarF, X, -74.5f, 6.f + Rng.Range(0.f, 2.f));
		for (float X = 78.f; X > -104.f; X -= 26.f) Terrace(FarF, X - 25.f, X, -86.f, true);
	};
	if (bVw) {} else if (bCity) CityNear(K); else OldTownNear();
	if (bVw) return;   // BuildView sorts it
	MakeChunks();
	{
		const FCrowdAudit& A = CrowdAudit;
		UE_LOG(LogPF, Log, TEXT("PF crowd: far %d near %d west %d east %d fans; drawn off the way to the pitch by %.0f / %.0f / %.0f / %.0f degrees; wrong view %d, seats wrong side %d, off his seat %d, backs cleaned %d"),
			A.StandFans[0], A.StandFans[1], A.StandFans[2], A.StandFans[3], A.FaceErr[0], A.FaceErr[1], A.FaceErr[2], A.FaceErr[3], A.WrongView[0] + A.WrongView[1] + A.WrongView[2] + A.WrongView[3], A.SeatWrongSide, A.OffSeat, A.BackFixed);
	}
	int32 NQ = 0; for (const TArray<FOp>& L : Ops) NQ += L.Num();
	UE_LOG(LogPF, Log, TEXT("PF stadium3d: %s ground %d city %d: %d ops (%d / %d / %d), %d fans, %d sprites, %d moving things"), *Venue, int32(Ground), bCity ? 1 : 0, NQ, Ops[LGround].Num(), Ops[LStands].Num(), Ops[LNear].Num(), Fans.Num(), Sprites.Num(), Live.Num());
}

// ------------------------------------------------------------------------------------------------ test tour
namespace
{
	struct FTour
	{
		bool bRead = false; float S = 0.f; double T0 = 0.0; TArray<float> Zooms;
		void Read()
		{
			if (bRead) return;
			bRead = true;
			FParse::Value(FCommandLine::Get(), TEXT("pfstadtour="), S);
			FString Zs;
			if (FParse::Value(FCommandLine::Get(), TEXT("pfstadzooms="), Zs, false)) { TArray<FString> Parts; Zs.ParseIntoArray(Parts, TEXT(",")); for (const FString& P : Parts) Zooms.Add(FCString::Atof(*P)); }
			float Z = 0.f;
			if (Zooms.Num() == 0 && FParse::Value(FCommandLine::Get(), TEXT("pfstadzoom="), Z) && Z > 0.f) Zooms.Add(Z);
			T0 = FPlatformTime::Seconds();
		}
		int32 Step() const { return S > 0.f ? int32((FPlatformTime::Seconds() - T0) / S) : 0; }
	};
	FTour GTour;
	const TCHAR* GTourNames[] = { TEXT("kickoff"), TEXT("far_tunnel"), TEXT("far_left"), TEXT("far_right"), TEXT("far_left_corner"), TEXT("far_right_corner"),
		TEXT("west_end_north"), TEXT("west_end_south"), TEXT("east_end_north"), TEXT("east_end_south"), TEXT("near_left_corner"), TEXT("near_right_corner"),
		TEXT("near_left"), TEXT("near_dugouts"), TEXT("west_goal"), TEXT("east_goal") };
	// kick-off, the far side (centre, tunnel, both corners), both goals and the four corners of each end, the near side
	const FVector2D GTourPts[] = { { 0, 0 }, { 0, 33 }, { -30, 33 }, { 30, 33 }, { -54, 33 }, { 54, 33 }, { -56, 12 }, { -56, -12 }, { 56, 12 }, { 56, -12 },
		{ -54, -34 }, { 54, -34 }, { -20, -34 }, { 10, -34 }, { -52, 0 }, { 52, 0 } };
}

float FPFStadium3D::TourZoom(float GameZoom, float ScreenH)
{
	GTour.Read();
	if (!GTour.Zooms.Num()) return GameZoom;
	const int32 NP = UE_ARRAY_COUNT(GTourPts);
	const float Z = GTour.Zooms[(GTour.S > 0.f ? GTour.Step() / NP : 0) % GTour.Zooms.Num()];
	return FMath::Max(0.25f, ScreenH / 1080.f * Z);
}

bool FPFStadium3D::TourCam(FVector2D& Cam, const FPFProjection& Proj)
{
	GTour.Read();
	if (GTour.S <= 0.f) return false;
	// at the whole-ground zoom the camera holds the centre of the stadium (beyond the play area's limits)
	const int32 NP = UE_ARRAY_COUNT(GTourPts);
	// -pfstadshots: one named screenshot per stop (stad_<stage>_z<zoom>_<where>.png), then quit after the last zoom
	{
		static const bool bShots = FParse::Param(FCommandLine::Get(), TEXT("pfstadshots"));
		static int32 LastShot = -1;
		const int32 St = GTour.Step();
		const double InStep = (FPlatformTime::Seconds() - GTour.T0) / GTour.S - St;
		const int32 NZ = FMath::Max(1, GTour.Zooms.Num());
		if (bShots && St >= NP * NZ) FPlatformMisc::RequestExit(false);
		else if (bShots && St != LastShot && InStep > 0.6)
		{
			LastShot = St;
			const float Z = GTour.Zooms.Num() ? GTour.Zooms[(St / NP) % NZ] : 0.f;
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("stad_%s_z%.2f_%s.png"), *GTourStage, Z, GTourNames[St % NP]), false, false);
		}
	}
	const bool bOverview = GTour.Zooms.Num() && GTour.Zooms[(GTour.Step() / NP) % GTour.Zooms.Num()] < 1.f;
	Cam = bOverview ? Proj.ToAtlas(FVector(0.f, 10.f, 0.f)) + FVector2D((GTour.Step() % NP) % 2 ? 0.f : 0.f, 0.f) : Proj.GroundToAtlas(GTourPts[GTour.Step() % NP]);
	return bOverview;
}

// ------------------------------------------------------------------------------------------------ drawing
// v0.32 fast32 (-pfnofast32): the stands of a view are up to sixty thousand pieces a frame. They are worked out on many cores, each its own run of them
// (they go back to front, so the runs are handed over in order), and four corners to a piece instead of six
bool FPFStadium3D::DrawFast32(UCanvas* C, int32 Layer, float FanScale, const FPFCrowdView& Crowd) const
{
	static const bool bOn = PF::Ship(TEXT("fast32"));
	const int32 I0 = Vw.I0, N = FMath::Min(Vw.I1, Ops[Layer].Num()) - I0; if (!bOn || !Vw.Key || N < 1500 || !C || !C->Canvas || !Sheet || !Sheet->GetResource()) return false;
	const int32 Runs = FMath::Clamp(N / 2500, 2, 12);
	FBatchedElements Be[12]; const FTexture* Tx = Sheet->GetResource();
	ParallelFor(Runs, [&](int32 k) { FRun32 R{ I0 + int32(int64(N) * k / Runs), I0 + int32(int64(N) * (k + 1) / Runs), &Be[k], Tx }; DrawLayer(C, Layer, FVector2D::ZeroVector, 1.f, FanScale, Crowd, &R); });
	for (int32 k = 0; k < Runs; ++k)
	{
		if (!Be[k].HasPrimsToDraw()) continue;
		// (Append does not move the corners' numbers along, so each run needs a list with nothing in it: asking for another picture's list first starts a new one)
		C->Canvas->GetBatchedElements(FCanvas::ET_Triangle, nullptr, GWhiteTexture, SE_BLEND_Additive);
		C->Canvas->GetBatchedElements(FCanvas::ET_Triangle, nullptr, Tx, SE_BLEND_Masked)->Append(Be[k]);
	}
	C->Canvas->GetBatchedElements(FCanvas::ET_Triangle, nullptr, GWhiteTexture, SE_BLEND_Additive);
	return true;
}

void FPFStadium3D::DrawLayer(UCanvas* C, int32 Layer, const FVector2D& TL, float ZoomIn, float FanScaleIn, const FPFCrowdView& Crowd, const FRun32* Run) const
{
	if (!Run && DrawFast32(C, Layer, FanScaleIn, Crowd)) return;
	const float Zoom = ZoomIn;
	if (!C || !Sheet || !(Run ? Run->Tx : Sheet->GetResource())) return;   // (GetResource gives a worker thread nothing)
	const double Tm0 = FPlatformTime::Seconds();
	const float SW = C->ClipX, SH = C->ClipY;
	const FVector2f Lo(TL.X, TL.Y), Hi(TL.X + SW / Zoom, TL.Y + SH / Zoom);
	const FVector2f T0(TL.X, TL.Y);
	TArray<FCanvasUVTri> Tris;
	Tris.Reserve(8192);
	int32 NTris = 0;
	const FTile& Wt = Tiles.IsValidIndex(MWhite) ? Tiles[MWhite] : FTile();
	const FVector2D WUV((Wt.X + 4.f) / SheetW, (Wt.Y + 4.f) / SheetH);
	const float Bob = FMath::Sin(Crowd.Clock * 90.f);
	const int32 FanRows = FrontRows;
	auto Rect = [&](const FVector2D& P0, const FVector2D& P1, const FVector2D& U0, const FVector2D& U1, const FLinearColor& Col)
	{
		FCanvasUVTri A, B;
		A.V0_Pos = P0; A.V1_Pos = FVector2D(P1.X, P0.Y); A.V2_Pos = P1;
		A.V0_UV = U0; A.V1_UV = FVector2D(U1.X, U0.Y); A.V2_UV = U1;
		B.V0_Pos = P0; B.V1_Pos = P1; B.V2_Pos = FVector2D(P0.X, P1.Y);
		B.V0_UV = U0; B.V1_UV = U1; B.V2_UV = FVector2D(U0.X, U1.Y);
		A.V0_Color = A.V1_Color = A.V2_Color = B.V0_Color = B.V1_Color = B.V2_Color = Col;
		Tris.Add(A); Tris.Add(B);
	};
	auto TileUV = [&](int32 M, float Fx0, float Fy0, float Fx1, float Fy1, FVector2D& U0, FVector2D& U1)
	{
		const FTile& T = Tiles[M];
		U0 = FVector2D((T.X + Fx0 * T.W) / SheetW, (T.Y + Fy0 * T.H) / SheetH);
		U1 = FVector2D((T.X + Fx1 * T.W) / SheetW, (T.Y + Fy1 * T.H) / SheetH);
	};
	// v0.19: a light's glow breaks the triangle list (it is added, not masked)
	auto Flush = [&]()
	{
		if (!Tris.Num()) return;
		if (Run)
		{
			const FTexture* Tx = Run->Tx; FBatchedElements& B = *Run->Be; const FHitProxyId No; B.AddReserveVertices(Tris.Num() * 2 + 8);
			auto Vx = [&](const FVector2D& P, const FVector2D& U, const FLinearColor& L) { return B.AddVertexf(FVector4f(P.X, P.Y, 0.f, 1.f), FVector2f(U), L, No); };
			for (int32 i = 0; i < Tris.Num(); ++i)
			{
				const FCanvasUVTri& A = Tris[i]; const int32 V0 = Vx(A.V0_Pos, A.V0_UV, A.V0_Color), V1 = Vx(A.V1_Pos, A.V1_UV, A.V1_Color), V2 = Vx(A.V2_Pos, A.V2_UV, A.V2_Color);
				B.AddTriangle(V0, V1, V2, Tx, SE_BLEND_Masked);
				if (i + 1 >= Tris.Num()) break;
				const FCanvasUVTri& Q = Tris[i + 1];
				if (Q.V0_Pos == A.V0_Pos && Q.V1_Pos == A.V2_Pos && Q.V0_UV == A.V0_UV && Q.V1_UV == A.V2_UV && Q.V0_Color == A.V0_Color) { B.AddTriangle(V0, V2, Vx(Q.V2_Pos, Q.V2_UV, Q.V2_Color), Tx, SE_BLEND_Masked); ++i; }
			}
			NTris += Tris.Num(); Tris.Reset(); return;
		}
		FCanvasTriangleItem TI(Tris, Sheet->GetResource());
		TI.BlendMode = SE_BLEND_Masked;
		C->DrawItem(TI);
		NTris += Tris.Num();
		Tris.Reset();
	};
	const float Now = float(FMath::Fmod(FPlatformTime::Seconds(), 100000.0));
	const float Played = FMath::Clamp(Crowd.Clock / 90.f, 0.f, 1.f);   // how far into the evening
	const TArray<FOp>& LayerOps = Ops[Layer];
	const TArray<FChunk>& Ch = Chunks[Layer];
	const bool bVw = Vw.Key != 0; const FViewDraw& Dv = Vw.D; const float FanScale0 = FanScaleIn;
	auto MapV = [&](const FVector3f& W, float& Q) { const float X = W.X - Dv.At.X, Y = W.Y - Dv.At.Y; const float U = X * Dv.Ax.X + Y * Dv.Ay.X, G = X * Dv.Ax.Y + Y * Dv.Ay.Y; Q = 1.f - Dv.Persp * G; return FVector2D(Dv.C.X + U / Q, Dv.C.Y + (G + W.Z * Dv.Az) / Q); };
	const int32 OpEnd = Run ? Run->I1 : bVw ? FMath::Min(Vw.I1, LayerOps.Num()) : LayerOps.Num();
	for (int32 Oi = Run ? Run->I0 : bVw ? Vw.I0 : 0; Oi < OpEnd; ++Oi)
	{
		FVector2D Sv[4]; float Qv[4] = { 1.f, 1.f, 1.f, 1.f };
		if (bVw)
		{
			const FOp& O = LayerOps[Oi]; const FW4& W = WV[O.Wi]; bool bOut = false; FVector2D Mn(1e9, 1e9), Mx(-1e9, -1e9);
			for (int32 i = 0; i < 4 && !bOut; ++i) { Sv[i] = MapV(W.P[i], Qv[i]); bOut = Qv[i] < 0.14f; Mn = FVector2D(FMath::Min(Mn.X, Sv[i].X), FMath::Min(Mn.Y, Sv[i].Y)); Mx = FVector2D(FMath::Max(Mx.X, Sv[i].X), FMath::Max(Mx.Y, Sv[i].Y)); }
			if (bOut) continue;
			const float Pad = O.Kind == KFan || O.Kind == KSprite ? 90.f * FanScale0 / Qv[0] : 0.f;
			if (Mx.X + Pad < 0. || Mn.X - Pad > SW || Mx.Y + Pad < 0. || Mn.Y - Pad > SH) continue;
		}
		const float FanScale = bVw ? FanScale0 / Qv[0] : FanScale0;
		if (!bVw && (Oi & 31) == 0 && Ch.IsValidIndex(Oi >> 5)) { const FChunk& Cc = Ch[Oi >> 5]; if (Cc.Hi.X < Lo.X || Cc.Lo.X > Hi.X || Cc.Hi.Y < Lo.Y || Cc.Lo.Y > Hi.Y) { Oi += 31; continue; } }
		const FOp& Op = LayerOps[Oi];
		if (!bVw && (Op.Hi.X < Lo.X || Op.Lo.X > Hi.X || Op.Hi.Y < Lo.Y || Op.Lo.Y > Hi.Y)) continue;
		if (Op.Kind == KLive) { DrawLive(Live[Op.Idx], T0, Zoom, FanScale, Crowd, Now, Tris); continue; }
		if (Op.Kind == KGlow) { Flush(); DrawGlow(C, Glows[Op.Idx], T0, Zoom); continue; }
		if (Op.Kind == KFace)
		{
			if (Op.OnAt >= 0.f && Played < Op.OnAt) continue;   // v0.19: this window's light isn't on yet
			FVector2D S[4];
			for (int32 i = 0; i < Op.N; ++i) S[i] = bVw ? Sv[i] : FVector2D((Op.P[i] - T0) * Zoom);
			FCanvasUVTri A; A.V0_Pos = S[0]; A.V1_Pos = S[1]; A.V2_Pos = S[2];
			A.V0_UV = FVector2D(Op.UV[0]); A.V1_UV = FVector2D(Op.UV[1]); A.V2_UV = FVector2D(Op.UV[2]);
			A.V0_Color = A.V1_Color = A.V2_Color = Op.Col;
			const double Fv = Op.Frames > 1 ? double(int32(Now * Op.Fps) % Op.Frames) * Op.OnAt * -1.0 : 0.0;   // v0.19: water: its frames lie under each other in the sheet (OnAt = -height)
			if (Op.Frames > 1) { A.V0_UV.Y += Fv; A.V1_UV.Y += Fv; A.V2_UV.Y += Fv; }
			Tris.Add(A);
			if (Op.N == 4)
			{
				FCanvasUVTri B = A; B.V1_Pos = S[2]; B.V2_Pos = S[3]; B.V1_UV = A.V2_UV; B.V2_UV = FVector2D(Op.UV[3]); B.V2_UV.Y += Fv;
				Tris.Add(B);
			}
			continue;
		}
		if (Op.Kind == KSprite)
		{
			const FSprite& Sp = Sprites[Op.Idx];
			const FVector2D F = bVw ? Sv[0] : FVector2D((Sp.Feet - T0) * Zoom);
			const bool bCrew = Sp.Tile >= MCrew0 && Sp.Tile <= MCrewLast, bMir = Sp.bFlip && !bCrew;   // v0.19: 80 high, drawn each way round
			const float Sh = bCrew ? 80.f : 64.f;
			const FVector2D P0(FMath::RoundToFloat(F.X - 32.f * FanScale), FMath::RoundToFloat(F.Y - (Sh - 1.f) * FanScale));
			const FVector2D P1(P0.X + FMath::RoundToFloat(64.f * FanScale), P0.Y + FMath::RoundToFloat(Sh * FanScale));
			FVector2D U0, U1; TileUV(Sp.Tile, bMir ? 1.f : 0.f, 0.f, bMir ? 0.f : 1.f, 1.f, U0, U1);
			Rect(P0, P1, U0, U1, Crowd.Light * Op.Col);
			// a photographer's flash when a goal goes in
			if (Crowd.bGoal && !(bCrew && Sp.Tile >= MCrew0 + 6) && ((int32(Crowd.T * 9.f) + int32(Sp.Hash & 7)) % 7) == 0)
			{
				const FVector2D Fc(F.X + (Sp.bFlip ? -6.f : 6.f) * FanScale, F.Y - 40.f * FanScale);
				const float R = 5.f * FanScale;
				Rect(Fc - FVector2D(R, R), Fc + FVector2D(R, R), WUV, WUV, FLinearColor(1.f, 1.f, 0.95f, 1.f));
			}
			continue;
		}
		if (Op.Kind == KScreen)
		{
			// the big screen: two lines of amber dot-matrix text, centred, each lit dot a parallelogram on the face
			FScreen Sc = Screens[Op.Idx]; const FVector2f Ts = bVw ? FVector2f::ZeroVector : FVector2f(TL.X, TL.Y); const float Zs = bVw ? 1.f : ZoomIn;
			if (bVw) { Sc.O = FVector2f(Sv[0]); Sc.U = FVector2f(Sv[1] - Sv[0]); Sc.V = FVector2f(Sv[2] - Sv[0]); }
			const int32 Cols = 70, Rows = 19;
			auto Cell = [&](int32 Cx, int32 Cy, const FLinearColor& Col)
			{
				const FVector2f A = Sc.O + Sc.U * (float(Cx) / Cols) + Sc.V * (float(Cy) / Rows);
				const FVector2f Du = Sc.U * (0.9f / Cols), Dv = Sc.V * (0.9f / Rows);
				FCanvasUVTri T1, T2;
				const FVector2D P0((A - Ts) * Zs), P1((A + Du - Ts) * Zs), P2((A + Du + Dv - Ts) * Zs), P3((A + Dv - Ts) * Zs);
				T1.V0_Pos = P0; T1.V1_Pos = P1; T1.V2_Pos = P2; T2.V0_Pos = P0; T2.V1_Pos = P2; T2.V2_Pos = P3;
				T1.V0_UV = T1.V1_UV = T1.V2_UV = T2.V0_UV = T2.V1_UV = T2.V2_UV = WUV;
				T1.V0_Color = T1.V1_Color = T1.V2_Color = T2.V0_Color = T2.V1_Color = T2.V2_Color = Col;
				Tris.Add(T1); Tris.Add(T2);
			};
			auto Line = [&](const FString& S, int32 Row0, const FLinearColor& Col)
			{
				const int32 W = S.Len() * 6 - 1, X0 = FMath::Max(0, (Cols - W) / 2);
				for (int32 c = 0; c < S.Len(); ++c)
				{
					const TCHAR* G = PFArt::Glyph57(S[c]);
					if (!G) continue;
					for (int32 r = 0; r < 7; ++r) for (int32 k = 0; k < 5; ++k) if (G[r * 5 + k] == '1' && X0 + c * 6 + k < Cols) Cell(X0 + c * 6 + k, Row0 + r, Col);
				}
			};
			const bool bFlash = Crowd.bGoal && (int32(Crowd.T * 4.f) & 1);
			Line(bFlash ? FString(TEXT("GOAL")) : Crowd.Screen1, 2, bFlash ? FLinearColor(1.f, 1.f, 0.6f) : FLinearColor(1.f, 0.72f, 0.16f));
			Line(Crowd.Screen2, 11, FLinearColor(0.6f, 1.f, 0.5f));
			continue;
		}
		// a supporter: seated, or on his feet (a goal, a big moment) - the same rules as the v0.9 crowd
		const FFan& F = Fans[Op.Idx];
		const uint32 Hh = F.Hash;
		int32 React = 0;
		if (Crowd.Mood != 0 && FanRows >= 8 && (Hh >> 28) < 13)
			React = Crowd.Mood > 0 ? (F.Side == Crowd.Team ? 1 : -1) : (F.Side == Crowd.Team ? -1 : 0);
		// v0.10.3 (P2.16): a goal's cheer ripples out from behind that goal at 20 m/s
		const float MoodAge = Crowd.MoodLen - Crowd.T;
		if (!Crowd.bOld && React > 0 && Crowd.GoalX != 0.f && MoodAge < FVector2f::Distance(F.G, FVector2f(Crowd.GoalX * 52.5f, 0.f)) / 20.f) React = 0;
		bool bStand = React != 0 || (Crowd.bGoal && (Hh >> 28) < 11);
		int32 Row = bStand && FanRows >= 2 ? 1 : 0;
		if (React > 0) { static const int32 Seq[] = { 2, 3, 4, 3 }; Row = Seq[(int32((Crowd.T + (Hh >> 20 & 7) * 0.05f) * 7.f)) % 4]; }
		if (React < 0 && Crowd.bOld) { const float Tn = (Crowd.Mood > 0 ? 5.f : 2.f) - Crowd.T; Row = Tn < 0.25f ? 5 : Tn < 1.2f + ((Hh >> 24) & 3) * 0.2f ? 6 : 7; }
		else if (React < 0)
		{
			// v0.10.3 (screenshot fixes 2/3): the "no!" frames were in step across the stand (0.2 s of spread), and from behind or
			// on fan 0 (arms straight out) the hands-on-head frames read as a T-pose. Each fan starts up to 0.6 s apart, only
			// half go to the head at all (the rest drop it into their hands), and fan 0 and the back views never use those frames.
			const float Tn = MoodAge - ((Hh >> 12) & 15) * 0.04f;
			const bool bHead = F.Fi != 0 && !F.bBack && ((Hh >> 24) & 1);
			Row = Tn < 0.f ? 1 : (bHead && Tn < 0.2f) ? 5 : (bHead && Tn < 0.7f + ((Hh >> 24) & 6) * 0.12f) ? 6 : 7;
		}
		if (React == 0 && !Crowd.bOld && FanRows >= 3)
		{
			// v0.10.3 (fable_iss_advice_v3 P1.2, ISS: they never stand still): some fans are always up pumping both arms (two
			// frames, 0.7 s a cycle, each on his own offset) - 1 in 7 when calm, 1 in 4 at mid, 1 in 2 when loud; at loud the
			// front two rows of the stand nearest the ball get up too; the near-touchline stand's front two rows always stand
			const int32 Every = Crowd.Heat > 0.75f ? 2 : Crowd.Heat > 0.25f ? 4 : 7;
			const bool bPump = (Hh % uint32(Every)) == 0;
			const bool bNearUp = F.Stand == 1 && F.Row < 2;
			bool bHotRow = false;
			if (Crowd.Heat > 0.75f && F.Row < 2)
			{
				const float Df = 34.f - Crowd.BallG.Y, Dn = Crowd.BallG.Y + 34.f, Dw = Crowd.BallG.X + 52.5f, De = 52.5f - Crowd.BallG.X;
				const float Mn = FMath::Min(FMath::Min(Df, Dn), FMath::Min(Dw, De));
				const int32 Near = Mn == Df ? 0 : Mn == Dn ? 1 : Mn == Dw ? 2 : 3;
				bHotRow = F.Stand == Near;
			}
			if (bPump || bNearUp || bHotRow) { bStand = true; Row = 1; }
			if (bPump) Row = (int32(Crowd.Time / 0.35f + ((Hh >> 8) & 7) * 0.29f) & 1) ? 2 : 1;
		}
		// test hook (v0.17 crowd captures): -pfcrowdpose=N holds every fan on sheet row N (0 seated, 1 standing, 2-4 cheer,
		// 5-7 "no!"); -pfcrowdpose=mix gives each fan one of the eight by his hash, so one still shows them all; =none
		// leaves the seats empty (the seats alone)
		static const int32 GPose = [] { FString P; if (!FParse::Value(FCommandLine::Get(), TEXT("pfcrowdpose="), P)) return -1; return P == TEXT("mix") ? 99 : P == TEXT("none") ? 98 : FMath::Clamp(FCString::Atoi(*P), 0, 7); }();
		if (GPose == 98) continue;
		if (GPose >= 0) { Row = GPose == 99 ? int32((Hh >> 5) % 8u) : GPose; bStand = Row > 0; React = 0; }
		Row = FMath::Min(Row, FanRows - 1);
		// v0.19 (fans19): the wave: in a quiet spell it runs round the ground, every fan up with both arms as it reaches him
		if (Crowd.Wave >= 0.f && React == 0 && GPose < 0 && FanRows >= 4 && (Hh & 15) != 0)
		{
			const float Ang = FMath::Frac(0.75f - FMath::Atan2(F.G.Y, F.G.X * 0.72f) / (2.f * PI));   // clockwise from the far stand's middle
			float Dw = Crowd.Wave - Ang - ((Hh >> 9) & 7) * 0.0022f;
			if (Dw >= 0.f && Dw < 0.034f) { bStand = true; Row = Dw < 0.006f || Dw > 0.028f ? 1 : 3; }
		}
		if (F.bUp && Row == 0) { Row = 1; bStand = true; }   // v0.19: a standing terrace
		const int32 PoseRow = Row;
		if (F.View == 1 || (F.View == 0 && F.bBack)) Row += FanRows;
		if (F.View == 3) Row += 8;
		const float CellX = F.View >= 2 ? 2048.f : 0.f;   // the turned views lie in the sheet's right half
		const float Hop = (bStand && React >= 0 && GPose < 0) ? FMath::RoundToFloat(FMath::Max(0.f, Bob * ((Hh & 3) == 0 ? 1.f : -1.f)) * 2.f) * FanScale : 0.f;
		FVector2D Anchor = bVw ? Sv[bStand ? 1 : 0] : FVector2D(((bStand ? F.Feet : F.Hip) - T0) * Zoom);
		Anchor = FVector2D(FMath::RoundToFloat(Anchor.X), FMath::RoundToFloat(Anchor.Y));
		const float Ay = bStand ? 79.f : 63.f;
		const FVector2D P0(FMath::RoundToFloat(Anchor.X - 32.f * FanScale), FMath::RoundToFloat(Anchor.Y - Ay * FanScale - Hop));
		const FVector2D P1(P0.X + FMath::RoundToFloat(64.f * FanScale), P0.Y + FMath::RoundToFloat(CellH * FanScale));
		const FLinearColor Col = Crowd.Light * Op.Col;
		Rect(P0, P1, FVector2D((CellX + (F.Fi + F.bFlip) * 64.f) / SheetW, float(Row * CellH) / SheetH), FVector2D((CellX + (F.Fi + 1 - F.bFlip) * 64.f) / SheetW, float((Row + 1) * CellH) / SheetH), Col);
		if (Crowd.bRain && F.bOpen && (Hh % 11) == 3 && React == 0 && Tiles.IsValidIndex(MUmbrella) && Tiles[MUmbrella].W > 8)
		{
			// v0.19 (weather19): umbrellas up where there is no roof
			const int32 Ui = int32((Hh >> 14) & 3);
			const FVector2D Q0(FMath::RoundToFloat(Anchor.X - 20.f * FanScale), FMath::RoundToFloat(Anchor.Y - (bStand ? 82.f : 64.f) * FanScale - Hop)), Q1(Q0.X + FMath::RoundToFloat(40.f * FanScale), Q0.Y + FMath::RoundToFloat(26.f * FanScale));
			FVector2D U0, U1; TileUV(MUmbrella, Ui / 4.f, 0.f, (Ui + 1) / 4.f, 1.f, U0, U1);
			Rect(Q0, Q1, U0, U1, Crowd.Light * Op.Col);
		}
		(void)PoseRow;
		if (F.bFlag && Tiles.IsValidIndex(MFlag))
		{
			// a flag on a pole from his right hand, waving (4 frames), held higher when he is up
			const int32 Fr = (int32(Crowd.Clock * 40.f + (Hh & 15)) & 3);
			const FVector2D Hand(Anchor.X + 9.f * FanScale, Anchor.Y - (bStand ? 44.f : 28.f) * FanScale - Hop);
			const FVector2D Q0(FMath::RoundToFloat(Hand.X - 1.f * FanScale), FMath::RoundToFloat(Hand.Y - 40.f * FanScale));
			const FVector2D Q1(Q0.X + FMath::RoundToFloat(24.f * FanScale), Q0.Y + FMath::RoundToFloat(16.f * FanScale));
			FVector2D U0, U1; TileUV(MFlag, Fr / 4.f, 0.f, (Fr + 1) / 4.f, 1.f, U0, U1);
			Rect(Q0, Q1, U0, U1, Col);
			// the rest of the pole down to his hand
			FVector2D V0, V1; TileUV(MFlag, Fr / 4.f, 0.f, Fr / 4.f + 2.f / 96.f, 1.f, V0, V1);
			Rect(FVector2D(Q0.X, Q1.Y), FVector2D(Q0.X + FMath::Max(1.f, FMath::RoundToFloat(2.f * FanScale)), FMath::RoundToFloat(Hand.Y)), V0, V1, Col);
		}
		// v0.10.3 (fable_iss_advice_v3 P2.16): at a goal the scorers' end flies big flags (3x, 4 frames at 8 Hz, about every
		// 10 m along its second row) and its front rows hold scarves overhead in the club's colours
		if (!Crowd.bOld && Crowd.bGoal && Crowd.GoalX != 0.f && React > 0 && (F.Stand == 2 || F.Stand == 3) && FMath::Sign(F.G.X) == Crowd.GoalX && Tiles.IsValidIndex(MFlag))
		{
			if (F.Row == 1 && FMath::Abs(FMath::Frac((F.G.Y + 45.f) / 10.f) - 0.5f) < 0.03f)
			{
				const int32 Fr = (int32(Crowd.Time * 8.f + (Hh & 3)) & 3);
				const FVector2D Hand(Anchor.X + 9.f * FanScale, Anchor.Y - 70.f * FanScale - Hop);
				const FVector2D Q0(FMath::RoundToFloat(Hand.X - 1.f * FanScale), FMath::RoundToFloat(Hand.Y - 60.f * FanScale));
				const FVector2D Q1(Q0.X + FMath::RoundToFloat(72.f * FanScale), Q0.Y + FMath::RoundToFloat(48.f * FanScale));
				FVector2D U0, U1; TileUV(MFlag, Fr / 4.f, 0.f, (Fr + 1) / 4.f, 1.f, U0, U1);
				Rect(Q0, Q1, U0, U1, Col);
				FVector2D V0, V1; TileUV(MFlag, Fr / 4.f, 0.f, Fr / 4.f + 2.f / 96.f, 1.f, V0, V1);
				Rect(FVector2D(Q0.X, Q1.Y), FVector2D(Q0.X + FMath::Max(1.f, FMath::RoundToFloat(3.f * FanScale)), FMath::RoundToFloat(Anchor.Y - 30.f * FanScale)), V0, V1, Col);
			}
			if (F.Row < 2 && F.Side == 0 && (Hh & 3) != 0)
			{
				// a scarf bar over the raised hands: two px strips, shirt over trim, swaying a pixel
				const float Sw = FMath::RoundToFloat(FMath::Sin(Crowd.Time * 6.f + (Hh & 7)) * FanScale);
				const float Y0 = FMath::RoundToFloat(Anchor.Y - 78.f * FanScale - Hop);
				const float X0 = FMath::RoundToFloat(Anchor.X - 16.f * FanScale + Sw), X1 = FMath::RoundToFloat(Anchor.X + 16.f * FanScale + Sw);
				const float T = FMath::Max(1.f, FMath::RoundToFloat(2.f * FanScale));
				Rect(FVector2D(X0, Y0), FVector2D(X1, Y0 + T), WUV, WUV, Crowd.Light * ScarfA);
				Rect(FVector2D(X0, Y0 + T), FVector2D(X1, Y0 + 2.f * T), WUV, WUV, Crowd.Light * ScarfB);
			}
		}
	}
	Flush();
	// cost on the game thread (culling + building the triangle list), logged now and then
	static double Acc[LNum] = {}; static int32 Frames[LNum] = {}; static int32 MaxTris[LNum] = {};
	if (bVw) return;
	Acc[Layer] += FPlatformTime::Seconds() - Tm0; MaxTris[Layer] = FMath::Max(MaxTris[Layer], NTris);
	if (++Frames[Layer] == 600)
	{
		UE_LOG(LogPF, Log, TEXT("PF stadium3d layer %d: %.3f ms a frame, up to %d triangles"), Layer, Acc[Layer] * 1000.0 / Frames[Layer], MaxTris[Layer]);
		Acc[Layer] = 0; Frames[Layer] = 0; MaxTris[Layer] = 0;
	}
}

// v0.19: what the new looks add to the crowd this frame: the wave in a quiet spell (14 s round the ground, every 80 s),
// umbrellas in the rain
FLinearColor FPFStadium3D::WeatherLight() const
{
	static const bool bWx = PF::Ship(TEXT("weather19"));
	static const FLinearColor L[5] = { FLinearColor::White, FLinearColor(0.66f, 0.72f, 0.84f), FLinearColor(0.88f, 0.94f, 1.04f), FLinearColor(0.84f, 0.88f, 0.92f), FLinearColor(0.80f, 0.83f, 0.88f) };
	return bWx ? L[FMath::Clamp(Weather, 0, 4)] : FLinearColor::White;
}
FPFCrowdView FPFStadium3D::Live19(const FPFCrowdView& In) const
{
	FPFCrowdView V = In;
	static const bool bWx = PF::Ship(TEXT("weather19"));
	V.bRain = bWx && Weather == 1;
	V.Light *= WeatherLight(); V.Light.A = 1.f;
	static const float Every = [] { float E = 80.f; FParse::Value(FCommandLine::Get(), TEXT("pfwave="), E); return FMath::Max(16.f, E); }();
	const float T = FMath::Fmod(V.Time, Every) - (Every - 15.f);
	if (PFFans19::On() && T >= 0.f && V.Mood == 0 && !V.bGoal && V.Heat < 0.9f) V.Wave = T / 14.f;
	return V;
}

void FPFStadium3D::DrawGround(UCanvas* C, const FVector2D& TL, float Zoom) const { FPFCrowdView V; V.bOld = false; DrawLayer(C, LGround, TL, Zoom, 1.f, V); }
void FPFStadium3D::DrawStands(UCanvas* C, const FVector2D& TL, float Zoom, float FanScale, const FPFCrowdView& Crowd) const { DrawLayer(C, LStands, TL, Zoom, FanScale, Live19(Crowd)); }
void FPFStadium3D::DrawNear(UCanvas* C, const FVector2D& TL, float Zoom, float FanScale, const FPFCrowdView& Crowd) const { DrawLayer(C, LNear, TL, Zoom, FanScale, Live19(Crowd)); }

// ------------------------------------------------------------------------------------------------ v0.28: views from somewhere else (PFView28.h)
void FPFStadium3D::BuildView(int32 Key, const FVector2D& ModelH, bool bPersp, const FVector& Eye, const FPFProjection& Pv, const FString& FanSheetRel, const FLinearColor& HomeShirt, const FLinearColor& HomeTrim, const FString& Stage, uint32 Seed)
{
	const double T0 = FPlatformTime::Seconds();
	Vw.Key = Key; Vw.H = ModelH.GetSafeNormal(); Vw.bPersp = bPersp; Vw.Eye = Eye;
	Build(Pv, FanSheetRel, HomeShirt, HomeTrim, Stage, Seed);
	Live.Reset(); Glows.Reset(); Protos.Reset();
	const FVector2f H(Vw.H);
	TArray<FOp> Out[LNum]; struct FKey { float D; int32 I; };
	TArray<FOp> All; TArray<uint8> Where; TArray<FKey> Keys;
	for (int32 L = 0; L < LNum; ++L)
		for (FOp& Op : Ops[L])
		{
			if (Op.Wi < 0 || Op.Kind == KLive || Op.Kind == KGlow) continue;
			const FW4& W = WV[Op.Wi];
			FVector3f Mid(0, 0, 0); float Zm = -1e9f, Far = -1e9f, Near = 1e9f;
			for (int32 i = 0; i < 4; ++i) { Mid += W.P[i] * 0.25f; Zm = FMath::Max(Zm, W.P[i].Z); const float D = W.P[i].X * H.X + W.P[i].Y * H.Y; Far = FMath::Max(Far, D); Near = FMath::Min(Near, D); }
			if (Op.Kind == KFace && Zm < 0.05f)
			{
				if (Vw.bPersp && Mid.X * Mid.X + Mid.Y * Mid.Y > 150.f * 150.f) continue;
				Out[LGround].Add(Op); continue;
			}
			// which side of the pitch it stands on, and whether that is the camera's side: there only the boards stay
			const bool bEnd = FMath::Abs(Mid.X) / 57.f > FMath::Abs(Mid.Y) / 37.f;
			const float Side = bEnd ? FMath::Sign(Mid.X) * H.X : FMath::Sign(Mid.Y) * H.Y;
			const float Off = bEnd ? FMath::Abs(Mid.X) - 52.5f : FMath::Abs(Mid.Y) - 34.f;
			const bool bNear = Side < -0.15f;
			if (bNear && (Op.Kind != KFace || Zm > 1.0f || Off > 7.f)) continue;
			// (a corner piece can stand past the end of the side it is counted with: if it is on the camera's side at all it goes)
			if (!bNear && Zm > 1.2f && ((H.X > 0.3f && Mid.X < -54.f) || (H.X < -0.3f && Mid.X > 54.f) || (H.Y > 0.3f && Mid.Y < -36.f))) continue;
			const int32 I = All.Add(Op); Where.Add(bNear ? LNear : LStands);
			Keys.Add({ Op.Kind == KFace ? Far : (W.P[1].X * H.X + W.P[1].Y * H.Y), I });
			(void)Near;
		}
	Keys.StableSort([](const FKey& A, const FKey& B) { return A.D > B.D; });
	for (const FKey& K : Keys) Out[Where[K.I]].Add(All[K.I]);
	// a big flat piece bends in perspective: it is cut into pieces of at most 7 m
	if (Vw.bPersp)
	{
		TArray<FOp> G;
		TFunction<void(const FOp&, int32)> Cut = [&](const FOp& Op, int32 Dep)
		{
			const FW4 W = WV[Op.Wi]; const float A = FMath::Max(FVector3f::Distance(W.P[0], W.P[1]), FVector3f::Distance(W.P[3], W.P[2])), B = FMath::Max(FVector3f::Distance(W.P[1], W.P[2]), FVector3f::Distance(W.P[0], W.P[3]));
			if (Op.N != 4 || Dep > 9 || (A < 7.f && B < 7.f)) { G.Add(Op); return; }
			FOp O1 = Op, O2 = Op; FW4 W1 = W, W2 = W;
			const int32 a0 = 0, a1 = A >= B ? 1 : 3, b0 = A >= B ? 3 : 1, b1 = 2;   // the long edges: a0-a1 and b0-b1
			const FVector3f Ma = (W.P[a0] + W.P[a1]) * 0.5f, Mb = (W.P[b0] + W.P[b1]) * 0.5f; const FVector2f Ua = (Op.UV[a0] + Op.UV[a1]) * 0.5f, Ub = (Op.UV[b0] + Op.UV[b1]) * 0.5f;
			W1.P[a1] = Ma; W1.P[b1] = Mb; O1.UV[a1] = Ua; O1.UV[b1] = Ub; W2.P[a0] = Ma; W2.P[b0] = Mb; O2.UV[a0] = Ua; O2.UV[b0] = Ub;
			O1.Wi = WV.Add(W1); O2.Wi = WV.Add(W2); Cut(O1, Dep + 1); Cut(O2, Dep + 1);
		};
		for (const FOp& Op : Out[LGround]) Cut(Op, 0);
		Out[LGround] = MoveTemp(G);
	}
	for (int32 L = 0; L < LNum; ++L) { Ops[L] = MoveTemp(Out[L]); Chunks[L].Reset(); }
	// v0.32 pan33: the slope of the stand opposite, from the pieces themselves (a mean every metre and a half up; it never comes nearer as it goes up)
	{
		TArray<FVector2D> Bin; Bin.SetNumZeroed(24); const FVector2f Rt(H.Y, -H.X); float First = 1e9f;
		for (const FOp& Op : Ops[LStands])
		{
			if (Op.Kind != KFan && Op.Kind != KFace) continue;
			const FW4& W = WV[Op.Wi]; const int32 Nw = Op.Kind == KFan ? 1 : 4; FVector3f M(0, 0, 0); for (int32 i = 0; i < Nw; ++i) M += W.P[i] / float(Nw);
			const float D = M.X * H.X + M.Y * H.Y; if (FMath::Abs(M.X * Rt.X + M.Y * Rt.Y) > 32.f || D < 20.f || D > 95.f || M.Z < 0.f) continue;
			First = FMath::Min(First, D); const int32 B = FMath::FloorToInt(M.Z / 1.5f); if (Bin.IsValidIndex(B)) { Bin[B].X += D; Bin[B].Y += 1.; }
		}
		Vw.Prof.Reset();
		if (First < 1e8f)
		{
			// under it the ends of the ground, which run toward the camera: as if at five metres up, half way up what is seen of them
			for (float D = -60.f; D < First - 14.f; D += 8.f) Vw.Prof.Add(FVector2f(D, 5.f));
			Vw.Prof.Add(FVector2f(First, 0.f)); float Dl = First;
			for (int32 B = 0; B < Bin.Num(); ++B) if (Bin[B].Y > 0.) { Dl = FMath::Max(Dl, float(Bin[B].X / Bin[B].Y)); Vw.Prof.Add(FVector2f(Dl, B * 1.5f + 0.75f)); }
			Vw.Prof.Add(FVector2f(Dl, Vw.Prof.Last().Y + 40.f));
		}
	}
	UE_LOG(LogPF, Display, TEXT("PF view %d stands: %d / %d / %d pieces in %.1f ms"), Key, Ops[LGround].Num(), Ops[LStands].Num(), Ops[LNear].Num(), (FPlatformTime::Seconds() - T0) * 1000.0);
}

void FPFStadium3D::DrawView(UCanvas* C, int32 Part, const FViewDraw& D, float FanScale, const FPFCrowdView& Crowd)
{
	Vw.D = D;
	DrawLayer(C, Part == 0 ? LGround : Part == 1 ? LStands : LNear, FVector2D::ZeroVector, 1.f, FanScale, Part == 0 ? Crowd : Live19(Crowd));
}

// v0.32 pan33: a camera that follows the play. Two pictures a little larger than the screen: one is shown, the other is drawn over two frames. What is shown
// was seen from where the camera stood a moment ago, so it is moved: a row of it shows the stand opposite at some height, and that is so far off; how far
// it goes across, up or down follows from that. (Standing still it goes nowhere: the picture is as it was drawn)
bool FPFStadium3D::DrawMoving33(UCanvas* C, FSlice& Sl, const FViewDraw& D, float FanScale, const FPFCrowdView& Crowd)
{
	UWorld* W = GWorld; const int32 SW = FMath::RoundToInt(C->ClipX), SH = FMath::RoundToInt(C->ClipY); if (!W || SW < 16 || SH < 16 || Vw.Prof.Num() < 3) return false;
	static const int32 Parts = []{ int32 N = 2; FParse::Value(FCommandLine::Get(), TEXT("pfpan33="), N); return FMath::Clamp(N, 1, 6); }();
	const int32 M = FMath::CeilToInt(SH * 0.05f), RW = SW + 2 * M, RH = SH + 2 * M;
	auto Same = [&](const FViewDraw& A) { return A.Ax.Equals(D.Ax, 1e-4) && A.Ay.Equals(D.Ay, 1e-4) && FMath::IsNearlyEqual(A.Az, D.Az, 1e-4f) && FMath::IsNearlyEqual(A.Persp, D.Persp, 1e-7f) && A.C.Equals(D.C, 0.01); };
	const double Now = FPlatformTime::Seconds(); const bool bStale = Now - Sl.Last > 0.5; Sl.Last = Now;
	auto Px = [&](const FVector2D& G) { return (D.Ax * G.X + D.Ay * G.Y).Size(); };
	const bool bSteady = Sl.bPrev && !bStale && Same(Sl.Prev) && Px(Sl.Prev.At - D.At) < M; Sl.Prev = D; Sl.bPrev = true;   // a camera that turns, zooms or cuts: straight to the screen
	if (!bSteady || Sl.Key != Vw.Key) { Sl.Key = Vw.Key; Sl.bShow = false; Sl.At = 0; if (!bSteady) return false; }
	if (Sl.Rt[0] && Sl.Rt[1] && (Sl.W != RW || Sl.H != RH)) { for (auto& R : Sl.Rt) R->ResizeTarget(RW, RH); Sl.W = RW; Sl.H = RH; Sl.bShow = false; Sl.At = 0; }
	if (!Sl.Rt[0] || !Sl.Rt[1])
	{
		for (auto& R : Sl.Rt) { R = NewObject<UTextureRenderTarget2D>(GetTransientPackage()); R->RenderTargetFormat = RTF_RGBA8_SRGB; R->TargetGamma = 1.f; R->ClearColor = FLinearColor(0, 0, 0, 0); R->Filter = TF_Nearest; R->bAutoGenerateMips = false; R->InitAutoFormat(RW, RH); R->UpdateResourceImmediate(true); }
		Sl.W = RW; Sl.H = RH; Sl.bShow = false; Sl.At = 0;
	}
	const int32 N = Ops[LStands].Num(); UTextureRenderTarget2D* R = Sl.Rt[Sl.Back];
	if (!Sl.At) { Sl.D[Sl.Back] = D; UKismetRenderingLibrary::ClearRenderTarget2D(W, R, FLinearColor(0, 0, 0, 0)); }
	{
		UCanvas* Rc = nullptr; FVector2D Sz; FDrawToRenderTargetContext Cx; UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(W, R, Rc, Sz, Cx);
		if (!Rc) return false;
		FViewDraw Dm = Sl.D[Sl.Back]; Dm.C += FVector2D(M, M);
		auto Cut = [&](int32 k) { return k >= Parts ? N : int32(int64(N) * k / Parts); };
		Vw.I0 = Cut(Sl.At); Vw.I1 = Cut(Sl.At + 1); DrawView(Rc, 1, Dm, FanScale, Crowd); Vw.I0 = 0; Vw.I1 = MAX_int32; ++Sl.At; Vw.D = D;
		UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(W, Cx);
		if (Sl.At >= Parts) { Sl.At = 0; Sl.Back = 1 - Sl.Back; Sl.bShow = true; }
	}
	if (!Sl.bShow) return false;
	const FViewDraw& A = Sl.D[1 - Sl.Back]; if (Px(A.At - D.At) > M * 0.9) { Sl.bShow = false; return false; }
	// each point of the slope: its row in the picture, its row on the screen, and where the picture's two edges come to on that row
	struct FRow { double Yo, Yn, X0, X1; }; TArray<FRow, TInlineAllocator<48>> Rows;
	const FVector2D Hd(Vw.H);
	for (const FVector2f& Pf : Vw.Prof)
	{
		const FVector2D W0 = Hd * Pf.X;   // a point straight ahead of the pitch's middle, that far off
		auto See = [&](const FViewDraw& E, double& X, double& Y, double& Q) { const FVector2D V = W0 - E.At; const FVector2D S = E.Ax * V.X + E.Ay * V.Y; Q = 1. - E.Persp * S.Y; X = E.C.X + S.X / FMath::Max(Q, 0.05); Y = E.C.Y + (S.Y + Pf.Y * E.Az) / FMath::Max(Q, 0.05); };
		double Xo, Yo, Qo, Xn, Yn, Qn; See(A, Xo, Yo, Qo); See(D, Xn, Yn, Qn); if (Qo < 0.14 || Qn < 0.14) continue;
		const double K = Qo / Qn; FRow Rw; Rw.Yo = Yo + M; Rw.Yn = Yn; Rw.X0 = Xn + (0. - M - Xo) * K; Rw.X1 = Xn + (double(SW) + M - Xo) * K;
		if (Rows.Num() && Rw.Yo > Rows.Last().Yo - 0.5) continue;   // up the picture, always
		Rows.Add(Rw);
	}
	if (Rows.Num() < 2) return false;
	// to the picture's own top and bottom
	auto On = [](const FRow& P, const FRow& Q, double Y) { const double T = (Y - P.Yo) / (Q.Yo - P.Yo); FRow O; O.Yo = Y; O.Yn = P.Yn + (Q.Yn - P.Yn) * T; O.X0 = P.X0 + (Q.X0 - P.X0) * T; O.X1 = P.X1 + (Q.X1 - P.X1) * T; return O; };
	if (Rows[0].Yo < RH) Rows.Insert(FRow{ double(RH), Rows[0].Yn + (RH - Rows[0].Yo), Rows[0].X0, Rows[0].X1 }, 0);
	if (Rows.Last().Yo > 0.) { const FRow L = Rows.Last(); Rows.Add(FRow{ 0., L.Yn - L.Yo, L.X0, L.X1 }); }
	TArray<FCanvasUVTri> Tr;
	for (int32 i = 0; i + 1 < Rows.Num(); ++i)
	{
		FRow P = Rows[i], Q = Rows[i + 1]; if (Q.Yo >= RH || P.Yo <= 0.) continue;
		if (P.Yo > RH) P = On(Rows[i], Rows[i + 1], RH); if (Q.Yo < 0.) Q = On(Rows[i], Rows[i + 1], 0.);
		FCanvasUVTri T; T.V0_Color = T.V1_Color = T.V2_Color = FLinearColor::White; const double Vp = P.Yo / RH, Vq = Q.Yo / RH;
		T.V0_Pos = FVector2D(Q.X0, Q.Yn); T.V0_UV = FVector2D(0, Vq); T.V1_Pos = FVector2D(Q.X1, Q.Yn); T.V1_UV = FVector2D(1, Vq); T.V2_Pos = FVector2D(P.X1, P.Yn); T.V2_UV = FVector2D(1, Vp); Tr.Add(T);
		T.V1_Pos = T.V2_Pos; T.V1_UV = T.V2_UV; T.V2_Pos = FVector2D(P.X0, P.Yn); T.V2_UV = FVector2D(0, Vp); Tr.Add(T);
	}
	FCanvasTriangleItem TI(Tr, Sl.Rt[1 - Sl.Back]->GetResource()); TI.BlendMode = SE_BLEND_Masked; C->DrawItem(TI);
	// test: -pfpancheck: the same frame both ways, one frame in ninety while the camera moves (Saved/pan_<n>_<whole or moved>.png; the number is how far it moved, in pixels)
	static const bool bCheck = FParse::Param(FCommandLine::Get(), TEXT("pfpancheck")); static int32 Fc = 0, Fs = 0;
	if (bCheck && ++Fc >= 90 && Px(A.At - D.At) > 1.5 && Fs < 60)
	{
		Fc = 0; UTextureRenderTarget2D* X = NewObject<UTextureRenderTarget2D>(GetTransientPackage()); X->RenderTargetFormat = RTF_RGBA8_SRGB; X->TargetGamma = 1.f; X->ClearColor = FLinearColor(0, 0, 0, 0); X->InitAutoFormat(SW, SH); X->UpdateResourceImmediate(true);
		for (int32 k = 0; k < 2; ++k)
		{
			UCanvas* Rc = nullptr; FVector2D Sz; FDrawToRenderTargetContext Cx; UKismetRenderingLibrary::ClearRenderTarget2D(W, X, FLinearColor(0, 0, 0, 0)); UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(W, X, Rc, Sz, Cx); if (!Rc) break;
			if (k) { FCanvasTriangleItem T2(Tr, Sl.Rt[1 - Sl.Back]->GetResource()); T2.BlendMode = SE_BLEND_Masked; Rc->DrawItem(T2); } else DrawView(Rc, 1, D, FanScale, Crowd);
			UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(W, Cx);
			UKismetRenderingLibrary::ExportRenderTarget(W, X, FPaths::ProjectSavedDir(), FString::Printf(TEXT("pan_%02d_%s_%d.png"), Fs, k ? TEXT("moved") : TEXT("whole"), FMath::RoundToInt(Px(A.At - D.At))));
		}
		++Fs;
	}
	return true;
}

// two pictures: one is shown, the other is being drawn, an eighth of the pieces at a time (they go back to front, so the parts lie right). Nothing is
// shown from here until the first is finished
bool FPFStadium3D::DrawSliced(UCanvas* C, FSlice& Sl, const FViewDraw& D, float FanScale, const FPFCrowdView& Crowd)
{
	UWorld* W = GWorld; const int32 SW = FMath::RoundToInt(C->ClipX), SH = FMath::RoundToInt(C->ClipY); if (!W || SW < 16 || SH < 16) return false;
	const double Now = FPlatformTime::Seconds(); const float Dt = float(FMath::Clamp(Now - Sl.Last, 0.001, 0.1)); if (Now - Sl.Last > 0.5) { Sl.bShow = false; Sl.At = 0; } Sl.Last = Now;
	if (Sl.Key != Vw.Key) { Sl.Key = Vw.Key; Sl.bShow = false; Sl.At = 0; }
	if (Sl.Rt[0] && Sl.Rt[1] && (Sl.W != SW || Sl.H != SH)) { for (auto& R : Sl.Rt) R->ResizeTarget(SW, SH); Sl.W = SW; Sl.H = SH; Sl.bShow = false; Sl.At = 0; }
	if (!Sl.Rt[0] || !Sl.Rt[1])
	{
		for (auto& R : Sl.Rt) { R = NewObject<UTextureRenderTarget2D>(GetTransientPackage()); R->RenderTargetFormat = RTF_RGBA8_SRGB; R->TargetGamma = 1.f; R->ClearColor = FLinearColor(0, 0, 0, 0); R->Filter = TF_Nearest; R->bAutoGenerateMips = false; R->InitAutoFormat(SW, SH); R->UpdateResourceImmediate(true); }
		Sl.W = SW; Sl.H = SH; Sl.bShow = false; Sl.At = 0;
	}
	auto Same = [&](const FViewDraw& A) { return A.Ax.Equals(D.Ax, 1e-4) && A.Ay.Equals(D.Ay, 1e-4) && FMath::IsNearlyEqual(A.Az, D.Az, 1e-4f) && FMath::IsNearlyEqual(A.Persp, D.Persp, 1e-7f) && A.C.Equals(D.C, 0.01); };
	if (Sl.bShow && !Same(Sl.D[1 - Sl.Back])) Sl.bShow = false;
	if (Sl.At && !Same(Sl.D[Sl.Back])) Sl.At = 0;
	const int32 Parts = 8, N = Ops[LStands].Num(), Do = FMath::Clamp(FMath::CeilToInt(Dt / 0.066f * Parts), 1, Parts);
	UTextureRenderTarget2D* R = Sl.Rt[Sl.Back];
	if (!Sl.At) { Sl.D[Sl.Back] = D; UKismetRenderingLibrary::ClearRenderTarget2D(W, R, FLinearColor(0, 0, 0, 0)); }
	{
		UCanvas* Rc = nullptr; FVector2D Sz; FDrawToRenderTargetContext Cx; UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(W, R, Rc, Sz, Cx);
		if (!Rc) return false;
		const int32 To = FMath::Min(Parts, Sl.At + Do); Vw.I0 = N * Sl.At / Parts; Vw.I1 = N * To / Parts; DrawView(Rc, 1, Sl.D[Sl.Back], FanScale, Crowd); Vw.I0 = 0; Vw.I1 = MAX_int32; Sl.At = To;
		UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(W, Cx);
		if (Sl.At >= Parts) { Sl.At = 0; Sl.Back = 1 - Sl.Back; Sl.bShow = true; }
	}
	if (!Sl.bShow) return false;
	const FViewDraw& A = Sl.D[1 - Sl.Back]; const FVector2D G = A.At - D.At, Of = A.Ax * G.X + A.Ay * G.Y;   // (a shaken camera: straight to the screen, or an edge would be bare)
	if (Of.SizeSquared() > 0.25) return false;
	FCanvasTileItem T(FVector2D(FMath::RoundToFloat(Of.X), FMath::RoundToFloat(Of.Y)), Sl.Rt[1 - Sl.Back]->GetResource(), FVector2D(SW, SH), FVector2D(0, 0), FVector2D(1, 1), FLinearColor::White); T.BlendMode = SE_BLEND_Masked; C->DrawItem(T);
	return true;
}
