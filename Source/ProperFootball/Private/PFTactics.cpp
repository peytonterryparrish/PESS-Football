// Proper Football v0.19 - tactics: the words, the ready-made styles, how the 32 sides of 1998 play, and the save text.
// PFTeamBrain.cpp and PFMatch.cpp read the dials and orders in the match; PFNationTactics.cpp is the screen.
//
// The ready-made styles come from how World Cup sides have really played (the names are ours): the Dutch of 1974 (a high
// line, everybody presses, everybody swaps), the Italian bolt (a sweeper behind a deep line, then one long ball), Brazil
// of 1970 and 1982 (short passes, full-backs who play as wingers), the Germans of 1974 and 1990 (wing-backs, a libero, a
// direct pass into two strikers), the Norwegians and Irish of the nineties (over the top, then the second ball), Argentina
// of 1986 (a deep block round one man in the hole), Spain later (short, patient, win it straight back).
#include "PFTactics.h"
#include "PFCore.h"
#include "PFWorld.h"
#include "PFMatch.h"

namespace PFTactics
{
	// -------------------------------------------------------------------------------------------- the dials
	const TCHAR* DialName(int32 D)
	{
		static const TCHAR* N[NumDials] = { TEXT("BACK LINE"), TEXT("PRESSING"), TEXT("WIDTH"), TEXT("PASSING"), TEXT("TEMPO"), TEXT("MEN FORWARD"), TEXT("OFFSIDE TRAP"), TEXT("WIN IT BACK") };
		return N[FMath::Clamp(D, 0, NumDials - 1)];
	}
	int32 DialMax(int32 D) { return D < 6 ? 4 : 1; }
	uint8 DialGet(const FPFTactics& T, int32 D)
	{
		switch (D) { case 0: return T.Line; case 1: return T.Press; case 2: return T.Width; case 3: return T.Direct; case 4: return T.Tempo; case 5: return T.Bodies; case 6: return T.bTrap; default: return T.bCounterPress; }
	}
	void DialSet(FPFTactics& T, int32 D, int32 V)
	{
		const uint8 U = uint8(FMath::Clamp(V, 0, DialMax(D)));
		switch (D) { case 0: T.Line = U; break; case 1: T.Press = U; break; case 2: T.Width = U; break; case 3: T.Direct = U; break; case 4: T.Tempo = U; break; case 5: T.Bodies = U; break; case 6: T.bTrap = U != 0; break; default: T.bCounterPress = U != 0; }
	}
	const TCHAR* DialWord(int32 D, int32 V)
	{
		static const TCHAR* W[NumDials][5] = {
			{ TEXT("VERY DEEP"), TEXT("DEEP"), TEXT("NORMAL"), TEXT("HIGH"), TEXT("VERY HIGH") },
			{ TEXT("STAND OFF"), TEXT("OWN HALF"), TEXT("NORMAL"), TEXT("HIGH UP"), TEXT("EVERYWHERE") },
			{ TEXT("VERY NARROW"), TEXT("NARROW"), TEXT("NORMAL"), TEXT("WIDE"), TEXT("TOUCHLINES") },
			{ TEXT("SHORT"), TEXT("MOSTLY SHORT"), TEXT("MIXED"), TEXT("FORWARD EARLY"), TEXT("LONG") },
			{ TEXT("PATIENT"), TEXT("CALM"), TEXT("NORMAL"), TEXT("QUICK"), TEXT("ONE TOUCH") },
			{ TEXT("VERY FEW"), TEXT("FEW"), TEXT("NORMAL"), TEXT("MANY"), TEXT("EVERYBODY") },
			{ TEXT("OFF"), TEXT("ON"), TEXT(""), TEXT(""), TEXT("") },
			{ TEXT("DROP BACK"), TEXT("STRAIGHT AWAY"), TEXT(""), TEXT(""), TEXT("") } };
		return W[FMath::Clamp(D, 0, NumDials - 1)][FMath::Clamp(V, 0, 4)];
	}
	const TCHAR* DialHelp(int32 D)
	{
		static const TCHAR* H[NumDials] = {
			TEXT("How far up your defenders stand. High squeezes the pitch and leaves grass behind them."),
			TEXT("Where your men start to close the ball. High up wins it near their goal and tires you."),
			TEXT("How far apart your men play with the ball."),
			TEXT("Keep it on the grass, or look for the front men first."),
			TEXT("How long a man keeps the ball before he moves it on."),
			TEXT("How many leave their place to attack. Those who go can be caught up the pitch."),
			TEXT("The back line steps up together as the pass is played. One slow man and they are through."),
			TEXT("What the nearest men do in the first four seconds after you lose the ball.") };
		return H[FMath::Clamp(D, 0, NumDials - 1)];
	}

	// -------------------------------------------------------------------------------------------- the ready-made styles
	static FPFTactics Tac(uint8 Line, uint8 Press, uint8 Width, uint8 Direct, uint8 Tempo, uint8 Bodies, bool bTrap = false, bool bBack = false)
	{
		FPFTactics T; T.Line = Line; T.Press = Press; T.Width = Width; T.Direct = Direct; T.Tempo = Tempo; T.Bodies = Bodies; T.bTrap = bTrap; T.bCounterPress = bBack; return T;
	}
	const TArray<FStyle>& Styles()
	{
		static TArray<FStyle> S;
		if (!S.Num())
		{
			S.Add({ TEXT("BALANCED"), TEXT("A bit of everything."), Tac(2, 2, 2, 2, 2, 2) });
			S.Add({ TEXT("TOTAL FOOTBALL"), TEXT("Dutch, 1974: high line, all press, all attack."), Tac(4, 4, 3, 1, 3, 4, true, true) });
			S.Add({ TEXT("THE BOLT"), TEXT("Italian, 1960s: shut the door, then one long ball."), Tac(0, 1, 1, 3, 2, 0) });
			S.Add({ TEXT("CARNIVAL"), TEXT("Brazilian, 1970 and 1982: short, quick, full-backs away."), Tac(3, 2, 2, 0, 3, 4) });
			S.Add({ TEXT("THE MACHINE"), TEXT("German, 1990: wing-backs, crosses, never stop."), Tac(2, 3, 4, 3, 3, 3) });
			S.Add({ TEXT("OVER THE TOP"), TEXT("Norwegian, 1990s: long to the front, win the second ball."), Tac(1, 2, 2, 4, 4, 1) });
			S.Add({ TEXT("THE SPRING"), TEXT("Deep and close together, then away at pace."), Tac(1, 1, 2, 3, 4, 2) });
			S.Add({ TEXT("KEEP BALL"), TEXT("Spanish: short and patient, win it straight back."), Tac(3, 3, 3, 0, 1, 2, false, true) });
			S.Add({ TEXT("DOWN THE WINGS"), TEXT("Old English: out wide, cross, big man."), Tac(2, 2, 4, 1, 3, 3) });
			S.Add({ TEXT("MAN IN THE HOLE"), TEXT("Argentine, 1986: a block behind one man with the ball."), Tac(1, 2, 1, 2, 2, 1) });
			S.Add({ TEXT("SIEGE"), TEXT("Every man forward. For the last ten minutes."), Tac(4, 4, 3, 3, 4, 4, false, true) });
			for (int32 i = 0; i < S.Num(); ++i) S[i].T.Style = uint8(i);
		}
		return S;
	}
	int32 StyleOf(const FPFTactics& T)
	{
		const TArray<FStyle>& S = Styles();
		for (int32 i = 0; i < S.Num(); ++i) { bool b = true; for (int32 d = 0; d < NumDials; ++d) b &= DialGet(S[i].T, d) == DialGet(T, d); if (b) return i; }
		return INDEX_NONE;
	}

	// -------------------------------------------------------------------------------------------- formations
	const TArray<FForm>& Forms()
	{
		using R = EPFRole;
		static TArray<FForm> F;
		if (!F.Num())
		{
			const FVector2D B4[4] = { {0.18, -0.85}, {0.15, -0.3}, {0.15, 0.3}, {0.18, 0.85} };
			auto Add = [](const TCHAR* Name, std::initializer_list<FVector2D> Sl, int32 Nd, int32 Nm)
			{
				FForm X; X.Name = Name; X.Slots.Add(FVector2D(0, 0)); X.Roles.Add(EPFRole::GK);
				for (const FVector2D& V : Sl) { const int32 k = X.Roles.Num() - 1; X.Slots.Add(V); X.Roles.Add(k < Nd ? EPFRole::DEF : k < Nd + Nm ? EPFRole::MID : EPFRole::FWD); }
				F.Add(X);
			};
			Add(TEXT("4-4-2"), { B4[0], B4[1], B4[2], B4[3], {0.44, -0.85}, {0.40, -0.3}, {0.40, 0.3}, {0.44, 0.85}, {0.72, -0.25}, {0.72, 0.25} }, 4, 4);
			Add(TEXT("4-3-3"), { B4[0], B4[1], B4[2], B4[3], {0.42, -0.5}, {0.38, 0}, {0.42, 0.5}, {0.68, -0.8}, {0.74, 0}, {0.68, 0.8} }, 4, 3);
			Add(TEXT("5-3-2"), { {0.22, -0.95}, {0.14, -0.45}, {0.12, 0}, {0.14, 0.45}, {0.22, 0.95}, {0.42, -0.5}, {0.40, 0}, {0.42, 0.5}, {0.72, -0.25}, {0.72, 0.25} }, 5, 3);
			Add(TEXT("3-5-2"), { {0.14, -0.5}, {0.12, 0}, {0.14, 0.5}, {0.40, -0.92}, {0.43, -0.42}, {0.36, 0}, {0.43, 0.42}, {0.40, 0.92}, {0.72, -0.25}, {0.72, 0.25} }, 3, 5);
			Add(TEXT("4-5-1"), { B4[0], B4[1], B4[2], B4[3], {0.46, -0.88}, {0.42, -0.42}, {0.35, 0}, {0.42, 0.42}, {0.46, 0.88}, {0.74, 0} }, 4, 5);
			Add(TEXT("4-2-3-1"), { B4[0], B4[1], B4[2], B4[3], {0.36, -0.28}, {0.36, 0.28}, {0.56, -0.8}, {0.58, 0}, {0.56, 0.8}, {0.74, 0} }, 4, 5);
			Add(TEXT("4-3-1-2"), { B4[0], B4[1], B4[2], B4[3], {0.42, -0.5}, {0.35, 0}, {0.42, 0.5}, {0.58, 0}, {0.72, -0.25}, {0.72, 0.25} }, 4, 4);
			Add(TEXT("3-4-3"), { {0.14, -0.5}, {0.12, 0}, {0.14, 0.5}, {0.40, -0.92}, {0.40, -0.3}, {0.40, 0.3}, {0.40, 0.92}, {0.68, -0.8}, {0.74, 0}, {0.68, 0.8} }, 3, 4);
			Add(TEXT("5-4-1"), { {0.22, -0.95}, {0.14, -0.45}, {0.12, 0}, {0.14, 0.45}, {0.22, 0.95}, {0.44, -0.8}, {0.40, -0.3}, {0.40, 0.3}, {0.44, 0.8}, {0.74, 0} }, 5, 4);
		}
		return F;
	}
	const FForm* FindForm(const FString& Name) { for (const FForm& F : Forms()) if (Name == F.Name) return &F; return nullptr; }
	FString NextForm(const FString& Name, int32 D)
	{
		const TArray<FForm>& F = Forms(); int32 k = 0; for (int32 i = 0; i < F.Num(); ++i) if (Name == F[i].Name) k = i;
		return F[((k + D) % F.Num() + F.Num()) % F.Num()].Name;
	}

	// -------------------------------------------------------------------------------------------- places and orders
	EPlace PlaceOf(EPFRole Role, FVector2D Slot)
	{
		const float Ay = FMath::Abs((float)Slot.Y), X = Slot.X;
		switch (Role)
		{
		case EPFRole::DEF: return Ay >= 0.6f ? PL_FB : PL_CB;
		case EPFRole::MID:
			if (Ay >= 0.9f && X < 0.415f) return PL_WB;
			if (Ay >= 0.6f) return PL_WM;
			if (X >= 0.55f) return PL_AM;
			return Ay < 0.15f || X < 0.375f ? PL_DM : PL_CM;
		case EPFRole::FWD: return Ay >= 0.6f ? PL_WF : PL_ST;
		default: return PL_GK;
		}
	}
	const TCHAR* PlaceName(EPlace P)
	{
		static const TCHAR* N[] = { TEXT("GOALKEEPER"), TEXT("CENTRE-BACK"), TEXT("FULL-BACK"), TEXT("WING-BACK"), TEXT("HOLDING MIDFIELDER"), TEXT("MIDFIELDER"), TEXT("WIDE MIDFIELDER"), TEXT("MAN IN THE HOLE"), TEXT("WINGER"), TEXT("STRIKER") };
		return N[FMath::Clamp(int32(P), 0, 9)];
	}
	// {words for 0, 1, 2, 3}; an empty word is not offered there. 1 is always "as the team plays"
	static const TCHAR* const AttW[10][4] = {
		{ TEXT("ROLL IT SHORT"), TEXT("AS HE SEES IT"), TEXT("KICK IT LONG"), TEXT("") },
		{ TEXT("NEVER LEAVE THE BACK"), TEXT("AS THE TEAM PLAYS"), TEXT("BRING IT OUT"), TEXT("UP FOR EVERY CORNER") },
		{ TEXT("STAY HOME"), TEXT("AS THE TEAM PLAYS"), TEXT("GO EVERY TIME"), TEXT("") },
		{ TEXT("STAY HOME"), TEXT("AS THE TEAM PLAYS"), TEXT("GO EVERY TIME"), TEXT("") },
		{ TEXT("SIT IN FRONT OF THE BACKS"), TEXT("AS THE TEAM PLAYS"), TEXT("JOIN IN"), TEXT("") },
		{ TEXT("STAY BEHIND THE BALL"), TEXT("AS THE TEAM PLAYS"), TEXT("GET IN THE BOX"), TEXT("") },
		{ TEXT("HOLD YOUR SIDE"), TEXT("AS THE TEAM PLAYS"), TEXT("CUT INSIDE"), TEXT("CHALK ON YOUR BOOTS") },
		{ TEXT("COME AND GET IT"), TEXT("AS THE TEAM PLAYS"), TEXT("GET IN THE BOX"), TEXT("") },
		{ TEXT("HOLD YOUR SIDE"), TEXT("AS THE TEAM PLAYS"), TEXT("CUT INSIDE"), TEXT("CHALK ON YOUR BOOTS") },
		{ TEXT("COME SHORT"), TEXT("AS THE TEAM PLAYS"), TEXT("GET IN BEHIND"), TEXT("HOLD IT UP") } };
	static const TCHAR* const DefW[10][4] = {
		{ TEXT("STAY ON YOUR LINE"), TEXT("AS HE SEES IT"), TEXT("SWEEP UP BEHIND"), TEXT("") },
		{ TEXT(""), TEXT("AS THE TEAM PLAYS"), TEXT("MARK HIM TIGHT"), TEXT("SPARE MAN BEHIND") },
		{ TEXT(""), TEXT("AS THE TEAM PLAYS"), TEXT("MARK HIM TIGHT"), TEXT("") },
		{ TEXT("STAY UP"), TEXT("AS THE TEAM PLAYS"), TEXT("BACK FIVE"), TEXT("") },
		{ TEXT(""), TEXT("AS THE TEAM PLAYS"), TEXT("HUNT THE BALL"), TEXT("DROP IN THE BACK LINE") },
		{ TEXT(""), TEXT("AS THE TEAM PLAYS"), TEXT("HUNT THE BALL"), TEXT("") },
		{ TEXT("STAY UP"), TEXT("AS THE TEAM PLAYS"), TEXT("TRACK HIM BACK"), TEXT("") },
		{ TEXT("STAY UP"), TEXT("AS THE TEAM PLAYS"), TEXT("HUNT THE BALL"), TEXT("") },
		{ TEXT("STAY UP"), TEXT("AS THE TEAM PLAYS"), TEXT("TRACK HIM BACK"), TEXT("") },
		{ TEXT("STAY UP"), TEXT("AS THE TEAM PLAYS"), TEXT("CHASE THE BACKS"), TEXT("") } };
	const TCHAR* AttWord(EPlace P, int32 V) { return AttW[FMath::Clamp(int32(P), 0, 9)][FMath::Clamp(V, 0, 3)]; }
	const TCHAR* DefWord(EPlace P, int32 V) { return DefW[FMath::Clamp(int32(P), 0, 9)][FMath::Clamp(V, 0, 3)]; }
	uint8 NextOrder(EPlace P, bool bAtt, uint8 V, int32 D)
	{
		int32 k = V; for (int32 i = 0; i < 4; ++i) { k = (k + (D < 0 ? 3 : 1)) % 4; if (*(bAtt ? AttWord(P, k) : DefWord(P, k))) return uint8(k); }
		return 1;
	}
	FPFOrders Legal(EPlace P, FPFOrders O)
	{
		O.Att = FMath::Min<uint8>(O.Att, 3); O.Def = FMath::Min<uint8>(O.Def, 3);
		if (!*AttWord(P, O.Att)) O.Att = 1; if (!*DefWord(P, O.Def)) O.Def = 1; return O;
	}

	// -------------------------------------------------------------------------------------------- the sides of 1998
	struct FNat { const TCHAR* Id; uint8 Style; uint8 Line, Press, Width, Direct, Tempo, Bodies, Trap, Back; const TCHAR* Orders; const TCHAR* Note; };
	// Orders: "place attack defence" for every man of that place: g c f w d m s h e t = GK CB FB WB DM CM WM AM WF ST
	static const FNat Nat[] = {
		{ TEXT("brazil"), 3, 3, 2, 2, 0, 3, 4, 0, 0, TEXT("f21 s21"), TEXT("Full-backs who play as wingers, two sitters to cover them.") },
		{ TEXT("scotland"), 5, 1, 3, 2, 3, 3, 1, 0, 0, TEXT("f21 t31"), TEXT("Hard work, wing-backs and an early ball.") },
		{ TEXT("morocco"), 6, 2, 2, 3, 1, 4, 2, 0, 0, TEXT("s21 t21"), TEXT("Quick feet out wide and runs in behind.") },
		{ TEXT("norway"), 5, 1, 1, 1, 4, 3, 1, 0, 0, TEXT("d01 e31 t31"), TEXT("A deep zone, then long to the big man.") },
		{ TEXT("italy"), 2, 0, 1, 1, 3, 2, 0, 0, 0, TEXT("c12 f11 t21"), TEXT("Nothing given away. One chance is enough.") },
		{ TEXT("chile"), 6, 1, 2, 2, 3, 3, 1, 0, 0, TEXT("t21 c12"), TEXT("Get it to the two up front.") },
		{ TEXT("cameroon"), 6, 2, 3, 2, 3, 3, 3, 0, 0, TEXT("t21 m12"), TEXT("Power, pace and a hard challenge.") },
		{ TEXT("austria"), 6, 1, 1, 2, 2, 2, 1, 0, 0, TEXT("c13"), TEXT("Sit in, stay patient, strike late.") },
		{ TEXT("france"), 7, 3, 3, 2, 1, 2, 2, 0, 1, TEXT("f21 d01 e21"), TEXT("The best back four there is, and full-backs who go.") },
		{ TEXT("south-africa"), 0, 2, 2, 3, 2, 2, 2, 0, 0, TEXT("t21"), TEXT("Width and a willing runner.") },
		{ TEXT("saudi-arabia"), 6, 1, 1, 2, 1, 2, 1, 0, 0, TEXT("t21"), TEXT("Short passes out of a deep block.") },
		{ TEXT("denmark"), 8, 2, 2, 4, 2, 4, 3, 0, 0, TEXT("s31 f21"), TEXT("Two brothers of the ball and wingers on the chalk.") },
		{ TEXT("spain"), 7, 3, 3, 3, 0, 2, 3, 0, 1, TEXT("e31 f21"), TEXT("The ball is theirs. So is most of the pitch.") },
		{ TEXT("nigeria"), 3, 3, 3, 3, 2, 4, 4, 0, 0, TEXT("s21 f21 t21"), TEXT("Everybody goes, and worry about it later.") },
		{ TEXT("paraguay"), 2, 0, 1, 1, 3, 1, 0, 0, 0, TEXT("c12 f01 t31"), TEXT("The hardest side in the world to get through.") },
		{ TEXT("bulgaria"), 6, 1, 1, 3, 3, 2, 1, 0, 0, TEXT("e21"), TEXT("Sit in, win it, and give it to the playmaker on the left.") },
		{ TEXT("netherlands"), 1, 4, 4, 4, 1, 3, 4, 1, 1, TEXT("f21 s31 c21"), TEXT("High line, whole pitch, everybody plays.") },
		{ TEXT("belgium"), 6, 3, 2, 2, 2, 2, 1, 1, 0, TEXT("m21"), TEXT("A flat line, a raised arm, and away.") },
		{ TEXT("south-korea"), 4, 2, 4, 3, 2, 4, 3, 0, 1, TEXT("m12 t12 f21"), TEXT("They never stop running.") },
		{ TEXT("mexico"), 7, 3, 2, 3, 1, 1, 3, 0, 0, TEXT("f21 s21"), TEXT("Patient for an hour, all out for the rest.") },
		{ TEXT("germany"), 4, 2, 3, 4, 3, 3, 3, 0, 0, TEXT("c13 f21 t31"), TEXT("A libero, two wing-backs and a head in the box.") },
		{ TEXT("usa"), 5, 2, 4, 2, 3, 3, 2, 0, 1, TEXT("t12 m12"), TEXT("Legs, lungs and a straight line to goal.") },
		{ TEXT("yugoslavia"), 7, 2, 1, 2, 1, 1, 2, 0, 0, TEXT("m01 t11"), TEXT("Slow, clever, and a free kick at the end of it.") },
		{ TEXT("iran"), 6, 1, 2, 2, 3, 4, 1, 0, 0, TEXT("t21 c13"), TEXT("Defend together, break with three.") },
		{ TEXT("romania"), 9, 2, 1, 2, 1, 1, 2, 0, 0, TEXT("m01 t21 c21"), TEXT("Everything goes through the number ten.") },
		{ TEXT("colombia"), 7, 2, 1, 1, 0, 0, 2, 1, 0, TEXT("f21"), TEXT("Short, short, short, and then one through the middle.") },
		{ TEXT("england"), 8, 2, 3, 3, 3, 3, 2, 0, 0, TEXT("f21 t21 c12"), TEXT("Wing-backs, crosses, and a boy with pace.") },
		{ TEXT("tunisia"), 2, 1, 1, 2, 2, 1, 0, 0, 0, TEXT("c12"), TEXT("Nine behind the ball.") },
		{ TEXT("argentina"), 9, 2, 3, 2, 1, 2, 3, 0, 1, TEXT("m12 t21 s21"), TEXT("Win it hard, then keep it on the floor.") },
		{ TEXT("jamaica"), 6, 1, 1, 2, 3, 4, 1, 0, 0, TEXT("t21"), TEXT("Sprinters. Give them grass.") },
		{ TEXT("japan"), 7, 3, 4, 2, 0, 3, 1, 1, 1, TEXT("m12 f21"), TEXT("Press, pass, press.") },
		{ TEXT("croatia"), 9, 1, 2, 3, 2, 3, 2, 0, 0, TEXT("f21 m01 t21 c13"), TEXT("Three artists, one finisher, wing-backs to feed them.") } };
	static const FNat* Find(const FString& Id) { for (const FNat& N : Nat) if (Id == N.Id) return &N; return nullptr; }
	int32 NumNations() { return UE_ARRAY_COUNT(Nat); }
	const TCHAR* ShapeOf(const FString& Id)
	{
		// half of them played three at the back that summer, and so do they here
		struct FSh { const TCHAR* Id; const TCHAR* F; };
		static const FSh S[] = { { TEXT("scotland"), TEXT("3-5-2") }, { TEXT("norway"), TEXT("4-5-1") }, { TEXT("chile"), TEXT("3-5-2") }, { TEXT("cameroon"), TEXT("5-3-2") }, { TEXT("austria"), TEXT("3-5-2") },
			{ TEXT("france"), TEXT("4-3-1-2") }, { TEXT("saudi-arabia"), TEXT("4-5-1") }, { TEXT("denmark"), TEXT("4-2-3-1") }, { TEXT("paraguay"), TEXT("5-3-2") }, { TEXT("bulgaria"), TEXT("4-3-3") },
			{ TEXT("netherlands"), TEXT("4-2-3-1") }, { TEXT("south-korea"), TEXT("3-5-2") }, { TEXT("mexico"), TEXT("3-5-2") }, { TEXT("germany"), TEXT("3-5-2") }, { TEXT("usa"), TEXT("3-5-2") }, { TEXT("yugoslavia"), TEXT("3-5-2") },
			{ TEXT("iran"), TEXT("5-3-2") }, { TEXT("romania"), TEXT("4-3-1-2") }, { TEXT("england"), TEXT("3-5-2") }, { TEXT("tunisia"), TEXT("5-4-1") }, { TEXT("argentina"), TEXT("4-3-1-2") }, { TEXT("jamaica"), TEXT("3-5-2") },
			{ TEXT("japan"), TEXT("3-5-2") }, { TEXT("croatia"), TEXT("3-5-2") }, { TEXT("brazil"), TEXT("4-4-2") }, { TEXT("italy"), TEXT("4-4-2") }, { TEXT("spain"), TEXT("4-4-2") }, { TEXT("nigeria"), TEXT("4-4-2") },
			{ TEXT("morocco"), TEXT("4-4-2") }, { TEXT("south-africa"), TEXT("4-4-2") }, { TEXT("belgium"), TEXT("4-4-2") }, { TEXT("colombia"), TEXT("4-4-2") } };
		for (const FSh& X : S) if (Id == X.Id) return X.F;
		return nullptr;
	}
	FString NationNote(const FString& Id) { const FNat* N = Find(Id); return N ? FString(N->Note) : FString(); }
	void OfNation(const FString& Id, FPFTeamSetup& T)
	{
		const FNat* N = Find(Id); if (!N) return;
		T.Tac = Tac(N->Line, N->Press, N->Width, N->Direct, N->Tempo, N->Bodies, N->Trap != 0, N->Back != 0); T.Tac.Style = N->Style;
		static const TCHAR* Key = TEXT("gcfwdmshet");
		TArray<FString> L; FString(N->Orders).ParseIntoArray(L, TEXT(" "));
		for (FPFPlayerSetup& P : T.XI)
		{
			const EPlace Pl = PlaceOf(P.Role, P.Slot); P.Orders = FPFOrders();
			for (const FString& X : L) if (X.Len() == 3)
			{
				const TCHAR* At = FCString::Strchr(Key, X[0]); int32 k = At ? int32(At - Key) : -1;
				if (k == PL_FB && Pl == PL_WB) k = PL_WB;   // a full-back's order is the wing-back's too
				if (k == int32(Pl)) P.Orders = Legal(Pl, FPFOrders{ uint8(X[1] - '0'), uint8(X[2] - '0') });
			}
		}
		// one sweeper is enough
		int32 Sw = -1; for (int32 i = 0; i < T.XI.Num(); ++i) if (T.XI[i].Role == EPFRole::DEF && T.XI[i].Orders.Def == 3 && (Sw < 0 || FMath::Abs(T.XI[i].Slot.Y) < FMath::Abs(T.XI[Sw].Slot.Y))) Sw = i;
		for (int32 i = 0; i < T.XI.Num(); ++i) if (i != Sw && T.XI[i].Role == EPFRole::DEF && T.XI[i].Orders.Def == 3) T.XI[i].Orders.Def = 1;
	}

	// -------------------------------------------------------------------------------------------- the save text
	// v1: eight dials then eleven "attack defence" pairs, all single digits: "1;22222200;11111111111111111111 11". Anything
	// that does not read cleanly leaves the defaults (an album saved before v0.19.2 has no line at all).
	FString ToText(const FPFTactics& T, const FPFOrders O[11])
	{
		FString S = TEXT("1;"); for (int32 d = 0; d < NumDials; ++d) S.AppendInt(DialGet(T, d));
		S += TEXT(";"); for (int32 i = 0; i < 11; ++i) { S.AppendInt(FMath::Min<int32>(O[i].Att, 3)); S.AppendInt(FMath::Min<int32>(O[i].Def, 3)); }
		return S;
	}
	bool FromText(const FString& S, FPFTactics& T, FPFOrders O[11])
	{
		TArray<FString> P; S.TrimStartAndEnd().ParseIntoArray(P, TEXT(";"));
		if (P.Num() < 2 || P[0] != TEXT("1") || P[1].Len() < NumDials) return false;
		for (TCHAR C : P[1]) if (C < '0' || C > '4') return false;
		FPFTactics N; for (int32 d = 0; d < NumDials; ++d) DialSet(N, d, P[1][d] - '0');
		T = N; const int32 St = StyleOf(N); T.Style = St < 0 ? 255 : uint8(St);
		if (P.Num() > 2 && P[2].Len() >= 22) { bool bOk = true; for (int32 i = 0; i < 22; ++i) bOk &= P[2][i] >= '0' && P[2][i] <= '3'; if (bOk) for (int32 i = 0; i < 11; ++i) O[i] = FPFOrders{ uint8(P[2][i * 2] - '0'), uint8(P[2][i * 2 + 1] - '0') }; }
		return true;
	}

	// -------------------------------------------------------------------------------------------- the self test (-pftacticstest)
	void SelfTest()
	{
		int32 Bad = 0; auto Check = [&Bad](bool b, const FString& What) { if (!b) { ++Bad; UE_LOG(LogPF, Warning, TEXT("PFTACTICS FAIL %s"), *What); } };
		for (const FForm& F : Forms())
		{
			int32 Nd = 0, Nm = 0, Nf = 0, Mirror = 0; FString Pl;
			Check(F.Slots.Num() == 11 && F.Roles.Num() == 11, FString(F.Name) + TEXT(" has eleven places"));
			for (int32 i = 1; i < 11; ++i) { Nd += F.Roles[i] == EPFRole::DEF; Nm += F.Roles[i] == EPFRole::MID; Nf += F.Roles[i] == EPFRole::FWD; for (int32 k = 1; k < 11; ++k) if (F.Roles[k] == F.Roles[i] && FMath::IsNearlyEqual((float)F.Slots[k].Y, -(float)F.Slots[i].Y, 0.001f) && FMath::IsNearlyEqual((float)F.Slots[k].X, (float)F.Slots[i].X, 0.001f)) { Mirror++; break; } Pl += FString(PlaceName(PlaceOf(F.Roles[i], F.Slots[i]))).Left(6) + TEXT(" "); }
			int32 A = 0, B = 0, C = 0; { TArray<FString> N; FString(F.Name).ParseIntoArray(N, TEXT("-")); A = FCString::Atoi(*N[0]); C = FCString::Atoi(*N.Last()); for (int32 k = 1; k < N.Num() - 1; ++k) B += FCString::Atoi(*N[k]); }
			Check(Nd == A && Nm == B && Nf == C, FString::Printf(TEXT("%s: %d-%d-%d men"), F.Name, Nd, Nm, Nf));
			Check(Mirror == 10, FString(F.Name) + TEXT(" is the same on both sides"));
			UE_LOG(LogPF, Display, TEXT("PFTACTICS %s: %s"), F.Name, *Pl);
		}
		for (int32 p = 0; p < 10; ++p)
		{
			Check(*AttWord(EPlace(p), 1) && *DefWord(EPlace(p), 1), TEXT("order 1 exists everywhere"));
			for (int32 b = 0; b < 2; ++b) { TSet<int32> Seen; uint8 V = 1; for (int32 i = 0; i < 8; ++i) { V = NextOrder(EPlace(p), b != 0, V, 1); Seen.Add(V); Check(*(b ? AttWord(EPlace(p), V) : DefWord(EPlace(p), V)) != 0, TEXT("an empty order offered")); } Check(Seen.Contains(1), TEXT("the orders come round")); }
		}
		for (const FPFClub& C : PFWorld::Nations())
		{
			FPFTeamSetup T = PFWorld::NationTeam(C); Check(Find(C.Id) != nullptr, C.Id + TEXT(" has a way of playing"));
			Check(T.XI.Num() == 11, C.Id + TEXT(" has eleven men")); int32 Told = 0; for (const FPFPlayerSetup& P : T.XI) Told += !(P.Orders == FPFOrders());
			Check(FindForm(C.Formation) != nullptr, C.Id + TEXT(" formation ") + C.Formation); (void)Told;
		}
		{
			FPFTactics A = Styles()[1].T, B; FPFOrders Oa[11], Ob[11]; for (int32 i = 0; i < 11; ++i) Oa[i] = FPFOrders{ uint8(i % 4), uint8((i * 3) % 4) };
			const FString S = ToText(A, Oa); Check(FromText(S, B, Ob), TEXT("the save text reads back")); bool bSame = B.Style == 1; for (int32 d = 0; d < NumDials; ++d) bSame &= DialGet(A, d) == DialGet(B, d); for (int32 i = 0; i < 11; ++i) bSame &= Oa[i] == Ob[i]; Check(bSame, TEXT("the save text is the same: ") + S);
			for (const TCHAR* X : { TEXT(""), TEXT("1"), TEXT("1;"), TEXT("2;22222200;1111111111111111111111"), TEXT("1;99999999;11"), TEXT("1;2222"), TEXT("junk;;;"), TEXT("1;2222220x") }) { FPFTactics T; FPFOrders O[11]; Check(!FromText(X, T, O) && T.Line == 2 && O[4] == FPFOrders(), FString(TEXT("a broken line changes nothing: ")) + X); }
		}
		for (const FNat& N : Nat) { const TCHAR* Sh = ShapeOf(N.Id); Check(Sh && FindForm(Sh), FString(N.Id) + TEXT(" has a shape that exists")); }
		UE_LOG(LogPF, Display, TEXT("PFTACTICS self test: %d failed (%d formations, %d styles, %d nations)"), Bad, Forms().Num(), Styles().Num(), NumNations());
	}
}
