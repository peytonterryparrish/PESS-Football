// COUPE 98: the front end. v0.12 set the French summer of 1998; v0.13 redraws every screen with the owner's own 1998 sheets
// (the toolkit is PFKit98.cpp, the art Tools/wc98/ui). C* helpers take design units (a 1920x1080 grid, see BeginLayout).
// No official marks, no real names, no words baked into pictures.
#include "PFFlow.h"
#include "PFView28.h"
#include "PFCore.h"
#include "PFGame.h"
#include "PFWorld.h"
#include "PFNation.h"
#include "PFCup.h"
#include "PFModes.h"
#include "PFEdit.h"
#include "PFEditor.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Misc/ConfigCacheIni.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#define COUPE(N) TEXT("GameData/UI/coupe/" N ".png")

FLinearColor PFHex(uint32 H, float A)
{
	FLinearColor C = FLinearColor::FromSRGBColor(FColor(uint8(H >> 16), uint8(H >> 8), uint8(H)));
	C.A = A;
	return C;
}
FLinearColor PFKitCol(const FLinearColor& K, float A) { FLinearColor C = FLinearColor::FromSRGBColor(FColor(uint8(K.R * 255.f), uint8(K.G * 255.f), uint8(K.B * 255.f))); C.A = A; return C; }

static const FString& PFVersion()
{
	static const FString V = []() { FString S = TEXT("0.14.1"); GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), S, GGameIni); return TEXT("V") + S; }();
	return V;
}

// ------------------------------------------------------------------------------------------------ text
static const float EmK = 1.172f;      // Roboto: line height / em
void UPFFlow::CTx(UCanvas* C, const FString& S, float X, float Y, float Px, FLinearColor Col, EPFAlign Al, bool bDisp, float MaxW, float Shadow)
{
	const FPFFont& F = bDisp ? FontDisp : FontCond;
	if (!F.Tex) { DText(C, S, X, Y, Px / 40.f, Col, Al); return; }
	float Sc = Px * EmK / F.Line * MU;
	// v0.19.5: a text too long for its place first gets narrower letters (down to 72%), then smaller ones, so a row of names
	// keeps one height and a name of 20 or 30 letters can still be read
	float Xk = 1.f;
	if (MaxW > 0.f) { const float W = F.Measure(S, Sc), R = W > 0.f ? MaxW * MU / W : 1.f; if (R < 1.f) { static const bool bNarrow = PF::Ship(TEXT("narrow195")); Xk = bNarrow ? FMath::Max(R, 0.72f) : 1.f; Sc *= R / Xk; } }
	const float Yy = OY + Y * MU + (Px * EmK * MU - F.Line * Sc) * 0.5f;
	if (Shadow > 0.f) TextFont(C, F, S, OX + X * MU + Shadow * MU, Yy + Shadow * MU, Sc, PFHex(0x040A34, 0.75f * Col.A), Al, Xk);
	TextFont(C, F, S, OX + X * MU, Yy, Sc, Col, Al, Xk);
}

void UPFFlow::CTxV(UCanvas* C, const FString& S, float X, float Y, float H, float Px, FLinearColor Col, EPFAlign Al, bool bDisp, float MaxW, float Shadow)
{
	CTx(C, S, X, Y + (H - 0.711f * Px) * 0.5f - 0.216f * Px, Px, Col, Al, bDisp, MaxW, Shadow);   // centred on the capitals
}

float UPFFlow::CMeasure(const FString& S, float Px, bool bDisp) const
{
	const FPFFont& F = bDisp ? FontDisp : FontCond;
	return F.Tex ? F.Measure(S, Px * EmK / F.Line) : S.Len() * Px * 0.5f;
}

int32 UPFFlow::CWrap(UCanvas* C, const FString& S, float X, float Y, float W, float Px, FLinearColor Col)
{
	TArray<FString> Words; S.ParseIntoArray(Words, TEXT(" "));
	FString Cur; int32 N = 0;
	for (const FString& Wd : Words)
	{
		const FString Try = Cur.IsEmpty() ? Wd : Cur + TEXT(" ") + Wd;
		if (!Cur.IsEmpty() && CMeasure(Try, Px) > W) { CTx(C, Cur, X, Y + N++ * Px * 1.3f, Px, Col); Cur = Wd; }
		else Cur = Try;
	}
	if (!Cur.IsEmpty()) CTx(C, Cur, X, Y + N++ * Px * 1.3f, Px, Col);
	return N;
}

// ------------------------------------------------------------------------------------------------ pieces
void UPFFlow::BadgeFit(UCanvas* C, const FString& Path, float X, float Y, float W, float H, FLinearColor Tint)
{
	UTexture2D* T = GetTex(Path);
	if (!T) return;
	const float K = FMath::Min(W / T->GetSizeX(), H / T->GetSizeY()), Tw = T->GetSizeX() * K, Th = T->GetSizeY() * K;
	Tex(C, Path, X + (W - Tw) * 0.5f, Y + (H - Th) * 0.5f, Tw, Th, Tint);
}

void UPFFlow::CFlag(UCanvas* C, const FString& Nation, float X, float Y, float W, float H, bool bWave, float A)
{
	UTexture2D* T = GetTex(PFWorld::FlagPath(Nation));
	if (!T) return;
	if (!bWave)
	{
		DBox(C, X - 3, Y - 3, W + 6, H + 6, PFHex(0x050A1E, A));
		const FVector2D P0 = DP(X, Y), P1 = DP(X + W, Y + H);
		TexUV(C, T, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, 0, 0, T->GetSizeX(), T->GetSizeY(), FLinearColor(1, 1, 1, A));
		return;
	}
	// v0.15 (owner: "These wavy flags in 3D look amazing, but can you pixelate them a little bit more"): the flag is drawn
	// from a small copy of itself with hard pixels, in whole-pixel columns that rise and fall a pixel at a time, the light
	// on the folds in five steps
	const float Pz = FMath::Max(3.f, FMath::RoundToFloat(W / 56.f));
	const int32 Gw = FMath::Max(8, FMath::RoundToInt(W / Pz)), Gh = FMath::Max(6, FMath::RoundToInt(H / Pz));
	const FString Key = FString::Printf(TEXT("pxflag/%s/%dx%d"), *PFWorld::FlagPath(Nation), Gw, Gh);
	if (!HasTex(Key))
	{
		TArray<uint8> Raw, Lo; int32 Rw = 0, Rh = 0; UTexture2D* Made = nullptr;
		if (PF::LoadPngRaw(PFWorld::FlagPath(Nation), Raw, Rw, Rh) && Rw > 0 && Rh > 0)
		{
			Lo.SetNumZeroed(Gw * Gh * 4);
			for (int32 y = 0; y < Gh; ++y) for (int32 x = 0; x < Gw; ++x)
			{
				const int32 X0 = x * Rw / Gw, X1 = FMath::Max(X0 + 1, (x + 1) * Rw / Gw), Y0 = y * Rh / Gh, Y1 = FMath::Max(Y0 + 1, (y + 1) * Rh / Gh);
				uint32 Acc[4] = {}; int32 Nn = 0;
				for (int32 yy = Y0; yy < Y1; ++yy) for (int32 xx = X0; xx < X1; ++xx) { const uint8* Q = &Raw[(yy * Rw + xx) * 4]; for (int32 c = 0; c < 4; ++c) Acc[c] += Q[c]; ++Nn; }
				for (int32 c = 0; c < 4; ++c) Lo[(y * Gw + x) * 4 + c] = uint8(Acc[c] / FMath::Max(1, Nn));
			}
			Made = PF::MakeTexture(Lo, Gw, Gh, true, false, false);
		}
		PutTex(Key, Made);
	}
	UTexture2D* Lt = GetTex(Key); if (!Lt) Lt = T;
	const float Tu = Lt->GetSizeX() / float(Gw), Tv = Lt->GetSizeY();
	for (int32 i = 0; i < Gw; ++i)
	{
		const float F = i / float(Gw), Amp = H * 0.06f * FMath::Min(1.f, F * 2.2f);
		const float Ph = Time * 3.4f - F * 8.f, Dy = FMath::RoundToFloat(FMath::Sin(Ph) * Amp / Pz) * Pz, Sh = 0.80f + FMath::RoundToFloat((0.5f + 0.5f * FMath::Cos(Ph)) * 4.f) / 4.f * 0.2f;
		const FVector2D P0 = DP(X + i * Pz, Y + Dy), P1 = DP(X + (i + 1) * Pz, Y + Dy + Gh * Pz);
		TexUV(C, Lt, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, Tu * i, 0, Tu * (i + 1), Tv, FLinearColor(Sh, Sh, Sh, A));
	}
}

// v0.18 (owner: "On the sticker album, the flags can be a touch pixelated"): the flag from a small master of itself (each
// master pixel the average of its patch of the 240 x 160 flag), drawn nearest pixel at whole screen pixels: no blur, the 1998
// pixel look. A flag pixel is about a 48th of the flag's width (at least 2 screen pixels); a tiny flag (under 40 pixels, on
// a small sticker) is kept at one, still crisp. bGrey: in grey, for a sticker not found yet.
void UPFFlow::CFlagPx(UCanvas* C, const FString& Nation, float X, float Y, float W, float H, float A, bool bGrey, float Edge)
{
	const FString Path = PFWorld::FlagPath(Nation);
	const FVector2D P0 = DP(X, Y), P1 = DP(X + W, Y + H);
	const float Ws = P1.X - P0.X, Hs = P1.Y - P0.Y; if (Ws < 2.f || Hs < 2.f) return;
	const int32 Pz = Ws < 40.f ? 1 : FMath::Max(2, FMath::RoundToInt(Ws / 80.f));   // about 80 master pixels across: "a touch pixelated"
	const int32 Gw = FMath::Max(2, FMath::RoundToInt(Ws / Pz)), Gh = FMath::Max(2, FMath::RoundToInt(Hs / Pz));
	const FString Key = FString::Printf(TEXT("pxflag2/%s/%dx%d%s"), *Path, Gw, Gh, bGrey ? TEXT("g") : TEXT(""));
	if (!HasTex(Key))
	{
		TArray<uint8> Raw, Lo; int32 Rw = 0, Rh = 0; UTexture2D* Made = nullptr;
		if (PF::LoadPngRaw(Path, Raw, Rw, Rh) && Rw > 0 && Rh > 0)
		{
			Lo.SetNumZeroed(Gw * Gh * 4);
			for (int32 y = 0; y < Gh; ++y) for (int32 x = 0; x < Gw; ++x)
			{
				// the patch's commonest colour (not its average): a stripe's edge stays one hard step, never a blurred row
				const int32 X0 = x * Rw / Gw, X1 = FMath::Max(X0 + 1, (x + 1) * Rw / Gw), Y0 = y * Rh / Gh, Y1 = FMath::Max(Y0 + 1, (y + 1) * Rh / Gh);
				TMap<uint32, int32> Cn; uint32 Pick = 0; int32 Most = 0;
				for (int32 yy = Y0; yy < Y1; ++yy) for (int32 xx = X0; xx < X1; ++xx) { uint32 V; FMemory::Memcpy(&V, &Raw[(yy * Rw + xx) * 4], 4); const int32 Nv = ++Cn.FindOrAdd(V); if (Nv > Most) { Most = Nv; Pick = V; } }
				uint8* D = &Lo[(y * Gw + x) * 4]; FMemory::Memcpy(D, &Pick, 4);
				if (bGrey) { const uint8 L = uint8(FMath::Clamp(D[0] * 0.11f + D[1] * 0.59f + D[2] * 0.30f, 0.f, 255.f)); D[0] = D[1] = D[2] = L; }   // B G R A
			}
			Made = PF::MakeTexture(Lo, Gw, Gh, true, false, false);
		}
		PutTex(Key, Made);
	}
	UTexture2D* T = GetTex(Key); if (!T) { CFlag(C, Nation, X, Y, W, H, false, A); return; }
	// whole screen pixels, centred on the box asked for
	const float Dw = Gw * Pz, Dh = Gh * Pz, Sx = FMath::RoundToFloat(P0.X + (Ws - Dw) * 0.5f), Sy = FMath::RoundToFloat(P0.Y + (Hs - Dh) * 0.5f);
	const float B = Edge == 3.f ? 3.f * MU : FMath::Max(1.f, FMath::RoundToFloat(Edge * MU)); Box(C, Sx - B, Sy - B, Dw + 2 * B, Dh + 2 * B, PFHex(0x050A1E, A));
	TexUV(C, T, Sx, Sy, Dw, Dh, 0, 0, Gw, Gh, bGrey ? FLinearColor(0.42f, 0.43f, 0.46f, A) : FLinearColor(1, 1, 1, A));
}

void UPFFlow::CTier(UCanvas* C, int32 N, float X, float Y, float H)
{
	if (UI2()) { for (int32 i = 0; i < 5; ++i) CBall2(C, true, X + i * H * 1.12f, Y, H, i < N ? FLinearColor::White : FLinearColor(0.10f, 0.12f, 0.2f, 0.55f)); return; }   // -pfui2: the gold 1998 ball
	for (int32 i = 0; i < 5; ++i) DTex(C, TEXT("GameData/UI/c98/px/ball.png"), X + i * H * 1.12f, Y, H, H, i < N ? FLinearColor::White : FLinearColor(0.10f, 0.12f, 0.2f, 0.55f));
}

void UPFFlow::CHead(UCanvas* C, const FString& Title, const FString& Sub, const FString& Right, const FString& Right2)
{
	Box(C, 0, 0, C->ClipX, OY + 92 * MU, PFHex(0x050A1E, 0.92f));
	const uint32 Tri[3] = { 0x1F3FB8, 0xF4F1E6, 0xE0262E };
	for (int32 i = 0; i < 3; ++i) Box(C, 0, OY + (92 + i * 3) * MU, C->ClipX, 3 * MU + 1, PFHex(Tri[i]));
	FCanvasTileItem It(DP(44, 10), GetTex(COUPE("cocarde"))->GetResource(), FVector2D(72, 72) * MU, FLinearColor::White);
	It.Rotation = FRotator(0, Time * 12.f, 0); It.PivotPoint = FVector2D(0.5f, 0.5f); It.BlendMode = SE_BLEND_Translucent; C->DrawItem(It);
	bool bAcc = false; for (TCHAR Ch : Title) bAcc |= Ch > 127;      // an accent needs room above the capitals
	CPx(C, Title, 140, Sub.IsEmpty() ? 20 : bAcc || Title.Len() > 24 ? (PF::Ship(TEXT("fit32")) && bAcc ? 9 : PF::Ship(TEXT("text32")) ? 12 : 17) : PF::Ship(TEXT("text32")) ? (PF::Ship(TEXT("fit32")) ? (PF::Ship(TEXT("head33")) ? 10 : 3) : 5) : 7, Title.Len() > 24 ? 2.f : bAcc ? 2.5f : PF::Ship(TEXT("head33")) ? 2.6f : 3.f, EPFAlign::Left, false, 1040);
	if (!Sub.IsEmpty()) CTxV(C, Sub, 142, PF::Ship(TEXT("text32")) ? (PF::Ship(TEXT("fit32")) ? 62 : 60) : 68, PF::Ship(TEXT("text32")) ? (PF::Ship(TEXT("fit32")) ? 27 : 29) : 22, PF::Ship(TEXT("text32")) ? 26 : 21, PFHex(PF::Ship(TEXT("text32")) ? 0xC6CCE4 : 0xA9B0D0), EPFAlign::Left, false, 1000);
	if (!Right.IsEmpty()) CTxV(C, Right, 1872, 10, 46, 38, FLinearColor::White, EPFAlign::Right, true, 660);
	if (!Right2.IsEmpty()) CTxV(C, Right2, 1872, 57, 32, 27, PFHex(PF::Ship(TEXT("text32")) ? 0xC6CCE4 : 0xA9B0D0), EPFAlign::Right, false, 660);
}

// the bar at the foot: what each button does, with the pad's glyphs or the keyboard's, whichever was used last; a click presses it
void UPFFlow::CHints(UCanvas* C, const TArray<FString>& Hints)
{
	const float Y0 = OY + 1020 * MU;
	Box(C, 0, Y0, C->ClipX, C->ClipY - Y0, PFHex(0x050A1E));
	const uint32 Tri[3] = { 0x1F3FB8, 0xF4F1E6, 0xE0262E };
	for (int32 i = 0; i < 3; ++i) Box(C, C->ClipX * i / 3.f, Y0 - 3 * MU, C->ClipX / 3.f + 1, 3 * MU + 1, PFHex(Tri[i]));
	float X = 48;
	for (const FString& H : Hints)
	{
		FString Key, Label;
		if (!H.Split(TEXT(":"), &Key, &Label)) Label = H;
		const float X0 = X;
		if (bPadLast)
		{
			static const TMap<FString, const TCHAR*> Ic = { { TEXT("A"), TEXT("pad_a") }, { TEXT("B"), TEXT("pad_b") }, { TEXT("X"), TEXT("pad_x") }, { TEXT("Y"), TEXT("pad_y") }, { TEXT("LB"), TEXT("pad_l1") }, { TEXT("RB"), TEXT("pad_r1") }, { TEXT("UD"), TEXT("dpad") }, { TEXT("LR"), TEXT("dpad") } };
			if (const TCHAR* const* P = Ic.Find(Key)) { const float W = Key.Len() == 2 && Key[1] == 'B' ? 52.f : 44.f; CIcon(C, *P, X, 1027, W, 46); X += W + 10; }
		}
		else
		{
			static const TMap<FString, const TCHAR*> Kb = { { TEXT("A"), TEXT("ENTER") }, { TEXT("B"), TEXT("ESC") }, { TEXT("X"), TEXT("K") }, { TEXT("Y"), TEXT("I") }, { TEXT("LB"), TEXT("Q") }, { TEXT("RB"), TEXT("E") }, { TEXT("UD"), TEXT("ARROWS") }, { TEXT("LR"), TEXT("< >") } };
			if (const TCHAR* const* P = Kb.Find(Key))
			{
				const float W = FMath::Max(42.f, CMeasure(*P, 22) + 26);
				DBox(C, X, 1029, W, 42, PFHex(0x4A5378)); DBox(C, X + 2, 1031, W - 4, 34, PFHex(0xD6DCF0)); DBox(C, X + 4, 1033, W - 8, 28, PFHex(0xA9B0D0));
				CTxV(C, *P, X + W * 0.5f, 1032, 30, 22, PFHex(0x050A1E), EPFAlign::Center); X += W + 10;
			}
		}
		CTxV(C, Label, X, 1027, 46, 26, PFHex(0xF4F1E6)); X += CMeasure(Label, 26);
		if (Key.Len() && Key != TEXT("UD") && Key != TEXT("LR")) Hot(X0, 1022, X - X0, 56, nullptr, 0, Key == TEXT("LB") ? 'Q' : Key == TEXT("RB") ? 'E' : Key[0]);
		X += 40;
	}
}

// a column of buttons; the item's Icon field carries its small second line
void UPFFlow::CMenu(UCanvas* C, TArray<FPFMenuItem>& Items, int32 S, float X, float Y, float W, float RowH, float Gap)
{
	int32* Sp = Screen == EPFScreen::Match && bPause ? &PauseSel : Screen == EPFScreen::Nation && UPFNation::Get(this) ? &UPFNation::Get(this)->Sel : Screen == EPFScreen::Cup && UPFCup::Get(this) ? &UPFCup::Get(this)->Sel : &Sel;
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FPFMenuItem& It = Items[i];
		const bool bSel = i == S, bSub = !It.Icon.IsEmpty();
		const float Ry = Y + i * (RowH + Gap), Px = bSub ? RowH * 0.46f : RowH * 0.52f;
		Hot(X, Ry, W, RowH, Sp, i);
		CNine(C, !It.bEnabled ? TEXT("btn_dis") : bSel ? TEXT("btn_sel") : TEXT("btn"), X, Ry, W, RowH);
		if (bSel) { if (UI2()) CBall2(C, false, X - 40, Ry + RowH * 0.5f - 44 + 2 * FMath::Sin(Time * 7.f), 88.f); else CPart(C, TEXT("ball"), X - 40, Ry + RowH * 0.5f - 46 + 2 * FMath::Sin(Time * 7.f), 3.f); }
		const FLinearColor Col = bSel ? FLinearColor::White : PFHex(0xF4F1E6), Cs = bSel ? PFHex(0xD6E2FF) : PFHex(0xA9B0D0);
		float ValW = 0.f;
		if (It.Value)
		{
			const FString V = bSel && It.OnChange ? TEXT("<  ") + It.Value() + TEXT("  >") : It.Value();
			ValW = FMath::Min(W * 0.58f, CMeasure(V, Px * 0.9f)) + 40;
			CTxV(C, V, X + W - 30, Ry, RowH, Px * 0.9f, bSel ? PFHex(0xFFE680) : PFHex(0xFFD23C), EPFAlign::Right, false, W * 0.58f);
			if (It.OnChange) { Hot(X + W * 0.4f, Ry, W * 0.3f, RowH, Sp, i, '<'); Hot(X + W * 0.7f, Ry, W * 0.3f, RowH, Sp, i, '>'); }
		}
		CTxV(C, It.Label, X + 64, Ry, bSub ? RowH * 0.66f : RowH, Px, Col, EPFAlign::Left, true, W - ValW - 90);
		if (bSub) CTxV(C, It.Icon, X + 66, Ry + RowH * 0.60f, RowH * 0.28f, RowH * 0.25f, Cs, EPFAlign::Left, false, W - ValW - 90);
	}
}

// the 32 flags, a column for each group
void UPFFlow::CNationGrid(UCanvas* C, int32 S, int32 HomeIdx, int32 AwayIdx, float X, float Y, float CW, float CH, TFunctionRef<float(int32)> Progress)
{
	const TArray<FPFClub>& N = PFWorld::Nations();
	UPFNation* Na = UPFNation::Get(this); UPFCup* Cu = UPFCup::Get(this); UPFEditor* Ed = UPFEditor::Get(this);
	int32* Sp = S < 0 ? nullptr : Screen == EPFScreen::Nation && Na ? &Na->Sel : Screen == EPFScreen::Cup && Cu ? &Cu->Sel : Screen == EPFScreen::Editor && Ed ? &Ed->Sel : &Sel;
	const float Fw = CW * 0.78f, Fh = Fw * 2.f / 3.f;
	static const bool bAlbumFlags = PF::Ship(TEXT("albumflags"));   // v0.18 ship state: on (-pfnoalbumflags: smooth flags in the album)
	const bool bPxFlags = bAlbumFlags && Screen == EPFScreen::Nation && Na && Na->Screen == EPFNScreen::Album;
	for (int32 g = 0; g < 8; ++g)
	{
		CNine(C, TEXT("slot"), X + g * CW + CW * 0.5f - 27, Y - 2, 54, 48);
		CPx(C, FString::Printf(TEXT("%c"), TEXT('A') + g), X + g * CW + CW * 0.5f, Y + 5, 2.f, EPFAlign::Center);
	}
	for (int32 i = 0; i < FMath::Min(32, N.Num()); ++i)
	{
		const float Cx = X + (i / 4) * CW + (CW - Fw) * 0.5f, Cy = Y + 64 + (i % 4) * CH;
		const bool bS = i == S, bH = i == HomeIdx, bA = i == AwayIdx;
		if (Sp) Hot(X + (i / 4) * CW, Cy - 8, CW, CH, Sp, i);
		if (bS || bH || bA)
		{
			const float E = 9.f; DBox(C, Cx - E, Cy - E, Fw + 2 * E, Fh + 2 * E, bS ? PFHex(0xF6B91C) : bH ? PFHex(0x4F8BFF) : PFHex(0xE0262E));
			if (bS) CNine(C, TEXT("sel"), Cx - E - 3, Cy - E - 3, Fw + 2 * E + 6, Fh + 2 * E + 6, 0.6f + 0.4f * FMath::Sin(Time * 8.f));
		}
		if (bPxFlags) CFlagPx(C, N[i].Id, Cx, Cy, Fw, Fh); else CFlag(C, N[i].Id, Cx, Cy, Fw, Fh, false);
		CTxV(C, N[i].Short, Cx + Fw * 0.5f, Cy + Fh + 11, 24, 25, bS ? PFHex(0xFFD23C) : FLinearColor::White, EPFAlign::Center);
		const float Pr = Progress(i);
		if (Pr >= 0.f) CMeter(C, Cx - 2, Cy + Fh + 38, Fw + 4, 14, Pr, Pr >= 1.f ? 0xF6B91C : 0x4F8BFF);
	}
}

bool UPFFlow::CGridMove(int32& S, const FPFPadState& Pad)
{
	const int32 Was = S; int32 g = S / 4, r = S % 4;
	if (Pad.pLeft) g = (g + 7) % 8;
	if (Pad.pRight) g = (g + 1) % 8;
	if (Pad.pUp) r = (r + 3) % 4;
	if (Pad.pDown) r = (r + 1) % 4;
	S = g * 4 + r;
	if (S != Was) PlaySfx(TEXT("ui_move"), 0.5f);
	return S != Was;
}

// how good a nation's lines are (its first eleven)
static const FIntVector4& NationLines(const FPFClub& N, int32& Ovr)
{
	static TMap<FString, TPair<FIntVector4, int32>> Cache; static int32 Ver = 0;
	if (Ver != PFEdit::Version()) { Cache.Reset(); Ver = PFEdit::Version(); }
	TPair<FIntVector4, int32>* F = Cache.Find(N.Id);
	if (!F)
	{
		const FPFTeamSetup T = PFWorld::NationTeam(N);
		int32 Sum[4] = { 0, 0, 0, 0 }, Cn[4] = { 0, 0, 0, 0 }, All = 0;
		for (const FPFPlayerSetup& P : T.XI) { const int32 R = int32(P.Role), O = P.Stats.Overall(P.Role == EPFRole::GK); Sum[R] += O; Cn[R]++; All += O; }
		for (int32 r = 0; r < 4; ++r) Sum[r] = Cn[r] ? FMath::RoundToInt(Sum[r] / float(Cn[r])) : 0;
		F = &Cache.Add(N.Id, { FIntVector4(Sum[0], Sum[1], Sum[2], Sum[3]), T.XI.Num() ? FMath::RoundToInt(All / float(T.XI.Num())) : 0 });
	}
	Ovr = F->Value;
	return F->Key;
}

void UPFFlow::CTeamCard(UCanvas* C, const FPFClub& N, const FString& Side, float X, float Y, float W, float H, bool bActive, bool bAway, bool bOppTable)
{
	CWin(C, X, Y, W, H, Side, bActive);
	const float Fw = FMath::Min(W * 0.56f, 260.f);
	const bool bU2 = UI2();
	if (bU2)
	{
		// -pfui2: the flag and the nation's crest side by side, the name on a plate
		const float Gw = FMath::Min(Fw * 0.74f, W * 0.5f - 44), Gh = Gw * 2 / 3, Cs = FMath::Min(132.f, Fw * 2 / 3 + 8);
		CFlag(C, N.Id, X + W * 0.5f - Gw - 16, Y + 62 + (Fw * 2 / 3 - Gh) * 0.5f, Gw, Gh, true);
		CCrest(C, N.Id, X + W * 0.5f + 12, Y + 62 + Fw / 3 - Cs * 0.5f, Cs);
	}
	else
	{
		CFlag(C, N.Id, X + (W - Fw) * 0.5f, Y + 62, Fw, Fw * 2 / 3, true);
		if (!N.Crest.IsEmpty()) { const FVector2D P = DP(X + W - 104, Y + 56); BadgeFit(C, N.Crest, P.X, P.Y, 76 * MU, 76 * MU); }
	}
	const float Ty = Y + 62 + Fw * 2 / 3 + 24;
	if (bU2) CPlate(C, bActive ? TEXT("modal_header_selected") : TEXT("modal_header_default"), X + 18, Ty - 6, W - 36, 58);
	CPx(C, N.Name, X + W * 0.5f, Ty + 6, 2.f, EPFAlign::Center, true, W - 50);
	CTier(C, N.Tier, X + W * 0.5f - 2.5f * 30 * 1.12f, Ty + 54, 30);
	int32 Ovr = 0; FIntVector4 L = NationLines(N, Ovr);
	if (bOppTable && UPFNation::OppScaled()) for (int32 i = 0; i < 4; ++i) L[i] = UPFNation::OppOvr(L[i]);   // v0.18 opp18: as My Nation plays them
	const float By = Ty + 100;
	for (int32 i = 0; i < 4; ++i)
	{
		const float Yy = By + i * 36;
		CTag(C, i, X + 24, Yy, 28); CTxV(C, FString::FromInt(L[i]), X + W - (PF::Ship(TEXT("fit32")) ? 34.f : 24.f), Yy, 28, 28, FLinearColor::White, EPFAlign::Right);
		CMeter(C, X + 78, Yy + 3, W - (PF::Ship(TEXT("fit32")) ? 158.f : 148.f), 22, FMath::Clamp((L[i] - 40) / 55.f, 0.05f, 1.f), 0xF6B91C);
	}
	const float Fy = By + 156, Fh = Y + H - Fy - 20;
	if (Fh > 80) { const float Iw = FMath::Min(W - 40, Fh * 264 / 314.f); CKitArt(C, N.Id, bAway ? N.Kits.Away : N.Kits.Home, X + (W - Iw) * 0.5f, Fy + (Fh - Iw * 314 / 264.f) * 0.5f, Iw * 314 / 264.f, 1.f, bActive ? 2 : 1); }
}

// ------------------------------------------------------------------------------------------------ screens
// v0.31 logo31 (-pfnologo31): the game's name is BONJOUR FOOTBALL 98, on the owner's own logo (Tools/coupe/logo31.py)
bool UPFFlow::Logo31() { static const bool b = PF::Ship(TEXT("logo31")) && FPaths::FileExists(PF::DataPath(TEXT("GameData/UI/c98/logo/bf98_t.png"))); return b; }
bool UPFFlow::DrawLogo31(UCanvas* C, const TCHAR* Tex, float X, float Y, float W, float A)
{
	UTexture2D* T = GetTex(FString(TEXT("GameData/UI/c98/logo/")) + Tex + TEXT(".png")); if (!T || !T->GetResource()) return false;
	const FVector2D P0 = DP(X, Y), P1 = DP(X + W, Y + W * T->GetSizeY() / T->GetSizeX()); FCanvasTileItem I(P0, T->GetResource(), P1 - P0, FLinearColor(1, 1, 1, A)); I.BlendMode = SE_BLEND_Translucent; C->DrawItem(I); return true;
}

void UPFFlow::CDrawTitle(UCanvas* C)
{
	MenuBack27(C, true, 0.f); FilmDraw(C, TEXT("title"), 0.18f); MenuAir27(C, true);
	for (int32 i = 0; i < 10; ++i) Box(C, 0, C->ClipY * (0.62f + i * 0.038f), C->ClipX, C->ClipY * 0.038f + 1, PFHex(0x050A1E, i * 0.07f));
	// the logo on a tricolour banner
	const float In0 = MenuIn27(0), Bob = 4.f * FMath::Sin(Time * 1.6f) - 520.f * (1.f - In0);   // v0.27: the banner comes down as the title opens
	const bool b31 = Logo31(); if (b31) DrawLogo31(C, TEXT("bf98_t"), 960 - 470, 36 + Bob * 1.35f, 940);
	if (!b31) {
	CPart(C, TEXT("swoosh"), 960 - 144 * 4.5f, 118 + Bob, 9.f);
	FCanvasTileItem K(DP(960 - 95, 70 + Bob), GetTex(COUPE("cocarde"))->GetResource(), FVector2D(190, 190) * MU, FLinearColor::White);
	K.Rotation = FRotator(0, Time * 10.f, 0); K.PivotPoint = FVector2D(0.5f, 0.5f); K.BlendMode = SE_BLEND_Translucent; C->DrawItem(K);
	CPx(C, TEXT("COUPE 98"), 960, 282 + Bob, 6.f, EPFAlign::Center);
	}
	CRibbon(C, TEXT("32 NATIONS - ONE SUMMER"), 2, 960 - 1700.f * (1.f - MenuIn27(3)), b31 ? 634 : 560, 900, 1.f, 2.f);
	// the parade of flags
	const TArray<FPFClub>& N = PFWorld::Nations();
	DBox(C, -400, 876, 2720, 104, PFHex(0x050A1E, 0.75f));
	const float Sp = 152, Tot = Sp * FMath::Max(1, N.Num()), Off = FMath::Fmod(Time * 46.f, Tot);
	for (int32 k = 0; k < 2; ++k) for (int32 i = 0; i < N.Num(); ++i) { const float Fx = i * Sp - Off + k * Tot - 140; if (Fx > -600 && Fx < 2500) CFlag(C, N[i].Id, Fx, 888, 120, 80, false); }
	if (FMath::Fmod(Time, 1.1f) < 0.75f) CPx(C, TEXT("PRESS START"), 960, 770, 2.f, EPFAlign::Center, true);
	CHints(C, { TEXT("A:START") });
	CTxV(C, PFVersion(), 1872, 1027, 46, 24, PFHex(0xA9B0D0), EPFAlign::Right);
}

TArray<FPFMenuItem> UPFFlow::CItems(EPFScreen S)
{
	TArray<FPFMenuItem> I;
	auto Add = [&I](const TCHAR* L, const TCHAR* Sub, TFunction<FString()> V, TFunction<void(int32)> Ch, TFunction<void()> Se) { FPFMenuItem M; M.Label = L; M.Icon = Sub; M.Value = V; M.OnChange = Ch; M.OnSelect = Se; I.Add(M); };
	if (S == EPFScreen::Main)
	{
		Add(TEXT("COUPE"), TEXT("THE TOURNAMENT"), nullptr, nullptr, [this]() { Go(EPFScreen::Cup); if (UPFCup* N = UPFCup::Get(this)) N->Enter(); });
		Add(TEXT("GAME MODES"), TEXT("SEVEN WAYS TO PLAY"), nullptr, nullptr, [this]() { Go(EPFScreen::Modes); if (UPFModes* N = UPFModes::Get(this)) N->Enter(); });   // v0.35 (the friendly is the eighth card there)
		Add(TEXT("MY NATION"), TEXT("YOUR OWN SQUAD"), nullptr, nullptr, [this]() { Go(EPFScreen::Nation); if (UPFNation* N = UPFNation::Get(this)) N->Enter(false); });
		Add(TEXT("STICKERS"), TEXT("THE STICKER ALBUM"), nullptr, nullptr, [this]() { Go(EPFScreen::Nation); if (UPFNation* N = UPFNation::Get(this)) N->Enter(true); });
		Add(TEXT("EDITOR"), TEXT("THE WORKSHOP"), nullptr, nullptr, [this]() { Go(EPFScreen::Editor); if (UPFEditor* N = UPFEditor::Get(this)) N->Enter(); });
		Add(TEXT("OPTIONS"), TEXT("SETTINGS"), nullptr, nullptr, [this]() { Go(EPFScreen::Options); });
		Add(TEXT("QUIT"), TEXT(""), nullptr, nullptr, [this]() { if (WorldRef.IsValid()) UKismetSystemLibrary::QuitGame(WorldRef.Get(), nullptr, EQuitPreference::Quit, false); });
		if (Room33()) Add(TEXT("TROPHY ROOM"), TEXT(""), nullptr, nullptr, [this]() { RoomOpen33(); });   // v0.33
	}
	else if (S == EPFScreen::Friendly)
	{
		static const TCHAR* Kt[3] = { TEXT("AUTOMATIC"), TEXT("FIRST"), TEXT("SECOND") }; static const TCHAR* Wn[5] = { TEXT("DRY"), TEXT("RAIN"), TEXT("SNOW"), TEXT("FOG"), TEXT("OVERCAST") };
		Add(TEXT("KICK OFF"), TEXT(""), nullptr, nullptr, [this]() { StartFriendly(); });
		Add(TEXT("YOU PLAY"), TEXT(""), [this]() { return FString(FriendlySide == 0 ? TEXT("HOME") : FriendlySide == 1 ? TEXT("AWAY") : TEXT("WATCH")); }, [this](int32 D) { FriendlySide = (FriendlySide + D + 3) % 3; }, nullptr);
		Add(TEXT("HOW YOU PLAY"), TEXT(""), [this]() { return FString(bMouse28 ? FPFMatch::Draw34() ? TEXT("MOUSE: DRAW THE BALL") : TEXT("FROM ABOVE, MOUSE") : TEXT("ON THE PITCH, PAD")); }, [this](int32) { bMouse28 = !bMouse28; }, nullptr);   // v0.28
		Add(TEXT("GROUND"), TEXT(""), [this]() { return Venues()[FriendlyVenue % Venues().Num()].Town; }, [this](int32 D) { FriendlyVenue = (FriendlyVenue + D + Venues().Num()) % Venues().Num(); }, nullptr);
		Add(TEXT("LIGHT"), TEXT(""), [this]() { return FString(FriendlyStage == 0 ? TEXT("AFTERNOON") : FriendlyStage == 1 ? TEXT("EVENING") : TEXT("FLOODLIGHTS")); }, [this](int32 D) { FriendlyStage = (FriendlyStage + D + 3) % 3; }, nullptr);
		Add(TEXT("WEATHER"), TEXT(""), [this]() { return FString(Wn[FriendlyWx % 5]); }, [this](int32 D) { FriendlyWx = (FriendlyWx + D + 5) % 5; }, nullptr);
		Add(TEXT("HOME KIT"), TEXT(""), [this]() { return FString(Kt[KitPickH % 3]); }, [this](int32 D) { KitPickH = (KitPickH + D + 3) % 3; }, nullptr);
		Add(TEXT("AWAY KIT"), TEXT(""), [this]() { return FString(Kt[KitPickA % 3]); }, [this](int32 D) { KitPickA = (KitPickA + D + 3) % 3; }, nullptr);
		Add(TEXT("HALF LENGTH"), TEXT(""), [this]() { return FString(PFLen28::Name(FriendlyLen % 4)); }, [this](int32 D) { FriendlyLen = (FriendlyLen + D + 4) % 4; SaveOptions(); }, nullptr);
	}
	else if (S == EPFScreen::Options)
	{
		static const TCHAR* SpL[] = { TEXT("SLOW"), TEXT("NORMAL"), TEXT("FAST") };
		Add(TEXT("MUSIC"), TEXT(""), [this]() { return FString::FromInt(MusicVol); }, [this](int32 D) { MusicVol = FMath::Clamp(MusicVol + D, 0, 10); SaveOptions(); }, nullptr); I.Last().Slider = MusicVol / 10.f;
		Add(TEXT("SOUND & CROWD"), TEXT(""), [this]() { return FString::FromInt(SfxVol); }, [this](int32 D) { SfxVol = FMath::Clamp(SfxVol + D, 0, 10); SaveOptions(); PlaySfx(TEXT("ui_select")); }, nullptr); I.Last().Slider = SfxVol / 10.f;
		Add(TEXT("HALF LENGTH"), TEXT(""), [this]() { return FString(PFLen28::Name(FriendlyLen % 4)); }, [this](int32 D) { FriendlyLen = (FriendlyLen + D + 4) % 4; SaveOptions(); }, nullptr);
		Add(TEXT("CAMERA"), TEXT(""), [this]() { return FString(CamPresets()[FMath::Clamp(CameraOpt, 0, NumCameras - 1)].Name); }, [this](int32 D) { CameraOpt = (CameraOpt + D + NumCameras) % NumCameras; SaveOptions(); ApplyCamera(); }, nullptr);
		Add(TEXT("NEW VIEW"), TEXT(""), [this]() { return ViewName(); }, [this](int32 D) { ViewStep(D); }, nullptr);   // v0.28
		Add(TEXT("GAME SPEED"), TEXT(""), [this]() { return FString(SpL[FMath::Clamp(SpeedOpt, 0, 2)]); }, [this](int32 D) { SpeedOpt = (SpeedOpt + D + 3) % 3; SaveOptions(); }, nullptr);
		static const TCHAR* NmL[] = { TEXT("EVERY PLAYER"), TEXT("NEAR THE BALL"), TEXT("OFF") };
		Add(TEXT("RATINGS IN PLAY"), TEXT(""), [this]() { return FString(NmL[FMath::Clamp(RateOpt, 0, 2)]); }, [this](int32 D) { RateOpt = (RateOpt + D + 3) % 3; SaveOptions(); }, nullptr);   // v0.19.4
		Add(TEXT("COMMENTARY"), TEXT(""), [this]() { return FString(Voice31 ? TEXT("ON") : TEXT("OFF")); }, [this](int32) { Voice31 = 1 - Voice31; SaveOptions(); if (Voice31) { VoiceBusy31 = 0.; if (USoundBase* S = FindSound(TEXT("c31_start_0"))) UGameplayStatics::PlaySound2D(WorldRef.Get(), S, 1.15f * SfxVol / 10.f); } }, nullptr);   // v0.31
		Add(TEXT("MENU MOVEMENT"), TEXT(""), [this]() { return FString(MenuLife ? TEXT("ON") : TEXT("OFF")); }, [this](int32) { MenuLife = 1 - MenuLife; SaveOptions(); }, nullptr);   // v0.21.2: the living pictures and the films
		Add(TEXT("CONTROLS"), TEXT(""), nullptr, nullptr, [this]() { bCtl = true; });
		Add(TEXT("BACK"), TEXT(""), nullptr, nullptr, [this]() { Go(EPFScreen::Main); Sel = 5; });
	}
	return I;
}

void UPFFlow::CTickMain(const FPFPadState& Pad)
{
	TArray<FPFMenuItem> I = CItems(EPFScreen::Main);
	const int32 Was = Sel; Sel = FMath::Clamp(Sel, 0, I.Num() - 1);
	if (Sel < 6)
	{
		if (Pad.pRight) Sel = Sel % 3 < 2 ? Sel + 1 : Sel - 2;
		if (Pad.pLeft) Sel = Sel % 3 > 0 ? Sel - 1 : Sel + 2;
		const int32 Low = Room33() && Sel % 3 == 0 ? 7 : 6;   // the row under the tiles: the trophy room, QUIT
		if (Pad.pDown) Sel = Sel < 3 ? Sel + 3 : Low;
		if (Pad.pUp) Sel = Sel < 3 ? Low : Sel - 3;
	}
	else if (Pad.pUp) Sel = Sel == 7 ? 3 : 4; else if (Pad.pDown) Sel = Sel == 7 ? 0 : 1; else if (Room33() && (Pad.pLeft || Pad.pRight)) Sel = 13 - Sel;
	if (Sel != Was) PlaySfx(TEXT("ui_move"), 0.5f);
	if (Pad.pA && I[Sel].OnSelect) { PlaySfx(TEXT("ui_select"), 0.6f); I[Sel].OnSelect(); return; }
	if (Pad.pB) Go(EPFScreen::Title);
}

void UPFFlow::CDrawMain(UCanvas* C)
{
	MenuBack27(C, false, UI2() ? 0.30f : 0.42f); FilmDraw(C, TEXT("main"), 0.45f); MenuAir27(C, false);
	if (Logo31()) { CHead(C, FString(), FString(), TEXT("32 NATIONS"), PFVersion()); Box(C, 0, OY, OX + 330 * MU, 91 * MU, PFHex(0x050A1E)); DrawLogo31(C, TEXT("bf98_s"), 36, 2, 262); CPx(C, TEXT("MAIN MENU"), 322, 20, 3.f, EPFAlign::Left, false, 900); }
	else CHead(C, TEXT("COUPE 98"), TEXT("MAIN MENU"), TEXT("32 NATIONS"), PFVersion());
	TArray<FPFMenuItem> Items = CItems(EPFScreen::Main);
	const TArray<FPFClub>& N = PFWorld::Nations(); UPFNation* Na = UPFNation::Get(this);
	static const TCHAR* Pic[6] = { TEXT("tile_cup"), TEXT("tile_play"), TEXT("tile_nation"), TEXT("tile_blank"), TEXT("tile_editor"), TEXT("tile_blank") };
	const int32 Rot = int32(Time / 2.6f);
	for (int32 i = 0; i < 6; ++i)
	{
		const float X = 48 + (i % 3) * 408, Y = 156 + (i / 3) * 306; const bool bS = i == Sel; const float Dim = bS ? 1.f : 0.62f;
		CWin(C, X, Y, 384, 282, FString(), bS); Hot(X, Y, 384, 282, &Sel, i);
		DTex(C, FString::Printf(TEXT("GameData/UI/c98/ic/%s.png"), Pic[i]), X + 24, Y + 24, 336, 126, FLinearColor(Dim, Dim, Dim, 1));
		if (i == 3 && Na && N.Num()) for (int32 k = 0; k < 3; ++k) Na->DrawSticker(C, (k * 211 + 185 + (Rot / 3) * 37) % FMath::Max(1, Na->NumPeople()), k == 1 ? 3 : 0, X + 100 + k * 64, Y + 30 + FMath::Abs(k - 1) * 4, 84, Dim);
		if (i == 5) { CIcon(C, TEXT("gear"), X + 80, Y + 32, 110, 110, Dim); CIcon(C, TEXT("clock"), X + 206, Y + 32, 90, 110, Dim); }
		CPx(C, Items[i].Label, X + 192, Y + 174, 2.f, EPFAlign::Center, !bS, 340);
		CTxV(C, Items[i].Icon, X + 192, Y + 222, 30, 25, bS ? PFHex(0xFFE680) : PFHex(0xA9B0D0), EPFAlign::Center);
		if (bS) CNine(C, TEXT("sel"), X - 6, Y - 6, 396, 294, 0.55f + 0.45f * FMath::Sin(Time * 7.f));
	}
	CNine(C, Sel == 6 ? TEXT("btn_sel") : TEXT("btn"), 456, 788, 384, 70); Hot(456, 788, 384, 70, &Sel, 6); CTxV(C, TEXT("QUIT"), 648, 788, 70, 40, Sel == 6 ? FLinearColor::White : PFHex(0xF4F1E6), EPFAlign::Center, true);
	if (Room33()) { CNine(C, Sel == 7 ? TEXT("btn_sel") : TEXT("btn"), 48, 788, 384, 70); Hot(48, 788, 384, 70, &Sel, 7); CTxV(C, TEXT("TROPHY ROOM"), 240, 788, 70, 36, Sel == 7 ? FLinearColor::White : PFHex(0xF4F1E6), EPFAlign::Center, true, 340); }   // v0.33
	static const TCHAR* Say[8] = { TEXT("Take one of the 32 nations through the groups and the knockout rounds to the cup."), TEXT("Arcade, Be a Pro, Manager, Score Match, Top Goal, Tactician, Super Strikers. And a friendly."), TEXT("No flag, every flag: win francs, open packs and build one side from all the nations."),
		TEXT("704 players, 22 from each nation, every one with his own portrait. Collect them in eight prints."), TEXT("Change any nation, player or sticker: names, shirts, ratings, pictures. Share it as one file."), TEXT("Music, crowd, half length, twelve cameras and the game speed."), TEXT("Back to the desktop. See you soon!"), TEXT("Beat a nation and its souvenir is yours. Fifty pieces: trophies, grounds, souvenirs.") };
	CNine(C, TEXT("win"), 48, 896, 1824, 96); CTxV(C, Say[FMath::Clamp(Sel, 0, 7)], 960, 896, 96, 34, FLinearColor::White, EPFAlign::Center, false, 1740);
	// the preview
	const float Px = 1296, Pw = 576;
	CWin(C, Px, 156, Pw, 702, Items[FMath::Clamp(Sel, 0, Items.Num() - 1)].Label, true);
	if (N.Num() < 32) return;
	if (Sel == 0) { CPart(C, TEXT("cup"), Px + Pw * 0.5f - 180, 210, 3.f); for (int32 i = 0; i < 4; ++i) CFlag(C, N[(Rot * 4 + i * 9) % 32].Id, Px + 60 + i * 120, 752, 96, 64, false); }
	else if (Sel == 1)
	{
		const FPFClub& A = N[(Rot * 5 + 8) % 32]; const FPFClub& B = N[(Rot * 11 + 3) % 32];
		CFlag(C, A.Id, Px + 50, 220, 210, 140, true); CFlag(C, B.Id, Px + 316, 220, 210, 140, true); CPx(C, TEXT("VS"), Px + Pw * 0.5f, 396, 3.f, EPFAlign::Center);
		CKitArt(C, A.Id, A.Kits.Home, Px + 24, 480, 320); CKitArt(C, B.Id, B.Kits.Home, Px + 290, 480, 320);
	}
	else if (Sel == 2 && Na) { static const int32 T[] = { 3, 7, 5 }; for (int32 i : { 0, 2, 1 }) { const float W = i == 1 ? 280 : 210; Na->DrawSticker(C, (Rot * 37 + i * 151 + 9) % Na->NumPeople(), T[i], Px + 60 + i * 130 - (i == 1 ? 12 : 0) + (i == 2 ? 20 : 0), i == 1 ? 230 : 290, W); } CPx(C, FString::Printf(TEXT("%lld F"), Na->Francs), Px + Pw * 0.5f, 700, 3.f, EPFAlign::Center); }
	else if (Sel == 3 && Na)
	{
		const int32 Nt = Rot % 32; CFlag(C, N[Nt].Id, Px + 40, 206, 84, 56, false); CPx(C, N[Nt].Name, Px + 144, 217, 2.f, EPFAlign::Left, true, 390);
		for (int32 i = 0; i < 6; ++i) Na->DrawSlot(C, N[Nt].FirstSticker - 1 + i, Px + 40 + (i % 3) * 172, 290 + (i / 3) * 212, 150);
		const float Pr = Na->AlbumShare(); CPx(C, FString::Printf(TEXT("ALBUM %d%%"), FMath::FloorToInt(Pr * 100)), Px + Pw * 0.5f, 738, 2.f, EPFAlign::Center); CMeter(C, Px + 60, 790, Pw - 120, 26, Pr, 0xF6B91C);
	}
	else if (Sel == 4 && Na) { const int32 P = (Rot * 53 + 180) % Na->NumPeople(); Na->DrawSticker(C, P, 0, Px + 40, 230, 250); const FPFClub& Cl = N[P / 22]; FPFSquadFile Sq; if (PFWorld::LoadNationSquad(Cl.Id, Sq) && Sq.Players.IsValidIndex(P % 22)) CShirtBack(C, Cl.Kits.Home, PFWorld::ShirtName(Sq.Players[P % 22].Name, Sq.Players[P % 22].Shirt), Sq.Players[P % 22].Number, Px + 300, 270, 250); CTxV(C, FString::Printf(TEXT("%d CHANGES OF YOURS"), PFEdit::Count()), Px + Pw * 0.5f, 650, 50, 34, PFHex(0xFFD23C), EPFAlign::Center); }
	else if (Sel == 7) RoomPeek33(C, Px, 156, Pw);
	else { FCanvasTileItem It(DP(Px + Pw * 0.5f - 180, 300), GetTex(COUPE("cocarde"))->GetResource(), FVector2D(360, 360) * MU, FLinearColor::White); It.Rotation = FRotator(0, Time * 14.f, 0); It.PivotPoint = FVector2D(0.5f, 0.5f); It.BlendMode = SE_BLEND_Translucent; C->DrawItem(It); }
	CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:SELECT"), TEXT("B:TITLE") });
}

void UPFFlow::CTickFriendly(const FPFPadState& Pad)
{
	const TArray<FPFClub>& N = PFWorld::Nations();
	if (N.Num() < 32) { if (Pad.pB) Go(EPFScreen::Main); return; }
	if (PNStage < 2)
	{
		CGridMove(Sel, Pad);
		if (PNStage == 0) FriendlyHome = Sel; else FriendlyAway = Sel;
		if (Pad.pX) { do Sel = FMath::RandRange(0, N.Num() - 1); while (PNStage == 1 && Sel == FriendlyHome); (PNStage == 0 ? FriendlyHome : FriendlyAway) = Sel; PlaySfx(TEXT("ui_move"), 0.6f); }
		if (Pad.pA || Pad.pStart)
		{
			if (PNStage == 1 && Sel == FriendlyHome) { PlaySfx(TEXT("ui_move"), 0.6f); return; }     // a nation can't play itself
			PlaySfx(TEXT("ui_select"), 0.6f);
			if (PNStage == 0) { if (FriendlyAway == FriendlyHome) FriendlyAway = (FriendlyHome + 4) % 32; PNStage = 1; Sel = FriendlyAway; }
			else { PNStage = 2; Sel = 0; }
		}
		else if (Pad.pB) { if (PNStage == 0) { Go(EPFScreen::Main); Sel = 1; } else { PNStage = 0; Sel = FriendlyHome; } }
		return;
	}
	TArray<FPFMenuItem> Items = CItems(EPFScreen::Friendly);
	if (MenuInput(Items, Sel, Pad)) return;
	if (Pad.pB) { PNStage = 1; Sel = FriendlyAway; }
}

void UPFFlow::CDrawFriendly(UCanvas* C)
{
	const TArray<FPFClub>& N = PFWorld::Nations();
	if (!N.IsValidIndex(FriendlyHome) || !N.IsValidIndex(FriendlyAway)) return;
	static const TCHAR* T[] = { TEXT("CHOOSE THE HOME NATION"), TEXT("CHOOSE THE AWAY NATION"), TEXT("READY TO KICK OFF") };
	if (PNStage < 2)
	{
		CBg(C, U2(TEXT("2003"), TEXT("ui2/13_cobalt_broadcast")), UI2() ? 0.25f : 0.55f);
		CHead(C, TEXT("PLAY NOW"), TEXT("FRIENDLY MATCH"), T[PNStage], TEXT("32 NATIONS, 8 GROUPS"));
		CTeamCard(C, N[FriendlyHome], TEXT("HOME"), 36, 146, 400, 848, PNStage == 0, false); CTeamCard(C, N[FriendlyAway], TEXT("AWAY"), 1484, 146, 400, 848, PNStage == 1, false);
		CWin(C, 456, 146, 1008, 848);
		CNationGrid(C, Sel, PNStage > 0 ? FriendlyHome : -1, -1, 472, 176, 122.f, 190.f, [](int32) { return -1.f; });
		CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:CONFIRM"), TEXT("X:RANDOM"), TEXT("B:BACK") });
		return;
	}
	// the chosen ground in the chosen light is the backdrop
	CBg(C, VenueScene(FriendlyVenue, FriendlyStage, FriendlyWx)); CWeather(C, FriendlyWx);
	const FPFVenue& V = Venues()[FriendlyVenue % Venues().Num()];
	CHead(C, V.Town, TEXT("GROUND, LIGHT AND KITS"), N[FriendlyHome].Name.ToUpper() + TEXT("  v  ") + N[FriendlyAway].Name.ToUpper(), T[2]);
	const FPFMatchSetup S = NationMatch(N[FriendlyHome], N[FriendlyAway], FriendlySide);
	TArray<FPFMenuItem> Items = CItems(EPFScreen::Friendly);
	CWin(C, 48, 400, 720, 594, TEXT("MATCH")); CList(C, Items, &Sel, 76, 432, 664, 54, 6, 9);
	CWin(C, 792, 620, 420, 374, TEXT("GROUND")); DTexFit(C, FString::Printf(TEXT("GameData/UI/c98/ic/ground_%s.png"), *V.Id), 820, 654, 364, 206);
	const TCHAR* Wi[5] = { FriendlyStage == 2 ? TEXT("wx_night") : TEXT("wx_sun"), TEXT("wx_rain"), TEXT("wind"), TEXT("wx_cloud"), TEXT("wx_cloud") };
	if (FriendlyWx == 2) { CNine(C, TEXT("slot"), 840, 872, 92, 92); for (int32 i = 0; i < 7; ++i) DBox(C, 858 + (i * 31) % 58, 888 + (i * 23) % 60, 9, 9, FLinearColor::White); } else CIcon(C, Wi[FriendlyWx % 5], 840, 872, 92, 92);
	{ FString L0 = PlaceLine(S), L1, L2; if (!L0.Split(TEXT("  -  "), &L1, &L2)) L1 = L0; CTxV(C, L1, 950, 876, 42, 30, FLinearColor::White, EPFAlign::Left, false, 230); CTxV(C, L2.IsEmpty() ? FString(TEXT("DRY")) : L2, 950, 918, 42, 28, PFHex(0xFFD23C), EPFAlign::Left, false, 230); }
	CWin(C, 1236, 560, 636, 434, TEXT("KITS"));
	for (int32 k = 0; k < 2; ++k)
	{
		const FPFTeamSetup& Tm = k ? S.Away : S.Home; const float X = 1262 + k * 296;
		CTxV(C, Tm.Name.ToUpper(), X + 142, 596, 40, 32, FLinearColor::White, EPFAlign::Center, false, 280); CKitArt(C, Tm.Figure, Tm.Kit, X + 18, 640, 290); CTxV(C, Tm.bAwayKit ? TEXT("SECOND KIT") : TEXT("FIRST KIT"), X + 142, 934, 26, 22, PFHex(0xA9B0D0), EPFAlign::Center);
	}
	if (PFWorld::KitsClash(S.Home.Kit, S.Away.Kit)) CRibbon(C, TEXT("KITS TOO ALIKE"), 1, 1554, 460, 560, 1.f, 2.f);
	CHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SELECT"), TEXT("B:BACK") });
}

void UPFFlow::CDrawOptions(UCanvas* C)
{
	CBg(C, U2(TEXT("2041"), TEXT("ui2/15_tactics_blue")), UI2() ? 0.2f : 0.45f);
	CHead(C, TEXT("OPTIONS"), TEXT("SETTINGS"), FString(), PFVersion());
	if (bCtl) { CDrawControls(C); return; }
	TArray<FPFMenuItem> Items = CItems(EPFScreen::Options);
	CWin(C, 420, 138, 1080, 816, TEXT("OPTIONS"), true); CList(C, Items, &Sel, 460, 192, 1000, 72, 8, 9);
	CHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SELECT"), TEXT("B:BACK") });
}

// v0.23.2 kitpick24 (owner: "did you create the away kits"): they come out by themselves only when the shirts clash; here Y
// on the kick-off screen puts your side in its second kit or back in its first, in the friendly, both cups and My Nation
bool UPFFlow::PreKits24() const
{
	static const bool bOn = PF::Ship(TEXT("kitpick24")); if (!bOn || !MatchActor) return false; const FPFMatchSetup& S = MatchActor->Match.Setup;
	return !S.bTraining && !S.bWatchOnly && (S.Home.bHuman || S.Away.bHuman) && MatchActor->Match.P.Num() >= 22 && !S.Home.Figure.IsEmpty() && !S.Away.Figure.IsEmpty() && PFWorld::FindNation(S.Home.Figure) && PFWorld::FindNation(S.Away.Figure);
}

// may that side wear that shirt: the other side has one that can be told from it (in 4 pairings of 100 it has not: then no change is offered)
bool UPFFlow::KitOk24(const FPFMatchSetup& S, int32 Side, bool bSecond) const
{
	const FPFClub *Nt = PFWorld::FindNation((Side ? S.Away : S.Home).Figure), *No = PFWorld::FindNation((Side ? S.Home : S.Away).Figure); if (!Nt || !No) return false;
	const FPFKit& K = bSecond ? Nt->Kits.Away : Nt->Kits.Home; return !PFWorld::KitsClash(K, No->Kits.Home) || !PFWorld::KitsClash(K, No->Kits.Away);
}

// the other side keeps what it wears unless the two would be too alike, then it wears whichever of its two is further off
void UPFFlow::KitSwap24(FPFMatchSetup& S, int32 Side, bool bSecond)
{
	FPFTeamSetup &T = Side ? S.Away : S.Home, &O = Side ? S.Home : S.Away; const FPFClub *Nt = PFWorld::FindNation(T.Figure), *No = PFWorld::FindNation(O.Figure); if (!Nt || !No) return;
	T.bAwayKit = bSecond; T.Kit = bSecond ? Nt->Kits.Away : Nt->Kits.Home;
	auto D = [&T](const FPFKit& K) { return FMath::Abs(K.Shirt.R - T.Kit.Shirt.R) + FMath::Abs(K.Shirt.G - T.Kit.Shirt.G) + FMath::Abs(K.Shirt.B - T.Kit.Shirt.B); };
	const bool b1 = PFWorld::KitsClash(T.Kit, No->Kits.Home), b2 = PFWorld::KitsClash(T.Kit, No->Kits.Away);
	O.bAwayKit = b1 && (!b2 || D(No->Kits.Away) > D(No->Kits.Home)); O.Kit = O.bAwayKit ? No->Kits.Away : No->Kits.Home;
	PFWorld::DressKeepers(S);
}

void UPFFlow::KitToggle24()
{
	FPFMatch& M = MatchActor->Match; const int32 Side = M.Setup.MouseTeam >= 0 ? M.Setup.MouseTeam : M.Setup.Home.bHuman ? 0 : 1; FPFTeamSetup& T = Side ? M.Setup.Away : M.Setup.Home;
	const bool bSecond = !T.bAwayKit; if (!KitOk24(M.Setup, Side, bSecond)) return; KitSwap24(M.Setup, Side, bSecond); M.Dress24();
	if (PreMatchFrom != EPFScreen::Friendly && ShotsLeft <= 0) { KitOwn.Add(T.TacKey.IsEmpty() ? T.ClubSlug : T.TacKey, bSecond ? 2 : 1); SaveOptions(); }
	UE_LOG(LogPF, Display, TEXT("PFKIT24 %s in their %s kit, %s in their %s kit"), *M.Setup.Home.Name, M.Setup.Home.bAwayKit ? TEXT("second") : TEXT("first"), *M.Setup.Away.Name, M.Setup.Away.bAwayKit ? TEXT("second") : TEXT("first"));
}

// -pfkittest24: every pairing, each side in each of its two kits: can the shirts be told apart, and has every nation a second sheet
void UPFFlow::KitTest24()
{
	const TArray<FPFClub>& N = PFWorld::Nations(); int32 Pairs = 0, None = 0, Alike = 0, Gk = 0, Sheets = 0, Same = 0; TMap<FString, int32> Who;
	for (const FPFClub& X : N) { const bool b = FPaths::FileExists(PF::DataPath(FString::Printf(TEXT("GameData/Kits/away23/%s_away.png"), *X.Id))); Sheets += b; if (!b) UE_LOG(LogPF, Display, TEXT("PFKIT24 %s has no second kit sheet of its own"), *X.Id); if (PFWorld::KitsClash(X.Kits.Home, X.Kits.Away)) { ++Same; UE_LOG(LogPF, Display, TEXT("PFKIT24 %s: its two shirts are alike"), *X.Id); } }
	for (int32 a = 0; a < N.Num(); ++a) for (int32 b = 0; b < N.Num(); ++b) if (a != b) for (int32 k = 0; k < 2; ++k)
	{
		FPFMatchSetup S; S.Home.Figure = N[a].Id; S.Away.Figure = N[b].Id; PFWorld::DressTeams(S, N[a].Kits, N[b].Kits); if (!KitOk24(S, 0, k == 1)) { ++None; continue; } KitSwap24(S, 0, k == 1); ++Pairs;
		if (FParse::Param(FCommandLine::Get(), TEXT("pfkitdump"))) UE_LOG(LogPF, Display, TEXT("PFKITPAIR %s %s %s %s"), *N[a].Id, S.Home.bAwayKit ? TEXT("a") : TEXT("h"), *N[b].Id, S.Away.bAwayKit ? TEXT("a") : TEXT("h"));
		if (PFWorld::KitsClash(S.Home.Kit, S.Away.Kit)) { ++Alike; Who.FindOrAdd(FString::Printf(TEXT("%s %s"), *N[a].Id, k ? TEXT("second") : TEXT("first")))++; }
		for (const FPFKit* K : { &S.Home.KeeperKit, &S.Away.KeeperKit }) Gk += PFWorld::KitsClash(*K, S.Home.Kit) || PFWorld::KitsClash(*K, S.Away.Kit);
	}
	FString W; for (const auto& K : Who) W += FString::Printf(TEXT("%s %d, "), *K.Key, K.Value);
	UE_LOG(LogPF, Display, TEXT("PFKIT24 %d of %d nations have a second kit sheet; %d choices (%d more not offered, too like both of theirs): shirts too alike %d, a keeper like the men %d, a nation's two shirts alike %d. %s"), Sheets, N.Num(), Pairs, None, Alike, Gk, Same, *W);
}

void UPFFlow::CDrawPreMatch(UCanvas* C)
{
	if (!MatchActor) return;
	if (Tac.bOpen) { TacDraw(C); return; }   // v0.19.4
	const FPFMatch& M = MatchActor->Match; const FPFMatchSetup& S = M.Setup;
	// the tunnel first, then the ground itself
	const bool bGround = PreMatchT > 3.2f;
	CBg(C, bGround ? MatchScene(S) : U2(TEXT("2040"), TEXT("ui2/05_tunnel_glow")), 0.f); if (bGround) CWeather(C, S.Weather);
	for (int32 i = 0; i < 8; ++i) Box(C, 0, C->ClipY * (0.45f + i * 0.07f), C->ClipX, C->ClipY * 0.07f + 1, PFHex(0x050A1E, 0.08f + i * 0.05f));
	const int32 Vi = Venues().IndexOfByPredicate([&S](const FPFVenue& V) { return V.Id == S.Venue; });
	CHead(C, Vi >= 0 ? Venues()[Vi].Town : FString(TEXT("MATCH DAY")), PlaceLine(S), S.bWatchOnly && S.MouseTeam < 0 ? TEXT("CPU V CPU") : TEXT("KICK-OFF"), TEXT("MATCH DAY"));
	UPFNation* Na = UPFNation::Get(this);
	// v0.18.4 kickmid (owner: "the home and away brackets are too low on the screen. They need to be centered perfectly"):
	// the two panels, tab to foot (Y - 18 .. Y + 594, 612 tall), centred in the room between the top bar (its stripes end at
	// 101) and the bottom bar (its stripes start at 1017): 152 above and 152 below, at any screen size (all in design units).
	// Everything in the panels and the VS move with them. The owner marked it BEST (v0.18.4); -pfnokickmid: as v0.18.
	static const bool bKickMid = PF::Ship(TEXT("kickmid"));
	const float Py = bKickMid ? 101.f + (1017.f - 101.f - 612.f) * 0.5f + 18.f : 408.f, Dy = Py - 408.f;
	// v0.27 matchgap27 (owner: "The versus symbol and then those boxes on the left and right of it need to be a little smaller so that there's
	// better spacing"): the boxes 756 wide instead of 840 (312 between them, it was 144) and the VS a size smaller
	static const bool bGap = PF::Ship(TEXT("matchgap27"));
	static const bool bFit = PF::Ship(TEXT("fit32"));   // v0.32: the eleventh man and the socks stood on the frame: a little more panel, everything in it a little higher
	const float Up = bFit ? 9.f : 0.f;
	for (int32 t = 0; t < 2; ++t)
	{
		const FPFTeamSetup& T = t ? S.Away : S.Home; const float W = bGap ? 756.f : 840.f, X = t ? 1920.f - 48.f - W : 48.f;
		const float Lx = X + (bGap ? 366.f : 408.f), Sw = bGap ? 152.f : 168.f;   // the list of men; a sticker's width
		CWin(C, X, Py - Up, W, 594 + Up * 2.f, t ? TEXT("AWAY") : TEXT("HOME"), T.bHuman || S.MouseTeam == t);
		const FString Fig = T.Figure.IsEmpty() ? FString(TEXT("france")) : T.Figure;
		const bool bNat = !T.BadgePath.Contains(TEXT("cocarde"));
		if (bNat) CFlag(C, Fig, X + 30, 466 + Dy, 150, 100, true); else DTex(C, COUPE("cocarde"), X + 44, 456 + Dy, 120, 120);
		CPx(C, T.Name, X + 206, 470 + Dy, 3.f, EPFAlign::Left, true, UI2() ? W - 350 : W - 240);
		{
			// v0.19.4: and the style
			const TArray<PFTactics::FStyle>& Ss = PFTactics::Styles(); const FString Sn = T.Tac.Style == 254 ? FString(TEXT("AS IN 1998")) : T.Tac.Style < Ss.Num() ? FString(Ss[T.Tac.Style].Name) : FString(TEXT("OWN MIX"));
			CTxV(C, FString::Printf(TEXT("%s    OVERALL %d    %s"), T.bHuman || S.MouseTeam == t ? TEXT("1 PLAYER") : TEXT("CPU"), M.TeamOverall(t), *(S.bTraining ? FString() : T.Formation + TEXT("    ") + Sn)), X + 206, 538 + Dy, 34, 30, PFHex(0xFFD23C), EPFAlign::Left, false, W - 350);
		}   // v0.19.3: and how they line up
		// his two best outfield men as stickers, and the kit
		if (Na)
		{
			TArray<int32> Bst; for (int32 i = 0; i < T.XI.Num(); ++i) if (T.XI[i].Role != EPFRole::GK) Bst.Add(i);
			Bst.Sort([&T](int32 a, int32 b) { return T.XI[a].Stats.Overall(false) > T.XI[b].Stats.Overall(false); });
			for (int32 k = 0; k < FMath::Min(2, Bst.Num()); ++k) { const int32 Pn = Na->FindPerson(T.XI[Bst[k]].Portrait); if (Pn >= 0) Na->DrawSticker(C, Pn, 0, X + 28 + k * (Sw + 12.f), 596 + Dy + (bGap ? 6.f : 0.f), Sw, 1.f, 1.f, 4); }
		}
		if (UI2()) { CCrest(C, T.Figure, X + W - 126, 448 + Dy, 104); CKitArt(C, T.Figure, T.Kit, X + 150, 832 + Dy - Up, bFit ? 144 : 150); } else CKitPic(C, T.Kit, X + 140, 836 + Dy, 140);
		if (PreKits24())
		{
			CTxV(C, T.bAwayKit ? TEXT("SECOND") : TEXT("FIRST"), X + 84, 878 + Dy, 30, 26, PFHex(0xFFD23C), EPFAlign::Center, false, 120); CTxV(C, TEXT("KIT"), X + 84, 908 + Dy, 30, 26, PFHex(0xFFD23C), EPFAlign::Center, false, 120);
			if ((T.bHuman || S.MouseTeam == t) && ShotsLeft <= 0 && KitOk24(S, t, !T.bAwayKit)) 
			{
				if (bPadLast) CIcon(C, TEXT("pad_y"), X + 62, 832 + Dy, 44, 44);
				else { const float Kx = X + 63, Ky = 832 + Dy; DBox(C, Kx, Ky, 42, 42, PFHex(0x4A5378)); DBox(C, Kx + 2, Ky + 2, 38, 34, PFHex(0xD6DCF0)); DBox(C, Kx + 4, Ky + 4, 34, 28, PFHex(0xA9B0D0)); CTxV(C, TEXT("I"), Kx + 21, Ky + 3, 30, 22, PFHex(0x050A1E), EPFAlign::Center); }   // (the key, as in the bar below)
			}
		}
		for (int32 i = 0; i < T.XI.Num(); ++i)
		{
			const FPFPlayerSetup& P = T.XI[i]; const float Y = 584 + Dy - Up * 0.6f + i * 36;
			CTag(C, int32(P.Role), Lx, Y + 3, 28); CTxV(C, FString::FromInt(P.Number), Lx + 88, Y, 34, 28, PFHex(0xA9B0D0), EPFAlign::Right); CTxV(C, P.Name, Lx + 106, Y, 34, 29, FLinearColor::White, EPFAlign::Left, false, bGap ? 216.f : 236.f);
			CTxV(C, FString::FromInt(P.Stats.Overall(P.Role == EPFRole::GK)), X + W - (bFit ? 38 : 30), Y, 34, 29, PFHex(0xFFD23C), EPFAlign::Right);
		}
	}
	// the VS: with kickmid its letters' middle on the panels' middle (Py + 297); the pixel font's capitals are 17 units a
	// size step tall from the top it is given (CPx)
	const float Vs = bGap ? 4.f : 5.f;
	CPx(C, TEXT("VS"), 960, bKickMid ? Py + 297.f - 17.f * Vs * 0.5f : 640.f, Vs, EPFAlign::Center);
	// v0.18 (owner: "if we want to back out, allow us to back out. Right now it just says kickoff"): B or Esc goes back
	static const bool bKickBack = PF::Ship(TEXT("kickback"));
	if (bKickBack && ShotsLeft <= 0) { if (PreTactics() && PreKits24() && KitOk24(S, S.MouseTeam >= 0 ? S.MouseTeam : S.Home.bHuman ? 0 : 1, !(S.Home.bHuman || S.MouseTeam == 0 ? S.Home : S.Away).bAwayKit)) CHints(C, { TEXT("A:KICK OFF"), TEXT("X:TACTICS"), (S.Home.bHuman || S.MouseTeam == 0 ? S.Home : S.Away).bAwayKit ? TEXT("Y:FIRST KIT") : TEXT("Y:SECOND KIT"), TEXT("B:BACK") }); else if (PreTactics()) CHints(C, { TEXT("A:KICK OFF"), TEXT("X:TACTICS"), TEXT("B:BACK") }); else CHints(C, { TEXT("A:KICK OFF"), TEXT("B:BACK") }); } else CHints(C, { TEXT("A:KICK OFF") });
}

// v0.21.2: every button, with the ball and without it (options and pause)
void UPFFlow::CDrawControls(UCanvas* C)
{
	struct FRow { const TCHAR* Ic[2]; const TCHAR* Kb; const TCHAR* Ball; const TCHAR* Not; };
	static const FRow R[] = {
		{ { TEXT("dpad"), nullptr }, TEXT("WASD / ARROWS"), TEXT("MOVE, AIM EVERY PASS AND SHOT"), TEXT("MOVE") },
		{ { TEXT("pad_a"), nullptr }, TEXT("J / ENTER"), TEXT("PASS - HOLD FOR POWER"), TEXT("SWITCH PLAYER") },
		{ { TEXT("pad_b"), nullptr }, TEXT("L"), TEXT("SHOOT - HOLD FOR POWER"), TEXT("SLIDE TACKLE") },
		{ { TEXT("pad_x"), nullptr }, TEXT("K"), TEXT("CROSS OR LONG BALL - HOLD FOR LENGTH"), TEXT("TACKLE") },
		{ { TEXT("pad_y"), nullptr }, TEXT("I"), TEXT("THROUGH BALL"), TEXT("TACKLE") },
		{ { TEXT("pad_l1"), TEXT("pad_b") }, TEXT("Q + L"), TEXT("CHIP"), TEXT("LB ALONE: SWITCH PLAYER") },
		{ { TEXT("pad_r1"), TEXT("pad_b") }, TEXT("E + L"), TEXT("PLACED SHOT, BENT INTO THE CORNER"), nullptr },
		{ { TEXT("pad_r2"), nullptr }, TEXT("SHIFT"), TEXT("SPRINT"), TEXT("SPRINT") },
		{ { TEXT("stick_r"), nullptr }, TEXT("Z / C"), TEXT("FEINT, STEP-OVER"), nullptr },
		{ { TEXT("dpad_ud"), nullptr }, TEXT("1 / 2"), TEXT("THE WHOLE SIDE BACK OR FORWARD"), TEXT("THE WHOLE SIDE BACK OR FORWARD") },
	};
	CWin(C, 110, 138, 1700, 846, TEXT("CONTROLS"), true);
	CTxV(C, TEXT("PAD"), 250, 178, 40, 28, PFHex(0xA9B0D0), EPFAlign::Center); CTxV(C, TEXT("KEYBOARD"), 490, 178, 40, 28, PFHex(0xA9B0D0), EPFAlign::Center);
	CTxV(C, TEXT("WITH THE BALL"), 680, 178, 40, 28, PFHex(0xFFD23C), EPFAlign::Left, true); CTxV(C, TEXT("WITHOUT IT"), 1290, 178, 40, 28, PFHex(0xFFD23C), EPFAlign::Left, true);
	for (int32 i = 0; i < UE_ARRAY_COUNT(R); ++i)
	{
		const float Y = 222 + i * 63; const FRow& Q = R[i]; if (i % 2 == 0) DBox(C, 140, Y, 1640, 60, PFHex(0x2A3A78, 0.45f));
		const FString I0 = Q.Ic[0];
		if (I0 == TEXT("stick_r")) CTxV(C, TEXT("RIGHT STICK"), 250, Y, 60, 26, PFHex(0xF4F1E6), EPFAlign::Center, true);
		else if (I0 == TEXT("dpad_ud")) { CIcon(C, TEXT("dpad"), 194, Y + 7, 46, 46); CTxV(C, TEXT("UP, DOWN"), 250, Y, 60, 24, PFHex(0xF4F1E6)); }
		else if (i == 0) CTxV(C, TEXT("LEFT STICK"), 250, Y, 60, 26, PFHex(0xF4F1E6), EPFAlign::Center, true);
		else if (Q.Ic[1]) { CIcon(C, Q.Ic[0], 184, Y + 7, 54, 46); CTxV(C, TEXT("+"), 250, Y, 60, 30, PFHex(0xF4F1E6), EPFAlign::Center, true); CIcon(C, Q.Ic[1], 266, Y + 7, 46, 46); }
		else { const float W = I0 == TEXT("pad_r2") ? 54.f : 46.f; CIcon(C, Q.Ic[0], 250 - W * 0.5f, Y + 7, W, 46); }
		CTxV(C, Q.Kb, 490, Y, 60, 26, PFHex(0xDCE6FF), EPFAlign::Center, false, 260); CTxV(C, Q.Ball, 680, Y, 60, 28, FLinearColor::White, EPFAlign::Left, false, 590);
		if (Q.Not) CTxV(C, Q.Not, 1290, Y, 60, 28, FLinearColor::White, EPFAlign::Left, false, 480);
	}
	CTxV(C, TEXT("A LOOSE BALL: B STRIKES OR HEADS IT AT GOAL (FAR OUT IT CLEARS IT), A, X AND Y PLAY IT TO A MAN. PRESS EARLY FOR A FIRST-TIME SHOT. NO BUTTON, NO STRIKE."), 960, 862, 40, 25, PFHex(0xFFE680), EPFAlign::Center, false, 1620);
	CTxV(C, TEXT("YOUR KEEPER WITH THE BALL: A THROWS IT, Y ROLLS IT, X THROWS IT LONG, B KICKS IT OUT OF HIS HANDS."), 960, 904, 40, 25, PFHex(0xDCE6FF), EPFAlign::Center, false, 1620);
	CHints(C, { TEXT("B:BACK") });
}

void UPFFlow::CDrawPause(UCanvas* C)
{
	BeginLayout(C);
	if (Tac.bOpen) { TacDraw(C); return; }   // v0.19
	Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E, 0.62f));
	if (bCtl) { CDrawControls(C); return; }
	const FPFMatch& M = MatchActor->Match;
	CWin(C, 560, 136, 800, 820, TEXT("PAUSE"), true);
	CPx(C, FString::Printf(TEXT("%s %d - %d %s"), *M.Setup.Home.Short, M.Score[0], M.Score[1], *M.Setup.Away.Short), 960, 206, 3.f, EPFAlign::Center, true, 660);
	TArray<FPFMenuItem> Items; Items.SetNum(8);
	if (PauseWhy) CTxV(C, PauseWhy, 960, 274, 36, 25, PFHex(0xFFE680), EPFAlign::Center, true, 740);
	Items[0].Label = TEXT("RESUME"); Items[0].Icon = TEXT("BACK TO THE GAME");
	Items[1].Label = TEXT("TACTICS"); Items[1].Icon = TEXT("FORMATION, STYLE, WHAT EACH MAN IS TOLD");   // v0.19
	Items[2].Label = TEXT("CAMERA"); Items[2].Icon = TEXT("TAB / VIEW CHANGES IT IN PLAY TOO");   // v0.15
	Items[2].Value = [this, &M]() { return FString(M.Setup.MouseTeam >= 0 ? M.Drawn34() ? (Board29 == 1 ? TEXT("CLOSER") : Board29 == 2 ? TEXT("A STEP BACK") : TEXT("CLOSE")) : PFView28::Get(PFView28::Mouse + Board29).Name : CamPresets()[FMath::Clamp(CameraOpt, 0, NumCameras - 1)].Name); }; Items[2].OnChange = [](int32) {};
	Items[3].Label = TEXT("NEW VIEW"); Items[3].Icon = View28 > 0 ? PFView28::Get(View28).Say : TEXT("FIFTEEN WAYS OF SEEING IT, FELT AT ONCE");   // v0.28
	Items[3].Value = [this]() { return ViewName(); }; Items[3].OnChange = [](int32) {};
	Items[4].Label = TEXT("FEEL"); Items[4].Icon = PFFeelPick::Get(Feel28Opt).Say;
	Items[4].Value = [this]() { return FString(PFFeelPick::Get(Feel28Opt).Name); }; Items[4].OnChange = [](int32) {};
	Items[5].Label = TEXT("GAME SPEED"); Items[5].Icon = TEXT("HOW FAST THE MATCH PLAYS, FELT AT ONCE");   // v0.21.5
	Items[5].Value = [this]() { static const TCHAR* SpL[] = { TEXT("SLOW"), TEXT("NORMAL"), TEXT("FAST") }; return FString(SpL[FMath::Clamp(SpeedOpt, 0, 2)]); }; Items[5].OnChange = [](int32) {};
	Items[6].Label = TEXT("CONTROLS"); Items[6].Icon = TEXT("WHAT EVERY BUTTON DOES");   // v0.21.2
	Items[7].Label = bQuitAsk ? TEXT("LEAVE THE MATCH?") : TEXT("QUIT MATCH"); Items[7].Icon = bQuitAsk ? TEXT("PRESS AGAIN TO LEAVE. IN THE CUP AND MY NATION IT IS A DEFEAT") : TEXT("LEAVE THE MATCH");
	CMenu(C, Items, PauseSel, 610, 316, 700, 68, 9);
	CHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SELECT"), TEXT("B:RESUME") });
}

// half-time and full-time board
void UPFFlow::DrawMatchStats(UCanvas* C, const FPFMatch& M, const FString& Title, float A)
{
	BeginLayout(C);
	const FLinearColor Wt(1, 1, 1, A);
	CWin(C, 250, 130, 1420, 860, Title, true, A);
	BadgeFit(C, M.Setup.Home.BadgePath, DP(330, 196).X, DP(330, 196).Y, 290 * MU, 194 * MU, Wt);
	BadgeFit(C, M.Setup.Away.BadgePath, DP(1300, 196).X, DP(1300, 196).Y, 290 * MU, 194 * MU, Wt);
	CPx(C, FString::Printf(TEXT("%d - %d"), M.Score[0], M.Score[1]), 960, 240, 6.f, EPFAlign::Center, false, 560, A);
	CPx(C, M.Setup.Home.Name, 475, 412, 2.f, EPFAlign::Center, true, 420, A); CPx(C, M.Setup.Away.Name, 1445, 412, 2.f, EPFAlign::Center, true, 420, A);
	TArray<const FPFMatchEvent*> Ev[2];
	for (const FPFMatchEvent& E : M.Events) Ev[FMath::Clamp(E.Team, 0, 1)].Add(&E);
	for (int32 Tm = 0; Tm < 2; ++Tm)
	{
		const int32 N = Ev[Tm].Num(), First = N > 4 ? (int32(Time / 1.5f) % (N - 3)) : 0;   // scrolls a line every 1.5 s
		for (int32 k = 0; k < 4 && First + k < N; ++k) CTxV(C, Ev[Tm][First + k]->Text, Tm == 0 ? 475 : 1445, 464 + k * 36, 34, 28, PFHex(0xDCE6FF, A), EPFAlign::Center, false, 420);   // v0.19.3: each side's under its own flag (they met in the middle, under neither)
	}
	// v0.32 motm32 (-pfnomotm32): the man of the match, his picture in the middle: who scored most for the side that won, or the keeper who let nothing in
	int32 Best = -1;
	if (Title == TEXT("RESULT") && PF::Ship(TEXT("motm32")) && M.P.Num())
	{
		float Bv = 0.f; for (const FPFPlayer& Q : M.P)
		{
			const int32 Op = 1 - Q.Team; const float Won = M.Score[Q.Team] > M.Score[Op] ? 1.5f : M.Score[Q.Team] == M.Score[Op] ? 0.5f : 0.f;
			const float V = Q.bKeeper ? (M.Score[Op] == 0 ? 1.f + 0.12f * M.Shots[Op] + Won : 0.f) : Q.Goals > 0 ? 2.f * Q.Goals + Won : 0.f; if (V > Bv) { Bv = V; Best = Q.Index; }
		}
		UPFNation* Na = UPFNation::Get(this); if (Best >= 0 && Na && Na->FindPerson(M.P[Best].Setup.Portrait) >= 0)
		{
			const FPFPlayer& Q = M.P[Best]; FString L, R, Nm = Q.Setup.Name; if (Nm.Split(TEXT(". "), &L, &R)) Nm = R; const FString Why = Q.bKeeper ? FString(TEXT("NOTHING PAST HIM")) : Q.Goals == 1 ? FString(TEXT("1 GOAL")) : FString::Printf(TEXT("%d GOALS"), Q.Goals);
			CTxV(C, TEXT("MAN OF THE MATCH"), 960, 366, 34, 28, PFHex(0xFFD23C, A), EPFAlign::Center, true, 420);
			DBox(C, 884, 406, 152, 144, PFHex(0xF6B91C, A)); DBox(C, 888, 410, 144, 136, PFHex(0x050A1E, A)); Na->DrawFace(C, Q.Setup.Portrait, 890, 412, 140, 132, A);
			CTxV(C, Nm.ToUpper(), 960, 554, 42, 34, Wt, EPFAlign::Center, true, 420); CTxV(C, Why, 960, 592, 32, 26, PFHex(0xDCE6FF, A), EPFAlign::Center, false, 420);
		}
		else Best = -1;
	}
	if (!M.Events.Num() && Best < 0) CTxV(C, TEXT("NO GOALS, NO CARDS"), 960, 520, 40, 30, PFHex(0xA9B0D0, A), EPFAlign::Center);
	const float PT = M.PossT[0] + M.PossT[1];
	const int32 PossH = PT < 1.f ? 50 : FMath::RoundToInt(100.f * M.PossT[0] / PT);
	const int32 Vals[][2] = { { PossH, 100 - PossH }, { M.Shots[0], M.Shots[1] }, { M.Corners[0], M.Corners[1] }, { M.Fouls[0], M.Fouls[1] }, { M.Yellows[0], M.Yellows[1] }, { M.Reds[0], M.Reds[1] } };
	static const TCHAR* Labels[] = { TEXT("POSSESSION"), TEXT("SHOTS"), TEXT("CORNERS"), TEXT("FOULS"), TEXT("YELLOW CARDS"), TEXT("RED CARDS") };
	for (int32 r = 0; r < 6; ++r)
	{
		const float RY = 630 + r * 54; const int32 Hv = Vals[r][0], Av = Vals[r][1];
		CTxV(C, r == 0 ? FString::Printf(TEXT("%d%%"), Hv) : FString::FromInt(Hv), 410, RY, 42, 38, Wt, EPFAlign::Right, true);
		CTxV(C, r == 0 ? FString::Printf(TEXT("%d%%"), Av) : FString::FromInt(Av), 1510, RY, 42, 38, Wt, EPFAlign::Left, true);
		CTxV(C, Labels[r], 960, RY, 42, 30, PFHex(0xDCE6FF, A), EPFAlign::Center);
		const float Tot = FMath::Max(1, Hv + Av), BW = 350;
		if (A > 0.5f) { CNine(C, TEXT("track"), 436, RY + 7, BW, 28, A); CNine(C, TEXT("track"), 1134, RY + 7, BW, 28, A); }
		DBox(C, 442 + (BW - 12) * (1.f - Hv / Tot), RY + 13, (BW - 12) * Hv / Tot, 16, PFHex(0x4F8BFF, A));
		DBox(C, 1140, RY + 13, (BW - 12) * Av / Tot, 16, PFHex(0xE0262E, A));
	}
}
