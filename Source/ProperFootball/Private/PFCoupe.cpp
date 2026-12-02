// v0.12 COUPE 98: the French summer of 1998 front end (owner: "completely revamp the menu UI ... a very French aesthetic ...
// red, white, and blue, and then all the flags and the nations"). Every picture is drawn by Tools/coupe/build_ui.py and
// flags.py: hexagons, the tricolour cockade, halftone print and album paper - nothing copied from another game, no
// official marks. C* helpers take design units (a 1920x1080 grid, see BeginLayout).
#include "PFFlow.h"
#include "PFCore.h"
#include "PFGame.h"
#include "PFWorld.h"
#include "PFNation.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Misc/ConfigCacheIni.h"
#include "Kismet/KismetSystemLibrary.h"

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
	static const FString V = []() { FString S = TEXT("0.12.0"); GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), S, GGameIni); return TEXT("V") + S; }();
	return V;
}

// ------------------------------------------------------------------------------------------------ text
static const float EmK = 1.172f;      // Roboto: line height / em
void UPFFlow::CTx(UCanvas* C, const FString& S, float X, float Y, float Px, FLinearColor Col, EPFAlign Al, bool bDisp, float MaxW, float Shadow)
{
	const FPFFont& F = bDisp ? FontDisp : FontCond;
	if (!F.Tex) { DText(C, S, X, Y, Px / 40.f, Col, Al); return; }
	float Sc = Px * EmK / F.Line * MU;
	if (MaxW > 0.f) { const float W = F.Measure(S, Sc); if (W > MaxW * MU) Sc *= MaxW * MU / W; }
	const float Yy = OY + Y * MU + (Px * EmK * MU - F.Line * Sc) * 0.5f;
	if (Shadow > 0.f) TextFont(C, F, S, OX + X * MU + Shadow * MU, Yy + Shadow * MU, Sc, PFHex(0x040A34, 0.75f * Col.A), Al);
	TextFont(C, F, S, OX + X * MU, Yy, Sc, Col, Al);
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
void UPFFlow::CPan(UCanvas* C, const TCHAR* Style, float X, float Y, float W, float H, float A)
{
	// the 9-slices carry a 10-unit shadow margin round the box
	DNine(C, FString::Printf(TEXT("GameData/UI/coupe/%s.png"), Style), X - 10, Y - 10, W + 20, H + 20, 1.f, FLinearColor(1, 1, 1, A));
}

void UPFFlow::BadgeFit(UCanvas* C, const FString& Path, float X, float Y, float W, float H, FLinearColor Tint)
{
	UTexture2D* T = GetTex(Path);
	if (!T) return;
	const float K = FMath::Min(W / T->GetSizeX(), H / T->GetSizeY()), Tw = T->GetSizeX() * K, Th = T->GetSizeY() * K;
	Tex(C, Path, X + (W - Tw) * 0.5f, Y + (H - Th) * 0.5f, Tw, Th, Tint);
}

void UPFFlow::CFlag(UCanvas* C, const FString& Nation, float X, float Y, float W, float H, bool bWave, float A)
{
	UTexture2D* T = GetTex(FString::Printf(TEXT("GameData/Nations/flags/%s.png"), *Nation));
	if (!T) return;
	if (!bWave)
	{
		DBox(C, X - 2, Y - 2, W + 4, H + 4, PFHex(0xFFFFFF, A)); DBox(C, X - 1, Y - 1, W + 2, H + 2, PFHex(0x081240, A));
		const FVector2D P0 = DP(X, Y), P1 = DP(X + W, Y + H);
		TexUV(C, T, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, 0, 0, T->GetSizeX(), T->GetSizeY(), FLinearColor(1, 1, 1, A));
		return;
	}
	const int32 N = 110;
	for (int32 i = 0; i < N; ++i)
	{
		const float F = i / float(N), Amp = H * 0.055f * FMath::Min(1.f, F * 2.2f);
		const float Ph = Time * 3.4f - F * 8.f, Dy = FMath::Sin(Ph) * Amp, Sh = 0.82f + 0.18f * FMath::Cos(Ph);
		const FVector2D P0 = DP(X + W * F, Y + Dy), P1 = DP(X + W * (i + 1) / N, Y + Dy + H);
		TexUV(C, T, P0.X, P0.Y, P1.X - P0.X, P1.Y - P0.Y, T->GetSizeX() * F, 0, T->GetSizeX() * (i + 1) / float(N), T->GetSizeY(), FLinearColor(Sh, Sh, Sh, A));
	}
}

void UPFFlow::CTier(UCanvas* C, int32 N, float X, float Y, float H)
{
	for (int32 i = 0; i < 5; ++i) DTex(C, COUPE("cocarde"), X + i * H * 1.12f, Y, H, H, i < N ? FLinearColor::White : FLinearColor(0.12f, 0.16f, 0.35f, 0.45f));
}

void UPFFlow::CBack(UCanvas* C, bool bAlbum, bool bSky)
{
	BeginLayout(C);
	const float K = FMath::Max(C->ClipX / 960.f, C->ClipY / 540.f), W = 960.f * K, H = 540.f * K;
	Tex(C, bAlbum ? COUPE("bg_album") : COUPE("bg"), (C->ClipX - W) * 0.5f, (C->ClipY - H) * 0.5f, W, H);
	if (bSky && !bAlbum) for (float X = OX - 1920.f * MU; X < C->ClipX; X += 1920.f * MU) if (X + 1920.f * MU > 0) Tex(C, COUPE("skyline"), X, C->ClipY - 300.f * MU, 1920.f * MU, 300.f * MU);
}

void UPFFlow::CHead(UCanvas* C, const FString& Title, const FString& Sub, const FString& Right, const FString& Right2)
{
	const float Y1 = OY + 104 * MU;
	if (UTexture2D* T = GetTex(COUPE("strip"))) TexUV(C, T, 0, 0, C->ClipX, Y1, 0, 0, T->GetSizeX(), T->GetSizeY(), FLinearColor::White);
	const uint32 Tri[3] = { 0x1846C8, 0xFAFAFC, 0xDC202E };
	for (int32 i = 0; i < 3; ++i) Box(C, 0, Y1 + i * 4 * MU, C->ClipX, 4 * MU + 1, PFHex(Tri[i]));
	FCanvasTileItem It(DP(40, 12), GetTex(COUPE("cocarde"))->GetResource(), FVector2D(80, 80) * MU, FLinearColor::White);
	It.Rotation = FRotator(0, Time * 12.f, 0); It.PivotPoint = FVector2D(0.5f, 0.5f); It.BlendMode = SE_BLEND_Translucent; C->DrawItem(It);
	CTxV(C, Title, 140, 8, 60, 58, FLinearColor::White, EPFAlign::Left, true, 1000, 3);
	CTxV(C, Sub, 142, 68, 28, 26, PFHex(0xA8C4FF), EPFAlign::Left, false, 1000);
	if (!Right.IsEmpty()) CTxV(C, Right, 1876, 14, 48, 40, FLinearColor::White, EPFAlign::Right, true, 700, 2);
	if (!Right2.IsEmpty()) CTxV(C, Right2, 1876, 64, 28, 26, PFHex(0xA8C4FF), EPFAlign::Right, false, 700);
}

void UPFFlow::CHints(UCanvas* C, const TArray<FString>& Hints)
{
	const float Y0 = OY + 1024 * MU;
	if (UTexture2D* T = GetTex(COUPE("strip"))) TexUV(C, T, 0, Y0, C->ClipX, C->ClipY - Y0, 0, 0, T->GetSizeX(), T->GetSizeY(), FLinearColor::White);
	Box(C, 0, Y0 - 3 * MU, C->ClipX, 3 * MU + 1, PFHex(0xDC202E));
	float X = 50;
	for (const FString& H : Hints)
	{
		FString Key, Label;
		if (!H.Split(TEXT(":"), &Key, &Label)) Label = H;
		static const TMap<FString, uint32> Cols = { { TEXT("A"), 0x2E9E4F }, { TEXT("B"), 0xD4262E }, { TEXT("X"), 0x2458D8 }, { TEXT("Y"), 0xE0A816 } };
		const uint32* Kc = Cols.Find(Key);
		const FString Sh = Key == TEXT("UD") ? TEXT("STICK") : Key == TEXT("LR") ? TEXT("< >") : Key;
		const float Kw = Kc ? 38.f : CMeasure(Sh, 24) + 22;
		if (Kc) { DTex(C, COUPE("hex"), X, 1032, 40, 40, PFHex(*Kc)); CTxV(C, Sh, X + 20, 1032, 40, 26, FLinearColor::White, EPFAlign::Center); }
		else { DBox(C, X, 1036, Kw, 32, PFHex(0xFAFAFC)); CTxV(C, Sh, X + Kw * 0.5f, 1036, 32, 24, PFHex(0x0A1650), EPFAlign::Center); }
		X += Kw + 12;
		CTxV(C, Label, X, 1030, 44, 28, PFHex(0xE8EEFF));
		X += CMeasure(Label, 28) + 44;
	}
}

// a menu: white print buttons, red when chosen; the item's Icon field carries its small second line
void UPFFlow::CMenu(UCanvas* C, TArray<FPFMenuItem>& Items, int32 S, float X, float Y, float W, float RowH, float Gap)
{
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FPFMenuItem& It = Items[i];
		const bool bSel = i == S;
		const float Rx = X + (bSel ? 22.f + 5.f * FMath::Sin(Time * 6.f) : 0.f), Ry = Y + i * (RowH + Gap);
		CPan(C, bSel ? TEXT("btn_sel") : TEXT("btn"), Rx, Ry, W, RowH, It.bEnabled ? 1.f : 0.5f);
		if (bSel) DTex(C, COUPE("cocarde"), Rx - RowH * 0.42f, Ry + RowH * 0.08f, RowH * 0.84f, RowH * 0.84f);
		const FLinearColor Col = bSel ? FLinearColor::White : PFHex(0x0E2270), Cs = bSel ? PFHex(0xFFE2E2) : PFHex(0x5A6CA8);
		const bool bSub = !It.Icon.IsEmpty();
		const float Px = bSub ? RowH * 0.50f : RowH * 0.54f;
		float ValW = 0.f;
		if (It.Slider >= 0.f)
		{
			const float SW = W * 0.36f, Sx = Rx + W - SW - 30, Sy = Ry + RowH * 0.5f - 8;
			DBox(C, Sx - 2, Sy - 2, SW + 4, 20, PFHex(bSel ? 0xFFFFFF : 0x0E2270)); DBox(C, Sx, Sy, SW, 16, PFHex(bSel ? 0x7A0A18 : 0xD6DEF4));
			const uint32 Tri[3] = { 0x1846C8, 0xFAFAFC, 0xDC202E };
			const float Fw = SW * FMath::Clamp(It.Slider, 0.f, 1.f);
			for (int32 k = 0; k < 3; ++k) { const float A = SW * k / 3.f, B = FMath::Min(Fw, SW * (k + 1) / 3.f); if (B > A) DBox(C, Sx + A, Sy, B - A, 16, PFHex(Tri[k])); }
			DTex(C, COUPE("cocarde"), Sx + Fw - 17, Sy - 9, 34, 34);
			ValW = SW + 50;
		}
		else if (It.Value)
		{
			const FString V = bSel && It.OnChange ? TEXT("<  ") + It.Value() + TEXT("  >") : It.Value();
			ValW = FMath::Min(W * 0.58f, CMeasure(V, Px * 0.9f)) + 40;
			CTxV(C, V, Rx + W - 26, Ry, RowH, Px * 0.9f, bSel ? PFHex(0xFFE680) : PFHex(0xC01828), EPFAlign::Right, false, W * 0.58f);
		}
		CTxV(C, It.Label, Rx + 46, Ry, bSub ? RowH * 0.66f : RowH, Px, Col, EPFAlign::Left, true, W - ValW - 70);
		if (bSub) CTxV(C, It.Icon, Rx + 48, Ry + RowH * 0.60f, RowH * 0.30f, RowH * 0.27f, Cs, EPFAlign::Left, false, W - ValW - 70);
	}
}

// the 32 flags, a column for each group
void UPFFlow::CNationGrid(UCanvas* C, int32 S, int32 HomeIdx, int32 AwayIdx, float X, float Y, float CW, float CH, TFunctionRef<float(int32)> Progress)
{
	const TArray<FPFClub>& N = PFWorld::Nations();
	const float Fw = CW * 0.80f, Fh = Fw * 2.f / 3.f;
	for (int32 g = 0; g < 8; ++g)
	{
		const float Gx = X + g * CW + CW * 0.5f;
		DTex(C, COUPE("hex"), Gx - 24, Y, 48, 48, PFHex(g % 2 ? 0xDC202E : 0xFAFAFC));
		CTxV(C, FString::Printf(TEXT("%c"), TEXT('A') + g), Gx, Y, 48, 32, g % 2 ? FLinearColor::White : PFHex(0x0E2270), EPFAlign::Center, true);
	}
	for (int32 i = 0; i < FMath::Min(32, N.Num()); ++i)
	{
		const float Cx = X + (i / 4) * CW + (CW - Fw) * 0.5f, Cy = Y + 62 + (i % 4) * CH;
		const bool bS = i == S, bH = i == HomeIdx, bA = i == AwayIdx;
		if (bS || bH || bA)
		{
			const float E = bS ? 8.f + 2.f * FMath::Sin(Time * 8.f) : 7.f;
			DBox(C, Cx - E, Cy - E, Fw + 2 * E, Fh + 2 * E, bS ? PFHex(0xFFD63C) : bH ? PFHex(0x3C78FA) : PFHex(0xDC202E));
		}
		CFlag(C, N[i].Id, Cx, Cy, Fw, Fh, false);
		CTxV(C, N[i].Short, Cx + Fw * 0.5f, Cy + Fh + 5, 26, 25, bS ? PFHex(0xFFD63C) : FLinearColor::White, EPFAlign::Center, false, 0, 2);
		const float Pr = Progress(i);
		if (Pr >= 0.f) { DBox(C, Cx - 2, Cy + Fh + 31, Fw + 4, 10, PFHex(0x081240)); DBox(C, Cx, Cy + Fh + 33, Fw * Pr, 6, Pr >= 1.f ? PFHex(0xFFD63C) : PFHex(0x3CC86A)); }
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
	static TMap<FString, TPair<FIntVector4, int32>> Cache;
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

void UPFFlow::CTeamCard(UCanvas* C, const FPFClub& N, const FString& Side, float X, float Y, float W, float H, bool bActive, bool bAway)
{
	CPan(C, TEXT("pan_navy"), X, Y, W, H);
	if (bActive) CPan(C, TEXT("sel"), X - 4, Y - 4, W + 8, H + 8, 0.7f + 0.3f * FMath::Sin(Time * 7.f));
	CTxV(C, Side, X + W * 0.5f, Y + 20, 34, 28, PFHex(0xA8C4FF), EPFAlign::Center, false, W - 40);
	const float Fw = FMath::Min(W * 0.56f, 260.f);
	CFlag(C, N.Id, X + (W - Fw) * 0.5f, Y + 66, Fw, Fw * 2 / 3, true);
	const float Ty = Y + 66 + Fw * 2 / 3 + 22;
	CTxV(C, N.Name.ToUpper(), X + W * 0.5f, Ty, 50, 46, FLinearColor::White, EPFAlign::Center, true, W - 40, 3);
	CTier(C, N.Tier, X + W * 0.5f - 2.5f * 30 * 1.12f, Ty + 56, 30);
	int32 Ovr = 0; const FIntVector4 L = NationLines(N, Ovr);
	static const TCHAR* Nm[4] = { TEXT("GK"), TEXT("DEF"), TEXT("MID"), TEXT("ATT") };
	const float By = Ty + 100;
	for (int32 i = 0; i < 4; ++i)
	{
		const float Yy = By + i * 30, Bx = X + 84, Bw = W - 160;
		CTxV(C, Nm[i], X + 26, Yy, 24, 24, PFHex(0xA8C4FF)); CTxV(C, FString::FromInt(L[i]), X + W - 26, Yy, 24, 26, FLinearColor::White, EPFAlign::Right);
		DBox(C, Bx, Yy + 5, Bw, 14, PFHex(0x040A34)); DBox(C, Bx, Yy + 5, Bw * FMath::Clamp((L[i] - 40) / 55.f, 0.05f, 1.f), 14, PFHex(i % 2 ? 0xFAFAFC : 0xDC202E));
	}
	const float Fy = By + 126, Fh = Y + H - Fy - 14;
	if (Fh > 80) { const float Iw = FMath::Min(W - 20, Fh * 605 / 560.f); DTex(C, FString::Printf(TEXT("GameData/Nations/figures/%s_%s.png"), *N.Id, bAway ? TEXT("away") : TEXT("player")), X + (W - Iw) * 0.5f, Fy + (Fh - Iw * 560 / 605.f) * 0.5f, Iw, Iw * 560 / 605.f); }
}

// ------------------------------------------------------------------------------------------------ screens
void UPFFlow::CDrawTitle(UCanvas* C)
{
	CBack(C);
	FCanvasTileItem R(DP(960 - 700, 400 - 700), GetTex(COUPE("rays"))->GetResource(), FVector2D(1400, 1400) * MU, FLinearColor(1, 1, 1, 0.16f));
	R.Rotation = FRotator(0, Time * 5.f, 0); R.PivotPoint = FVector2D(0.5f, 0.5f); R.BlendMode = SE_BLEND_Translucent; C->DrawItem(R);
	const float B = 1.f + 0.012f * FMath::Sin(Time * 2.2f);
	FCanvasTileItem K(DP(960 - 250 * B, 120 - 250 * (B - 1)), GetTex(COUPE("cocarde"))->GetResource(), FVector2D(500, 500) * (MU * B), FLinearColor::White);
	K.Rotation = FRotator(0, Time * 8.f, 0); K.PivotPoint = FVector2D(0.5f, 0.5f); K.BlendMode = SE_BLEND_Translucent; C->DrawItem(K);
	CTx(C, TEXT("COUPE"), 930, 236, 190, FLinearColor::White, EPFAlign::Right, true, 0, 10);
	CTx(C, TEXT("98"), 990, 196, 250, PFHex(0xFFD63C), EPFAlign::Left, true, 0, 10);
	CPan(C, TEXT("btn_sel"), 560, 520, 800, 62);
	CTxV(C, TEXT("32 NATIONS  ·  UN ÉTÉ  ·  ONE SUMMER"), 960, 520, 62, 36, FLinearColor::White, EPFAlign::Center, true, 760);
	// the parade of flags
	const TArray<FPFClub>& N = PFWorld::Nations();
	const float Sp = 152, Tot = Sp * FMath::Max(1, N.Num()), Off = FMath::Fmod(Time * 46.f, Tot);
	for (int32 k = 0; k < 2; ++k) for (int32 i = 0; i < N.Num(); ++i) { const float Fx = i * Sp - Off + k * Tot - 140; if (Fx > -600 && Fx < 2500) CFlag(C, N[i].Id, Fx, 650 + 6 * FMath::Sin(Time * 2.f + i), 126, 84, false); }
	CPan(C, TEXT("pan_navy"), 480, 784, 960, 76);
	if (FMath::Fmod(Time, 1.1f) < 0.75f) CTx(C, TEXT("APPUYEZ SUR START  ·  PRESS START"), 960, 796, 46, FLinearColor::White, EPFAlign::Center, true, 0, 4);
	CTx(C, PFVersion(), 1890, 1036, 24, PFHex(0xA8C4FF), EPFAlign::Right);
}

TArray<FPFMenuItem> UPFFlow::CItems(EPFScreen S)
{
	TArray<FPFMenuItem> I;
	auto Add = [&I](const TCHAR* L, const TCHAR* Sub, TFunction<FString()> V, TFunction<void(int32)> Ch, TFunction<void()> Se) { FPFMenuItem M; M.Label = L; M.Icon = Sub; M.Value = V; M.OnChange = Ch; M.OnSelect = Se; I.Add(M); };
	static const TCHAR* LenL[] = { TEXT("1.5 MIN"), TEXT("2.5 MIN"), TEXT("4 MIN"), TEXT("5 MIN") };
	if (S == EPFScreen::Main)
	{
		Add(TEXT("PLAY NOW"), TEXT("MATCH AMICAL - 32 NATIONS"), nullptr, nullptr, [this]() { Go(EPFScreen::Friendly); PNStage = 0; Sel = FriendlyHome; });
		Add(TEXT("MY NATION"), TEXT("MA SÉLECTION - BUILD YOUR MIXED TEAM"), nullptr, nullptr, [this]() { Go(EPFScreen::Nation); if (UPFNation* N = UPFNation::Get(this)) N->Enter(false); });
		Add(TEXT("STICKER ALBUM"), TEXT("L'ALBUM DES VIGNETTES"), nullptr, nullptr, [this]() { Go(EPFScreen::Nation); if (UPFNation* N = UPFNation::Get(this)) N->Enter(true); });
		Add(TEXT("OPTIONS"), TEXT("RÉGLAGES"), nullptr, nullptr, [this]() { Go(EPFScreen::Options); });
		Add(TEXT("QUIT"), TEXT("AU REVOIR"), nullptr, nullptr, [this]() { if (WorldRef.IsValid()) UKismetSystemLibrary::QuitGame(WorldRef.Get(), nullptr, EQuitPreference::Quit, false); });
	}
	else if (S == EPFScreen::Friendly)
	{
		Add(TEXT("KICK OFF"), TEXT(""), nullptr, nullptr, [this]() { StartFriendly(); });
		Add(TEXT("YOU PLAY"), TEXT(""), [this]() { return FString(FriendlySide == 0 ? TEXT("HOME") : FriendlySide == 1 ? TEXT("AWAY") : TEXT("WATCH")); }, [this](int32 D) { FriendlySide = (FriendlySide + D + 3) % 3; }, nullptr);
		Add(TEXT("TIME"), TEXT(""), [this]() { return FString(FriendlyStage == 0 ? TEXT("AFTERNOON") : FriendlyStage == 1 ? TEXT("EVENING") : TEXT("FLOODLIGHTS")); }, [this](int32 D) { FriendlyStage = (FriendlyStage + D + 3) % 3; }, nullptr);
		Add(TEXT("HALF LENGTH"), TEXT(""), [this]() { return FString(LenL[FriendlyLen % 4]); }, [this](int32 D) { FriendlyLen = (FriendlyLen + D + 4) % 4; SaveOptions(); }, nullptr);
	}
	else if (S == EPFScreen::Options)
	{
		static const TCHAR* SpL[] = { TEXT("SLOW"), TEXT("NORMAL"), TEXT("FAST") };
		Add(TEXT("MUSIC"), TEXT("MUSIQUE"), nullptr, [this](int32 D) { MusicVol = FMath::Clamp(MusicVol + D, 0, 10); SaveOptions(); }, nullptr); I.Last().Slider = MusicVol / 10.f;
		Add(TEXT("SOUND & CROWD"), TEXT("SONS ET PUBLIC"), nullptr, [this](int32 D) { SfxVol = FMath::Clamp(SfxVol + D, 0, 10); SaveOptions(); PlaySfx(TEXT("ui_select")); }, nullptr); I.Last().Slider = SfxVol / 10.f;
		Add(TEXT("HALF LENGTH"), TEXT("DURÉE D'UNE MI-TEMPS"), [this]() { return FString(LenL[FriendlyLen % 4]); }, [this](int32 D) { FriendlyLen = (FriendlyLen + D + 4) % 4; SaveOptions(); }, nullptr);
		Add(TEXT("CAMERA"), TEXT("CAMÉRA"), [this]() { return FString(CamPresets()[FMath::Clamp(CameraOpt, 0, NumCameras - 1)].Name); }, [this](int32 D) { CameraOpt = (CameraOpt + D + NumCameras) % NumCameras; SaveOptions(); ApplyCamera(); }, nullptr);
		Add(TEXT("GAME SPEED"), TEXT("VITESSE DU JEU"), [this]() { return FString(SpL[FMath::Clamp(SpeedOpt, 0, 2)]); }, [this](int32 D) { SpeedOpt = (SpeedOpt + D + 3) % 3; SaveOptions(); }, nullptr);
		Add(TEXT("BACK"), TEXT("RETOUR"), nullptr, nullptr, [this]() { Go(EPFScreen::Main); });
	}
	return I;
}

void UPFFlow::CDrawMain(UCanvas* C)
{
	CBack(C);
	CHead(C, TEXT("COUPE 98"), TEXT("MENU PRINCIPAL  -  MAIN MENU"), TEXT("32 NATIONS"), PFVersion());
	TArray<FPFMenuItem> Items = CItems(EPFScreen::Main);
	CMenu(C, Items, Sel, 110, 170, 740, 132, 26);
	CPan(C, TEXT("pan_navy"), 980, 170, 840, 766);
	const TArray<FPFClub>& N = PFWorld::Nations();
	UPFNation* Na = UPFNation::Get(this);
	if (!N.Num()) return;
	const FLinearColor Soft = PFHex(0xDCE6FF);
	const int32 K = FMath::Clamp(Sel, 0, 4), Rot = int32(Time / 2.6f);
	if (K == 0)
	{
		const FPFClub& A = N[(Rot * 5 + 8) % N.Num()]; const FPFClub& B = N[(Rot * 11 + 3) % N.Num()];
		CFlag(C, A.Id, 1030, 220, 330, 220, true); CFlag(C, B.Id, 1440, 220, 330, 220, true);
		DTex(C, FString::Printf(TEXT("GameData/Nations/figures/%s_player.png"), *A.Id), 1000, 430, 432, 400); DTex(C, FString::Printf(TEXT("GameData/Nations/figures/%s_player.png"), *B.Id), 1368, 430, 432, 400);
		CTx(C, TEXT("VS"), 1400, 280, 84, PFHex(0xFFD63C), EPFAlign::Center, true, 0, 5);
		CWrap(C, TEXT("Pick any two of the 32 nations, choose the light and the length, and kick off."), 1030, 846, 740, 30, Soft);
	}
	else if (K == 1 && Na)
	{
		static const int32 T[] = { 3, 5, 7, 6, 4 };
		for (int32 i : { 0, 4, 1, 3, 2 }) { const float W = 250 + (2 - FMath::Abs(i - 2)) * 50; Na->DrawSticker(C, (Rot * 37 + i * 151 + 9) % FMath::Max(1, Na->NumPeople()), T[i], 1400 + (i - 2) * 138 - W * 0.5f, 480 - W * 0.667f, W); }
		CWrap(C, TEXT("No flag, every flag. Open packs, collect stickers in eight tiers and build one side from all the nations."), 1030, 790, 740, 30, Soft);
		CTx(C, FString::Printf(TEXT("%lld F"), Na->Francs), 1400, 880, 36, PFHex(0xFFD63C), EPFAlign::Center, true);
	}
	else if (K == 2 && Na)
	{
		DTex(C, COUPE("bg_album"), 1020, 210, 760, 428);
		const int32 Nt = Rot % N.Num();
		CFlag(C, N[Nt].Id, 1050, 236, 96, 64, false); CTxV(C, N[Nt].Name.ToUpper(), 1166, 236, 64, 46, PFHex(0x0E2270), EPFAlign::Left, true, 580);
		for (int32 i = 0; i < 5; ++i) Na->DrawSlot(C, N[Nt].FirstSticker - 1 + i, 1050 + i * 144, 330, 132);
		const float Pr = Na->AlbumShare();
		CTx(C, FString::Printf(TEXT("ALBUM %d%%"), FMath::FloorToInt(Pr * 100)), 1400, 660, 60, FLinearColor::White, EPFAlign::Center, true, 0, 4);
		DBox(C, 1078, 752, 644, 28, FLinearColor::White); DBox(C, 1082, 756, 636, 20, PFHex(0x081240)); DBox(C, 1082, 756, 636 * Pr, 20, PFHex(0xDC202E));
		CWrap(C, TEXT("704 players, 22 from each nation. Every sticker you pull is stuck in here."), 1030, 830, 740, 30, Soft);
	}
	else
	{
		FCanvasTileItem It(DP(1400 - 220, 280), GetTex(COUPE("cocarde"))->GetResource(), FVector2D(440, 440) * MU, FLinearColor::White);
		It.Rotation = FRotator(0, Time * 14.f, 0); It.PivotPoint = FVector2D(0.5f, 0.5f); It.BlendMode = SE_BLEND_Translucent; C->DrawItem(It);
		CWrap(C, K == 3 ? TEXT("Music, crowd, half length, twelve cameras and the game speed.") : TEXT("Back to the desktop. À bientôt!"), 1030, 830, 740, 32, Soft);
	}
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
		else if (Pad.pB) { if (PNStage == 0) Go(EPFScreen::Main); else { PNStage = 0; Sel = FriendlyHome; } }
		return;
	}
	TArray<FPFMenuItem> Items = CItems(EPFScreen::Friendly);
	if (MenuInput(Items, Sel, Pad)) return;
	if (Pad.pB) { PNStage = 1; Sel = FriendlyAway; }
}

void UPFFlow::CDrawFriendly(UCanvas* C)
{
	const TArray<FPFClub>& N = PFWorld::Nations();
	CBack(C, false, false);
	static const TCHAR* T[] = { TEXT("CHOOSE THE HOME NATION"), TEXT("CHOOSE THE AWAY NATION"), TEXT("READY TO KICK OFF") };
	CHead(C, TEXT("PLAY NOW"), TEXT("MATCH AMICAL"), T[FMath::Clamp(PNStage, 0, 2)], TEXT("32 NATIONS, 8 GROUPS"));
	if (N.IsValidIndex(FriendlyHome)) CTeamCard(C, N[FriendlyHome], TEXT("HOME  -  DOMICILE"), 36, 140, 400, 866, PNStage == 0, false);
	FPFMatchSetup S;
	if (N.IsValidIndex(FriendlyHome) && N.IsValidIndex(FriendlyAway)) PFWorld::DressTeams(S, N[FriendlyHome].Kits, N[FriendlyAway].Kits);
	if (N.IsValidIndex(FriendlyAway)) CTeamCard(C, N[FriendlyAway], TEXT("AWAY  -  EXTÉRIEUR"), 1484, 140, 400, 866, PNStage == 1, S.Away.bAwayKit);
	CPan(C, TEXT("pan_plain"), 454, 128, 1012, PNStage < 2 ? 878 : 514);
	CNationGrid(C, PNStage < 2 ? Sel : -1, PNStage > 0 ? FriendlyHome : -1, PNStage > 1 ? FriendlyAway : -1, 462, 136, 124.5f, PNStage < 2 ? 190.f : 110.f, [](int32) { return -1.f; });
	if (PNStage == 2)
	{
		TArray<FPFMenuItem> Items = CItems(EPFScreen::Friendly);
		CPan(C, TEXT("pan_navy"), 462, 660, 996, 346);
		CMenu(C, Items, Sel, 510, 684, 890, 66, 12);
		CHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SELECT"), TEXT("B:BACK") });
	}
	else CHints(C, { TEXT("UD:CHOOSE"), TEXT("A:CONFIRM"), TEXT("X:RANDOM"), TEXT("B:BACK") });
}

void UPFFlow::CDrawOptions(UCanvas* C)
{
	CBack(C);
	CHead(C, TEXT("OPTIONS"), TEXT("RÉGLAGES"), FString(), PFVersion());
	TArray<FPFMenuItem> Items = CItems(EPFScreen::Options);
	CMenu(C, Items, Sel, 360, 170, 1180, 108, 24);
	CHints(C, { TEXT("UD:MOVE"), TEXT("LR:CHANGE"), TEXT("A:SELECT"), TEXT("B:BACK") });
}

void UPFFlow::CDrawPreMatch(UCanvas* C)
{
	if (!MatchActor) return;
	const FPFMatch& M = MatchActor->Match; const FPFMatchSetup& S = M.Setup;
	CBack(C);
	static const TMap<FString, FString> StageName = { { TEXT("Daylight"), TEXT("AFTERNOON KICK-OFF") }, { TEXT("Sunset"), TEXT("EVENING KICK-OFF") }, { TEXT("Floodlit_Night"), TEXT("UNDER THE FLOODLIGHTS") } };
	static const TCHAR* Towns[] = { TEXT("SAINT-DENIS"), TEXT("PARIS"), TEXT("MARSEILLE"), TEXT("LYON"), TEXT("LENS"), TEXT("NANTES"), TEXT("TOULOUSE"), TEXT("SAINT-ÉTIENNE"), TEXT("BORDEAUX"), TEXT("MONTPELLIER") };
	const FString* Sn = StageName.Find(S.Stage);
	CHead(C, Towns[GetTypeHash(S.Home.Name + S.Away.Name) % 10], Sn ? *Sn : S.Stage, S.bWatchOnly ? TEXT("CPU V CPU") : TEXT("JOUR DE MATCH"), TEXT("MATCH DAY"));
	for (int32 t = 0; t < 2; ++t)
	{
		const FPFTeamSetup& T = t ? S.Away : S.Home;
		const float X = t ? 1040 : 80, W = 800;
		CPan(C, TEXT("pan_navy"), X, 150, W, 830);
		const bool bNat = T.BadgePath.Contains(TEXT("/flags/"));
		const FString Fig = T.Figure.IsEmpty() ? FString(TEXT("france")) : T.Figure;
		if (bNat) CFlag(C, Fig, X + W * 0.5f - 165, 200, 330, 220, true); else DTex(C, COUPE("cocarde"), X + W * 0.5f - 115, 192, 230, 230);
		CTxV(C, T.Name.ToUpper(), X + W * 0.5f, 440, 70, 62, FLinearColor::White, EPFAlign::Center, true, W - 60, 4);
		CTxV(C, FString::Printf(TEXT("%s    OVERALL %d"), T.bHuman ? TEXT("1 PLAYER") : TEXT("CPU"), M.TeamOverall(t)), X + W * 0.5f, 512, 40, 34, PFHex(0xFFD63C), EPFAlign::Center);
		DTex(C, FString::Printf(TEXT("GameData/Nations/figures/%s_%s.png"), *Fig, T.bAwayKit ? TEXT("away") : TEXT("player")), X + 14, 566, 400, 370);
		for (int32 i = 0; i < T.XI.Num(); ++i)
		{
			const FPFPlayerSetup& P = T.XI[i]; const float Y = 572 + i * 35;
			CTxV(C, FString::FromInt(P.Number), X + 460, Y, 32, 26, PFHex(0xA8C4FF), EPFAlign::Right); CTxV(C, P.Name, X + 476, Y, 32, 28, FLinearColor::White, EPFAlign::Left, false, 244);
			CTxV(C, FString::FromInt(P.Stats.Overall(P.Role == EPFRole::GK)), X + W - 28, Y, 32, 28, PFHex(0xFFD63C), EPFAlign::Right);
		}
	}
	CTx(C, TEXT("VS"), 960, 230, 110, PFHex(0xFFD63C), EPFAlign::Center, true, 0, 7);
	if (!S.bWatchOnly && FMath::Fmod(Time, 1.f) < 0.7f) CTx(C, TEXT("PRESS A"), 960, 560, 40, FLinearColor::White, EPFAlign::Center, true, 160, 3);
	CHints(C, { TEXT("A:KICK OFF") });
}

void UPFFlow::CDrawPause(UCanvas* C)
{
	BeginLayout(C);
	Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x040A34, 0.62f));
	const FPFMatch& M = MatchActor->Match;
	CPan(C, TEXT("pan_navy"), 560, 290, 800, 480);
	CTxV(C, TEXT("PAUSE"), 960, 316, 80, 76, FLinearColor::White, EPFAlign::Center, true, 0, 5);
	CTxV(C, FString::Printf(TEXT("%s  %d - %d  %s"), *M.Setup.Home.Short, M.Score[0], M.Score[1], *M.Setup.Away.Short), 960, 406, 50, 46, PFHex(0xFFD63C), EPFAlign::Center, true);
	TArray<FPFMenuItem> Items; Items.SetNum(2);
	Items[0].Label = TEXT("RESUME"); Items[0].Icon = TEXT("REPRENDRE"); Items[1].Label = TEXT("QUIT MATCH"); Items[1].Icon = TEXT("ABANDONNER");
	CMenu(C, Items, PauseSel, 660, 490, 600, 104, 24);
	CHints(C, { TEXT("UD:MOVE"), TEXT("A:SELECT"), TEXT("B:RESUME") });
}

// half-time and full-time board, over the ground itself
void UPFFlow::DrawMatchStats(UCanvas* C, const FPFMatch& M, const FString& Title, float A)
{
	BeginLayout(C);
	const FLinearColor Wt(1, 1, 1, A);
	CPan(C, TEXT("pan_navy"), 250, 96, 1420, 890, A);
	CTxV(C, Title, 960, 122, 60, 54, PFHex(0xFFD63C, A), EPFAlign::Center, true, 0, 4);
	BadgeFit(C, M.Setup.Home.BadgePath, DP(340, 200).X, DP(340, 200).Y, 300 * MU, 200 * MU, Wt);
	BadgeFit(C, M.Setup.Away.BadgePath, DP(1280, 200).X, DP(1280, 200).Y, 300 * MU, 200 * MU, Wt);
	CTxV(C, FString::Printf(TEXT("%d"), M.Score[0]), 900, 210, 180, 190, Wt, EPFAlign::Right, true, 0, 8);
	CTxV(C, TEXT("-"), 960, 210, 180, 120, PFHex(0xDC202E, A), EPFAlign::Center, true);
	CTxV(C, FString::Printf(TEXT("%d"), M.Score[1]), 1020, 210, 180, 190, Wt, EPFAlign::Left, true, 0, 8);
	CTxV(C, M.Setup.Home.Name.ToUpper(), 490, 420, 50, 42, Wt, EPFAlign::Center, true, 440);
	CTxV(C, M.Setup.Away.Name.ToUpper(), 1430, 420, 50, 42, Wt, EPFAlign::Center, true, 440);
	TArray<const FPFMatchEvent*> Ev[2];
	for (const FPFMatchEvent& E : M.Events) Ev[FMath::Clamp(E.Team, 0, 1)].Add(&E);
	for (int32 Tm = 0; Tm < 2; ++Tm)
	{
		const int32 N = Ev[Tm].Num(), First = N > 4 ? (int32(Time / 1.5f) % (N - 3)) : 0;   // scrolls a line every 1.5 s
		for (int32 k = 0; k < 4 && First + k < N; ++k) CTxV(C, Ev[Tm][First + k]->Text, Tm == 0 ? 900 : 1020, 480 + k * 36, 34, 28, PFHex(0xDCE6FF, A), Tm == 0 ? EPFAlign::Right : EPFAlign::Left, false, 560);
	}
	const float PT = M.PossT[0] + M.PossT[1];
	const int32 PossH = PT < 1.f ? 50 : FMath::RoundToInt(100.f * M.PossT[0] / PT);
	const int32 Vals[][2] = { { PossH, 100 - PossH }, { M.Shots[0], M.Shots[1] }, { M.Corners[0], M.Corners[1] }, { M.Fouls[0], M.Fouls[1] }, { M.Yellows[0], M.Yellows[1] }, { M.Reds[0], M.Reds[1] } };
	static const TCHAR* Labels[] = { TEXT("POSSESSION"), TEXT("SHOTS"), TEXT("CORNERS"), TEXT("FOULS"), TEXT("YELLOW CARDS"), TEXT("RED CARDS") };
	for (int32 r = 0; r < 6; ++r)
	{
		const float RY = 644 + r * 52; const int32 Hv = Vals[r][0], Av = Vals[r][1];
		CTxV(C, r == 0 ? FString::Printf(TEXT("%d%%"), Hv) : FString::FromInt(Hv), 420, RY, 42, 38, Wt, EPFAlign::Right, true);
		CTxV(C, r == 0 ? FString::Printf(TEXT("%d%%"), Av) : FString::FromInt(Av), 1500, RY, 42, 38, Wt, EPFAlign::Left, true);
		CTxV(C, Labels[r], 960, RY, 42, 30, PFHex(0xDCE6FF, A), EPFAlign::Center);
		const float Tot = FMath::Max(1, Hv + Av), BW = 340;
		DBox(C, 446, RY + 12, BW, 18, PFHex(0x040A34, A)); DBox(C, 446 + BW * (1.f - Hv / Tot), RY + 12, BW * Hv / Tot, 18, PFHex(0x3C78FA, A));
		DBox(C, 1134, RY + 12, BW, 18, PFHex(0x040A34, A)); DBox(C, 1134, RY + 12, BW * Av / Tot, 18, PFHex(0xDC202E, A));
	}
}
