// Proper Football v0.19.4 - the small match display (candidate, off: -pfhud19). Owner: "the match engine UI could be upgraded in
// arcade fashion to have the national flags there and their player portraits bottom right and left corners. Make sure it's
// smaller so it's not in the way of the field"; "make sure the match engine UI fits and matches the main menu UI".
//
// The menus' own frames (navy, blue edge, gold), at two thirds of the old size: one board for flags, codes, score and clock
// top left; a card in each bottom corner with the man's portrait on his nation's flag, his shirt name and his legs; a smaller
// radar with no frame. The three crosses only come up once there is one to show.
#include "PFFlow.h"
#include "PFNation.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFWorld.h"
#include "Engine/Canvas.h"

bool UPFFlow::Hud19() { static const bool b = PF::NewLook(TEXT("hud19")); return b; }

static FLinearColor RateCol19(int32 R, float A) { FLinearColor C = R >= 80 ? PFHex(0xFFD23C) : R >= 70 ? PFHex(0x7CF07C) : R >= 55 ? PFHex(0xFFCC4C) : PFHex(0xFF6152); C.A = A; return C; }

void UPFFlow::HudScore19(UCanvas* C, const FPFMatch& M, float A, const FString& Clock, const FString& Under)
{
	const FLinearColor Wt(1, 1, 1, A);
	const float X = 28 - OX / FMath::Max(0.01f, MU), Y = 20, H = 46;   // (v0.19.5: the screen's own corner on a wide screen)
	CNine(C, TEXT("row"), X, Y, 408, H, A, 2.f);
	DBox(C, X + 300, Y + 6, 2, H - 12, PFHex(0x3C58C8, A));
	auto Flag = [&](const FString& Path, float Fx) { DBox(C, Fx - 2, Y + 8, 46, 30, PFHex(0x050A1E, 0.9f * A)); const FVector2D F = DP(Fx, Y + 10); BadgeFit(C, Path, F.X, F.Y, 42 * MU, 26 * MU, Wt); };
	Flag(M.Setup.Home.BadgePath, X + 12); Flag(M.Setup.Away.BadgePath, X + 246);
	CTxV(C, M.Setup.Home.Short, X + 86, Y, H, 23, Wt, EPFAlign::Center, true, 54, 2);
	CTxV(C, M.Setup.Away.Short, X + 214, Y, H, 23, Wt, EPFAlign::Center, true, 54, 2);
	// the score: the clock's lettering, bigger than anything else on the board (v0.19.4 play test: the pixel digits only come in whole
	// steps, so 1-0 was twice the size of 0-0 and hung below it)
	CTxV(C, FString::Printf(TEXT("%d-%d"), M.Score[0], M.Score[1]), X + 150, Y, H, 37, PFHex(0xFFD23C, A), EPFAlign::Center, true, 76, 2);
	CTxV(C, Clock, X + 353, Y, H, 27, PFHex(0xFFD23C, A), EPFAlign::Center, true, 92, 2);
	if (!Under.IsEmpty()) { CNine(C, TEXT("slot"), X + 304, Y + H + 4, 104, 28, A, 2.f); CTxV(C, Under, X + 356, Y + H + 4, 28, 19, PFHex(0xFFD23C, A), EPFAlign::Center, true, 92); }
}

void UPFFlow::HudPlate19(UCanvas* C, const FPFMatch& M, int32 Idx, bool bLeft, float A)
{
	if (!M.P.IsValidIndex(Idx)) return;
	const FPFPlayer& Q = M.P[Idx]; const FPFTeamSetup& T = Q.Team == 0 ? M.Setup.Home : M.Setup.Away;
	const float Fs = 72, Pw = 296, H = 54, Bot = 1056, X0 = bLeft ? 28.f - OX / FMath::Max(0.01f, MU) : 1920 - 28 - Pw + OX / FMath::Max(0.01f, MU), Fx = bLeft ? X0 : X0 + Pw - Fs, Y0 = Bot - H;
	// the strip behind: name over legs
	const float Sx = bLeft ? X0 + Fs - 8 : X0, Sw = Pw - Fs + 8, Tx = bLeft ? Sx + 18 : Sx + 14;
	CNine(C, TEXT("row"), Sx, Y0, Sw, H, A, 2.f);
	// his number in gold before his name (v0.19.4: it sat in a box over his chin and the frame)
	const FString No = FString::FromInt(Q.Setup.Number); const float Nw = No.Len() > 1 ? 34.f : 22.f;
	CTxV(C, No, Tx, Y0 + 4, 27, 24, PFHex(0xFFD23C, A), EPFAlign::Left, true, Nw, 2);
	CTxV(C, PFWorld::FitName(PFWorld::ShirtName(Q.Setup.Name, Q.Setup.Shirt), 15), Tx + Nw, Y0 + 4, 27, 24, FLinearColor(1, 1, 1, A), EPFAlign::Left, true, Sw - 72 - Nw, 2);
	const int32 Rt = Q.Setup.Stats.Overall(Q.bKeeper);
	CTxV(C, FString::FromInt(Rt), Sx + Sw - 14, Y0 + 4, 27, 24, RateCol19(Rt, A), EPFAlign::Right, true, 40, 2);
	const float Bw = Sw - 34;
	DBox(C, Tx - 2, Y0 + 35, Bw + 4, 9, PFHex(0x050A1E, A));
	DBox(C, Tx, Y0 + 37, Bw * FMath::Clamp(Q.Stamina, 0.f, 1.f), 5, PFHex(Q.Stamina > 0.35f ? 0x37D050 : 0xE0262E, A));
	// his portrait on his flag, in a gold frame, standing a little higher than the strip
	const float Fy = Bot - Fs;
	DBox(C, Fx, Fy, Fs, Fs, PFHex(0x0A1030, A)); DBox(C, Fx + 2, Fy + 2, Fs - 4, Fs - 4, PFHex(0xF2C23C, A)); DBox(C, Fx + 5, Fy + 5, Fs - 10, Fs - 10, PFHex(0x14235C, A));
	{ const FVector2D F = DP(Fx + 5, Fy + 5); BadgeFit(C, T.BadgePath, F.X, F.Y, (Fs - 10) * MU, (Fs - 10) * 0.66f * MU, FLinearColor(1, 1, 1, A)); }
	if (UPFNation* Na = UPFNation::Get(this)) Na->DrawFace(C, Q.Setup.Portrait, Fx + 5, Fy + 5, Fs - 10, Fs - 10, A);
}

void UPFFlow::HudCross19(UCanvas* C, const FPFMatch& M)
{
	if (M.FoulX <= 0 && M.FoulXT <= 0.f) return;
	const bool bFlash = M.FoulXT > 0.f && FMath::Fmod(M.FoulXT, 0.3f) < 0.15f;
	const float X0 = 108 - OX / FMath::Max(0.01f, MU), Y0 = 968;
	CNine(C, TEXT("row"), X0, Y0, M.FoulX >= 3 ? 196 : 148, 30, 1.f, 2.f);
	CTxV(C, M.FoulX >= 3 ? TEXT("NEXT = FOUL") : TEXT("SLIDES"), X0 + 10, Y0, 30, 17, PFHex(M.FoulX >= 3 ? 0xFF6A5A : 0xA9B0D0), EPFAlign::Left, true, M.FoulX >= 3 ? 110 : 60);
	for (int32 k = 0; k < 3; ++k) CTxV(C, TEXT("X"), X0 + (M.FoulX >= 3 ? 136 : 88) + k * 20, Y0, 30, 22, k < M.FoulX ? (bFlash && k == M.FoulX - 1 ? FLinearColor::White : PFHex(0xFF2A2A)) : PFHex(0x4A5378), EPFAlign::Center, true);
}
