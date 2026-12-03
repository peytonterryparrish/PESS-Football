#include "PFSprites.h"
#include "PFWorld.h"
#include "PFCore.h"
#include "Engine/Texture2D.h"

const TCHAR* FPFSpriteSet::DirName(EPFDir D)
{
	// slot k is k*15 degrees clockwise from south; the 45-degree slots keep PixelLab's 8 names, the 30-degree ones are aNNN
	static const TCHAR* N[24] = { TEXT("south"), TEXT("a015"), TEXT("a030"), TEXT("south-east"), TEXT("a060"), TEXT("a075"), TEXT("east"), TEXT("a105"),
		TEXT("a120"), TEXT("north-east"), TEXT("a150"), TEXT("a165"), TEXT("north"), TEXT("a195"), TEXT("a210"), TEXT("north-west"), TEXT("a240"),
		TEXT("a255"), TEXT("west"), TEXT("a285"), TEXT("a300"), TEXT("south-west"), TEXT("a330"), TEXT("a345") };
	return N[((int32(D) % 24) + 24) % 24];
}

int32 FPFSpriteSet::SlotOf(const FString& Name)
{
	for (int32 k = 0; k < 24; ++k) if (Name == DirName(EPFDir(k))) return k;
	return -1;
}

bool FPFSpriteSet::Load(const FString& InId)
{
	Id = InId;
	TSharedPtr<FJsonObject> J = PF::LoadJson(FString::Printf(TEXT("GameData/Sprites/%s.json"), *Id));
	if (!J.IsValid()) return false;
	Kind = J->GetStringField(TEXT("kind"));
	Cell = J->GetIntegerField(TEXT("cell"));
	bKitKeyed = J->GetBoolField(TEXT("kit_keyed"));
	const TArray<TSharedPtr<FJsonValue>>& Pv = J->GetArrayField(TEXT("pivot"));
	Pivot = FVector2D(Pv[0]->AsNumber(), Pv[1]->AsNumber());
	const TArray<TSharedPtr<FJsonValue>>& Sz = J->GetArrayField(TEXT("size"));
	AtlasPx = FVector2D(Sz[0]->AsNumber(), Sz[1]->AsNumber());
	// kit-keyed atlases must keep raw 8-bit codes, so they load as linear textures; the material decodes sRGB itself
	TArray<uint8> Px; int32 PxW = 0, PxH = 0;
	if (!PF::LoadPngRaw(J->GetStringField(TEXT("atlas")), Px, PxW, PxH)) return false;
	if (InId.StartsWith(TEXT("W98/"))) { FString Nt, Kd; if (InId.Mid(4).Split(TEXT("_"), &Nt, &Kd, ESearchCase::IgnoreCase, ESearchDir::FromEnd)) PFWorld::RecolourFigure(Px, PxW, PxH, Nt, Kd); }   // v0.13: an edited kit
	double Tx = 1.; if (J->TryGetNumberField(TEXT("texels"), Tx)) Texels = FMath::Max(0.25f, float(Tx));
	J->TryGetBoolField(TEXT("static"), bStatic);
	Atlas = PF::MakeTexture(Px, PxW, PxH, !bKitKeyed, Texels > 1.01f, Texels > 1.01f);
	if (!Atlas) return false;
	const TSharedPtr<FJsonObject>& F = J->GetObjectField(TEXT("frames"));
	for (const auto& KV : F->Values)
	{
		const FString Key = *KV.Key;
		const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
		FPFFrame Fr;
		const double X = A[0]->AsNumber() * Cell, Y = A[1]->AsNumber() * Cell;
		Fr.UV0 = FVector2D(X / AtlasPx.X, Y / AtlasPx.Y);
		Fr.UV1 = FVector2D((X + Cell) / AtlasPx.X, (Y + Cell) / AtlasPx.Y);
		Fr.bFlip = A.Num() > 2 && A[2]->AsNumber() > 0.5;
		Fr.bValid = true;
		// v0.10.3 (play test S08: "the referee floats 15-20 px above his shadow"): a locomotion frame's lowest opaque row is
		// put on the pivot. Walks, jogs and stands fully (officials' runs too); a player's run, sprint or dribble keeps up to
		// 2 px of its bounce.
		{
			FString D0, Ps;
			Key.Split(TEXT("/"), &D0, &Ps);
			const bool bOfficial = Kind == TEXT("official") || Kind == TEXT("coach");
			const bool bWalk = Ps.StartsWith(TEXT("walk")) || Ps.StartsWith(TEXT("idle")) || Ps.StartsWith(TEXT("jog"));
			const bool bRun = Ps.StartsWith(TEXT("run")) || Ps.StartsWith(TEXT("sprint")) || Ps.StartsWith(TEXT("dribble")) || Ps.StartsWith(TEXT("jockey"));
			if (bWalk || bRun)
			{
				const int32 X0 = int32(X), Y0 = int32(Y);
				int32 Bottom = -1;
				for (int32 yy = Cell - 1; yy >= 0 && Bottom < 0; --yy)
				{
					const int32 Row = Y0 + yy;
					if (Row < 0 || Row >= PxH) continue;
					for (int32 xx = 0; xx < Cell; ++xx)
					{
						const int32 Col = X0 + xx;
						if (Col >= 0 && Col < PxW && Px[(int64(Row) * PxW + Col) * 4 + 3] > 96) { Bottom = yy; break; }
					}
				}
				if (Bottom >= 0 && !bStatic)
				{
					const int32 Up = int32(Pivot.Y) - Bottom;   // > 0: the feet are above the pivot
					const int32 Keep = (bRun && !bOfficial) ? 2 : 0;
					Fr.Lift = int8(FMath::Clamp(Up - Keep, 0, 24));
				}
			}
		}
		Frames.Add(FName(*Key), Fr);
		FString Dir, Pose;
		if (Key.Split(TEXT("/"), &Dir, &Pose)) Poses.Add(FName(*Pose));
	}
	if (Kind == TEXT("official")) { Raw = MoveTemp(Px); RawW = PxW; RawH = PxH; }
	// v0.8: hand anchors (Tools/pipeline/hand_anchors.py), so a held ball is drawn in the gloves
	// v0.9.4: officials and managers never hold the ball and have no anchors: only look when the file is there (no log warning)
	const FString HandsRel = FString::Printf(TEXT("GameData/Sprites/%s_hands.json"), *Id);
	if (TSharedPtr<FJsonObject> HJ = FPaths::FileExists(PF::DataPath(HandsRel)) ? PF::LoadJson(HandsRel) : nullptr)
		for (const auto& KV : HJ->Values)
		{
			const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
			if (A.Num() >= 2) Hands.Add(FName(*KV.Key), FVector2D(A[0]->AsNumber(), A[1]->AsNumber()));
		}
	// v0.9.9: approved animations
	if (J->HasField(TEXT("anims")))
		for (const auto& KV : J->GetObjectField(TEXT("anims"))->Values)
		{
			const TSharedPtr<FJsonObject>& O = KV.Value->AsObject();
			FPFAnim A; A.N = O->GetIntegerField(TEXT("n")); A.Dt = O->GetNumberField(TEXT("dt")); A.bLoop = O->GetBoolField(TEXT("loop")); A.Ev = O->GetIntegerField(TEXT("ev"));
			// v0.10.1: per-direction contact frames and the directions the take may be drawn in
			const TSharedPtr<FJsonObject>* ED;
			if (O->TryGetObjectField(TEXT("ev_dir"), ED))
			{
				bLegacy = false;
				for (const auto& E : (*ED)->Values) { const int32 Sl = SlotOf(FString(*E.Key)); if (Sl >= 0) A.EvDir.Add(Sl, int32(E.Value->AsNumber())); }
			}
			const TArray<TSharedPtr<FJsonValue>>* OK;
			if (O->TryGetArrayField(TEXT("dirs_ok"), OK))
				for (const TSharedPtr<FJsonValue>& V : *OK) { const int32 Sl = SlotOf(V->AsString()); if (Sl >= 0) A.OkSlots.Add(Sl); }
			if (A.N > 0) Anims.Add(FName(*KV.Key), A);
		}
	for (const auto& KV : Anims)
	{
		// "header_02" with no plain "header": a take of the action "header"
		FString K = KV.Key.ToString(), Base, Num;
		if (K.Split(TEXT("_"), &Base, &Num, ESearchCase::IgnoreCase, ESearchDir::FromEnd) && Num.Len() == 2 && Num.IsNumeric() && (Id == TEXT("P01") || Id == TEXT("PK1") || !Anims.Contains(FName(*Base))))
			AnimTakes.FindOrAdd(FName(*Base)).Add(KV.Key);
	}
	for (auto& KV : AnimTakes) KV.Value.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	// v0.9.8: resolve every pose's 24 slots to the nearest direction drawn (8- or 12-direction art, or a mix)
	TMap<FName, TArray<int32>> Have;
	TSet<int32> AllSlots;
	for (const auto& KV : Frames)
	{
		FString Dir, Pose;
		if (!KV.Key.ToString().Split(TEXT("/"), &Dir, &Pose)) continue;
		const int32 Sl = SlotOf(Dir);
		if (Sl >= 0) { Have.FindOrAdd(FName(*Pose)).AddUnique(Sl); AllSlots.Add(Sl); }
	}
	DirStep = (AllSlots.Contains(2) || AllSlots.Contains(4) || AllSlots.Contains(8) || AllSlots.Contains(10)) ? 30.f : 45.f;
	// v0.10.1: an approved take's frames resolve only over the directions it may be drawn in (dirs_ok), if any of them is drawn
	for (auto& KV : Have)
	{
		FString PS = KV.Key.ToString(), An, Fn;
		if (!PS.Split(TEXT("_f"), &An, &Fn, ESearchCase::CaseSensitive, ESearchDir::FromEnd) || !Fn.IsNumeric()) continue;
		const FPFAnim* A = Anims.Find(FName(*An));
		if (!A || !A->OkSlots.Num()) continue;
		TArray<int32> Ok = KV.Value.FilterByPredicate([A](int32 Sl) { return A->OkSlots.Contains(Sl); });
		if (Ok.Num()) KV.Value = Ok;
	}
	for (const auto& KV : Have)
	{
		TArray<FName>& R = Resolved.Add(KV.Key); TArray<uint8>& RS = ResolvedSlot.Add(KV.Key);
		R.SetNum(24); RS.SetNum(24);
		for (int32 k = 0; k < 24; ++k)
		{
			int32 Best = KV.Value[0], BestD = 99;
			for (int32 Sl : KV.Value) { const int32 Dd = FMath::Min((Sl - k + 24) % 24, (k - Sl + 24) % 24); if (Dd < BestD || (Dd == BestD && Sl > Best)) { BestD = Dd; Best = Sl; } }
			R[k] = FName(*FString::Printf(TEXT("%s/%s"), DirName(EPFDir(Best)), *KV.Key.ToString())); RS[k] = uint8(Best);
		}
	}
	// v0.10.1: per slot, the contact frame of the direction drawn and how far off it is
	for (auto& KV : Anims)
	{
		FPFAnim& A = KV.Value;
		A.EvAt.Init(A.Ev, 24); A.OffAt.Init(0, 24);
		const TArray<uint8>* RS = ResolvedSlot.Find(AnimFrame(KV.Key, 0));
		if (!RS) continue;
		for (int32 k = 0; k < 24; ++k)
		{
			const int32 Sl = (*RS)[k];
			if (const int32* E = A.EvDir.Find(Sl)) A.EvAt[k] = FMath::Clamp(*E, 0, A.N - 1);
			A.OffAt[k] = 15 * FMath::Min((Sl - k + 24) % 24, (k - Sl + 24) % 24);
		}
	}
	UE_LOG(LogPF, Log, TEXT("PF sprite set %s: %d frames, %d poses, %d hand anchors, %d-direction art, %d approved animations"), *Id, Frames.Num(), Poses.Num(), Hands.Num(), DirStep < 40.f ? 12 : 8, Anims.Num());
	return true;
}

const FPFFrame& FPFSpriteSet::Get(EPFDir Dir, FName Pose, uint8* OutSlot) const
{
	static FPFFrame None;
	const int32 D = ((int32(Dir) % 24) + 24) % 24;
	for (FName P : { Pose, FName(TEXT("idle")) })
		if (const TArray<FName>* R = Resolved.Find(P))
			if (const FPFFrame* F = Frames.Find((*R)[D])) { if (OutSlot) *OutSlot = ResolvedSlot[P][D]; return *F; }
	return None;
}

const FPFAnim* FPFSpriteSet::FindAnim(FName Action, int32 Seed, FName* OutName) const
{
	// v0.11.1: several approved takes of an action win over its plain name (P01 keeps "shot" for the code that asks for it
	// by name, and "shot_00".."shot_05" for variety)
	if (const TArray<FName>* T = AnimTakes.Find(Action))
		if (T->Num())
		{
			const FName N = (*T)[((Seed % T->Num()) + T->Num()) % T->Num()];
			if (OutName) *OutName = N;
			return Anims.Find(N);
		}
	if (const FPFAnim* A = Anims.Find(Action)) { if (OutName) *OutName = Action; return A; }
	return nullptr;
}

int32 FPFSpriteSet::EvFor(FName Anim, int32 Slot) const
{
	const FPFAnim* A = Anims.Find(Anim);
	if (!A) return -1;
	const int32 k = ((Slot % 24) + 24) % 24;
	return A->EvAt.IsValidIndex(k) ? A->EvAt[k] : A->Ev;
}

int32 FPFSpriteSet::DirOff(FName Anim, int32 Slot) const
{
	const FPFAnim* A = Anims.Find(Anim);
	if (!A) return 0;
	const int32 k = ((Slot % 24) + 24) % 24;
	return A->OffAt.IsValidIndex(k) ? A->OffAt[k] : 0;
}

const FVector2D* FPFSpriteSet::HandAt(EPFDir Dir, FName Pose) const
{
	const int32 D = ((int32(Dir) % 24) + 24) % 24;
	if (const TArray<FName>* R = Resolved.Find(Pose)) return Hands.Find((*R)[D]);
	return nullptr;
}

FName FPFClip::At(float T, int32* OutIndex) const
{
	float Acc = 0;
	for (int32 i = 0; i < Poses.Num(); ++i)
	{
		Acc += Times[i];
		if (T < Acc || i == Poses.Num() - 1) { if (OutIndex) *OutIndex = i; return Poses[i]; }
	}
	if (OutIndex) *OutIndex = 0;
	return Poses.Num() ? Poses[0] : NAME_None;
}

namespace PFClips
{
	static TMap<FName, FPFClip> Make()
	{
		TMap<FName, FPFClip> M;
		auto Add = [&M](const TCHAR* Name, std::initializer_list<const TCHAR*> P, std::initializer_list<float> T, int32 Ev = -1)
		{
			FPFClip C;
			for (const TCHAR* S : P) C.Poses.Add(FName(S));
			for (float F : T) C.Times.Add(F);
			C.EventIndex = Ev;
			M.Add(FName(Name), C);
		};
		// timings in seconds at animation rate 1.0; the ball leaves on EventIndex
		// v0.9 arcade poses (Tools/pixellab/poses_base.py ARC_*): bodies without them draw the v0.8 pose instead
		// (FPFMatch::Draw, ArcFallback). Big back-swing, strike, a long-held high follow-through.
		Add(TEXT("shot"),     { TEXT("shot_a_plant"), TEXT("shot_a_back"), TEXT("shot_a_strike"), TEXT("shot_a_follow"), TEXT("idle") }, { 0.05f, 0.07f, 0.06f, 0.14f, 0.04f }, 2);   // v0.10: the lock ends 0.18 s after contact; the follow-through finishes drawing (PFPresent.cpp)
		// v0.9.8 goal kick after the run-up (ISS study: plant 0.08, strike 0.06, a long follow-through 0.25)
		Add(TEXT("goal_kick"), { TEXT("shot_a_plant"), TEXT("shot_a_back"), TEXT("shot_a_strike"), TEXT("shot_a_follow"), TEXT("idle") }, { 0.08f, 0.06f, 0.06f, 0.25f, 0.04f }, 2);
		Add(TEXT("pass"),     { TEXT("pass_back"), TEXT("pass_strike"), TEXT("idle") }, { 0.06f, 0.08f, 0.02f }, 1);   // v0.10: wind-up f03-f04 0.06, contact held, the rest at the take's pace (PFPresent.cpp)
		Add(TEXT("lob"),      { TEXT("shot_a_back"), TEXT("shot_a_strike"), TEXT("shot_a_follow") }, { 0.06f, 0.08f, 0.14f }, 1);
		Add(TEXT("volley"),   { TEXT("volley_strike"), TEXT("shot_follow") }, { 0.10f, 0.14f }, 0);
		Add(TEXT("header"),   { TEXT("header_stand"), TEXT("header"), TEXT("header_stand") }, { 0.10f, 0.18f, 0.10f }, 1);
		// ISS slide (docs/ISS_STUDY.md 5.3): drop 0.05 s, one held flat slide 0.33 s, hand down, crouch up: ~0.73 s
		Add(TEXT("slide"),    { TEXT("slide_go"), TEXT("slide_flat"), TEXT("slide_hand"), TEXT("slide_up"), TEXT("idle") }, { 0.06f, 0.38f, 0.14f, 0.18f, 0.03f }, 1);   // v0.9: the flat slide held a little longer than ISS so it reads
		Add(TEXT("block"),    { TEXT("tackle_lunge"), TEXT("tackle_lunge"), TEXT("idle") }, { 0.20f, 0.25f, 0.10f });   // v0.10.2: a defender in a shot's path (approved "block" takes)
		Add(TEXT("tackle"),   { TEXT("tackle_lunge"), TEXT("tackle_poke"), TEXT("idle") }, { 0.07f, 0.15f, 0.05f }, 0);
		Add(TEXT("fall"),     { TEXT("stumble"), TEXT("fall_ground"), TEXT("fall_ground"), TEXT("getup_kneel"), TEXT("idle") }, { 0.15f, 0.45f, 0.45f, 0.35f, 0.15f });   // v0.10: down 0.80 s, then up (fable section 4: fouled 1.3 s)
		Add(TEXT("celebrate"),{ TEXT("celebrate_arms_up"), TEXT("celebrate_fist"), TEXT("celebrate_arms_up"), TEXT("celebrate_point") }, { 0.4f, 0.4f, 0.4f, 0.8f });   // v0.8: the airplane frames failed the sprite audit (66 broken cells)
		Add(TEXT("knee_slide"),{ TEXT("celebrate_knee_slide"), TEXT("celebrate_arms_up") }, { 1.0f, 1.0f });
		Add(TEXT("chest"),    { TEXT("chest_control"), TEXT("idle") }, { 0.20f, 0.05f });
		Add(TEXT("throwin"),  { TEXT("throwin_back"), TEXT("throwin_release"), TEXT("idle") }, { 0.25f, 0.15f, 0.08f }, 1);
		Add(TEXT("dejected"), { TEXT("hands_on_head") }, { 2.0f });
		Add(TEXT("feint"),    { TEXT("turn_plant"), TEXT("dribble_touchR") }, { 0.12f, 0.12f });   // right-stick skill move
		// goalkeeper
		// v0.9.5 (ISS frame-by-frame): spring, one long-held stretch through the flight (low 0.29 s, high 0.45 s), down
		// flat about 0.4 s, then a kneel and up (ISS: back up 21-29 frames after landing)
		// v0.10 (owner: "if we miss and the goalie dives, make him stay down for like a second"): flight, 0.70 s down, a
		// 0.40 s get-up and a 0.15 s settle (a missed dive); a held or parried ball shortens it (FPFMatch::OnDiveTouch)
		Add(TEXT("gk_dive_low_R"), { TEXT("gk_ready"), TEXT("gk_push_R"), TEXT("gk_stretch_R"), TEXT("getup_kneel"), TEXT("gk_ready") }, { 0.03f, 0.06f, 0.95f, 0.35f, 0.15f }, 2);
		Add(TEXT("gk_dive_high_R"), { TEXT("gk_ready"), TEXT("gk_push_R"), TEXT("gk_stretch_R"), TEXT("getup_kneel"), TEXT("gk_ready") }, { 0.03f, 0.06f, 1.11f, 0.35f, 0.15f }, 2);
		Add(TEXT("gk_dive_low_L"), { TEXT("gk_ready"), TEXT("gk_push_L"), TEXT("gk_stretch_L"), TEXT("getup_kneel"), TEXT("gk_ready") }, { 0.03f, 0.06f, 0.95f, 0.35f, 0.15f }, 2);
		Add(TEXT("gk_dive_high_L"), { TEXT("gk_ready"), TEXT("gk_push_L"), TEXT("gk_stretch_L"), TEXT("getup_kneel"), TEXT("gk_ready") }, { 0.03f, 0.06f, 1.11f, 0.35f, 0.15f }, 2);
		// v0.9.5 (ISS: after a ground or chest catch he always goes down on the ball, 0.7-1.8 s): catch, kneel on it, up
		Add(TEXT("gk_catch"),  { TEXT("gk_catch_chest"), TEXT("getup_kneel"), TEXT("gk_hold_ball") }, { 0.18f, 0.38f, 0.2f });
		Add(TEXT("gk_catch_high"), { TEXT("gk_catch_high"), TEXT("gk_hold_ball") }, { 0.22f, 0.2f });
		// v0.11.4: drawn from the approved takes (PFPresent.cpp); the poses here are only a fallback
		Add(TEXT("gk_smother"), { TEXT("gk_catch_chest"), TEXT("getup_kneel"), TEXT("gk_hold_ball") }, { 0.18f, 0.38f, 0.2f });
		Add(TEXT("gk_tip"),    { TEXT("gk_catch_high") }, { 0.60f });
		Add(TEXT("gk_parry"),  { TEXT("gk_catch_chest") }, { 0.50f });
		Add(TEXT("gk_punch"),  { TEXT("gk_catch_high"), TEXT("idle") }, { 0.25f, 0.45f });
		Add(TEXT("header_dive"), { TEXT("header") }, { 0.95f });
		Add(TEXT("bicycle"),   { TEXT("volley_strike") }, { 1.05f });
		Add(TEXT("gk_pickup"), { TEXT("gk_scoop"), TEXT("gk_catch_chest"), TEXT("getup_kneel"), TEXT("gk_hold_ball") }, { 0.16f, 0.10f, 0.30f, 0.15f });   // gathers a ground ball into his arms
		Add(TEXT("gk_punt"),   { TEXT("gk_hold_ball"), TEXT("gk_punt_drop"), TEXT("gk_punt_strike"), TEXT("idle") }, { 0.15f, 0.12f, 0.16f, 0.1f }, 2);
		Add(TEXT("gk_throw"),  { TEXT("gk_throw_back"), TEXT("gk_throw_release"), TEXT("idle") }, { 0.2f, 0.14f, 0.08f }, 1);
		// officials
		Add(TEXT("ref_whistle"), { TEXT("ref_whistle") }, { 0.8f });
		Add(TEXT("ref_card"),    { TEXT("ref_point"), TEXT("ref_card"), TEXT("ref_card") }, { 0.3f, 0.8f, 0.8f });
		Add(TEXT("lino_flag"),   { TEXT("lino_flag_up") }, { 1.2f });
		return M;
	}

	const FPFClip& Get(FName Name)
	{
		static const TMap<FName, FPFClip> M = Make();
		static FPFClip Empty;
		const FPFClip* C = M.Find(Name);
		return C ? *C : Empty;
	}
}
