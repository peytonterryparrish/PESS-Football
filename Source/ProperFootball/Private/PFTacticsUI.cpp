// Proper Football v0.19 - the TACTICS screen: how the side plays (a ready-made style or eight dials of your own), the
// formation, and what each man is told to do with the ball and without it. One screen for My Nation (TACTICS in the hub, or
// Menu on the team screen) and for a match (TACTICS in the pause menu: it counts from the next kick). Everything is kept in
// Saved/pf_tactics.txt, a line a side (your own team, and each nation you have changed); the album's save is not touched.
//
// In play: the d-pad up and down (while the stick moves your man) or the keys 1 and 2 push the side up or pull it back a step.
#include "PFFlow.h"
#include "PFNation.h"
#include "PFGame.h"
#include "PFCore.h"
#include "PFWorld.h"
#include "PFTactics.h"
#include "Engine/Canvas.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace PFTacUI
{
	constexpr int32 Rows = 2 + PFTactics::NumDials;                          // style, formation, the dials
	constexpr float Px = 1034, Py = 178, Pw = 792, Ph = 600;                  // the pitch on the right
	FString File() { return FPaths::ProjectSavedDir() / TEXT("pf_tactics.txt"); }
	static bool bShut26 = false;   // v0.26: the file is there and cannot be read: nothing is saved over it this time
	TMap<FString, FString>& Book()
	{
		static TMap<FString, FString> B; static bool bRead = false;
		if (!bRead)
		{
			bRead = true; FString S;
			const int32 Rd = PF::LoadSafe(File(), S, TEXT("="), TEXT("=")); bShut26 = Rd < 0;
			if (Rd > 0) { TArray<FString> L; S.ParseIntoArrayLines(L); for (const FString& Ln : L) { FString K, V; if (Ln.Split(TEXT("="), &K, &V) && K.Len() && K.Len() < 40) B.Add(K, V); } }
		}
		return B;
	}
	FVector2D Spot(FVector2D Slot)
	{
		// the formation on the board: our goal at the foot, the strikers near the top
		const float D = Slot.X <= 0.06f ? 0.097f : FMath::GetMappedRangeValueClamped(FVector2f(0.12f, 0.74f), FVector2f(0.252f, 0.865f), (float)Slot.X);
		return FVector2D(Px + Pw * (0.5f + 0.415f * Slot.Y), Py + Ph * (1.f - D));
	}
	// a name plate's width: 150, less where five men stand in a line, so two never touch
	float PlateOf(const PFTactics::FForm& F)
	{
		float W = 150.f;
		for (int32 a = 0; a < 11; ++a) for (int32 b = a + 1; b < 11; ++b) { const FVector2D A = Spot(F.Slots[a]), B = Spot(F.Slots[b]); if (FMath::Abs(A.Y - B.Y) < 32) W = FMath::Min(W, float(FMath::Abs(A.X - B.X)) - 10.f); }
		return FMath::FloorToFloat(W);
	}
}
using namespace PFTacUI;

bool UPFFlow::TacLoad(const FString& Key, FString& Form, FPFTactics& T, FPFOrders O[11])
{
	const FString* V = Book().Find(Key); if (!V) return false;
	FString F, S; if (!V->Split(TEXT("|"), &F, &S) || !PFTactics::FindForm(F)) return false;
	if (!PFTactics::FromText(S, T, O)) return false;
	Form = F; return true;
}

void UPFFlow::TacSave(const FString& Key, const FString& Form, const FPFTactics& T, const FPFOrders O[11])
{
	if (Key.IsEmpty() || bTacNoSave) return;
	Book().Add(Key, Form + TEXT("|") + PFTactics::ToText(T, O));
	FString S; for (const auto& KV : Book()) S += KV.Key + TEXT("=") + KV.Value + TEXT("\n");
	if (!bShut26) PF::SaveSafe(File(), S);
}

// a side the player runs takes the field as he last set it
void UPFFlow::TacApply(FPFMatchSetup& S)
{
	for (FPFTeamSetup* T : { &S.Home, &S.Away })
	{
		if (!(S.MouseTeam >= 0 ? T == (S.MouseTeam ? &S.Away : &S.Home) : T->bHuman && !S.bWatchOnly) || T->XI.Num() != 11) continue;
		if (T->TacKey.IsEmpty()) T->TacKey = T->ClubSlug;
		FString Form; FPFTactics Tc; FPFOrders O[11];
		if (!TacLoad(T->TacKey, Form, Tc, O)) continue;
		if (T->TacKey != TEXT("my_team") && Form != T->Formation) FPFMatch::Reform(T->XI, T->Formation = Form);
		T->Tac = Tc; if (Form != T->Formation) continue;   // the album's eleven was picked again in another formation: the dials stay, what each man was told does not
		for (int32 i = 0; i < 11; ++i) T->XI[i].Orders = PFTactics::Legal(PFTactics::PlaceOf(T->XI[i].Role, T->XI[i].Slot), O[i]);
	}
}

void UPFFlow::TacOpen(const FString& Key, const FString& Title, const FPFTeamSetup& T, TFunction<void(FPFTacEdit&)> OnForm, TFunction<void(FPFTacEdit&)> OnClose)
{
	Tac = FPFTacEdit(); Tac.bOpen = true; Tac.Key = Key; Tac.Title = Title; Tac.Form = T.Formation.IsEmpty() ? FString(TEXT("4-4-2")) : T.Formation; Tac.T = T.Tac; Tac.Kit = T.Kit; Tac.KeeperKit = T.KeeperKit; Tac.Nation = T.ClubSlug;
	for (int32 i = 0; i < 11; ++i) if (T.XI.IsValidIndex(i)) { Tac.O[i] = T.XI[i].Orders; Tac.Names[i] = PFWorld::ShirtName(T.XI[i].Name, T.XI[i].Shirt); Tac.Nos[i] = T.XI[i].Number; Tac.Faces[i] = T.XI[i].Portrait; }
	Tac.bNation = Key != TEXT("my_team") && PFTactics::NationNote(Tac.Nation).Len() > 0; if (Tac.bNation) { FPFTeamSetup N; N.Formation = Tac.Form; PFTactics::OfNation(Tac.Nation, N); Tac.NatT = N.Tac; }
	TacStyle();
	Tac.OnForm = MoveTemp(OnForm); Tac.OnClose = MoveTemp(OnClose);
}

// which ready-made style the dials now stand at: 254 = the nation's own way, 255 = a mix of the player's
void UPFFlow::TacStyle()
{
	const int32 St = PFTactics::StyleOf(Tac.T); FPFTactics A = Tac.T, B = Tac.NatT; A.Style = B.Style = 0;
	Tac.T.Style = Tac.bNation && FMemory::Memcmp(&A, &B, sizeof(A)) == 0 ? 254 : St < 0 ? 255 : uint8(St);
}

void UPFFlow::TacTick(const FPFPadState& Pad)
{
	const TArray<PFTactics::FStyle>& St = PFTactics::Styles();
	auto Move = [this]() { PlaySfx(TEXT("ui_move"), 0.5f); }; auto Pick = [this]() { PlaySfx(TEXT("ui_select"), 0.6f); };
	auto Reform = [&](int32 D)
	{
		Tac.Form = PFTactics::NextForm(Tac.Form, D); if (Tac.OnForm) Tac.OnForm(Tac);
		const PFTactics::FForm* F = PFTactics::FindForm(Tac.Form); for (int32 i = 0; i < 11 && F; ++i) Tac.O[i] = PFTactics::Legal(PFTactics::PlaceOf(F->Roles[i], F->Slots[i]), Tac.O[i]);
		TacSave(Tac.Key, Tac.Form, Tac.T, Tac.O); Move();
	};
	if (Pad.pB || Pad.pStart) { Pick(); Tac.bOpen = false; if (Tac.OnClose) Tac.OnClose(Tac); return; }
	if (Pad.pLB || Pad.pRB) { Reform(Pad.pRB ? 1 : -1); return; }
	if (Pad.pX) { Tac.bMen = !Tac.bMen; Pick(); return; }
	const int32 D = (Pad.pRight ? 1 : 0) - (Pad.pLeft ? 1 : 0);
	if (!Tac.bMen)
	{
		if (Pad.pDown) { Tac.Row = (Tac.Row + 1) % Rows; Move(); }
		if (Pad.pUp) { Tac.Row = (Tac.Row + Rows - 1) % Rows; Move(); }
		const int32 Dd = D ? D : Pad.pA ? 1 : 0; if (!Dd) return;
		if (Tac.Row == 0)
		{
			// the ready-made ones round and round, with the nation's own way between the last and the first
			const int32 N = St.Num() + (Tac.bNation ? 1 : 0), At = Tac.T.Style < St.Num() ? Tac.T.Style : Tac.T.Style == 254 ? St.Num() : Dd > 0 ? -1 : N;
			const int32 k = (At + Dd + N) % N; Tac.T = k < St.Num() ? St[k].T : Tac.NatT; TacStyle();
		}
		else if (Tac.Row == 1) { Reform(Dd); return; }
		else
		{
			const int32 k = Tac.Row - 2, Mx = PFTactics::DialMax(k); const int32 V = PFTactics::DialGet(Tac.T, k);
			PFTactics::DialSet(Tac.T, k, Pad.pA && !D ? (V + 1) % (Mx + 1) : FMath::Clamp(V + Dd, 0, Mx));
			TacStyle();
		}
		TacSave(Tac.Key, Tac.Form, Tac.T, Tac.O); Move(); return;
	}
	// the men: the stick goes to the nearest one that way, A his order with the ball, Y his order without it
	const PFTactics::FForm* F = PFTactics::FindForm(Tac.Form); if (!F) return;
	if (Pad.pLeft || Pad.pRight || Pad.pUp || Pad.pDown)
	{
		const FVector2D Dir(D, (Pad.pDown ? 1 : 0) - (Pad.pUp ? 1 : 0)), At = Spot(F->Slots[Tac.Man]); float Bs = 1e9f; int32 To = -1;
		for (int32 i = 0; i < 11; ++i)
		{
			const FVector2D V = Spot(F->Slots[i]) - At; const float Al = FVector2D::DotProduct(V, Dir), La = FMath::Abs(FVector2D::CrossProduct(V, Dir));
			if (i == Tac.Man || Al < 12.f) continue; const float Sc = Al + La * (FMath::Abs(Dir.X) > 0 ? 2.2f : 1.1f); if (Sc < Bs) { Bs = Sc; To = i; }
		}
		if (To >= 0) { Tac.Man = To; Move(); }
		return;
	}
	const PFTactics::EPlace Pl = PFTactics::PlaceOf(F->Roles[Tac.Man], F->Slots[Tac.Man]);
	if (Pad.pA) { Tac.O[Tac.Man].Att = PFTactics::NextOrder(Pl, true, Tac.O[Tac.Man].Att, 1); Pick(); }
	else if (Pad.pY) { Tac.O[Tac.Man].Def = PFTactics::NextOrder(Pl, false, Tac.O[Tac.Man].Def, 1); Pick(); }
	else return;
	TacSave(Tac.Key, Tac.Form, Tac.T, Tac.O);
}

void UPFFlow::TacDraw(UCanvas* C)
{
	const TArray<PFTactics::FStyle>& St = PFTactics::Styles(); const PFTactics::FForm* F = PFTactics::FindForm(Tac.Form); if (!F) return;
	const FLinearColor Wt = FLinearColor::White, Gold = PFHex(0xFFD23C), Soft = PFHex(0xA9B0D0), Cream = PFHex(0xF4F1E6);
	const bool bNat = Tac.T.Style == 254, bOwn = !bNat && Tac.T.Style >= St.Num();
	const FString StyleN = bNat ? TEXT("AS IN 1998") : bOwn ? TEXT("YOUR OWN MIX") : St[Tac.T.Style].Name;
	if (Screen == EPFScreen::Match) Box(C, 0, 0, C->ClipX, C->ClipY, PFHex(0x050A1E, 0.80f)); else CBg(C, U2(TEXT("2026"), TEXT("ui2/13_cobalt_broadcast")), UI2() ? 0.35f : 0.6f);
	CHead(C, TEXT("TACTICS"), Tac.Title.ToUpper(), Tac.Form, StyleN);
	// ---- left: how the side plays
	const float Lx = 40, Lw = 920, Rh = 66, Gp = 8, Ry0 = 170;
	CWin(C, Lx, 146, Lw, 848, TEXT("THE TEAM"), !Tac.bMen);
	for (int32 r = 0; r < Rows; ++r)
	{
		const float Y = Ry0 + 14 + r * (Rh + Gp), X = Lx + 26, W = Lw - 52; const bool bSel = !Tac.bMen && Tac.Row == r;
		CRow(C, X, Y, W, Rh, bSel); if (!Tac.bMen) { Hot(X, Y, W, Rh, &Tac.Row, r); Hot(X + W * 0.36f, Y, W * 0.32f, Rh, &Tac.Row, r, '<'); Hot(X + W * 0.68f, Y, W * 0.32f, Rh, &Tac.Row, r, '>'); }
		CTxV(C, r == 0 ? TEXT("STYLE") : r == 1 ? TEXT("FORMATION") : PFTactics::DialName(r - 2), X + 26, Y, Rh, 30, bSel ? Wt : Cream, EPFAlign::Left, true, W * 0.34f);
		const FString V = r == 0 ? StyleN : r == 1 ? Tac.Form : FString(PFTactics::DialWord(r - 2, PFTactics::DialGet(Tac.T, r - 2)));
		CTxV(C, bSel ? TEXT("<  ") + V + TEXT("  >") : V, X + W - 26, Y, Rh, 28, bSel ? PFHex(0xFFE680) : Gold, EPFAlign::Right, false, W * 0.42f);
		if (r >= 2)
		{
			// the pips: where the dial stands
			const int32 Mx = PFTactics::DialMax(r - 2), Vv = PFTactics::DialGet(Tac.T, r - 2); const float Pw1 = 26, Pg = 6;
			for (int32 k = 0; k <= Mx; ++k) { const float Qx = X + W * 0.385f + k * (Pw1 + Pg), Qy = Y + Rh * 0.5f - 9; DBox(C, Qx - 2, Qy - 2, Pw1 + 4, 22, PFHex(0x050A1E, 0.85f)); DBox(C, Qx, Qy, Pw1, 18, k == Vv ? PFHex(0xFFD23C) : PFHex(0x3A4A86)); if (k == Vv) DBox(C, Qx, Qy, Pw1, 6, FLinearColor(1, 1, 1, 0.35f)); }
		}
	}
	const FString Help = Tac.bMen ? FString(TEXT("Pick a man on the pitch, then what he does with the ball and without it.")) : Tac.Row == 0 ? (bNat ? PFTactics::NationNote(Tac.Nation) : bOwn ? FString(TEXT("Dials of your own. Left and right take a ready-made style again.")) : FString(St[Tac.T.Style].Note)) : Tac.Row == 1 ? FString(TEXT("LB and RB change it from anywhere on this screen.")) : FString(PFTactics::DialHelp(Tac.Row - 2));
	static const float Hy = PF::Ship(TEXT("fit32")) ? 918.f : 928.f;   // v0.32: clear of the frame
	DBox(C, Lx + 26, Hy, Lw - 52, 48, PFHex(0x050A1E, 0.55f));
	CTxV(C, Help, Lx + Lw * 0.5f, Hy, 48, 25, Soft, EPFAlign::Center, false, Lw - 84);
	// ---- right: the eleven and what each is told
	CWin(C, 980, 146, 900, 848, TEXT("THE MEN"), Tac.bMen);
	for (int32 b = 0; b < 10; ++b) DBox(C, Px, Py + Ph * b / 10.f, Pw, Ph / 10.f + 1, b % 2 ? PFHex(0x2E8B22) : PFHex(0x35992A));
	const FLinearColor Ln = PFHex(0xF4F1E6, 0.85f); const float Lt = 3;
	auto Frame = [&](float X, float Y, float W, float H) { DBox(C, X, Y, W, Lt, Ln); DBox(C, X, Y + H - Lt, W, Lt, Ln); DBox(C, X, Y, Lt, H, Ln); DBox(C, X + W - Lt, Y, Lt, H, Ln); };
	Frame(Px + 8, Py + 8, Pw - 16, Ph - 16); DBox(C, Px + 8, Py + Ph * 0.5f, Pw - 16, Lt, Ln);
	Frame(Px + Pw * 0.28f, Py + 8, Pw * 0.44f, Ph * 0.13f); Frame(Px + Pw * 0.28f, Py + Ph * 0.87f - 8, Pw * 0.44f, Ph * 0.13f);
	Frame(Px + Pw * 0.40f, Py + 8, Pw * 0.20f, Ph * 0.05f); Frame(Px + Pw * 0.40f, Py + Ph * 0.95f - 8, Pw * 0.20f, Ph * 0.05f);
	{ const float R = Ph * 0.115f, Cx = Px + Pw * 0.5f, Cy = Py + Ph * 0.5f + 1; for (int32 a = 0; a < 60; ++a) { const float T = a * 2 * PI / 60; DBox(C, FMath::RoundToFloat((Cx + R * FMath::Cos(T)) / 3) * 3 - 2, FMath::RoundToFloat((Cy + R * FMath::Sin(T)) / 3) * 3 - 2, 5, 5, Ln); } }
	// where the back line stands when the ball is on halfway (the dial), a dashed line with its word
	{
		const float L = 0.31f + 0.045f * (int32(Tac.T.Line) - 2), Yl = Py + Ph * (1.f - L) + 26; const FLinearColor Lc = PFHex(0xFFD23C, 0.8f);
		for (float x = Px + 14; x < Px + Pw - 24; x += 24)
		{
			DBox(C, x, Yl, 12, 4, Lc);   // v0.19.5: behind the men and their plates, right across (left out round them, it was two ticks)
		}
	}
	auto Arrow = [&](FVector2D A, FVector2D Dir, float Len, const FLinearColor& Col)
	{
		// a pixel arrow: blocks along the way, a chevron at the tip
		Dir = Dir.GetSafeNormal(); const FVector2D Sd(-Dir.Y, Dir.X);
		for (int32 ps = 0; ps < 2; ++ps)
		{
			const float E = ps ? 0.f : 2.f; const FLinearColor Cc = ps ? Col : PFHex(0x050A1E, 0.85f);
			for (float t = 0; t < Len; t += 5) { const FVector2D Q = A + Dir * t; DBox(C, FMath::RoundToFloat(Q.X) - 3 - E, FMath::RoundToFloat(Q.Y) - 3 - E, 6 + 2 * E, 6 + 2 * E, Cc); }
			for (int32 s = -1; s <= 1; s += 2) for (float t = 0; t < 14; t += 4) { const FVector2D Q = A + Dir * (Len - t * 0.9f) + Sd * s * t * 0.9f; DBox(C, FMath::RoundToFloat(Q.X) - 3 - E, FMath::RoundToFloat(Q.Y) - 3 - E, 6 + 2 * E, 6 + 2 * E, Cc); }
		}
	};
	const float Sh = 58, Pwd = PlateOf(*F);   // a shirt, a name plate
	for (int32 i = 0; i < 11; ++i)
	{
		const FVector2D P = Spot(F->Slots[i]); const PFTactics::EPlace Pl = PFTactics::PlaceOf(F->Roles[i], F->Slots[i]); const FPFOrders O = Tac.O[i]; const float Sg = F->Slots[i].Y < 0 ? -1.f : 1.f;
		const FLinearColor Ac = PFHex(0xFFE680), Dc = PFHex(0x7FC4FF);
		using namespace PFTactics;
		if (Pl != PL_GK && O.Att == 2) { const bool bCut = Pl == PL_WM || Pl == PL_WF; Arrow(P + FVector2D(bCut ? -Sg * 26 : 0, -44), bCut ? FVector2D(-Sg, -1) : FVector2D(0, -1), bCut ? 34 : 30, Ac); }
		if (Pl != PL_GK && O.Att == 3) Arrow(P + FVector2D(Pl == PL_WM || Pl == PL_WF ? Sg * 34 : 0, Pl == PL_CB ? -36 : Pl == PL_ST ? 40 : -10), Pl == PL_ST ? FVector2D(0, 1) : FVector2D(0, -1), 26, Ac);
		if (Pl != PL_GK && O.Att == 0) { const float Yb = P.Y + Sh * 0.5f + 28; DBox(C, P.X - 24, Yb - 2, 48, 8, PFHex(0x050A1E, 0.85f)); DBox(C, P.X - 22, Yb, 44, 4, Ac); }   // v0.19.3: under his name (over his head it touched the man in front)
	}
	for (int32 i = 0; i < 11; ++i)
	{
		const FVector2D P = Spot(F->Slots[i]); const bool bSel = Tac.bMen && Tac.Man == i; const FPFOrders O = Tac.O[i]; const bool bTold = !(O == FPFOrders());
		if (Tac.bMen) Hot(P.X - 60, P.Y - 40, 120, 96, &Tac.Man, i, '-');
		DBox(C, P.X - 22, P.Y + Sh * 0.5f - 6, 44, 8, PFHex(0x050A1E, 0.35f));
		if (!CTacShirt(C, Tac.Nation, i == 0 ? Tac.KeeperKit : Tac.Kit, i == 0, Tac.Nos[i], P.X, P.Y + Sh * 0.5f + 4, 74)) CKitPic(C, i == 0 ? Tac.KeeperKit : Tac.Kit, P.X - 31, P.Y - 20, 44, 1.f, true);   // the socks stand to the right of the shirt in the picture: the shirt over the name
		const float Yp = P.Y + Sh * 0.5f;
		if (bSel) DBox(C, P.X - Pwd * 0.5f - 4, Yp - 4, Pwd + 8, 34, PFHex(0xFFD23C));
		DBox(C, P.X - Pwd * 0.5f, Yp, Pwd, 26, bSel ? PFHex(0x1F3FB8) : PFHex(0x0B1440));   // v0.19.4: solid, the pitch lines showed through the names
		CTxV(C, Tac.Names[i].IsEmpty() ? FString(PFTactics::PlaceName(PFTactics::PlaceOf(F->Roles[i], F->Slots[i]))) : PFWorld::FitName(Tac.Names[i], 14), P.X, Yp, 26, 19, bSel ? Wt : bTold ? PFHex(0xFFD23C) : Cream, EPFAlign::Center, false, Pwd - 26);
		// v0.19.3: a gold mark before the name: told something with the ball; a blue one after it: without the ball
		if (O.Att != 1) DBox(C, P.X - Pwd * 0.5f + 3, Yp + 8, 8, 10, PFHex(0xFFD23C)); if (O.Def != 1) DBox(C, P.X + Pwd * 0.5f - 11, Yp + 8, 8, 10, PFHex(0x7FC4FF));
	}
	// the man picked out: his place and his two orders
	{
		const int32 i = Tac.Man; const PFTactics::EPlace Pl = PFTactics::PlaceOf(F->Roles[i], F->Slots[i]); const FPFOrders O = Tac.O[i]; const float Y = 800, X = 1006, W = 848;
		DBox(C, X, Y, W, 176, PFHex(0x050A1E, 0.6f));
		if (!Tac.bMen) { CTxV(C, TEXT("WHAT EACH MAN IS TOLD"), X + W * 0.5f, Y + 22, 60, 34, Cream, EPFAlign::Center, true); CTxV(C, TEXT("Arrow: he goes forward.  Bar under his name: he holds.  Dashed line: your back line."), X + W * 0.5f, Y + 82, 36, 24, Soft, EPFAlign::Center, false, W - 50); CTxV(C, TEXT("Gold mark: an order with the ball.  Blue mark: an order without it."), X + W * 0.5f, Y + 118, 36, 24, Soft, EPFAlign::Center, false, W - 50); }
		else
		{
			CTxV(C, Tac.Names[i].ToUpper(), X + 22, Y + 8, 46, 33, Wt, EPFAlign::Left, true, W * 0.56f); CTxV(C, PFTactics::PlaceName(Pl), X + W - 22, Y + 8, 46, 26, Soft, EPFAlign::Right, false, W * 0.38f);
			for (int32 k = 0; k < 2; ++k)
			{
				const float Yy = Y + 58 + k * 58; CRow(C, X + 12, Yy, W - 24, 54, false); Hot(X + 12, Yy, W - 24, 54, nullptr, 0, k ? 'Y' : 'A');
				CTxV(C, k ? TEXT("WITHOUT THE BALL") : TEXT("WITH THE BALL"), X + 34, Yy, 54, 26, Cream, EPFAlign::Left, true, W * 0.36f);
				CTxV(C, k ? PFTactics::DefWord(Pl, O.Def) : PFTactics::AttWord(Pl, O.Att), X + W - 34, Yy, 54, 26, (k ? O.Def : O.Att) == 1 ? Soft : PFHex(0xFFE680), EPFAlign::Right, false, W * 0.54f);
			}
		}
	}
	if (Tac.bMen) CHints(C, { TEXT("UD:CHOOSE A MAN"), TEXT("A:WITH THE BALL"), TEXT("Y:WITHOUT IT"), TEXT("X:THE TEAM"), TEXT("B:DONE") });
	else CHints(C, { TEXT("UD:CHOOSE"), TEXT("LR:CHANGE"), TEXT("X:THE MEN"), TEXT("B:DONE") });
}

// from the pause menu: the side on the pitch; it counts the moment the screen closes
void UPFFlow::TacOpenMatch()
{
	if (!MatchActor) return; FPFMatch& M = MatchActor->Match; const int32 Tm = M.Setup.MouseTeam >= 0 ? M.Setup.MouseTeam : M.Setup.Home.bHuman ? 0 : 1;
	FPFTeamSetup T = Tm == 0 ? M.Setup.Home : M.Setup.Away; int32 Men[11]; M.SlotMen(Tm, Men); T.XI.Reset();
	for (int32 i = 0; i < 11; ++i) T.XI.Add(M.P.IsValidIndex(Men[i]) ? M.P[Men[i]].Setup : FPFPlayerSetup());
	TacOpen(T.TacKey, FString::Printf(TEXT("SAVED FOR %s"), *T.Name.ToUpper()), T, [this, Tm](FPFTacEdit& E)
	{
		FPFMatch& Mm = MatchActor->Match; Mm.ApplyTactics(Tm, E.Form, E.T, E.O); int32 Wh[11]; Mm.SlotMen(Tm, Wh);
		for (int32 i = 0; i < 11; ++i) { const FPFPlayerSetup& Ps = Mm.P[Wh[i]].Setup; E.Names[i] = PFWorld::ShirtName(Ps.Name, Ps.Shirt); E.Nos[i] = Ps.Number; E.Faces[i] = Ps.Portrait; }
	}, [this, Tm](FPFTacEdit& E) { MatchActor->Match.ApplyTactics(Tm, E.Form, E.T, E.O); if (E.Key == TEXT("my_team") && PF::Ship(TEXT("team26"))) if (UPFNation* Na = UPFNation::Get(this)) Na->TacticsForm26(E.Form);   // v0.26: your album side keeps the formation it was given in a match
		if (Screen == EPFScreen::PreMatch) MatchActor->Match.ReKickoff(); });
}

bool UPFFlow::PreTactics() const
{
	if (!MatchActor || !PF::Ship(TEXT("pretac194"))) return false; const FPFMatchSetup& S = MatchActor->Match.Setup;
	return !S.bTraining && (S.MouseTeam >= 0 || (!S.bWatchOnly && (S.Home.bHuman || S.Away.bHuman))) && MatchActor->Match.P.Num() >= 22;
}

// -pftacticstest: the screen driven by a pad, every row and man, and what it does to a side (nothing is saved)
void UPFFlow::TacTest()
{
	int32 Bad = 0; auto Check = [&Bad](bool b, const FString& W) { if (!b) { ++Bad; UE_LOG(LogPF, Warning, TEXT("PFTACTICS FAIL %s"), *W); } };
	const int32 St0 = PFTactics::Styles().Num(); bTacNoSave = true; const TArray<FPFClub>& N = PFWorld::Nations(); FPFTeamSetup T = PFWorld::NationTeam(N[0]);
	TacOpen(TEXT("test"), TEXT("TEST"), T, nullptr, nullptr); Check(Tac.bOpen && Tac.Form == N[0].Formation, TEXT("the screen opens with the side's formation"));
	auto Tap = [this](bool FPFPadState::* B, int32 Times = 1) { for (int32 i = 0; i < Times; ++i) { FPFPadState P; P.*B = true; TacTick(P); } };
	Tap(&FPFPadState::pRight); Check(Tac.T.Style < St0, TEXT("right on STYLE takes a ready-made one")); { const uint8 S0 = Tac.T.Style; Tap(&FPFPadState::pRight, St0 + 1); Check(Tac.T.Style == S0, TEXT("STYLE goes round, the nation's own way among them")); }
	for (int32 r = 1; r < Rows; ++r)
	{
		Tap(&FPFPadState::pDown); Check(Tac.Row == r, TEXT("down goes to the next row"));
		if (r == 1) { const FString F0 = Tac.Form; Tap(&FPFPadState::pRight); Check(Tac.Form != F0, TEXT("the formation changes")); Tap(&FPFPadState::pLB); Check(Tac.Form == F0, TEXT("LB takes it back")); continue; }
		const int32 Mx = PFTactics::DialMax(r - 2); Tap(&FPFPadState::pLeft, 6); Check(PFTactics::DialGet(Tac.T, r - 2) == 0, FString(PFTactics::DialName(r - 2)) + TEXT(" goes down to 0")); Tap(&FPFPadState::pRight, 6); Check(PFTactics::DialGet(Tac.T, r - 2) == Mx, FString(PFTactics::DialName(r - 2)) + TEXT(" goes up to its top")); Tap(&FPFPadState::pA); Check(PFTactics::DialGet(Tac.T, r - 2) == 0, TEXT("A goes round"));
	}
	Check(Tac.T.Style == 255, TEXT("turned dials are your own mix"));
	Tap(&FPFPadState::pX); Check(Tac.bMen, TEXT("X goes to the men"));
	for (const PFTactics::FForm& F : PFTactics::Forms())
	{
		// every man of every formation can be reached with the stick
		Tac.Form = F.Name; TSet<int32> Seen; TArray<int32> Open; Open.Add(9); Seen.Add(9);
		while (Open.Num()) { const int32 M = Open.Pop(); for (bool FPFPadState::* B : { &FPFPadState::pLeft, &FPFPadState::pRight, &FPFPadState::pUp, &FPFPadState::pDown }) { Tac.Man = M; Tap(B); if (!Seen.Contains(Tac.Man)) { Seen.Add(Tac.Man); Open.Add(Tac.Man); } } }
		Check(PlateOf(F) >= 110, FString::Printf(TEXT("%s: the name plates are only %.0f wide"), F.Name, PlateOf(F))); Check(Seen.Num() == 11, FString::Printf(TEXT("%s: %d of 11 men reached"), F.Name, Seen.Num()));
		// and no two name plates touch
		for (int32 a = 0; a < 11; ++a) for (int32 b = a + 1; b < 11; ++b) { const FVector2D A = Spot(F.Slots[a]), B = Spot(F.Slots[b]); const bool bTouch = FMath::Abs(A.X - B.X) < PlateOf(F) + 6 && FMath::Abs(A.Y - B.Y) < 32; Check(!bTouch, FString::Printf(TEXT("%s: the names of %d and %d touch"), F.Name, a, b)); const bool bOver = FMath::Abs(A.X - B.X) < 105 && FMath::Abs(A.Y - B.Y) < 62; Check(!bOver, FString::Printf(TEXT("%s: the shirt of %d is under %d"), F.Name, a, b)); }
		for (int32 i = 0; i < 11; ++i) { const FVector2D A = Spot(F.Slots[i]); const float Hw = PlateOf(F) * 0.5f + 4; Check(A.X - Hw >= Px && A.X + Hw <= Px + Pw && A.Y - 45 >= Py && A.Y + 56 <= Py + Ph + 2, FString::Printf(TEXT("%s: man %d is on the board"), F.Name, i)); }
	}
	Tac.Form = TEXT("4-4-2"); Tac.Man = 9; const FPFOrders O0 = Tac.O[9]; Tap(&FPFPadState::pA); Check(Tac.O[9].Att != O0.Att, TEXT("A changes his order with the ball")); Tap(&FPFPadState::pY); Check(Tac.O[9].Def != O0.Def, TEXT("Y changes his order without it"));
	Tap(&FPFPadState::pB); Check(!Tac.bOpen, TEXT("B closes it"));
	// changing formation keeps eleven different men and the keeper in goal, from every formation to every other
	for (const PFTactics::FForm& A : PFTactics::Forms()) for (const PFTactics::FForm& B : PFTactics::Forms())
	{
		FPFTeamSetup X = T; for (int32 i = 0; i < 11; ++i) X.XI[i].Number = i + 1; FPFMatch::Reform(X.XI, A.Name); FPFMatch::Reform(X.XI, B.Name); TSet<int32> Nos; for (const FPFPlayerSetup& P : X.XI) Nos.Add(P.Number);
		Check(Nos.Num() == 11 && X.XI[0].Number == 1, FString::Printf(TEXT("%s to %s keeps the eleven"), A.Name, B.Name));
	}
	UE_LOG(LogPF, Display, TEXT("PFTACTICS screen self test: %d failed"), Bad); bTacNoSave = false;
}
