// Proper Football v0.19 team brain (owner: "All the defenders are just hanging back the whole game. They need to step up out
// of their own box and play a little bit higher up the field ... Players need to be making forward runs ... outside defenders
// need to be making runs, coming back").
//
// Why they sat deep (v0.18.4): the defenders' places were measured from their own goal, so with the ball on halfway the line
// stood on the edge of its box; and each defender marked 1.6 m goal-side of a striker who stands on the last man's shoulder,
// so the pair walked each other back to the six-yard box.
//
// Now the back line is one unit with a height of its own (WantLineX): about 18 m behind the ball in midfield, up to halfway
// when the ball is in their third, the edge of the box held while the ball is 20-30 m out, and the six-yard line only when
// the ball is in the box. It steps up when the man on the ball is pressed or faces his own goal, and drops off when he has
// time to look up with a man running. A defender holds that line and lets a man beyond it be offside; he goes with a man who
// runs in behind, and steps out to one who comes short. The midfield is a second bank ahead of it, the near striker the first
// press. On the ball the full-backs go: the near one offers outside and overlaps, the far one holds with the centre-backs,
// and both sprint back goal-side when it is lost. The carrier weighs every team-mate (will it get there, what is it worth
// there, what does losing it here cost) against carrying it.
// Ship state: PF::Ship("brain19"); -pfnobrain19 is v0.18.4's AI (the simulator's A/B).
#include "PFMatch.h"
#include "PFCore.h"
#include "PFTactics.h"

namespace
{
	constexpr float HalfLen = 52.5f, HalfWid = 34.f, GoalHalf = 3.66f;   // as PFMatch.cpp
	inline float RateK(float S, float K) { static const bool bOld = FParse::Param(FCommandLine::Get(), TEXT("pfoldratings")); return FMath::Clamp(((bOld ? S : 62.f + (S - 62.f) * K) - 1.f) / 98.f, 0.f, 1.f); }
	inline float T01(uint8 S) { return RateK(float(S), 1.35f); }
	inline FVector2D V2(const FVector& V) { return FVector2D(V.X, V.Y); }
	inline FVector2D SafeN(FVector2D V, FVector2D Def = FVector2D(1, 0)) { const double L = V.Size(); return L > 1e-4 ? V / L : Def; }
	float Tune(const TCHAR* Name, float Def) { float V = Def; FParse::Value(FCommandLine::Get(), Name, V); return V; }
	float Curve(float X, const FVector2D* Pts, int32 N)
	{
		if (X <= Pts[0].X) return Pts[0].Y;
		for (int32 i = 1; i < N; ++i) if (X <= Pts[i].X) return FMath::Lerp((float)Pts[i - 1].Y, (float)Pts[i].Y, (X - (float)Pts[i - 1].X) / float(Pts[i].X - Pts[i - 1].X));
		return Pts[N - 1].Y;
	}
}

int64 FPFMatch::DefDiag[32] = {};
int64 FPFMatch::AttDiag[56] = {}; int64 FPFMatch::SideDiag[2][10] = {};
bool FPFMatch::AttackOn() { static const bool b = PF::Ship(TEXT("attack192")); return b && BrainOn(); }   // v0.19.2: the box filled, the wings used, a way out

bool FPFMatch::BrainOn() { static const bool b = PF::Ship(TEXT("brain19")); return b; }

// ------------------------------------------------------------------------------------------------ the measurements
void FPFMatch::DefenceStats(int32 Team, float Dt)
{
	FDefStat& St = DefSt[Team];
	const int32 D = AttackDir(Team);
	const float B = Ball.Pos.X * D;
	const int32 Ow = Ball.Owner >= 0 ? P[Ball.Owner].Team : -1;
	// a spell on the wing: a wide man or full-back has it past halfway, 17 m or more from the middle: how far he gets, how it ends
	if (Team == 0)
	{
		static int32 Sp = -1; static float SpX = 0.f, SpT = 0.f;
		if (Sp >= 0 && Ball.Owner != Sp)
		{
			if (Ball.Owner < 0 && Ball.LastTouch == Sp) { const int32 K = Ball.LastKind; AttDiag[K == int32(EPFKick::Lob) ? 35 : K == int32(EPFKick::Pass) ? 36 : K == int32(EPFKick::Shot) ? 37 : K == int32(EPFKick::Through) ? 38 : 39]++; }
			else AttDiag[40]++;
			AttDiag[33] += int64(SpX * 100.f); AttDiag[34] += int64(SpT * 100.f); if (SpX > 28.5f) AttDiag[41]++; Sp = -1;
		}
		if (Sp < 0 && Ball.Owner >= 0)
		{
			const FPFPlayer& Q = P[Ball.Owner]; const EAtkKind K = AtkKindOf(Q);
			if ((K == AK_WM || K == AK_WF || K == AK_FB || K == AK_WB) && Q.Pos.X * AttackDir(Q.Team) > 0.f && FMath::Abs(Q.Pos.Y) > 17.f) { Sp = Q.Index; SpX = -99.f; SpT = 0.f; AttDiag[32]++; }
		}
		if (Sp >= 0) { SpT += Dt; SpX = FMath::Max(SpX, (float)P[Sp].Pos.X * AttackDir(P[Sp].Team)); }
	}
	if (Ow >= 0 && !(P[Ball.Owner].bKeeper && bKeeperHands))
	{
		// v0.19.2: where the ball is in the two end quarters, the men in the box with it near, the way out when it is at ours
		if (Ow == Team && B > 26.25f) { AttDiag[0]++; if (FMath::Abs(Ball.Pos.Y) < 10.f) AttDiag[1]++; if (FMath::Abs(Ball.Pos.Y) > 22.f) AttDiag[2]++; }
		if (Ow == Team && B > 22.5f)
		{
			AttDiag[3]++;
			for (const FPFPlayer& Pl : P) if (Pl.Team == Team && !Pl.bKeeper && !Pl.bSentOff)
			{
				const float X = Pl.Pos.X * D;
				if (X > HalfLen - 16.5f && FMath::Abs(Pl.Pos.Y) < 20.16f) AttDiag[4]++;
				if (FVector2D::Distance(Pl.Pos, GoalCentre(Team, true)) < 35.f) AttDiag[5]++;
				if (X < 0.f) AttDiag[6]++;
				if (X > 15.f && FMath::Abs(Pl.Pos.Y) > 22.f) AttDiag[7]++;
			}
		}
		if (Ow == Team && B > -15.f)
			for (const FPFPlayer& Pl : P) if (Pl.Team == Team && !Pl.bSentOff && Pl.Index != Ball.Owner && (AtkKindOf(Pl) == AK_WM || AtkKindOf(Pl) == AK_WF))
			{
				const int32 k = B > 22.5f ? 22 : 16; float Mk = 20.f; for (const FPFPlayer& O : P) if (O.Team != Team && !O.bSentOff) Mk = FMath::Min(Mk, (float)FVector2D::Distance(O.Pos, Pl.Pos));
				AttDiag[k]++; AttDiag[k + 1] += int64(FMath::Abs(Pl.Pos.Y) * 100.f); AttDiag[k + 2] += int64((Pl.Pos.X * D - B) * 100.f); if (Mk > 4.f) AttDiag[k + 3]++; if (Pl.AtkRun != AR_None) AttDiag[k + 4]++; float Ur; AttDiag[k + 5] += int64(FMath::Abs(AttackSpot(Pl, Ur).Y) * 100.f);
			}
		if (Ow == Team && Ball.Owner != AttDiag[28]) { AttDiag[28] = Ball.Owner; const EAtkKind K = AtkKindOf(P[Ball.Owner]); AttDiag[29]++; if (K == AK_WM || K == AK_WF) AttDiag[30]++; if (K == AK_FB || K == AK_WB) AttDiag[31]++; }
		if (Ow == 1 - Team && B < -22.5f)
		{
			AttDiag[8]++; float Hi = -99.f;
			for (const FPFPlayer& Pl : P) if (Pl.Team == Team && !Pl.bKeeper && !Pl.bSentOff) { const float X = Pl.Pos.X * D; Hi = FMath::Max(Hi, X); if (X > -7.5f) AttDiag[9]++; }
			AttDiag[10] += int64((Hi + HalfLen) * 100.f);
		}
		// one line: how far the deepest of the back line stands behind the rest, the ball in the middle of the pitch
		if (Ow == 1 - Team && FMath::Abs(B) < 20.f)
		{
			float X1 = 99.f, X2 = 99.f; for (const FPFPlayer& Pl : P) if (Pl.Team == Team && !Pl.bSentOff && Pl.Setup.Role == EPFRole::DEF) { const float X = Pl.Pos.X * D; if (X < X1) { X2 = X1; X1 = X; } else X2 = FMath::Min(X2, X); }
			AttDiag[11]++; if (X2 - X1 > 8.f) AttDiag[12]++;
		}
	}
	// full-backs: past the ball in their half while we have it, and how long they take to get back goal-side after losing it
	if (Ow == Team)
	{
		if (St.Had != 1) { DefDiag[12]++; St.Had = 1; FMemory::Memzero(St.bFbPast, sizeof(St.bFbPast)); }
		for (const FPFPlayer& Pl : P)
			if (Pl.Team == Team && !Pl.bSentOff && Pl.Index < 22 && Pl.Setup.Role == EPFRole::DEF && FMath::Abs(Pl.Setup.Slot.Y) >= 0.6f)
			{
				DefDiag[17] += int64(Pl.Pos.X * D * 100.f); DefDiag[18]++;
				if (Pl.Index != Ball.Owner && !St.bFbPast[Pl.Index] && Pl.Pos.X * D > FMath::Max(0.f, B) + 1.f) { St.bFbPast[Pl.Index] = true; DefDiag[11]++; }
			}
		St.LostT = -1.f;
	}
	else if (Ow == 1 - Team)
	{
		if (St.Had != 0)
		{
			St.Had = 0; St.LostT = 0.f;
			for (const FPFPlayer& Pl : P) if (Pl.Team == Team && Pl.Index < 22) St.bFbOut[Pl.Index] = !Pl.bSentOff && Pl.Setup.Role == EPFRole::DEF && FMath::Abs(Pl.Setup.Slot.Y) >= 0.6f && Pl.Pos.X * D > B - 1.f;
		}
		if (St.LostT >= 0.f)
		{
			St.LostT += Dt;
			for (const FPFPlayer& Pl : P) if (Pl.Team == Team && Pl.Index < 22 && St.bFbOut[Pl.Index] && Pl.Pos.X * D < B - 2.f) { St.bFbOut[Pl.Index] = false; DefDiag[15] += int64(St.LostT * 1000.f); DefDiag[16]++; }
		}
		if (P[Ball.Owner].bKeeper && bKeeperHands) return;
		float Sum = 0.f, Hi = -99.f, Near = 99.f; int32 N = 0, InBox = 0;
		for (const FPFPlayer& Pl : P)
		{
			if (Pl.Team != Team || Pl.bKeeper || Pl.bSentOff) continue;
			Hi = FMath::Max(Hi, (float)Pl.Pos.X * D); Near = FMath::Min(Near, (float)FVector2D::Distance(Pl.Pos, V2(Ball.Pos)));
			if (Pl.Setup.Role != EPFRole::DEF) continue;
			Sum += Pl.Pos.X * D; N++; if (Pl.Pos.X * D < -HalfLen + 16.5f) InBox++;
		}
		if (!N) return;
		const float L = Sum / N; const int32 Zn = B < -17.5f ? 2 : B < 17.5f ? 4 : 6;
		DefDiag[0]++; DefDiag[1] += int64(L * 100.f); DefDiag[Zn]++; DefDiag[Zn + 1] += int64(L * 100.f);
		if (B > -17.5f) { DefDiag[9]++; if (InBox >= 3) DefDiag[8]++; }
		DefDiag[10] += int64((Hi - L) * 100.f); DefDiag[13] += int64(Near * 100.f); DefDiag[14]++;
	}
}

// ------------------------------------------------------------------------------------------------ what it was told, and now
const TCHAR* FPFMatch::MoodName(int32 M)
{
	static const TCHAR* N[] = { TEXT("EVERYBODY BACK"), TEXT("HOLD WHAT WE HAVE"), TEXT("AS WE SET OUT"), TEXT("PUSH UP"), TEXT("EVERYBODY UP") };
	return N[FMath::Clamp(M + 2, 0, 4)];
}

void FPFMatch::Push(int32 Team, int32 D)
{
	Mood[Team] = int8(FMath::Clamp(int32(Mood[Team]) + D, -2, 2)); MoodToast = 2.2f; TacT = 0.f;
}

void FPFMatch::TacticsTick(float Dt)
{
	MoodToast = FMath::Max(0.f, MoodToast - Dt);
	TacT -= Dt; if (TacT > 0.f) return; TacT = 0.5f;
	for (int32 t = 0; t < 2; ++t)
	{
		const FPFTeamSetup& S = t == 0 ? Setup.Home : Setup.Away; FPFTactics T = S.Tac;
		if (!(S.bHuman && !Setup.bWatchOnly) && Setup.HalfSeconds > 1.f)
		{
			// the bench of a computer side: behind in the last half hour it comes out, a step at a time; ahead by one near the
			// end it sits on it (a side that plays high football never does); ten men play a step deeper
			const float U = (Half - 1 + FMath::Clamp(HalfT / Setup.HalfSeconds, 0.f, 1.f)) * 45.f; const int32 Df = Score[t] - Score[1 - t];
			int32 M = 0;
			if (Df < 0) M = U > 80.f ? 2 : U > (Df < -1 ? 50.f : 62.f) ? 1 : 0;
			else if (Df > 0 && S.Tac.Bodies < 4) M = Df == 1 ? (U > 80.f ? -2 : U > 70.f ? -1 : 0) : 0;
			int32 Men = 0; for (const FPFPlayer& Q : P) Men += Q.Team == t && !Q.bSentOff; if (Men < 11 && M > -2 && Df >= 0) M--;
			Mood[t] = int8(M);
		}
		auto Add = [](uint8& V, int32 D) { V = uint8(FMath::Clamp(int32(V) + D, 0, 4)); };
		const int32 M = Mood[t];
		Add(T.Line, M); Add(T.Bodies, M); Add(T.Press, M); if (M > 0) Add(T.Tempo, 1); if (M < 0) Add(T.Direct, 1);
		if (M == 2) T.bCounterPress = true; if (M == -2) { T.bTrap = false; T.bCounterPress = false; }
		TacLive[t] = T;
	}
	bTacLive = true;
}

void FPFMatch::Assign(const TArray<const FPFPlayerSetup*>& Men, const FString& Form, int32 Who[11])
{
	// each place takes the man who suits it best: one of its own kind, then one from the line next to it, on his own side
	const PFTactics::FForm* F = PFTactics::FindForm(Form); if (!F) F = &PFTactics::Forms()[0];
	TSet<int32> Used; for (int32 i = 0; i < 11; ++i) Who[i] = -1;
	TArray<TPair<float, int32>> Pr;
	for (int32 i = 0; i < 11; ++i) for (int32 k = 0; k < Men.Num() && k < 11; ++k)
	{
		const int32 Ra = int32(F->Roles[i]), Rb = int32(Men[k]->Role); if ((Ra == 0) != (Rb == 0)) continue;
		Pr.Add({ FMath::Abs(Ra - Rb) * 10.f + FMath::Abs(float(F->Slots[i].Y - Men[k]->Slot.Y)) * 3.f + FMath::Abs(float(F->Slots[i].X - Men[k]->Slot.X)) * 4.f, i * 16 + k });
	}
	Pr.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key || (A.Key == B.Key && A.Value < B.Value); });
	for (const TPair<float, int32>& X : Pr) { const int32 i = X.Value / 16, k = X.Value % 16; if (Who[i] < 0 && !Used.Contains(k)) { Who[i] = k; Used.Add(k); } }
	for (int32 i = 0; i < 11; ++i) if (Who[i] < 0) for (int32 k = 0; k < 11; ++k) if (!Used.Contains(k)) { Who[i] = k; Used.Add(k); break; }
}

void FPFMatch::Reform(TArray<FPFPlayerSetup>& XI, const FString& Form)
{
	const PFTactics::FForm* F = PFTactics::FindForm(Form); if (!F || XI.Num() != 11) return;
	TArray<const FPFPlayerSetup*> Men; for (const FPFPlayerSetup& P : XI) Men.Add(&P);
	int32 Who[11]; Assign(Men, Form, Who); const TArray<FPFPlayerSetup> Old = XI;
	for (int32 i = 0; i < 11; ++i) { XI[i] = Old[Who[i]]; XI[i].Slot = F->Slots[i]; XI[i].Role = F->Roles[i]; XI[i].Orders = FPFOrders(); }
}

void FPFMatch::SlotMen(int32 Team, int32 Out[11]) const { for (int32 i = 0; i < 11; ++i) Out[i] = SlotMan[Team][i]; }

void FPFMatch::ApplyTactics(int32 Team, const FString& Form, const FPFTactics& T, const FPFOrders O[11])
{
	FPFTeamSetup& S = Team == 0 ? Setup.Home : Setup.Away; S.Tac = T; Mood[Team] = 0; TacT = 0.f;
	if (P.Num() < 22) return;
	const PFTactics::FForm* F = PFTactics::FindForm(Form);
	if (F && Form != S.Formation)
	{
		TArray<const FPFPlayerSetup*> Men; for (int32 i = 0; i < 11; ++i) Men.Add(&P[Team * 11 + i].Setup);
		int32 Who[11]; Assign(Men, Form, Who); { FVector2D Sl[11]; for (int32 i = 0; i < 11; ++i) Sl[i] = FVector2D(F->Slots[i]); SentOffLast26(Team, Sl, Who); }
		for (int32 i = 0; i < 11; ++i) { const int32 k = Team * 11 + Who[i]; SlotMan[Team][i] = k; P[k].Setup.Slot = F->Slots[i]; if (i > 0) P[k].Setup.Role = F->Roles[i]; }
		S.Formation = Form;
	}
	for (int32 i = 0; i < 11; ++i) { FPFPlayerSetup& Ps = P[SlotMan[Team][i]].Setup; Ps.Orders = PFTactics::Legal(PFTactics::PlaceOf(Ps.Role, Ps.Slot), O[i]); }
}

// ------------------------------------------------------------------------------------------------ without the ball
float FPFMatch::WantLineX(int32 Team) const
{
	const int32 D = AttackDir(Team);
	const FPFTactics& Tc = TacOf(Team);
	// where the ball is going to be in a moment (a long ball is read early)
	const float B = FMath::Clamp((float)(Ball.Pos.X + Ball.Vel.X * (Ball.Owner >= 0 ? 0.25f : 0.5f)) * D, -HalfLen, HalfLen);
	static const FVector2D C[] = { {-52.f, -47.f}, {-44.f, -44.f}, {-34.f, -39.f}, {-26.f, -35.f}, {-16.f, -29.5f}, {-6.f, -23.f}, {4.f, -16.5f}, {16.f, -10.f}, {30.f, -4.5f}, {52.f, -1.5f} };
	float L = Curve(B, C, UE_ARRAY_COUNT(C));
	// the middle of the pitch is where a side chooses: 6 m up or down by the LINE dial, nothing once the ball is at the box
	const float Free = FMath::Clamp((B + 36.f) / 26.f, 0.f, 1.f);
	L += FPFTactics::K(Tc.Line) * 6.5f * Free;
	if (Ball.Owner >= 0 && P[Ball.Owner].Team != Team)
	{
		const FPFPlayer& C0 = P[Ball.Owner];
		float Near = 99.f;
		for (const FPFPlayer& Q : P) if (Q.Team == Team && !Q.bSentOff && !Q.bKeeper) Near = FMath::Min(Near, (float)FVector2D::Distance(Q.Pos, C0.Pos));
		const float Face = C0.Facing.X * D;   // > 0: he faces his own goal (away from ours)
		if (Near < 2.6f || Face > 0.4f) L += 2.5f * Free;                  // pressed, or going backwards: up together
		else if (Near > 5.f && Face < -0.5f) L -= 2.5f * Free;             // time to look up: drop off a step
	}
	else if (Ball.Owner < 0 && Ball.LastTeam == Team && Ball.Vel.X * D > 6.f) L += 3.f * Free;   // cleared: out they come
	if (LastMinuteChase(Team)) L += 5.f * Free;
	// the trap: up together as he shapes to pass (the men beyond are left to the flag: BrainMark)
	if (Tc.bTrap && Ball.Owner >= 0 && P[Ball.Owner].Team != Team && P[Ball.Owner].PendingKick != EPFKick::None) L += 4.f * Free;
	return FMath::Clamp(L, -47.5f, -0.5f);
}

void FPFMatch::BrainTick(int32 Team, float Dt)
{
	if (Team == 0)
	{
		const int32 Ow = Ball.Owner >= 0 ? P[Ball.Owner].Team : -1;
		for (int32 t = 0; t < 2; ++t) { LostT[t] += Dt; WonT[t] += Dt; }
		LastPassAge += Dt; TacticsTick(Dt);
		if (Ball.Owner != CarryBy) { CarryBy = Ball.Owner; CarryAge = 0.f; } else if (Ball.Owner >= 0) CarryAge += Dt;
		// each side's spells with the ball: how long, how far up, how it lost it (off his foot, or a pass that went astray)
		{
			static int32 St = -1; static float T = 0.f, X = -99.f; static bool bK = false;
			if (Ow >= 0 && Ow != St) { if (St >= 0) { int64* Sd = SideDiag[St]; Sd[0]++; Sd[1] += int64(T * 100.f); Sd[2] += int64(X * 100.f); Sd[bK ? 3 : 4]++; if (X > 17.5f) Sd[5]++; if (X < 0.f) Sd[6]++; if (!Setup.bWatchOnly && Ball.Owner == Human) Sd[bK ? 7 : 8]++; } St = Ow; T = 0.f; X = -99.f; }
			if (Ow >= 0) { bK = false; X = FMath::Max(X, (float)Ball.Pos.X * AttackDir(Ow)); T += Dt; } else if (Ball.LastTeam == St && Ball.Vel.Size() > 6.f) bK = true;
		}
		if (Ow >= 0 && Ow != LastPossTeam) { if (LastPossTeam >= 0) { LostT[LastPossTeam] = 0.f; WonT[Ow] = 0.f; } LastPossTeam = Ow; }
	}
	if (!BrainOn()) return;
	const int32 D = AttackDir(Team);
	const float W = WantLineX(Team);
	LineX[Team] += FMath::Clamp(W - LineX[Team], -7.5f * Dt, 5.f * Dt);
	// who picks up whom: the back line first, then the midfield, each the nearest man to his own place that nobody has
	const bool bTheirs = (Ball.Owner >= 0 && P[Ball.Owner].Team != Team) || (Ball.Owner < 0 && Ball.LastTeam != Team);
	TArray<TPair<float, int32>, TInlineAllocator<128>> Pairs;
	int32 Old[22]; for (int32 i = 0; i < 22; ++i) Old[i] = MarkOf[i];
	for (const FPFPlayer& Pl : P) if (Pl.Team == Team && Pl.Index < 22) MarkOf[Pl.Index] = -1;
	if (!bTheirs) return;
	const float B = Ball.Pos.X * D;
	for (const FPFPlayer& Pl : P)
	{
		if (Pl.Team != Team || Pl.bKeeper || Pl.bSentOff || Pl.Index >= 22) continue;
		const bool bDef = Pl.Setup.Role == EPFRole::DEF;
		if (!bDef && (Pl.Setup.Role == EPFRole::FWD || B > 12.f)) continue;
		const FVector2D S = DefenceSpot(Pl);
		const float R = bDef ? (Pl.Setup.Orders.Def == 2 ? 14.f : 11.5f) : (B < -14.f ? 11.f : 8.f);
		for (const FPFPlayer& O : P)
		{
			if (O.Team == Team || O.bKeeper || O.bSentOff || O.Index == Ball.Owner || O.Index >= 22) continue;
			const float Ds = FVector2D::Distance(S, O.Pos);
			if (Ds > R) continue;
			if (!bDef && O.Pos.X * D < LineX[Team] - 1.f) continue;   // a man beyond the back line is theirs
			float Cost = Ds + 0.35f * FVector2D::Distance(Pl.Pos, O.Pos) + (bDef ? 0.f : 5.f);
			if (Old[Pl.Index] == O.Index) Cost -= 3.f;
			Pairs.Add(TPair<float, int32>(Cost, Pl.Index * 64 + O.Index));
		}
	}
	Pairs.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& Bb) { return A.Key < Bb.Key || (A.Key == Bb.Key && A.Value < Bb.Value); });
	uint32 Taken = 0;
	for (const TPair<float, int32>& Pr : Pairs)
	{
		const int32 Me = Pr.Value / 64, Op = Pr.Value % 64;
		if (MarkOf[Me] >= 0 || (Taken & (1u << Op))) continue;
		MarkOf[Me] = Op; Taken |= 1u << Op;
	}
}

FVector2D FPFMatch::DefenceSpot(const FPFPlayer& Pl) const
{
	const int32 D = AttackDir(Pl.Team);
	const float B = Ball.Pos.X * D, BY = Ball.Pos.Y, L = LineX[Pl.Team];
	const EAtkKind K = AtkKindOf(Pl);
	const float Sy = Pl.Setup.Slot.Y * D;   // his side, world
	const bool bBallSide = FMath::Abs(BY) < 4.f || FMath::Sign(BY) == FMath::Sign(Sy + 1e-4f);
	const float Deep = FMath::Clamp((-20.f - B) / 20.f, 0.f, 1.f);   // 1: the ball is at our box
	float X = L, Y = 0.f;
	switch (K)
	{
	case AK_CB: X = L + (Pl.Setup.Orders.Def == 3 ? -4.f : 0.f); Y = Sy * FMath::Lerp(FMath::Abs(Sy) > 0.4f ? 21.f : 17.f, 13.f, Deep) + BY * 0.42f; break;
	case AK_FB: X = L + (bBallSide ? 1.5f : 0.f); Y = Sy * FMath::Lerp(17.f, 13.5f, Deep) + BY * 0.46f; break;
	case AK_WB:
		// a wing-back: the fifth defender when the ball is in our half (always, if told BACK FIVE), a midfielder when it is not
		X = L + (Pl.Setup.Orders.Def == 2 ? 1.f : Pl.Setup.Orders.Def == 0 ? 14.f : FMath::Lerp(1.f, 10.f, FMath::Clamp((B + 14.f) / 20.f, 0.f, 1.f)) + (bBallSide ? 2.f : 0.f)); Y = Sy * FMath::Lerp(24.f, 17.f, Deep) + BY * 0.4f; break;
	case AK_DM: X = Pl.Setup.Orders.Def == 3 ? L : L + 7.5f; Y = Sy * (FMath::Abs(Sy) > 0.15f ? 28.f : 12.f) + BY * 0.55f; break;
	case AK_AM: X = Pl.Setup.Orders.Def == 0 ? FMath::Max(L + 22.f, FMath::Min(B + 2.f, 8.f)) : L + 17.f; Y = BY * 0.6f; break;
	case AK_CM: X = L + 11.f; Y = Sy * 20.f + BY * 0.5f; break;
	case AK_WM: X = Pl.Setup.Orders.Def == 0 ? FMath::Max(L + 18.f, FMath::Min(B + 1.f, 10.f)) : Pl.Setup.Orders.Def == 2 ? L + 8.f : L + 12.f; Y = Sy * 22.f + BY * 0.4f; break;
	case AK_WF: X = Pl.Setup.Orders.Def == 0 ? FMath::Max(L + 14.f, FMath::Min(B + 1.f, 12.f)) : Pl.Setup.Orders.Def == 2 ? L + 12.f : L + 17.f; Y = Sy * 24.f + BY * 0.35f; break;
	case AK_ST:
	{
		// one drops in on their holding man, the other stays up as the way out (STAY UP / FIRST TO PRESS change it)
		int32 Other = -1; for (const FPFPlayer& Q : P) if (Q.Team == Pl.Team && Q.Index != Pl.Index && !Q.bSentOff && AtkKindOf(Q) == AK_ST) Other = Q.Index;
		const bool bStay = Pl.Setup.Orders.Def == 0 || (Pl.Setup.Orders.Def != 2 && (Other < 0 || Pl.Index > Other));
		X = bStay ? FMath::Max(L + 25.f, FMath::Min(B + 6.f, 14.f)) : FMath::Max(L + 18.f, FMath::Min(B + 1.f, 18.f));
		// v0.19.2 the way out: the ball at our box, he stands on halfway on their last man's shoulder (a side told to bring
		// everybody back brings him too)
		if (bStay && AttackOn()) X = FMath::Max(X, (Pl.Setup.Orders.Def == 0 ? 4.f : -1.f) + 9.f * FMath::Min(0.f, FPFTactics::K(TacOf(Pl.Team).Bodies)));
		Y = Sy * 18.f + BY * (bStay ? 0.2f : 0.5f); break;
	}
	default: return FVector2D(-50.f * D, 0.f);
	}
	// the midfield gets goal-side of the ball in our half; nobody but the strikers waits beyond it
	if ((K == AK_DM && Pl.Setup.Orders.Def != 3) || K == AK_CM || (K == AK_WM && Pl.Setup.Orders.Def != 0)) X = FMath::Max(FMath::Min(X, B - 1.5f), L + (K == AK_DM ? 3.5f : 5.f));
	// WIDTH without the ball: a narrow side stays closer together
	Y *= 1.f + 0.07f * FPFTactics::K(TacOf(Pl.Team).Width);
	return FVector2D(FMath::Clamp(X, -48.f, 40.f) * D, FMath::Clamp(Y, -HalfWid + 2.f, HalfWid - 2.f));
}

bool FPFMatch::BrainMark(FPFPlayer& Pl, FVector2D& Target, float& Urgency)
{
	const int32 D = AttackDir(Pl.Team), Tm = Pl.Team;
	const float L = LineX[Tm], B = Ball.Pos.X * D;
	const bool bDef = Pl.Setup.Role == EPFRole::DEF;
	const FVector2D Spot = DefenceSpot(Pl), Own = GoalCentre(Tm, false);
	Target = Spot; Urgency = 0.8f;
	const int32 M = Pl.Index < 22 ? MarkOf[Pl.Index] : -1;
	if (M >= 0)
	{
		const FPFPlayer& A = P[M];
		const float Ax = A.Pos.X * D, Vx = A.Vel.X * D;
		const bool bTight = Pl.Setup.Orders.Def == 2;
		if (B < -24.f || (bDef && L < -35.f))
		{
			// at our box: goal-side and touch-tight, between him and the ball's line to him
			Target = A.Pos + SafeN(Own - A.Pos) * (bTight ? 0.8f : 1.1f) + SafeN(V2(Ball.Pos) - A.Pos) * 0.45f + A.Vel * 0.25f;
			Urgency = 0.97f; Pl.bSprint = FVector2D::Distance(Target, Pl.Pos) > 2.5f;
		}
		else if (bDef)
		{
			const bool bCanPlay = Ball.Owner >= 0 ? FVector2D::Distance(P[Ball.Owner].Pos, A.Pos) < 42.f : true;
			const bool bTrap = TacOf(Tm).bTrap && L > -34.f && Ball.Owner >= 0;   // the line holds until it is played
			const bool bOff = AttackOn() && Ball.Owner >= 0 && Ax < L - 3.5f && Ax < B;   // he is beyond the line already: the flag has him
			const bool bRuns = Vx < -2.8f && Ax < L + 7.f && bCanPlay && !bTrap && !bOff;
			const float Ys = FMath::Clamp((float)A.Pos.Y + FMath::Sign((float)(Own.Y - A.Pos.Y)) * 0.6f, (float)Spot.Y - 8.f, (float)Spot.Y + 8.f);
			if (bRuns)
			{
				// he goes: go with him, goal-side, flat out (never waiting on the line for a flag)
				const float Goal = FMath::Min(L, Ax - 1.4f + Vx * 0.35f);
				Target = FVector2D(Goal * D, FMath::Clamp((float)A.Pos.Y + (float)A.Vel.Y * 0.3f, (float)Spot.Y - 13.f, (float)Spot.Y + 13.f));
				Urgency = 0.98f; Pl.bSprint = true; DefDiag[20]++;
			}
			else if (Ax > L + 1.5f)
			{
				// he comes short: out to him if the ball may come, not further than the line can stand
				const bool bNearBall = FVector2D::Distance(V2(Ball.Pos), A.Pos) < 20.f;
				const float Out = (bTight ? 9.f : bNearBall ? 6.f : 2.f) * (AtkKindOf(Pl) == AK_FB ? 1.35f : 1.f);
				Target = FVector2D(FMath::Clamp(Ax - 1.3f, L, L + Out) * D, Ys);
				Urgency = 0.92f;
			}
			else Target = FVector2D((Pl.Setup.Orders.Def == 3 ? L - 4.f : L) * D, Ys);   // level with it or beyond: he holds the line
		}
		else
		{
			// midfield: his man goal-side, no further than his zone
			FVector2D G = A.Pos + SafeN(Own - A.Pos) * 1.5f + A.Vel * 0.2f;
			const FVector2D Off = G - Spot;
			if (Off.Size() > 8.5f) G = Spot + SafeN(Off) * 8.5f;
			G.X = FMath::Max((float)G.X * D, L + 1.5f) * D;
			Target = G; Urgency = 0.92f;
			if (Vx < -4.f) Pl.bSprint = true;
		}
	}
	// back goal-side: nobody jogs home after a lost ball
	const FVector2D To = Target - Pl.Pos;
	if (bDef && AttackOn() && To.X * D > 3.f && Pl.AtkRun == AR_None) { Urgency = FMath::Max(Urgency, 0.97f); Pl.bSprint = Pl.bSprint || To.X * D > 6.f; }   // v0.19.2: left behind the others, he is back up with them at once
	if (To.X * D < -5.f && Pl.Pos.X * D > Target.X * D) { Urgency = FMath::Max(Urgency, 0.98f); Pl.bSprint = Pl.bSprint || To.Size() > 6.f; }
	else if (To.Size() > 9.f) { Urgency = FMath::Max(Urgency, 0.95f); Pl.bSprint = Pl.bSprint || To.Size() > 14.f; }
	return true;
}

float FPFMatch::PressCost(const FPFPlayer& Pl, float D2) const
{
	// a defender leaves the line for the ball only when it is near the line; otherwise a midfielder or a striker goes
	const int32 D = AttackDir(Pl.Team);
	const float Gap = Ball.Pos.X * D - LineX[Pl.Team];
	const EAtkKind K = AtkKindOf(Pl);
	float M = 1.f;
	if (K == AK_CB) M = Gap > 12.f ? 4.f : Gap > 6.f ? 2.f : 1.f;
	else if (K == AK_FB) M = Gap > 16.f ? 2.5f : 1.f;
	if (Pl.Setup.Orders.Def == 2 && K != AK_CB && K != AK_FB) M *= 0.6f;                 // HUNT / FIRST TO PRESS
	if (Pl.Setup.Orders.Def == 0 && (K == AK_ST || K == AK_WF || K == AK_AM || K == AK_WM || K == AK_WB)) M *= 2.5f;                // STAY UP
	if (K == AK_WB) M *= Gap > 18.f ? 1.6f : 1.f;
	return D2 * M;
}

// ------------------------------------------------------------------------------------------------ on the ball: more runs
bool FPFMatch::BrainRuns(int32 Team, const FPFPlayer& C)
{
	const int32 D = AttackDir(Team);
	const float B = Ball.Pos.X * D, BY = Ball.Pos.Y;
	const bool bPadSide = (Team == 0 ? Setup.Home.bHuman : Setup.Away.bHuman) && !Setup.bWatchOnly;
	const float Line = SecondLastX(1 - Team, D), Bod = FPFTactics::K(TacOf(Team).Bodies);
	auto Free = [&](const FPFPlayer& Q)
	{
		return Q.Team == Team && !Q.bSentOff && !Q.bKeeper && Q.Index != C.Index && Q.AtkRun == AR_None && Q.AtkRunCool <= 0.f && Q.RunT <= 0.f && Q.BoostT <= 0.f && !(Q.Index == Human && bPadSide) && Q.Act == EPFAct::None;
	};
	// 1. the full-back goes: outside the ball on his side, from behind it (one at a time: the other holds with the centre-backs)
	int32 FbOut = 0; for (const FPFPlayer& Q : P) if (Q.Team == Team && !Q.bSentOff && AtkKindOf(Q) == AK_FB && (Q.AtkRun == AR_Overlap || Q.Pos.X * D > B + 4.f)) FbOut++;
	const float Sd = FMath::Abs(BY) > 5.f ? FMath::Sign(BY) : 0.f;
	if (B > -22.f && FbOut < (Bod > 0.6f ? 2 : 1))
		for (FPFPlayer& Q : P)
		{
			if (!Free(Q) || AtkKindOf(Q) != AK_FB || Q.Setup.Orders.Att == 0) continue;
			const float Qs = FMath::Sign((float)Q.Pos.Y), Qx = Q.Pos.X * D;
			if (Sd != 0.f && Qs != Sd) continue;
			if (Qx > B + 1.f || B - Qx > 22.f || FVector2D::Distance(Q.Pos, C.Pos) > 34.f) continue;
			const float Will = (Q.Setup.Orders.Att >= 2 ? 0.55f : 0.22f) * (1.f + 0.6f * Bod) * (B > 5.f ? 1.4f : 1.f);
			if (Rng.Unit() > Will) continue;
			StartAtkRun(Q, AR_Overlap, FVector2D(FMath::Min(FMath::Max(B + 13.f, Qx + 16.f), HalfLen - 7.f) * D, Qs * (HalfWid - 4.f)), 3.2f);
			return true;
		}
	// 2. a midfielder arrives late: the ball in their last third, the middle of the box empty
	if (B > HalfLen - (AttackOn() ? 40.f : 34.f))
	{
		int32 In = 0; for (const FPFPlayer& Q : P) if (Q.Team == Team && Q.Pos.X * D > HalfLen - 18.f && FMath::Abs(Q.Pos.Y) < 18.f) In++;
		if (In < 3)
			for (FPFPlayer& Q : P)
			{
				const EAtkKind K = AtkKindOf(Q);
				if (!Free(Q) || (K != AK_CM && K != AK_WM && K != AK_AM && K != AK_WB) || Q.Setup.Orders.Att == 0) continue;
				const float Qx = Q.Pos.X * D;
				if (Qx < B - 16.f || Qx > HalfLen - 16.f) continue;
				if (Rng.Unit() > (Q.Setup.Orders.Att >= 2 ? 0.5f : AttackOn() ? 0.3f : 0.18f) * (1.f + 0.5f * Bod)) continue;
				StartAtkRun(Q, AR_Third, FVector2D(FMath::Min(HalfLen - 11.f, FMath::Max(Line, B) + 6.f) * D, FMath::Clamp((float)Q.Pos.Y * 0.4f, -8.f, 8.f)), 2.2f);
				return true;
			}
	}
	return false;
}

// ------------------------------------------------------------------------------------------------ the man on the ball
float FPFMatch::ThreatAt(int32 Team, FVector2D At) const
{
	const int32 D = AttackDir(Team);
	const float X = At.X * D, Dg = FVector2D::Distance(At, GoalCentre(Team, true));
	const float Cen = 1.f - 0.45f * FMath::Clamp((FMath::Abs((float)At.Y) - 8.f) / 24.f, 0.f, 1.f);
	static const float Mid = Tune(TEXT("pfbmid="), 0.06f);
	return 0.008f + Mid * FMath::Clamp((X + HalfLen) / (2.f * HalfLen), 0.f, 1.f) + (0.085f * FMath::Exp(-Dg / 17.f) + 0.30f * FMath::Exp(-Dg / 7.f)) * Cen * 1.35f;
}

float FPFMatch::GroundPassP(const FPFPlayer& From, const FPFPlayer& To, FVector2D Aim, float& OutRoom) const
{
	const FVector2D Tl = Aim - From.Pos; const float Ln = Tl.Size();
	const float Pas = T01(From.Setup.Stats.Passing);
	const float V = (11.f + 0.16f * Ln) * (Calm31For(From.Team) ? CalmK(CK_Zip) : 1.f);   // its average pace along the way (it skids, then rolls)
	const float Tf = Ln / V;
	float Slack = 9.f; OutRoom = 12.f;
	for (const FPFPlayer& O : P)
	{
		if (O.Team == From.Team || O.bSentOff) continue;
		const float Sp = FMath::Max(4.f, O.A.MaxSpeed), Re = 0.14f + 0.5f * O.A.ReactSec;
		for (int32 i = 1; i <= 5; ++i)
		{
			const float U = i / 5.f; const FVector2D At = From.Pos + Tl * U;
			const float Ds = FMath::Max(0.f, (float)FVector2D::Distance(O.Pos + O.Vel * FMath::Min(0.25f, Tf * U), At) - 0.9f);
			Slack = FMath::Min(Slack, Ds / Sp + (Ds > 0.01f ? Re : 0.f) - Tf * U);
		}
		OutRoom = FMath::Min(OutRoom, (float)FVector2D::Distance(O.Pos + O.Vel * FMath::Min(0.5f, Tf), Aim));
	}
	const float Lane = 1.f / (1.f + FMath::Exp(-(Slack - 0.02f) * 7.f));
	const float Len = FMath::Clamp(1.f - (0.0035f + 0.010f * (1.f - Pas)) * Ln, 0.3f, 1.f);
	return Lane * Len;
}

bool FPFMatch::BrainCarry(FPFPlayer& Pl, float Near)
{
	const int32 Tm = Pl.Team, D = AttackDir(Tm);
	const FPFTactics& Tc = TacOf(Tm);
	static const float BrkK = Tune(TEXT("pfbbreak="), 0.5f);
	const float Dir = FPFTactics::K(Tc.Direct) + (WonT[Tm] < 3.5f ? BrkK : 0.f), Tem = FPFTactics::K(Tc.Tempo);   // the break: forward first
	const float Line = FMath::Max(SecondLastX(1 - Tm, D), (float)Ball.Pos.X * D);
	const float Here = ThreatAt(Tm, Pl.Pos), LoseHere = ThreatAt(1 - Tm, Pl.Pos);
	const float See = 0.5f * T01(Pl.Setup.Stats.Passing) + 0.5f * T01(Pl.Setup.Stats.Positioning);   // how well he reads it
	int32 Best = -1; float BestS = -9.f, BestP = 0.f; bool bBestLob = false; FVector2D BestAt = FVector2D::ZeroVector;
	for (const FPFPlayer& Q : P)
	{
		if (Q.Team != Tm || Q.Index == Pl.Index || Q.bSentOff) continue;
		const float Ds = FVector2D::Distance(Q.Pos, Pl.Pos);
		if (Ds < 4.5f || Ds > 48.f) continue;
		if (Q.Pos.X * D > 0.f && Q.Pos.X * D > Line + 0.25f) continue;   // offside
		if (Q.bKeeper && (Near > 4.f || Pl.Pos.X * D > -18.f || Q.Pos.X * D > Pl.Pos.X * D)) continue;
		const float Tf = Ds / 12.5f;
		const FVector2D Aim = Q.Pos + Q.Vel * FMath::Min(0.7f, Tf * 0.8f);
		float Room = 0.f;
		const float Pg = Ds < 36.f ? GroundPassP(Pl, Q, Aim, Room) : 0.f;
		// in the air: over the men between, harder to play and to take, a fight where he is marked
		float RoomA = 12.f; for (const FPFPlayer& O : P) if (O.Team != Tm && !O.bSentOff) RoomA = FMath::Min(RoomA, (float)FVector2D::Distance(O.Pos + O.Vel * 0.6f, Aim));
		const float Pl0 = Ds > 18.f ? FMath::Clamp(0.22f + 0.085f * FMath::Min(RoomA, 7.f), 0.f, 0.82f) * (0.55f + 0.45f * T01(Pl.Setup.Stats.Passing)) * (Calm31For(Tm) ? CalmK(CK_Air) : 1.f) : 0.f;
		static const float RunV = Tune(TEXT("pfbrun="), 1.5f);
		const float V = ThreatAt(Tm, Aim) * (Q.AtkRun != AR_None && Q.AtkRun != AR_Short && Q.Vel.X * D > 3.f ? RunV : 1.f);   // a man going at them is worth more than where he is
		const float Loss = ThreatAt(1 - Tm, Pl.Pos + (Aim - Pl.Pos) * 0.6f);
		for (int32 k = 0; k < 2; ++k)
		{
			const float Pr = k ? Pl0 : Pg;
			if (Pr < 0.2f) continue;
			const float Rm = k ? RoomA : Room;
			const float Open = 0.75f + 0.25f * FMath::Clamp((Rm - 1.5f) / 5.f, 0.f, 1.f);
			static const float Rk0 = Tune(TEXT("pfbrisk="), -1.f); const float Rk = Rk0 >= 0.f ? Rk0 : Calm31For(Tm) ? CalmK(CK_Risk) : 1.05f;
			float S = Pr * V * Open - (1.f - Pr) * Loss * Rk;
			static const float Kp0 = Tune(TEXT("pfbkeep="), -1.f); const float Kp = Kp0 >= 0.f ? Kp0 : Calm31For(Tm) ? CalmK(CK_Keep) : 0.011f;
			S += Pr * Kp;                                                            // keeping it is worth something
			S += 0.0011f * Dir * FMath::Clamp((float)(Aim.X - Pl.Pos.X) * D, -10.f, 25.f) * Pr;   // DIRECT looks forward, SHORT does not mind
			if (k) S -= 0.004f * (1.f - Dir);
			if (FMath::Abs(Aim.Y - Pl.Pos.Y) > 26.f && Rm > 7.f) S += 0.006f;               // the switch to the free side
			// v0.19.2 the wings: a free man out wide from the middle of their half on is worth more than his distance from goal
			// says (the cross, the cut-back, the full-back inside out); a WIDE side more so, a NARROW one hardly
			static const float WingV = Tune(TEXT("pfbwing="), 0.026f);
			if (AttackOn() && FMath::Abs(Aim.Y) > 19.f && FMath::Abs(Pl.Pos.Y) < 19.f && Aim.X * D > -8.f && Rm > 3.f) S += Pr * WingV * (1.f + 0.8f * FPFTactics::K(Tc.Width)) * FMath::Clamp(((float)Aim.X * D + 12.f) / 20.f, 0.3f, 1.f) * FMath::Clamp(Rm / 8.f, 0.4f, 1.f);
			if (Q.Index == LastPassFrom && LastPassAge < 2.5f) S -= 0.007f;                 // not straight back to him
			S += (Rng.Unit() - 0.5f) * 0.030f * (1.f - See);
			if (S > BestS) { BestS = S; Best = Q.Index; BestP = Pr; bBestLob = k == 1; BestAt = Aim; }
		}
	}
	// carrying it: how much grass is ahead, and who is on him
	const FVector2D Fw = Pl.AIDir.IsNearlyZero() ? FVector2D(D, 0) : Pl.AIDir;
	float Ahead = 14.f; int32 Men = 0;
	for (const FPFPlayer& O : P)
	{
		if (O.Team == Tm || O.bSentOff) continue;
		const FVector2D R = O.Pos - Pl.Pos; const float Al = FVector2D::DotProduct(R, Fw), La = FMath::Abs(FVector2D::CrossProduct(Fw, R));
		if (Al > -0.5f && Al < 14.f && La < 2.5f + Al * 0.25f) { Ahead = FMath::Min(Ahead, FMath::Max(Al, 0.f)); if (Al < 6.f) Men++; }
	}
	const float Drib = DribbleSkill(Pl.Setup.Stats);
	const float Keep = FMath::Clamp((Near > 4.5f ? 0.97f : Near > 2.5f ? 0.86f : 0.62f + 0.22f * Drib) - 0.10f * FMath::Max(0, Men - 1), 0.3f, 0.98f);
	// v0.19.3: the pad's man coming at him at full tilt: he gives it before he gets there, or keeps it out of his reach
	// (the computer lost two attacks in five off its man's foot to him)
	float PadIn = 0.f;
	if (BallOn() && !Setup.bWatchOnly && P.IsValidIndex(Human) && P[Human].Team != Tm)
	{
		const FPFPlayer& Hm = P[Human]; const FVector2D R = Pl.Pos - Hm.Pos; const float Dh = R.Size();
		const float Cl = FVector2D::DotProduct(Hm.Vel - Pl.Vel, SafeN(R));   // how fast he closes
		if (Dh < 5.f) PadIn = FMath::Clamp((5.f - Dh) / 3.f, 0.f, 1.f) * FMath::Clamp(0.35f + Cl / 5.f, 0.f, 1.f);
	}
	const FVector2D To = Pl.Pos + Fw * FMath::Clamp(Ahead, 1.f, 9.f);
	float Carry = Keep * (ThreatAt(Tm, To) + 0.010f) - (1.f - Keep) * LoseHere * 1.1f;
	// he has had it a while: give it (QUICK sooner, PATIENT later)
	Carry -= 0.0045f * FMath::Max(0.f, CarryAge - (1.6f - 0.7f * Tem));
	static const float PadInK = []() { float V = 0.05f; FParse::Value(FCommandLine::Get(), TEXT("pfbpadin="), V); return V; }();
	Carry -= PadInK * PadIn;
	if (Near > 5.f && Ahead > 9.f) Carry += 0.006f;   // grass ahead: drive into it
	if (Calm31For(Tm) && Near > 3.5f && CarryAge < CalmK(CK_Look)) Carry += CalmK(CK_Hold);   // v0.31: he takes a look first
	(void)Here;
	if (Best < 0 || BestS <= Carry) { DefDiag[22]++; return false; }
	StartClip(Pl, bBestLob ? TEXT("lob") : TEXT("pass"), bBestLob ? EPFKick::Lob : EPFKick::Pass);
	Pl.KickTarget = Best; Pl.KickAim = BestAt; Pl.KickPower = 0.6f; (void)BestP;
	LastPassFrom = Pl.Index; LastPassAge = 0.f; DefDiag[21]++;
	// pass and move: a short ball forward, and on he goes for the return
	const float Fwd = (P[Best].Pos.X - Pl.Pos.X) * D;
	if (!bBestLob && Fwd > 2.f && FVector2D::Distance(P[Best].Pos, Pl.Pos) < 22.f && Pl.AtkRunCool <= 0.f && AtkRunCount(Tm) < 3 && AtkKindOf(Pl) != AK_CB && AtkKindOf(Pl) != AK_DM && Rng.Unit() < 0.5f)
	{
		const float Sd = FMath::Abs(P[Best].Pos.Y - Pl.Pos.Y) > 1.f ? -FMath::Sign(P[Best].Pos.Y - Pl.Pos.Y) : 1.f;
		StartAtkRun(Pl, AR_PassGo, Pl.Pos + SafeN(FVector2D(D, Sd * 0.8f)) * 13.f, 1.8f);
	}
	return true;
}
