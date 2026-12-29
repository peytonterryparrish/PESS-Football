// Proper Football - the arcade match: 11v11 simulation in world metres, AI, the human controller, and the 2D renderer.
#pragma once

#include "CoreMinimal.h"
#include "PFCore.h"
#include "PFSprites.h"
#include "PFStadium3D.h"
#include "PFView28.h"
#include "PFBallPhys.h"
#include "PFTactics.h"   // v0.19

class UCanvas;
class UTexture2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;

// ---------------------------------------------------------------- stats -> visible ability
// The key design rule: attributes produce EXTREME, obvious differences on the pitch. A 20-rated player is slow, heavy-touched
// and clumsy; a 90-rated one is visibly fast, sharp and accurate. Mapping curves live in PFAbility (PFMatch.cpp) only.
struct FPFStats
{
	uint8 Pace = 50, Accel = 50, Agility = 50, Control = 50, Passing = 50, Shooting = 50, Heading = 50,
		Tackling = 50, Positioning = 50, Reactions = 50, Stamina = 50, Keeping = 20;
	int32 Overall(bool bKeeper) const;
};

struct FPFAbility
{
	float MaxSpeed = 6.f;      // m/s running (sprint adds SprintMul)
	float SprintMul = 1.2f;
	float Accel = 12.f;        // m/s^2
	float TurnRate = 540.f;    // deg/s
	float TurnKeep = 0.6f;     // fraction of speed kept through a sharp cut
	float TouchDist = 1.2f;    // how far ahead each dribble touch pushes the ball (heavy touch = big)
	float FirstTouchErr = 0.3f;// chance-scale of a miscontrol on receiving
	float PassErrDeg = 6.f;
	float ShotErrDeg = 8.f;
	float ShotPower = 26.f;    // m/s at full charge
	float PassPower = 1.f;
	float ReactSec = 0.3f;
	float AnimRate = 1.f;      // clip playback speed (pace/agility)
	float TackleReach = 1.3f;
	float TackleWin = 0.5f;
	float HeadReach = 2.3f;
	float KeeperReach = 2.5f;  // dive reach
	float KeeperReact = 0.25f;
};
FPFAbility PFAbility(const FPFStats& S, bool bKeeper);

enum class EPFRole : uint8 { GK, DEF, MID, FWD };

struct FPFPlayerSetup
{
	FString Name = TEXT("Player");
	FString Shirt, Portrait;          // v0.13: the name on his back (empty = surname); "<nation>_<squad place>" for his picture
	int32 Number = 1;
	EPFRole Role = EPFRole::MID;
	FPFStats Stats;
	FString Sprite = TEXT("O01");     // base character sprite set id
	FVector2D Slot = FVector2D(0.5, 0); // formation slot: x 0 own goal .. 1 opponents' goal, y -1 (left) .. 1 (right) of the attacking direction
	FPFOrders Orders;                        // v0.19: what he is told to do (PFTactics.h)
};

struct FPFKit
{
	FLinearColor Shirt = FLinearColor::White, Trim = FLinearColor::Black, Shorts = FLinearColor::White, Socks = FLinearColor::White;
	int32 Pattern = 0;   // 0 solid, 1 vertical stripes, 2 hoops, 3 halves
};

struct FPFTeamSetup
{
	FString Name = TEXT("Home"), Short = TEXT("HOM");
	FPFKit Kit;
	FPFKit KeeperKit;
	// the club's own animated kit art (v0.7, GameData/Sprites/Clubs/<slug>_<kit>.json); empty for generated clubs
	FString ClubSlug;
	bool bAwayKit = false, bKeeper2 = false;
	FString Figure;           // v0.12: the nation whose sprites this side wears (GameData/Sprites/W98/<Figure>_player / _away / _keeper)
	FString KeeperFigure;     // v0.20: the nation whose keeper's shirt he borrows when his own is the other side's colour (empty: his own)
	TArray<FPFPlayerSetup> XI;
	bool bHuman = false;
	FPFTactics Tac;           // v0.19: how the side plays (PFTactics.h)
	FString Formation, TacKey;   // v0.19: the XI is in this formation's order; the line of pf_tactics.txt the player's side is kept under
	FString BadgePath;
	bool bGenNames = false;   // v0.10.3 (E03): the names were generated (friendlies): the match may change one to keep surnames unique
};

struct FPFMatchSetup
{
	FPFTeamSetup Home, Away;
	FString StadiumSlug = TEXT("arsenal");
	FString Stage = TEXT("Daylight");   // Daylight / Sunset / Floodlit_Night
	float HalfSeconds = 150.f;         // real seconds per half
	uint64 Seed = 1;
	bool bWatchOnly = false;           // manager mode watch: both teams AI
	FString Venue;                     // v0.13: the host town (GameData/UI/c98/venues.json), empty = none chosen
	int32 Weather = 0;                 // v0.13: 0 dry, 1 rain, 2 snow, 3 fog, 4 overcast (drawn; v0.14: rain makes the pitch slick, snow heavy - PFBallPhys)
	int32 MouseTeam = -1;              // v0.28 FROM ABOVE (PFMouse28.cpp): the side the mouse gives orders to; it plays itself otherwise (bWatchOnly is on)
	bool bTraining = false;            // v0.1 sandbox: one player, an empty pitch and two keepers
	int32 Mode35 = 0, ProMan = -1;     // v0.35 the seven game modes (FPFMatch::EMode35; 0: an ordinary match); BE A PRO: your man's place in the home eleven
	float Level = 0.f;                 // v0.23 cup23: how well the computer reads the game and how fast it plays, by the round of the cup (PFRun23.cpp); 0 = as always
};

enum class EPFAct : uint8 { None, Clip, Slide, Fall, Dive, Celebrate };
enum class EPFKick : uint8 { None, Pass, Lob, Through, Shot, Clear, Volley, Header, Punt, Throw, Chip };

struct FPFPlayer
{
	FPFPlayerSetup Setup;
	FPFAbility A;
	int32 Team = 0;
	int32 Index = 0;
	bool bKeeper = false;
	FVector2D Pos = FVector2D::ZeroVector, Vel = FVector2D::ZeroVector;
	FVector2D Facing = FVector2D(1, 0);
	FVector2D Wish = FVector2D::ZeroVector;   // desired move direction * (0..1)
	FVector2D Home = FVector2D::ZeroVector;   // managers: centre of the technical area
	bool bSprint = false;
	EPFAct Act = EPFAct::None;
	FName Clip;
	float ActT = 0, ActLen = 0;
	bool bEventFired = false;
	EPFKick PendingKick = EPFKick::None;
	FVector2D KickAim = FVector2D::ZeroVector;
	float KickPower = 0;
	int32 KickTarget = -1;
	float Charge = 0;      // shot charge 0..1
	bool bCharging = false;
	float Stride = 0;      // metres travelled (officials/managers)
	float Gait = 0;        // run-cycle phase in cycles (1 cycle = two steps); advanced by cadence, not raw distance
	float TouchPhase = 0;  // dribble: phase of the current touch (0 = on the foot)
	FVector2D DribbleDir = FVector2D(1, 0);
	FVector2D AIDir = FVector2D::ZeroVector;   // AI carrier's committed running line (changes at human-like speed)
	float NoTouch = 0;     // seconds before this player may touch the ball again
	float ReactWait = 0;
	float Stamina = 1;
	FVector2D DiveDir = FVector2D::ZeroVector;
	int32 SpriteSet = 0;
	int32 SetFront = -1, SetBack = -1;   // v0.15: a keeper's takes seen from the front (north goal) and from behind (south goal); -1 none
	bool bBooked = false;
	bool bSentOff = false;
	bool bWonBallThisSlide = false;
	// v0.10 presentation (PFPresent.cpp): what is drawn between actions. PresClip/PresT/PlantT/PrevSpeed are drawing only
	// (advanced per frame, never read by the sim); bRestAdded marks an action whose rest hold was added (sim)
	FName PresClip; float PresT = 9.f;   // the kick that just ended: its follow-through finishes drawing while he stands or jogs
	float PresT0 = 0.f;                  // v0.10.1: PresT when the kick's lock ended (the follow-through draws at any speed for 0.15 s)
	uint8 LocoBand = 255; float BandT = 0.f;   // v0.10.1 (P8): the locomotion take drawn (0 walk, 1 run, 2 sprint, 3 dribble) and how long, with hysteresis
	// v0.19.3 (switch smooth193), drawing only: the pace he is drawn at (0 still, 1 walk, 2 jog, 3 run, 4 sprint, 5 dribble; 255
	// the old way), the one he wants and for how long; and the view he is seen from, which turns one drawn view at a time
	uint8 MoveSt = 255, MoveWant = 255; float MoveWantT = 0.f, MoveT = 9.f;
	float Tw29 = 0.f; double Tw29T = -1.; FVector2D BdC = FVector2D::ZeroVector, BdOff = FVector2D::ZeroVector; bool bBdDive = false; FVector2D Gl30 = FVector2D::ZeroVector; int32 Gl30N = -1;   // v0.29: a dive turned the way it goes in a view, and where his body was drawn last
	uint8 LookDir = 255, LookPrev = 255; float LookT = 0.f;
	float RiseRest = 0.f, StrikeWait = 0.f;   // v0.23 headwait23: no second jump straight after one that met nothing; how long a planned header has been held back
	float RiseT = -1.f;   // v0.21.5 (PFRun22.cpp), drawing only: going up for a header before the ball is there (s since he bent his knees, -1 no)
	float GoT = 0.f, StopT = 0.f, StillT = 0.f, TopT = 0.f;   // v0.21.3 (PFRun22.cpp), drawing only: the push-off and the stop being drawn (s left), how long he stood, his recent top speed
	// v0.23 (PFTackle23.cpp), drawing only: the tackling move being drawn (0 none, 1 standing, 2 slide, 3 brought down, 4 hop, 5 jolt), its clock, when
	// he starts to get up, the slide's drawing, the steps after it (s in), the drawn stride's offset from Gait; the side, the near or the held
	// block, standing at its end, brought down by a foul (the way he faced then), the run's own push-off or stop not drawn (he made it here), and where he was drawn last
	uint8 TkM = 0; int32 TkN = -1; float TkT = 0.f, TkUp = 0.f, TkF = 0.f, TkEnd = 0.f, TkGo = 0.f; bool bTkL = false, bTkNear = false, bTkLong = false, bTkStand = false, bTkFoul = false, bTkMute = false;
	FVector2D TkFace = FVector2D(1, 0), TkPos = FVector2D::ZeroVector;
	float PlantT = 0.f, PrevSpeed = 0.f; // a brake / plant pose after a fast run stops (PrevSpeed: his recent top speed, decaying)
	// v0.10.2 (round 3 picks): which approved kick take a clip draws (pass_short, pass_long, through_ball, cross, corner;
	// chosen on the clip's first tick, kept through the follow-through; "-" = the clip's own), and the turn-back
	EPFKick KickKind = EPFKick::None; FName KickAnim;
	float TouchT = 0.f;   // v0.14.1: a first touch being drawn (s left)
	float TurnT = 0.f; FVector2D TurnRef = FVector2D(1, 0), TurnFrom = FVector2D(1, 0);
	bool bRestAdded = false;
	// v0.11.4: bOneHand: this dive is at full stretch (or beaten), so it is drawn one-handed and pushes the ball wide, never
	// holds it (sim); the rest is drawing only. ActN: how many clips he has started (a keeper's takes vary by this);
	// SetT: seconds he has been set for a shot; Skill*: the skill take being drawn
	bool bOneHand = false;
	int32 ActN = 0;
	// v0.17 -pfgkdive2 (FPFMatch::Dive2Begin / Dive2Pos): a dive drawn along its take's ground path. DivePos0: where he took off;
	// DiveVPos: where the old dive has him (the save is judged there, so the saves are unchanged); DiveZ: the height of the ball
	// he dives for; DivePush: the offset that keeps his lying body out of the net; DiveP0N: the ActN these belong to.
	// DiveStance: the stance drawn when the dive was started (for the dive of ActN DiveStanceN); DiveBlend: where the take-off
	// starts against the take's own place, so it carries on from that stance (eased out over the first half of the flight)
	FVector2D DivePos0 = FVector2D::ZeroVector, DiveVPos = FVector2D::ZeroVector, DivePush = FVector2D::ZeroVector, DiveBlend = FVector2D::ZeroVector;
	FVector2D DiveMeet = FVector2D::ZeroVector; float DiveMeetT = 0.f, DiveLift = 0.f;   // v0.19.5 (DiveMeetBall): how much further his path goes (metres) and how much higher he flies (texels) so that his gloves are on the ball as it reaches him, DiveMeetT into the dive
	float DiveZ = 0.f; int32 DiveP0N = -1, DiveStanceN = -1; FName DiveStance;
	float SetT = 0.f, SkillT = 0.f, SkillLen = 0.6f; FName SkillAnim; bool bSkillTurn = false, bJog = false;
	float AIThink = 0;
	float FeintT = 0;          // skill move in progress (s left)
	float Skill27 = 0.f;       // v0.27: the computer's man tries no other before this (AtmosTime)
	FVector2D FeintDir = FVector2D::ZeroVector;
	float FooledT = 0;         // a defender who bought a feint: committed the wrong way for a moment
	bool bSettled = false;     // v0.9.2: reached his spot; stays put until it moves well away (no stop-start jitter)
	uint8 DrawDir = 255;       // v0.9.2: the view drawn last frame (changes only past a margin: no flicker between views)
	float RunT = 0;            // v0.9.2 LB call: seconds left on a forward run the pad's player asked for
	FVector2D RunTo = FVector2D::ZeroVector;
	float BoostT = 0;          // v0.9.4: seconds left on the burst a through ball's runner gets (faster for better players)
	float BoostMul = 1.f;      // top-speed multiplier while it lasts (acceleration gets twice the gain)
	float CarryT = 0;          // v0.9.8: a through ball taken in stride: his first touch carries him on (s left, stick idle)
	FVector2D CarryDir = FVector2D(1, 0);
	float RunSeenT = 9.f;      // v0.10 attack stats: seconds since he was last seen on a forward run off the ball (sim measure)
	// v0.10 attacking runs (TeamAI): the run he is on (0 none, 1 in behind, 2 checking short, 3 channel, 4 overlap, 5 third man),
	// its target, time left, and the cool-down before he may start another
	uint8 AtkRun = 0; FVector2D AtkRunTo = FVector2D::ZeroVector; float AtkRunT = 0.f, AtkRunCool = 0.f, AtkRunAge = 0.f;
	float CrossPeak = -1.f, CrossZa = 1.7f;   // v0.10: the cross being struck: its peak height and the height it reaches the target at (-1 = an ordinary lob)
	int32 Goals = 0;   // v0.10.3: goals he has scored this match (the goal show's "KENYON  2 GOALS")
	// v0.17 anim-moves (PFGkMotion.cpp, a keeper only): the frame drawn last tick (its set, pose and mirror), and GkPin, the
	// texels his drawing is held by while an in-place take's own drawing drifts (folded into Pos when the take ends)
	const struct FPFFrame* GkLastF = nullptr; int32 GkLastSet = -1; FName GkLastPose; bool bGkLastMir = false;
	FVector2D GkPin = FVector2D::ZeroVector;
	FVector2D GkRef = FVector2D::ZeroVector;   // his body's centre (x) and lowest row (y) in the first frame of this take (texels: GkShadowPos)
	FVector2D GkLinePin = FVector2D::ZeroVector;   // v0.17 fix2: the part of a hand-over his goal line kept his position from (texels, drawing only; eases out)
	// v0.17 fix2b: the ball in his hands, as drawn last tick (texels on the screen) and its take; GkBallBlend, the texels the
	// ball is drawn off its hold point while it goes over to a new take's (eases out: GkDrawSettle)
	FVector2D GkBallBlend = FVector2D::ZeroVector, GkBallScr = FVector2D::ZeroVector; FName GkBallPose; bool bGkBallHad = false;
	// v0.18 match-keepers: the drawn glove the ball is in for frame GkHandPose (texels from his feet point, the frame before the
	// game's mirror; PFGkCatch.cpp GkGlovePre: the hand it was in stays the hand it is in)
	FVector2D GkHand = FVector2D::ZeroVector; FName GkHandPose; bool bGkHand = false;
	float LowT = 0.f;   // v0.24 steady24 (drawing only): how long he has had nowhere to go
	float CelSide = 0.f, CelLie = 0.f;   // v0.23.3 celshadow24 (drawing only): where his celebration drawing lies about his spot, and how flat
	float HopT = 0.f;   // v0.19.4: seconds left of his hop over the leg of a man who slid the ball off him (drawing only)
	// v0.21.2 gkstand22 (PFGkStand22.cpp, drawing only): the save he is about to make, the time the ball still needs and since it was coming; how
	// far he is into his set stance (frames) and for how long; his side steps
	FName StTake; float StLead = -1.f, StT = 9.f, StSet = 0.f, StBob = 0.f, ShufT = 0.f, ShufPh = 0.f; bool bShufR = false, bStR = false;
	mutable FVector2D RiseOff = FVector2D::ZeroVector;   // v0.21.1 gkdive22: texels his get-up is drawn off its place, so it starts exactly as he lies (eases out as he rises)
	mutable float RiseDrop = 0.f;   // v0.19.4: texels his get-up is drawn lower, so it starts where he lay (eases out)
	float GkLineHold = 0.f;   // v0.17 fix2b: metres his drawing is held short of his goal line (at least what keeps his feet out; let go at 2.5 m/s)
	// v0.18 match-ball (PFBallPlay.cpp): a strike timed so its contact frame meets the ball - its kick (EPFKick; 0 none), the clip it
	// belongs to (ActN), the button that asked for it (0 B, 1 A, 2 Y, 3 X, 4 none: an AI or unasked header)
	uint8 Strike = 0, StrikeBtn = 4; int32 StrikeN = -1; int32 FtN = -1;   // FtN: the kick he last thought of hitting first time
	// v0.23.1 the keeper off his line and on crosses (PFKeeper24.cpp): the man he watches and where that man has (or will have) the ball, how
	// clear his way is (0 covered .. 1 through), how long he has been winding up, the dive at his feet (its way, its length, tried already)
	int32 GkTh = -1; FVector2D GkThAt = FVector2D::ZeroVector, GkGoDir = FVector2D(1, 0); float GkThT = 0.f, GkThru = 0.f, GkApp = 0.f, GkThZ = 0.f, GkSeeT = 0.f, GkWindT = 0.f, GkGoT = 0.f, GkGoLen = 0.f; bool bGkTry = false, bGkRush = false;
	// ... and what he does about this ball in the air (0 stays, 1 catches, 2 punches; -1 not looked at yet), for which touch, when he gets it
	int32 GkCross = -1; int64 GkCrossEv = -1; float GkCrossT = 0.f, GkCrossReact = 0.f;
	uint8 OneV = 0; float OneVT = 0.f, OneVGap = 0.f, OneVSide = 0.f;   // the computer's man through on the keeper: 1 shoots, 2 goes round him, 3 chips him
};

struct FPFBall
{
	FVector Pos = FVector::ZeroVector, Vel = FVector::ZeroVector;
	int32 Owner = -1;
	int32 LastTouch = -1;
	int32 LastKind = 0;    // last EPFKick that moved it (16 = poked away, 17 = blocked, 18 = saved)
	int32 LastTeam = 0;
	float Roll = 0;   // distance rolled (sprite rotation)
	float Curl = 0;
	float Spin = 0;   // v0.14: r*w along its line (m/s, topspin +; rolling: equal to its ground speed) - PFBallPhys
	float GuideV = 0;   // its steady speed while guided (m/s)
	int32 Guide = -1; // v0.8 assisted pass: the team-mate it is being steered onto (-1 = free ball)
	FVector2D GuideDir0 = FVector2D(1, 0);   // v0.9.8: the line it was struck on (the steering stays within 6 deg of it)
	bool bSaved = false;   // v0.19.3: a shot the keeper has read and gets to (PFOnBall.cpp)
	bool bBeatsKeeper = false;   // v0.9.6: a well-struck pad shot the keeper will not get a hand to (rolled when struck)
	FVector2D ThroughAim = FVector2D::ZeroVector;   // v0.9.4: the space a through ball was played into
	float ThroughT = 0;                             // seconds since it was played
};

enum class EPFPhase : uint8 { PreKick, Play, Goal, Restart, HalfTime, FullTime, Out };   // v0.11.4: Out = the ball has gone out; play breathes for 2 s before the restart
enum class EPFRestart : uint8 { Kickoff, ThrowIn, GoalKick, Corner, FreeKick, Penalty };

struct FPFPadInput
{
	FVector2D Move = FVector2D::ZeroVector;   // screen space, y down
	bool bSprint = false;
	bool bPass = false, bLob = false, bThrough = false, bSwitch = false;  // pressed this frame
	bool bPassHeld = false, bThroughHeld = false;                         // v0.9.8 power bar: A / Y still held (a press with neither held is a tap)
	bool bLobHeld = false;                                                // v0.10 cross bar: X still held
	bool bShootHeld = false, bShootReleased = false, bShootPressed = false;
	bool bChipMod = false;                    // LB held: B becomes a chip shot
	bool bFinesseMod = false;                 // v0.16: RB held: B becomes a finesse shot (placed, curling in)
	bool bFeintL = false, bFeintR = false;   // right stick flicked left / right this frame
	FVector2D Look = FVector2D::ZeroVector;  // v0.10: the right stick (screen space, y down): set-piece height up / down
};

struct FPFMatchEvent { float Minute; int32 Team; FString Text; };

class PROPERFOOTBALL_API FPFMatch
{
public:
	void Init(const FPFMatchSetup& InSetup);
	void Tick(float Dt, const FPFPadInput& Pad);
	// -pfautopad: a scripted player drives the human side through the real pad input (long playtests, owner v0.7)
	FPFPadInput AutoPad(float Dt);
	bool bAutoPad = false; float AutoT = 0, AutoHold = 0; bool bAutoChip = false;
	float AutoPassHold = 0; bool bAutoPassY = false, bAutoPassX = false;   // v0.9.8: the bot holds A / Y for the power bar
	// playtest log (-pfautopad): what the pad's side did and what went wrong
	int32 PT_Passes = 0, PT_PassOK = 0, PT_Shots = 0, PT_Chips = 0, PT_Crosses = 0, PT_Feints = 0, PT_FeintBeat = 0, PT_KeeperThrows = 0, PT_ThrowIns = 0;
	int32 AnyPassFrom = -1, AnyPassTo = -1; float AnyPassT = 0, AnyPassMin = 99; FVector2D AnyPassFromPos;
	int32 PT_PadTackled = 0, PT_PadNicked = 0, PT_PadBeat = 0;   // v0.11.3 play test: how the pad's man loses the ball
	int32 PT_ShortN = 0, PT_ShortOK = 0, PT_ShortToTarget = 0, PT_ShortLost = 0, PT_PassKind = 0, PT_PassTarget = -1; FVector2D PT_PassFromPos = FVector2D::ZeroVector; float PT_PassLen = 0;   // v0.8: short (A) passes only
	int32 PT_ThroughN = 0, PT_ThroughOK = 0; float PT_ThroughLen = 0;   // v0.9.4
	int32 PT_KeeperCrowded = 0; float PT_MaxRoll = 0, PT_RollT = 0; int32 PT_LongRolls = 0; int32 PT_PassFrom = -1; float PT_PassT = 0;
	void Draw(UCanvas* C, UMaterialInterface* SpriteMat);
	void AddReferencedObjects(FReferenceCollector& Collector);

	// read-only state for HUD / career
	int32 Score[2] = { 0, 0 };
	float MatchClock = 0;     // game minutes 0..90
	EPFPhase Phase = EPFPhase::PreKick;
	TArray<FPFMatchEvent> Events;
	int32 Shots[2] = { 0, 0 };
	int32 Fouls[2] = { 0, 0 }, Yellows[2] = { 0, 0 }, Reds[2] = { 0, 0 };
	float PossT[2] = { 0, 0 };
	int32 Corners[2] = { 0, 0 };
	int32 Human = -1;          // controlled player index
	FPFMatchSetup Setup;
	TArray<FPFPlayer> P;
	TArray<FPFPlayer> Officials;   // [0] referee, [1] [2] assistant referees (drawn, never touch the ball)
	TArray<FPFPlayer> Managers;    // [0] home, [1] away: in their technical areas
	TArray<FVector2D> HeadScreen;  // v0.9.2: each player's head on screen last frame (HUD ratings); X < -1e8 = not drawn
	float DrawSpriteScale = 1.f;   // v0.10 bug fix: screen pixels per sprite pixel last frame (the HUD stacks its tags above the cursor)
	int32 TeamOverall(int32 Team) const;
	// test helpers (feel test): the stick direction that points along a world direction, and the goal a team attacks
	FVector2D StickFor(FVector2D WorldDir) const { return Proj.DirToScreen(WorldDir).GetSafeNormal(); }
	FVector2D AttackGoal(int32 Team) const { return GoalCentre(Team, true); }
	int32 AttackSign(int32 Team) const { return AttackDir(Team); }
	// v0.9.4 test helper: everyone but the man on the ball at his formation spot, standing (a side in shape round him)
	void TestTakeShape() { for (FPFPlayer& Pl : P) if (!Pl.bSentOff && Pl.Index != Ball.Owner) { Pl.Pos = FormationSpot(Pl); Pl.Vel = FVector2D::ZeroVector; Pl.bSettled = true; } }
	// v0.9.4 test helper: the AI's through ball from one player, along a direction (returns the receiver, -1 = none)
	int32 TestThroughBall(int32 From, FVector2D Dir)
	{
		FPFPlayer& Pl = P[From];
		const int32 R = BestPassTarget(Pl, Dir, true);
		if (R < 0) return -1;
		Pl.PendingKick = EPFKick::Through; Pl.KickTarget = R; Pl.KickPower = 0.75f; Pl.KickAim = P[R].Pos;
		FireKick(Pl);
		return R;
	}
	struct FCrew { TObjectPtr<UTexture2D> Tex = nullptr; FVector2D Pos; };
	TArray<FCrew> Crew;            // camera operators and ball boys (static sideline sprites from the owner's pack)
	FPFBall Ball;
	PFBallPhys::FSurface Surf;   // v0.14: the pitch the ball runs on (from the weather)
	float LastPassErrDeg = 0.f, LastPassPace = 1.f, LastPassSigDeg = 0.f, LastPassSigPace = 0.f;   // v0.14 tests: the error drawn for the last pass (line, pace multiplier)
	FString Banner;            // "GOAL!", "CORNER KICK" ...
	float BannerT = 0;
	// ---- v0.10 presentation (PFPresent.cpp): the goal sequence, the replay, rests and transitions
	float GoalT = -1.f;              // sim seconds into the goal sequence (-1: none); the HUD draws the letters and score off it
	int32 GoalTeam = -1, GoalScorer = -1, GoalMinute = 0, GoalCeleb = 0;
	int32 CelebLead = -1;            // v0.10.3 (E05): who leads the celebration run (the scorer; for an own goal the attacker nearest the ball)
	int32 GoalScoreWas[2] = { 0, 0 };   // the score before this goal (the HUD ticks the scorers' digit up)
	FString GoalWho;                 // "23' SURNAME"
	FVector2D GoalRunTo = FVector2D::ZeroVector;
	float FadeA = 0.f;               // black over the pitch (the cut back to the kick-off)
	bool bGoalSkippable = false;
	// goal sequence timeline (sim seconds): letters, score card, replay, fade to the kick-off
	static constexpr float GoalLetters0 = 0.15f;
	static constexpr float GoalLettersEnd = 2.3f;
	static constexpr float GoalScore0 = 2.3f;
	static constexpr float GoalScoreEnd = 4.3f;
	// v0.10.3 (fable_iss_advice_v3 P1.5): the replay shows the build-up - the last 5 s at 1x, then its final 1.2 s again
	// at 0.5x - so the show runs about 12.7 s (was 9.7: 2.4 s of replay at 0.7x); still skippable after 1.5 s
	static inline float GoalReplay0 = 5.8f;   // v0.28 (owner: "the matches are a touch too long"): 7.0 -> 5.8 and the replay's run-up 5.0 -> 3.6, about 4 s less a goal   // v0.10.3 (play test E05): a second more of the live celebration (was 5.0); v0.16: +1 s for the ball held in the net (GoalNetHold)
	static inline float GoalReplayFull = 3.6f;   // -pfnogoalshow28: 7.0 and 5.0 again (UPFFlow::Init)
	static constexpr float GoalReplaySlow = 1.2f;
	static constexpr float GoalReplaySlowRate = 0.5f;
	static inline float GoalFade0 = GoalReplay0 + GoalReplayFull + GoalReplaySlow / GoalReplaySlowRate;
	static inline float GoalEnd = GoalFade0 + 0.3f;
	FString GoalTally;               // v0.10.3: "KENYON  2 GOALS" under the letters
	// ---- v0.10.3 atmosphere (PFAtmos.cpp; fable_iss_advice_v3): -pfoldatmos restores the v0.10.2 crowd, HUD and whistle
	static inline bool bOldAtmos = false;
	static inline float CloseBeatSet = 0.45f;
	static inline float CloseBeatUnset = 0.65f;   // v0.10.3 (P2.13): an AI shot inside 12 m beats a set / unset keeper
	// crowd heat: 0 calm, 0.5 mid, 1 loud (ISS: a three-level bed that follows the attack); the flow fades the crowd
	// loops to it, the fans read it
	float CrowdHeat = 0.f;
	float HeatShotT = 0.f, HeatZoneT = 0.f, HeatSaveT = 0.f, HeatHoldT = 0.f, HeatMidT = 0.f;   // timers (s left)
	float SaveTagT = 0.f; int32 SaveTagBy = -1;   // "SAVE!" in small letters by the keeper (replaces the dark box)
	float ClapAt = -1.f;                          // a delayed applause one-shot (after the woodwork)
	float AddedT = 0.f, AddedRoll = 0.f;          // hidden stoppage time this half (s), and its random part
	float BannerAge = 0.f;                        // seconds the current banner text has been up (letters fly in)
	float AtmosTime = 0.f;                        // real seconds since the match began (fans, flashing)
	static int64 HeatDiag[8];                     // sim: 0 open-play ms, 1 loud ms, 2 bursts, 3 near misses, 4 calm gaps, 5 calm gap ms
	static TArray<float> HeatBursts;              // sim: each loud burst's length (median)
	float HeatBurstT = 0.f, HeatGapT = 0.f; bool bHeatWasLoud = false;
	void UpdateHeat(float Dt);
	float HalfLenNow() const;                     // the half's length with its hidden added time
	float ClockLeft() const;                      // HUD: real seconds left on the count-down clock (0 in added time)
	// v0.10.3 (play test E10): the match minute the banners, events and the HUD's minute tag all use: "67'", and in the
	// half's added time "45+1'" / "90+2'" (the count-down clock sits at 0:00 then)
	FString MinuteLabel() const;
	int32 HalfNum() const { return Half; }
	float PhaseTime() const { return PhaseT; }
	bool InAddedTime() const { return Phase != EPFPhase::PreKick && HalfT >= Setup.HalfSeconds; }
	bool LastMinuteChase(int32 Team) const;       // this side is one goal down in the last 30 s of the match
	void NearMiss(const FVector& At);             // a shot just past the post or over the bar (NearMissBy: the shooter)
	int32 NearMissBy = -1;
	void Woodwork();                              // the post or the bar: a freeze, a kick of the camera, applause after the ooh
	void HalfTimeScene(float Dt, const FPFPadInput& Pad);
	void FullTimeScene(float Dt);
	void BlowHalf();                              // the whistle at the end of a half (both the open-play and goal-show paths)
	FString ResultLine;                           // full time: "ARSENAL WIN" / "DRAW"
	bool bResultSet = false;
	PF::FRng AtmosRng;                            // added time and other presentation dice (the match's own stream is untouched)
	bool InReplay() const { return ReplayIdx >= 0; }
	void PresentTick(float Dt);      // per drawn frame: brake poses, follow-through clocks, the replay recorder
	void Run22Tick(FPFPlayer& Pl, float Ds); FName Run22Pose(const FPFPlayer& Pl, const FPFSpriteSet& S) const;   // v0.21.3 (PFRun22.cpp)
	int32 TkOwner = -1;   // v0.23 (PFTackle23.cpp), drawing only: who had the ball when the last frame was drawn
	void Tackle23Tick(FPFPlayer& Pl, float Ds); int32 Tackle23Drawing(const FPFPlayer& Pl) const; FName Tackle23Pose(const FPFPlayer& Pl, const FPFSpriteSet& S) const; void Tackle23Foul(FPFPlayer& Vic, const FPFPlayer& Off);
	void GkStandTick(FPFPlayer& K, float Ds); FName GkStandPose(const FPFPlayer& K, const FPFSpriteSet& S) const;   // v0.21.2 (PFGkStand22.cpp)
	bool AnimDrill(float Dt);        // v0.10.1 -pfanimdrill: a scripted player for sprite A/B footage; true while it runs (no match step)
	// v0.17 test hooks (PFGkReel.cpp): -pfgkreel stages every keeper take in a match scene and records it from two cameras;
	// -pfreel the same for the outfield takes. Drawing only: GKReelPose swaps the take drawn for the man being filmed.
	bool GKReel(float Dt);
	FName GKReelPose(const FPFPlayer& Pl, FName Pose) const;
	int32 GKReelWho = -1; FName GKReelTake, GKReelForce; float GKReelForceT = 0.f; bool bGKReelLoop = true;
	struct FSnap { TArray<FPFPlayer> P; FPFBall Ball; bool bKeeperHands = false; float T = 0; };
	TArray<FSnap> Replay;            // ring of snapshots (30 Hz, about 4 s), recorded while drawing open play
	int32 ReplayHead = 0, ReplayN = 0, ReplayIdx = -1; float RecAcc = 0, ReplayClock = 0;
	bool bInReplayDraw = false;
	bool bFinished = false;
	bool bQuit = false;        // left from the pause menu (career: the rest is simulated)
	FVector2D CamCenter;       // atlas px
	FVector2D CamFocusS = FVector2D::ZeroVector;   // v0.11.3: the smoothed point the camera frames (atlas px)
	FVector2D CamVel = FVector2D::ZeroVector;   // v0.10.3 (E08): the camera's pan velocity (atlas px / real s), speed-capped and eased
	bool bCamInReplay = false;                  // the camera was on the replay last frame (its first frame is a cut)
	static float CamZoom;
	// v0.11.1 camera presets (UPFFlow::ApplyCamera): CamLead = metres the view looks ahead toward the goal the side on the
	// ball attacks; CamBiasY = where the ball sits vertically (fraction of the half screen, + puts it lower, so more of the
	// far side shows); CamSpeed scales the pan's speed cap and acceleration; bCamLock pins the view to its target
	static float CamLead;
	static float CamBiasY;
	static float CamSpeed;
	static bool bCamLock;
	// v0.28 (PFView28.cpp): a view from somewhere else (0: the game's own picture); ProjStd is the game's own projection meanwhile
	// v0.28 (PFFeel28.cpp): how the pad's man handles, in parts that can each be tried (the pause menu's FEEL row, -pffeel28=quick,snap)
	enum : uint32 { F_Quick = 1, F_Flow = 2, F_Snap = 4, F_Zip = 8, F_Room = 16, F_Hold = 32, F_Sure = 64 };
	static uint32 Feel28; static bool FeelOn(uint32 B) { return (Feel28 & B) != 0; }
	TObjectPtr<UTexture2D> Props31 = nullptr; int32 PropsN31 = 0; FVector2D PropsO31 = FVector2D::ZeroVector; void DrawProps31(UCanvas* C);   // v0.31: what stands on the bare ground round the pitch (PFCalm31.cpp)
	// v0.31 calm31 (PFCalm31.cpp): a calmer match, the ball kept for longer
	enum ECalm : uint8 { CK_React, CK_Reach, CK_Keep, CK_Risk, CK_Fresh, CK_FreshK, CK_Take, CK_Hold, CK_Zip, CK_Look, CK_Shot, CK_Air, CK_VsPad, CK_N }; static bool Calm31(); static float CalmK(ECalm K); bool VsPad(int32 Team) const; bool Calm31For(int32 Team) const { return Calm31() && !VsPad(Team); }   // (against a player on the pad the computer keeps its old ways: the gain is his)
	bool Fresh31() const { return P.IsValidIndex(Ball.Owner) && Calm31For(P[Ball.Owner].Team) && BP_Clock - BP_OwnT < CalmK(CK_Fresh); }
	static uint32 FeelBits(const FString& Names); static void FeelTest28(const FString& Which); struct FLife28; void Life28(FLife28& L); static void LifeReport28(const FLife28& L, int32 N);
	bool PadMan(const FPFPlayer& Pl) const { return Pl.Index == Human && !Setup.bWatchOnly; }
	// v0.28 the mouse game (PFMouse28.cpp)
	struct FMouse28
	{
		int32 Sel = -1, Hover = -1;                                          // the man picked with a click; the one under the pointer
		int32 Kind = 0, From = -1, To = -1, ThruBy = -1; FVector2D At = FVector2D::ZeroVector; float Age = 0.f;   // the kick that is waiting: 1 to a man, 2 to a spot, 3 a shot, 4 a cross
		FVector2D RunAt[22]; float RunT[22] = {};                            // sent somewhere: how long he still goes there
		float HoldT = 0.f, NoteT = 0.f; FString Note; bool bSlow = false; int32 Given = 0, Done = 0, Lost = 0;
		// v0.29: a man taken hold of (press on him and pull him to where he is to go); one of theirs under the pointer and whom each man follows;
		// the man sent at the ball; 0 defend, 1 as set, 2 attack; how long since the mouse said anything; the man on the ball and how long
		bool bFree = true; int32 Grab = -1, Foe = -1, Mark[22], Hunt = -1, Mood = 1, OwnBy = -1, PassFrom = -1; FVector2D GrabAt = FVector2D::ZeroVector; bool bDrag = false; float HuntT = 0.f, IdleT = 9.f, OwnT = 0.f, PassT = 0.f; FPFTactics MoodT;
		int32 PassTry = 0, PassOk = 0, Runs = 0; bool bRepeat[22] = {}; FMouse28() { for (int32& M : Mark) M = -1; }
		// v0.33 mouse33 (-pfnomouse33): the man the right button leads with the ball, the way he was going, how long he carries on by himself; the right
		// button down; the man who is to slide when he gets there; whether the shot has a spot to go for
		int32 Drib = -1, Slide = -1; FVector2D DribDir = FVector2D::ZeroVector; float DribT = 0.f, SlideT = 0.f; bool bRHold = false, bAim = false; int32 Dribs = 0, Slides = 0, Lofts = 0;
	} Ms28;
	// v0.34 draw34 (PFDraw34.cpp, -pfnodraw34): the mouse game is played with lines drawn on the pitch, in the game's own close picture
	struct FPlan34 { int32 Kind = 0, To = -1; FVector2D At = FVector2D::ZeroVector; float Bend = 0.f; bool bLoft = false, bCross = false; };   // 1 to a man, 2 into space, 3 a shot, 5 he runs there with it
	struct FDraw34 { TArray<FVector2D> Pts; bool bOn = false, bFromMan = true, bAuto = false, bThink = false; int32 By = -1, Hover = -1, BendBy = -1, Turns = 0, Bent = 0; float K = 1.f, IdleT = 0.f, Bend = 0.f, LastT = 99.f, SlowT = 0.f, FastT = 0.f; FVector2D Pan = FVector2D::ZeroVector, LastFrom = FVector2D::ZeroVector; FPlan34 Last; } Dr34;
	static bool Draw34() { static const bool b = PF::Ship(TEXT("draw34")); return b; } bool Drawn34() const { return Setup.MouseTeam >= 0 && Setup.Mode35 != MD_Tac && (Setup.Mode35 != 0 || Draw34()); }
	// ---- v0.35 THE SEVEN GAME MODES (PFMode35.cpp; the screens are UPFModes). Nothing here runs with Setup.Mode35 at 0
	enum EMode35 : int32 { MD_None, MD_Arcade, MD_Pro, MD_Mgr, MD_Score, MD_Top, MD_Tac, MD_Tsu };
	struct FStep35 { int32 Kind = 0, From = -1, To = -1; FVector2D At = FVector2D::ZeroVector; float P = 1.f, Z = 0.8f; };   // 1 pass, 2 into space, 3 shot, 5 dribble
	struct FOrb35 { FVector2D At = FVector2D::ZeroVector; int32 Kind = 0; float T = 0.f; };
	struct FCut35 { int32 Kind = 0, By = -1, Kp = -1, Move = 0, Save = 0, Mash = 0; float T = 0.f, Pow = 0.f, G0 = 0.f, G1 = 0.f; bool bGoal = false, bDone = false, bMine = false; };   // 1 a special shot
	struct FMode35
	{
		float Real = 0.f, SwT = 0.f, CallT = 0.f; bool bGolden = false, bOver = false;
		int32 Fire = -1, Run = 0, RunBy = -1; float FireT = 0.f;                                                    // arcade: on fire
		int32 Seq = -1, Atk = 0, Res = 0, Kind = 0; float SeqT = 0.f, ResT = 0.f, LostT = 0.f; TArray<int32> Order, Mark;   // top goal: the ten chances. Res 1 goal 2 saved 3 off target 4 lost
		bool bAim = false, bShotSet = false; float ShotY = 0.f, ShotZ = 0.8f, ShotP = 0.f; int32 ShotBy = -1;         // where the shot goes
		bool bGuess = false, bGuessed = false; int32 Guess = -1, Zone = 1; float GuessT = 0.f;                        // your keeper: left, middle, right (as you see it)
		TArray<FStep35> Plan; bool bPlan = false; float ExT = 0.f, StepT = 0.f; int32 Turn = 0, PassRoll = 0, NStep = 0; bool bIssued = false; // tactical. PassRoll 1 it gets there, 2 it is cut out
		float Spirit[2] = { 40.f, 30.f }, Guts[2] = { 100.f, 100.f }, Haste[2] = { 0.f, 0.f }, Power[2] = { 0.f, 0.f }, Ice[2] = { 0.f, 0.f }, OrbT = 4.f, SupT = 0.f; TArray<FOrb35> Orbs; FCut35 Cut; int32 Got = -1, GotBy = -1; float GotT = 0.f;
		int32 LastOwn = -1, PrevOwn = -1, AssistBy = -1; float Rating = 6.f; int32 MyGoals = 0, MyAssists = 0, MyPass = 0, MyWon = 0, MyLost = 0; FString Say; float SayT = 0.f;   // be a pro
	} M35;
	bool Is35(int32 K) const { return Setup.Mode35 == K; } bool Quick35() const { return Setup.Mode35 == MD_Arcade || Setup.Mode35 >= MD_Score; } bool OneHalf35() const { return Quick35(); }
	int32 ProIdx35() const { return Is35(MD_Pro) && P.IsValidIndex(Setup.ProMan) ? Setup.ProMan : -1; } int32 Mine35() const { return Setup.MouseTeam >= 0 ? Setup.MouseTeam : 0; }
	float Tune35(int32 What, int32 Team) const;   // 0 how much quicker the man on the ball gets away, 1 how soon he shoots
	void ModeInit35(); void ModeFrame35(float Dt); void ModeStep35(float Dt); float ModeK35() const; int32 ModeView35() const; void ModeCam35(FVector2D& Target) const; bool ModeEnd35();
	float ShotOdds35(int32 Who, float Y, float Z) const; float PassOdds35(int32 From, FVector2D At, int32 To) const; void Shot35(FPFPlayer& Pl); void Pass35(FPFPlayer& Pl);
	void Stage35(int32 Atk, int32 Kind); void TopFrame35(float Dt); void TopNext35(); void TacFrame35(float Dt); void TacGo35(); bool TacHold35(FPFPlayer& Pl); int32 TacFrom35() const; void TsuFrame35(float Dt); bool TsuShot35(int32 Who); bool TsuDribble35(int32 Who); bool TsuTackle35(int32 Who); void TsuCut35(float Dt); bool ProCall35(); void ProStep35(); FString Man35(int32 I) const; void Say35(const FString& S, float T = 1.6f) { M35.Say = S; M35.SayT = T; }
	int32 DrawWho34() const; FPlan34 Plan34(int32 Who) const; void DrawInput34(float Dt, FVector2D Mouse, bool bL, bool bDown, bool bUp, bool bR, bool bRDown); bool DrawHold34(FPFPlayer& Pl); bool DrawRestart34(FPFPlayer& T, bool bFromRun); void Bend34(const FPFPlayer& Pl);
	static bool Mouse33() { static const bool b = PF::Ship(TEXT("mouse33")); return b; }
	float Pace33() const { static const float K = []{ float V = PF::Ship(TEXT("pace33")) ? 1.18f : 1.f; FParse::Value(FCommandLine::Get(), TEXT("pfpace="), V); return V; }(); return Setup.MouseTeam >= 0 && !Draw34() ? K : 1.f; }   // v0.33 (owner: "a little bit more fast-paced"): the mouse game
	bool Loft33(int32 From, FVector2D At, int32 Rec) const; bool Slide33(int32 I);
	bool Keeper33(const FPFPlayer& Pl, bool bHolds, FName& Take, int32& Fr, bool& bMir, float& Lift) const; UTexture2D* Keeper33Tex(const FPFPlayer& Pl, FName Take, int32 Fr, FVector2D& Uv0, FVector2D& Uv1, FVector2D& Pivot, float& Cell, FVector2D& Hand) const;   // PFKeeper33.cpp
	struct FScrMap { FVector2D TL = FVector2D::ZeroVector, VC = FVector2D::ZeroVector; float Zoom = 1.f, Persp = 0.f; } Scr28;   // how the last picture was drawn
	FVector2D ScreenOf28(FVector2D G) const; FVector2D GroundOf28(FVector2D S) const; int32 MouseWho28() const;
	void MouseInput28(float Dt, FVector2D Mouse, bool bL, bool bR, TCHAR Key, bool bSlow, bool bUp = false); bool MouseCarrier28(FPFPlayer& Pl, float Dt); bool MouseRun28(FPFPlayer& Pl, float Dt); void MouseSay28(const FString& S); float LaneRisk29(int32 From, FVector2D To, int32 Rec = -1) const; bool GoalSpot29(FVector2D G) const; int32 Nearest29(FVector2D G) const;
	// v0.29 the boards of the mouse game: how near (the wheel) and where; whether they are drawn the new way (-pfnoboard29)
	struct FBoard29 { float Z = 1.f, Want = 1.f, Slow = 0.f; bool bRep = false, bSeen = false, bGoal = false; FVector2D At = FVector2D::ZeroVector; } Bd29; void BoardTick29(float Dt);
	bool OnBoard29() const { static const bool b = PF::Ship(TEXT("board29")); return b && PFView28::Board(V28.N); }
	void Light29(UCanvas* C) const; FVector2D BallScreen29() const { return BallScreen29(Ball.Pos); } FVector2D BallScreen29(const FVector& W) const;
	FVector2D BallDrawn30 = FVector2D::ZeroVector; bool bBallDrawn30 = false;   // v0.30: where the ball was put on the screen this frame (in a keeper's hands too)
	bool Dive30() const { static const bool b = PF::Ship(TEXT("dive30")); return b && OnBoard29(); }   // v0.30: the dives of the mouse game
	bool DiveRight29(const FPFPlayer& K, float* OutAng = nullptr) const;
	bool GkMir29(const FPFPlayer& K, FName Pose) const;   // a keeper's standing drawing turned to face the play in this view
	static int32 BoardView; float BoardStep28(float Dt);   // test: -pfviewboard
	static int32 ViewOpt; FPFViewNow V28; FPFProjection ProjStd;
	void ViewStands(UCanvas* C, const FPFProjection& Pv, const FVector2D& TL, float Zoom, float ManScale, int32 Part, const FPFCrowdView& Crowd);
	const FPFProjection& SimProj() const { return V28.N ? ProjStd : Proj; }   // what the game works out from the drawings, it works out in its own picture, whatever the view
	void ViewTick(float Dt); bool ViewReset(); void ViewClamp(FVector2D& Target) const;
	static float CamDead;   // v0.11.3: the camera's dead zone, a fraction of the half screen
	// test diagnostics: 0 shots, 1 shot dist sum (dm), 2 saves (dive+standing), 3 AI tackles tried, 4 won, 5 slides, 6 lost on cut, 7 passes, 8 intercept/loose pickups, 9 shots inside 12 m
	static int64 Diag[72];   // (v0.10 bug pass: 48 own goals, 49 goals last touched by a keeper - they used to be added into 6 and 7 as x1000 / x100000, which made the per-match "lost on cut" and "passes" read 150 and 725)
	// v0.10 attack stats (sim): 0 possession ticks, 1 sum of the side's mean line height (cm, + = toward their goal), 2 sum of
	// width (cm), 3 runs seen (off-ball forward sprints near their line), 4 completed passes, 5 completed passes to a man on
	// a run, 6 passes received beyond the defence's line, 7 crosses, 8 crosses won by the crossing side, 9 sum of the
	// deepest-to-highest spread (cm), 10 AI runs started (in behind), 11 checking short, 12 channel, 13 overlap, 14 third man,
	// 15 recycled (passed back after no run was found), 16 ticks a team-mate was beyond the ball in the final third
	static int64 AtkDiag[24];
	// ---- v0.19 team brain (PFTeamBrain.cpp): the back line as one unit, marking, runs out of defence, the carrier's choices.
	// Ship state (-pfnobrain19 = v0.18.4's AI). DefDiag: what the side without the ball does, measured the same way for both
	// (sim): 0 ticks, 1 sum of the line's height (cm, the defenders' mean; + = their half); by where the ball is (our third,
	// the middle, theirs) 2/3, 4/5, 6/7 ticks and sums; 8 ticks three defenders stood in their own box with the ball outside
	// our third, 9 of these ticks; 10 sum of the depth from line to highest man (cm); 11 full-back runs past the ball in
	// their half, 12 possessions, 13 sum of the nearest man's distance to the carrier (cm), 14 ticks, 15 sum of ms a
	// full-back took to get back goal-side after the ball was lost, 16 of them; 17 full-back height in possession (cm) 18 ticks;
	// 19 goals after a ball over or through the line; 20 runs in behind tracked; 21 carrier passes by the brain, 22 carries
	static int64 DefDiag[32];
	static int64 AttDiag[56]; static int64 SideDiag[2][10];   // v0.19.2 the attack as the first advisor measured it: men in the box, the wings, the way out (PFATT in the sim)
	static bool AttackOn();
	static bool BrainOn();
	void DefenceStats(int32 Team, float Dt);
	struct FDefStat { float LostT = -1.f; bool bFbOut[22] = {}; bool bFbPast[22] = {}; int32 Had = -1; } DefSt[2];
	float LineX[2] = { -20.f, -20.f };          // the back line's height now (metres from halfway, + = their half)
	int32 MarkOf[22] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };                           // who each man has picked up (-1 nobody)
	float LostT[2] = { 99.f, 99.f }, WonT[2] = { 99.f, 99.f };   // seconds since the side lost / won the ball
	int32 LastPossTeam = -1;
	int32 LastPassFrom = -1; float LastPassAge = 99.f, CarryAge = 0.f; int32 CarryBy = -1;   // the last AI pass, and how long the man on the ball has had it
	// what the side was sent out to do, as it stands now: pushed up or pulled back from the pad, and a computer side's own
	// answer to the score and the clock (TacticsTick, twice a second)
	const FPFTactics& TacOf(int32 Team) const { return Team == Setup.MouseTeam && Ms28.Mood != 1 ? Ms28.MoodT : bTacLive ? TacLive[Team] : Team == 0 ? Setup.Home.Tac : Setup.Away.Tac; }
	FPFTactics TacLive[2]; bool bTacLive = false; float TacT = 0.f;
	// v0.19.4 the opening shot (PFOpen19.cpp, switch opening19)
	void Dress24();
	bool HoldsIt24(int32 I) const { return bKeeperHands && Ball.Owner == I; }   // v0.23.2: the ball is in this keeper's hands   // v0.23.2: the men in the kits Setup says
	void ReKickoff() { if (Phase == EPFPhase::PreKick) PlaceForKickoff(KickoffTeam); }   // v0.19.4: the tactics changed on the kick-off screen
	float SpZoom = 1.f;   // v0.19.4: the camera pulls back a fifth while a corner is taken, and eases in again
	float OpenT = -1.f; bool OpeningNow() const; void OpeningStart(); bool OpeningStep(float Dt, const FPFPadInput& Pad); bool OpeningCam(FVector2D& Cam, float& Zoom, float ScreenH) const;
	int8 Mood[2] = { 0, 0 }; float MoodToast = 0.f;                  // -2 everybody back .. +2 everybody up; the HUD says so for a moment
	void TacticsTick(float Dt);
	void Push(int32 Team, int32 D);                                  // the d-pad in play
	static const TCHAR* MoodName(int32 M);
	static void Assign(const TArray<const FPFPlayerSetup*>& Men, const FString& Form, int32 Who[11]);   // who plays where when the formation changes
	static void Reform(TArray<FPFPlayerSetup>& XI, const FString& Form);
	void SlotMen(int32 Team, int32 Out[11]) const;                   // the player (index) at each place of the side's formation
	void ApplyTactics(int32 Team, const FString& Form, const FPFTactics& T, const FPFOrders O[11]);   // from the pause menu
	int32 SlotMan[2][11] = { { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 }, { 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21 } };
	float WantLineX(int32 Team) const;                               // where the line should be for this ball
	void BrainTick(int32 Team, float Dt);                            // once a step before the side's men move
	FVector2D DefenceSpot(const FPFPlayer& Pl) const;                // a man's place without the ball
	bool BrainMark(FPFPlayer& Pl, FVector2D& Target, float& Urgency); // the man he has picked up, or the line
	float PressCost(const FPFPlayer& Pl, float D2) const;            // who goes to the ball: the line is not broken lightly
	bool BrainRuns(int32 Team, const FPFPlayer& C);                  // full-backs, late midfield runs
	float ThreatAt(int32 Team, FVector2D At) const;                  // how good the ball is there for that side (0..~0.4)
	float GroundPassP(const FPFPlayer& From, const FPFPlayer& To, FVector2D Aim, float& OutRoom) const;
	// v0.27 play27 (PFPlay27.cpp): what the computer's man on the ball may try, and the scorer on the grass
	uint8 Idea27[2] = { 0, 0 }; float IdeaEnd27[2] = { -1.f, -1.f }; static int64 Play27N[8];   // tried: take-on, cut-back, early ball, switch, drive, (bought)
	bool Play27(FPFPlayer& Pl, float Near, float DG); bool Play27Move(FPFPlayer& Pl, float Dt);
	int32 Celeb27() const; float Celeb27Len(FName Clip) const; float Celeb27Flat(const FPFPlayer& Pl) const; void GoalFilm27(float Dt); FName Celeb27Stand(const FPFPlayer& Pl, const FPFSpriteSet& S) const; FName Celeb27Pose(const FPFPlayer& Pl, const FPFSpriteSet& S) const;
	bool BrainCarry(FPFPlayer& Pl, float Near);                      // pass, switch it or carry it: true = he has decided
	int32 AtkPrevOwner = -1; bool bAtkFlight = false; int32 AtkCrossTeam = -1;
	void AttackStats(int32 Team, float Dt);      // stadium pixels -> screen pixels at 1080p (options: near / medium / far)
	static constexpr float BallDrawK = 0.56f;      // v0.10: drawn ball = 16 x this sprite pixels (was 0.72)
	static constexpr float PlayerHeightM = 1.82f;   // the sprite figure (64 px tall) is drawn at this real height
	static inline bool bOldAnims = false;   // v0.9.9: -pfoldanims draws the v0.9.7 poses instead of the approved animations
	static float HeightScale;
	// v0.11.4: the pad side's red crosses: a slide that should be a foul costs one; with three, the next slide that reaches
	// a man or his ball is a foul for certain
	int32 FoulX = 0; float FoulXT = 0.f;
	static float GameSpeed;
	static float NormalSpeed;   // v0.21.1: 0.656 (owner: "20% slower"; -pfnospeed21: 0.82). v0.11.4 (owner: "slowed down a little bit"; was 0.89): the default GameSpeed (Options GAME SPEED: SLOW 0.74, NORMAL, FAST 0.95); tests always run at it     // sim seconds per real second: 0.85 matches ISS Deluxe's on-screen pace at half-size players (v0.6 footage study)   // drawn heights (people, ball flight, goals) vs the stadium's projection: 0.5 = owner's "half the size" (v0.4)
	float Highlight = 0;
	float HitStop = 0, ShakeT = 9.f, ShakeAmp = 0;
	// v0.9.8 pass power bar (owner: "if I tap it, it's a very short pass to the closest player. But the longer I hold it,
	// the further the ball will travel to a different player"): A / Y held fill it; the charge picks the distance
	// (ISS study numbers: it fills in 0.45 s like the shot; under 0.12 s is a tap = the nearest man that way; then
	// 12 .. 42 m; the ball goes on release, or by itself when the bar is full)
	static constexpr float PassTapT = 0.18f;    // released sooner: a tap
	static constexpr float PassFullT = 0.45f;   // seconds from the press to a full bar
	static constexpr float PassMinD = 8.f;     // A: the distance the bar asks for just past a tap ..
	static constexpr float PassMaxD = 42.f;     // .. and full
	static constexpr float ThroughMinLead = 5.f;   // Y: how far ahead of the runner the ball is played, just past a tap ..
	static constexpr float ThroughMaxLead = 24.f;  // .. and full (a tap: 5.5 m, slipped in)
	float PassCharge = 0.f;          // the bar, 0..1 (HUD)
	bool bPassCharging = false;      // A or Y held with the ball (or one on its way)
	bool bPassChargeThrough = false; // it is Y's bar (through ball)
	bool bPassChargeLob = false;     // v0.10: it is X's bar (cross / lofted ball): fills in CrossFullT
	// v0.10 cross bar (owner: "the longer you hold it, the higher the ball goes and the further it goes to a player. If
	// you just tap it, it'll go to the nearest player"): a tap is a low ball to the nearest man on the aim line, then head
	// height to the middle man, and a full bar a high hanging ball to the farthest man (far post or the far winger)
	static constexpr float CrossFullT = 0.5f;
	static constexpr float CrossMidT = 0.30f;   // the bar's second tick (head-height balls below it, high ones above)
	float PendLobHoldT = 0.25f;                 // the released X hold, buffered with BufLob
	float BarFullT() const { return bPassChargeLob ? CrossFullT : PassFullT; }
	float CrossChargeFor(float Held) const { return FMath::Clamp((Held - PassTapT) / (CrossFullT - PassTapT), 0.f, 1.f); }
	int32 PadCrossPick(const FPFPlayer& From, FVector2D Aim, float Held, FVector2D& OutPt) const;
	void SetCross(FPFPlayer& Pl, FVector2D Target, float C, bool bTap);
	float PassHoldT = 0.f;           // seconds held
	float PendHoldT = 0.f;           // the released hold, buffered with BufPass / BufThrough until the ball is at his feet
	int32 ChargeOwner = -1;          // who was controlled when it started (a switch cancels it)
	int32 PassPick = -1;             // live: who the bar and the stick pick right now (HUD ring), -1 = into space
	FVector2D PassPickPt = FVector2D::ZeroVector;   // live: where a ball into space / a through ball would go
	float PassPickT = 0.f;           // through: seconds until the next re-pick (it is costly)
	float PassDistFor(float Held) const { return PassMinD + (PassMaxD - PassMinD) * FMath::Clamp((Held - PassTapT) / (PassFullT - PassTapT), 0.f, 1.f); }
	float ThroughLeadFor(float Held) const { return Held < PassTapT ? 5.5f : ThroughMinLead + (ThroughMaxLead - ThroughMinLead) * FMath::Clamp((Held - PassTapT) / (PassFullT - PassTapT), 0.f, 1.f); }
	// v0.9.8 the pad's choices (tests read them too): the receiver for a pass along a world direction with A held HoldT
	// seconds (-1 = none near the line: OutSpace is where it is played), and the runner and space for a through ball
	int32 PadPassTarget(const FPFPlayer& From, FVector2D Aim, float Held, FVector2D& OutSpace) const;
	int32 PadThroughPick(const FPFPlayer& From, FVector2D Aim, float Held, bool bLoftOnly, FVector2D& OutPt, float& OutT) const;
	float PadShotQ = -1.f;   // v0.9.6: the quality of the pad's shot being struck (0 scuffed .. 1 perfect), -1 none
	FString LastShotNote;    // v0.9.6: "far post, good" etc. (tests, captures)
	// ---- v0.16 shooting (owner: "a 95 overall player is having a hard time scoring on a 60 overall goalkeeper", "pick our
	// spot: left side of the goal, middle, or right side", "more variety, higher shots, power shots, finesse shots")
	enum EPadShot : uint8 { PS_Basic, PS_Power, PS_Finesse, PS_Chip };
	uint8 PadShotType = PS_Basic;     // the pad's shot being struck (Kick reads it)
	float PadShotZ = -1.f;            // the height it is struck to cross the goal line at (-1: the old rise)
	float PadShotCurl = 0.f;          // a finesse shot's bend (m/s2, + = left of its line)
	int8 PadBeats = -1;               // the contest's roll for the shot being struck: 1 beats the keeper, 0 he can save it, -1 none
	float PendShotCurl = 0.f;         // Kick: the bend handed to the ball after the common tail
	bool ShotRebound = false; float ShotFromD = 0.f;   // sim: the last shot came off a save or a block; from how far
	static inline float AIBeatK = 0.15f;   // the AI's contest scaled: AI v AI 3.9 goals a match at 0.15 (3.3 before v0.16), 4.3 at 0.35 (-pfaibeat=)
	static inline float AIRateW = 0.7f;  // ... and how much the shooter-v-keeper rating gap counts in it (-pfairatew=; the pad's: 1.1)
	float LastBeatP = -1.f;           // tests: the chance the last shot was given of beating the keeper
	int32 LastShotZone = 2;           // tests: -1 / +1 a post (world y), 0 the middle, 2 auto
	static float ShotBeatP(float Sq, float Kq, float Pf, float Pace, float Q, float Dist, float W = 1.10f);   // the shooter-v-keeper contest
	float KeeperQ(int32 ShooterTeam) const;                                                  // the keeper he faces, 0..1
	void ShotContest(FPFPlayer& Pl, FVector& V, const FVector2D& From, bool bHeader);          // v0.18 PFGkSave.cpp: any shot but the pad's strike
	void PadShoot(FPFPlayer& H, const FPFPadInput& Pad, FVector2D RawDir, FVector2D AimDir, bool bFirstTime);
	// ---- v0.16 anticipation (owner: "on rebounds, allow us to strike the ball before the ball gets to us ... charge up,
	// because the game knows the ball is going to get to our feet"): the ball's path ahead, who gets to it first, and the
	// pad's man's strike pressed and charged before it arrives (played first time as it reaches him)
	TArray<FVector> PathPos;          // the loose ball's predicted positions every PathDt (BallPhysics' own free flight)
	static constexpr float PathDt = 1.f / 30.f;
	void PredictBall();
	FVector BodyDeflect(const FVector& V, FVector2D Body);         // a shot glancing off a body (readable, not a random fan)
	FVector KeeperSpill(const FVector& V, const FPFPlayer& K);     // a spilled shot: back out, away from the middle of his goal
	bool InterceptFor(const FPFPlayer& Pl, FVector2D& OutAt, float& OutT, float React = 0.12f, float MaxZ = 1.05f) const;
	bool PadAnticipates(const FPFPlayer& H, FVector2D& OutAt, float& OutT) const;
	uint8 ShotKindLive = 0;           // HUD: the shot B would strike now (0 shot, 2 finesse, 3 chip; a full bar reads POWER)
	bool bPreShot = false;            // B pressed with the ball on its way to him: the shot is charging (or queued)
	bool bPreShotHeld = false;        // ... and B is still held
	float AntT = 99.f; FVector2D AntAt = FVector2D::ZeroVector;   // HUD / tests: the meeting point and when
	int32 PT_FirstTime = 0, PT_FirstTimeShots = 0;   // tests: first-time strikes played
	// ---- v0.16 dribbling (owner: "when I go left and then go right, it perfectly reads me every time"): defenders read the
	// man on the ball from where he was a moment ago (their reaction lag, longer the better he is than them)
	TArray<FVector2D> CarHistP, CarHistV; int32 CarHead = 0, CarOwner = -1;
	float DefLag(const FPFPlayer& Def, const FPFPlayer& Atk) const;
	FVector2D SeenBall(const FPFPlayer& Def, float Lead) const;
	static float DribbleSkill(const FPFStats& S);
	static float DefendSkill(const FPFStats& S);
	static float ClassGap(const FPFStats& Atk, const FPFStats& Def);   // the class gap on the ball, small gaps left out
	static inline float ReadDead = 0.15f;      // the class gap that does not count (-pfreaddead=)
	static inline float ReadLagK = 0.6f;       // the read lag per unit of gap past it (-pfreadlag=)
	static inline float ReadTackleK = 1.2f;    // the tackle and nick odds per unit of gap past it (-pfreadtackle=)
	static inline float AIDuelK = 0.35f;       // the share of it between two AI men (-pfaiduel=)
	float DuelK(const FPFPlayer& Carrier) const;
	// ---- v0.16 the goal (owner: "I want to see the ball in the net for at least 2 seconds before cutting away")
	static constexpr float GoalNetHold = 2.4f;
	float GoalHoldLogged = -1.f;
	// ---- v0.16 keeper dives: the take drawn by the shot's height, reach and pace (dramatic at full stretch), never twice running
	FName PickDiveTake(const FPFPlayer& K, bool bHigh, float Z, float Frac, float Speed, bool bOneHand);
	// ---- v0.17 -pfgkdive2: the dive's take (PFPresent's choice) when it carries a ground path, its first-tick set-up, where
	// he is along it (PFMatch.cpp), and sprite texels on screen as metres on the ground
	const FPFAnim* Dive2Take(const FPFPlayer& Pl, FName* OutTake = nullptr) const;
	const FPFAnim* Dive2Begin(FPFPlayer& Pl);
	void Dive2Stance(FPFPlayer& K) const;   // at the dive's start, before StartClip: the stance he is drawn in now
	void DiveMeetBall(FPFPlayer& K, const FPFAnim& A) const; float DiveLiftNow(const FPFPlayer& K) const;   // v0.19.5
	FVector2D Dive2Pos(const FPFPlayer& Pl, const FPFAnim& A, bool bRaw = false) const;   // bRaw: without the goal line's hold
	FVector2D Dive2Ground(const FPFPlayer& Pl, const FVector2D& Tex) const;
	FName LastDiveTake[2];
	void RoundTests(const FString& Which);   // v0.16 -pfroundtest (PFBallTest.cpp)
	// v0.9 turf and dust kicked up by slides and keeper landings (owner: "it's really hard to see how the slide tackles are looking")
	struct FDust { FVector Pos, Vel; float T = 0, Life = 0.5f; int32 Kind = 0; };
	TArray<FDust> Dust;
	void SpawnDust(FVector2D At, FVector2D Dir, int32 N, float Speed);
	// v0.9 crowd reactions: +1 cheering (home goal / home fans), -1 "no!" (a goal against, a near miss), seconds left
	int32 CrowdMood = 0; int32 CrowdTeam = 0; float CrowdT = 0;   // v0.9 impact: a few frames' freeze and a camera kick when a shot is struck
	TArray<FName> Sfx;         // sound cues raised this frame (the flow plays and clears them)
	FLinearColor CardColor = FLinearColor::Yellow;   // the card the referee is holding up (while his ref_card clip plays)       // >0 while something worth watching happens (manage mode slows down and shows sprites)

	// ---- v0.10 set pieces (PFSetPiece.cpp). Owner: "an orange arrow on the ball ... left of the field, right of the field,
	// middle ... how high do we want the kick, high, medium, low, and then how much power is up to us" and, for throw-ins,
	// "arrows and lines on the ground to see where we're about to throw the ball". The pad's taker turns a small arrow at the
	// ball with the left stick, picks the height with Y (higher) / X (lower) or the right stick, holds B (or A) to fill the
	// bar and lets go to strike. A tap of A plays it short to the ringed man. AI takers keep their own routine.
	enum : int32 { SPLow = 0, SPMed = 1, SPHigh = 2 };
	static constexpr float SPFullT = 0.8f;   // seconds from the press to a full set-piece bar
	bool bSPAim = false;                     // the pad's man is lining one up (drawing, HUD)
	FVector2D SPDir = FVector2D(1, 0);       // the arrow (world, unit)
	int32 SPHeight = SPMed;
	float SPCharge = 0.f;                    // the bar 0..1
	bool bSPCharging = false;
	float SPHoldT = 0.f;
	int32 SPPick = -1;                       // the team-mate it will reach (ring), -1 none
	FVector2D SPLand = FVector2D::ZeroVector;   // where it comes down (throw-in line end, landing mark while charging)
	bool bSPShot = false;                    // free kick / penalty: the arrow is on goal (a shot)
	EPFRestart SetPieceKind() const { return Restart; }
	// the last set piece the pad's man struck (tests): kind, arrow, height step, power, launch velocity, receiver, landing
	struct FSPLast { int32 Kind = -1; FVector2D Dir = FVector2D::ZeroVector; int32 Height = 0; float Power = 0; FVector Vel = FVector::ZeroVector; FVector From = FVector::ZeroVector; int32 Receiver = -1; FVector2D Land = FVector2D::ZeroVector; bool bShot = false, bShort = false; int32 N = 0; } SPLast;
	// test hook: a restart of this kind for Team at Spot (-1 kinds: none), as a foul / the ball going out would place it
	void TestRestart(EPFRestart Kind, int32 Team, FVector2D Spot);
	FVector2D TestRestartSpot(EPFRestart Kind, int32 Team, int32 Variant) const;

private:
	bool bSPReleased = false, bSPByA = false, bSPShort = false; float SPIdleT = 0.f, SPPower = 0.f; int32 SPLookStep = 0;
	int32 SPDemoN = 0; float SPDemoT = 0.f; int32 SPShotsTaken = 0;
	FVector2D SPTarget = FVector2D::ZeroVector;   // throw-in: the point the throw is aimed at when released
	bool bSPLaunch = false;                       // FireKick: the pad's set piece is the kick being struck (SetPieceLaunch sets the flight)
	bool bSPHandsDone = false;
	TMap<FName, bool> ThrowBehind;   // v0.16: throw-in frames ("dir/take_fNN") whose ball is drawn behind the body
	void SetPieceBegin(FPFPlayer& T);
	bool SetPieceHuman(FPFPlayer& T, const FPFPadInput& Pad, float Dt, bool bGKGo);
	void SetPieceGo(FPFPlayer& T);
	void SetPieceLaunch(FPFPlayer& T);
	void SetPiecePreview(const FPFPlayer& T);
	void SetPieceMates(float Dt);
	bool SetPieceAutoPad(float Dt, FPFPadInput& In);
	void SetPieceDemo(float Dt, FPFPadInput& In);
	FVector2D SPClampDir(FVector2D D) const;
	int32 SPMateNear(FVector2D At, float MaxD, int32 Team, int32 Except) const;
	int32 SPShortPick(const FPFPlayer& T) const;
	FVector SPPlanVel(const FPFPlayer& T, FVector From, int32 Height, float Power, bool bShot, FVector2D Dir, FVector2D* OutLand) const;
	FName SetPiecePose(const FPFPlayer& Pl) const;
	void SetPieceHands();
	void DrawSetPiece(UCanvas* C, TFunctionRef<FVector2D(float, float, float)> W2S, float SpriteScale);

private:
	friend class UPFModes; friend class UPFFlow;   // v0.26: the sounds are placed by where the ball is on the screen (PFAudio26.cpp)
	FPFProjection Proj;
	PF::FRng Rng;
	TArray<FPFSpriteSet> Sets;
	TMap<FString, int32> SetIndex;
	TObjectPtr<UTexture2D> Stadium = nullptr;
	TObjectPtr<UTexture2D> BallTex = nullptr;
	TObjectPtr<UTexture2D> ShadowTex = nullptr, RingTex = nullptr, CursorTex = nullptr;
	struct FGoalLayer { TObjectPtr<UTexture2D> Tex = nullptr; FVector2D XY, WH; };
	FGoalLayer GoalShadow[2], GoalRear[2], GoalFront[2];
	TObjectPtr<UMaterialInstanceDynamic> PitchMid = nullptr;
	TObjectPtr<UMaterialInstanceDynamic> PitchMidV = nullptr, PitchMidB = nullptr; TSharedPtr<FPFStadium3D> StadiumV; TMap<int32, TSharedPtr<FPFStadium3D>> StadiumVs; void ViewReady30(); FPFStadium3D::FSlice Slice30;   // v0.28: a view's grass and stands
	TObjectPtr<UMaterialInstanceDynamic> StadiumMid = nullptr;   // M_PFStadium: the owner's stadium art, sharp-bilinear (even pixels at 6.24x)
	FPFStadium3D Stadium3D;                    // v0.9.8: the 3D ground round the 2D pitch (PFStadium3D.cpp)
	bool bStadium3D = true;                    // false with -pfoldstadium: the v0.9.7 painted plate
	TObjectPtr<UTexture2D> FanTex = nullptr;   // the owner's ISS Deluxe supporters (GameData/Fans/fans.png: 20 fans, seated row + standing row)
	TArray<FIntVector> Fans;                   // this stadium's seats: atlas x, y (the hips) and which fan (Tools/pipeline/fans.py)   // M_PFPitch: dithered grass + markings, drawn over the plate's grass
	FLinearColor PitchTint = FLinearColor::White;
	float PitchX0 = 57.f, PitchY0 = 34.5f;
	TMap<uint64, TObjectPtr<UMaterialInstanceDynamic>> Mids;

	int32 Half = 1;
	float HalfT = 0;            // real seconds into the half
	float PhaseT = 0;
	EPFRestart Restart = EPFRestart::Kickoff;
	int32 RestartTeam = 0;
	FVector2D RestartSpot;
	int32 RestartTaker = -1;
	// v0.11.4: the ball is out (GoOut / OutStep): at a throw-in OutTaker fetches it and carries it to the line
	int32 OutTaker = -1, OutForced = -1; bool bOutCarry = false; float OutGrabT = 0.f;
	void GoOut(); void OutStep(float Dt, const FPFPadInput& Pad);
	int32 KickoffTeam = 0;
	int32 FirstKickoffTeam = 0;
	float Accum = 0;
	// v0.25.1 smooth25 (PFFrame25.cpp), drawing only: the men, the officials and the ball between their last two steps; the replay between two of its pictures
	struct FSmooth { FVector2D Pos; EPFAct Act; FName Clip; float ActT; };
	TArray<FSmooth> SmWas, SmReal, SmSet; FVector SmBall = FVector::ZeroVector, SmBallReal = FVector::ZeroVector; bool bSmHave = false, bSmIn = false; int32 ReplayNext = -1; float ReplayF = 0.f;
	void SmoothKeep(); bool SmoothIn(); void SmoothOut(); void SmoothReplay(bool bIn);
	struct FSmoothDraw { FPFMatch& M; bool b; explicit FSmoothDraw(FPFMatch& In) : M(In), b(In.SmoothIn()) {} ~FSmoothDraw() { if (b) M.SmoothOut(); } };
	FPFPadInput PendPad;          // presses seen on frames that ran no 120 Hz step (high frame rates), kept for the next step
	float BufPass = 0, BufLob = 0, BufThrough = 0, BufShoot = 0;   // input buffer (s left): a press counts if the player can act soon after
	float StuckT = 0;
	// ---- Laws of the Game (v0.7)
	bool bKeeperHands = false;    // the ball's owner is a keeper holding it in his hands (only inside his own penalty area)
	float HoldT = 0;              // seconds he has held it: over 8 = corner kick to the opponents (Law 12, 2025/26)
	uint32 OffsideMask = 0;       // players caught offside when a team-mate last played the ball (bit = player index)
	int32 OffsideTeam = -1;
	bool bNoOffsideKick = false;  // the next kick is a throw-in, corner or goal kick (no offside from those)
	bool bIndirectFK = false;     // the pending free kick is indirect (offside, back-pass, impeding the keeper)
	bool bIndirectLive = false; int32 IndirectTaker = -1;   // an indirect free kick nobody else has touched yet
	TArray<int32> Wall;           // defenders lined up 9.15 m from a free kick
	TArray<int32> ThrowCands;     // throw-in: the three nearest team-mates the human can pick from
	int32 ThrowPick = 0;
	float NetHitT[2] = { 9.f, 9.f }, NetHitV[2] = { 0.f, 0.f };
	float AfterT = 9.f;            // aftertouch (ISS): seconds since the pad's player struck a shot, cross or set piece
	int32 LastShotTeam = -1;

	int32 SpriteFor(const FString& Id);
	void RefereeChangeKit();                  // v0.10.3 (play test E01): officials' shirts recoloured when a side's kit is dark
	int32 RefKit = 0;                         // 0 black (the art), 1 yellow, 2 green, 3 red
	int32 ClubSpriteFor(const FString& Id);   // no stand-in: -1 when that club set isn't built
	int32 AttackDir(int32 Team) const;    // +1 attacks +x
	void KeeperViews();                  // v0.15: front or back takes by the goal a keeper defends
	FVector2D GoalCentre(int32 Team, bool bOpponents) const;
	void PlaceForKickoff(int32 KickTeam);
	void PlaceForRestart();
	void Step(float Dt, const FPFPadInput& Pad);
	void HumanControl(float Dt, const FPFPadInput& Pad);
	void TeamAI(int32 Team, float Dt);
	void KeeperAI(FPFPlayer& K, float Dt);
	void CarrierAI(FPFPlayer& Pl, float Dt);
	void MovePlayers(float Dt);
	void MoveOfficials(float Dt);
	void MoveManagers(float Dt);
	void BallPhysics(float Dt);
	void Possession(float Dt);
	void CheckOut();
	void StartClip(FPFPlayer& Pl, FName Clip, EPFKick Kick = EPFKick::None);
	void FireKick(FPFPlayer& Pl);
	void Kick(FPFPlayer& Pl, EPFKick Type, FVector2D Target, float Power, int32 Receiver = -1);
	int32 BestPassTarget(const FPFPlayer& From, FVector2D Dir, bool bThrough) const;
	int32 BestPassTargetCone(const FPFPlayer& From, FVector2D Dir, bool bThrough, float MinCos) const;
	// v0.9.4 through balls: the space to play it into (the longest lead the runner wins against every defender), the
	// runner's time to get there, his burst, and the point on the ball's path he runs to
	FVector2D ThroughSpace(const FPFPlayer& From, const FPFPlayer& R, float& OutRunT) const;
	float RunnerSpeed(const FPFPlayer& R, bool bWithBoost) const;
	float ThroughBoostFor(const FPFPlayer& R) const;
	FVector2D ThroughMeet(const FPFPlayer& R, float* OutT = nullptr) const;
	FVector2D MeetPoint(const FPFPlayer& R, float* OutT = nullptr) const;   // v0.14: where he meets a pass on its real path
	float PassArrive(float D, bool bPad) const;   // v0.14: the pace a pass of D metres is weighted to reach its man at
	float ThroughPace(const FPFPlayer& R, float Dist, float T) const;
	// v0.9.8: the race for one point (the first moment a defender or keeper can reach the ball against the runner);
	// false when a lofted ball would be blocked at the passer's feet
	bool ThroughRace(const FPFPlayer& R, FVector2D BallP, FVector2D Pt, bool bLoft, float& OutMargin, float& OutTr, float& OutTf, float* OutWait = nullptr) const;
	float PendThroughT = 0.f;
	mutable bool bRaceShape = false;   // v0.9.8: ThroughRace for the pad's pick (only the two nearest defenders chase)
	bool bPendSpace = false;          // v0.9.8: the pad's pass goes into space along the stick (no guide)
	bool bPadThroughFixed = false;    // v0.9.8: the pad chose the through ball's space already (PadThroughT is its timing)
	float PadThroughT = 0.f;
	float PendPassCharge = -1.f;      // v0.9.8: the pad's bar for the pass being struck (pace), -1 none
	// v0.9.8 goal kick (owner: "the keeper steps back about four steps, then runs up and kicks when the button is
	// pressed"): -1 off, else seconds into the routine; the queued long kick and where the stick aimed it
	float GKT = -1.f, GKRunT = -1.f; bool bGKQueued = false; FVector2D GKLine = FVector2D(1, 0), GKAim = FVector2D::ZeroVector;
	// v0.10 bug pass: the penalty just struck - the side the keeper guessed (-1 / 0 stay / +1, world y) and the side it went;
	// PenShotT >= 0 while it is on its way (KeeperAI dives where he guessed)
	int32 PenGuess = 0, PenWent = 0; float PenShotT = -1.f;
public:
	void BallTests();   // v0.14 -pfballtest (PFBallTest.cpp)
	mutable float DbgThroughMargin = 0, DbgThroughRun = 0, DbgMaxM = 0;   // test: the chosen space's predicted margin over the defence and the runner's time
	// ---- v0.18 match-ball (PFBallPlay.cpp; each a ship-state switch, PFBallPlay.h): the ball stays in the net, a tap finds the close
	// man, every kick leaves on its drawn contact frame (first-time strikes timed to the ball), crosses met by a header
	bool NetKeep(float Dt);                                  // BallPhysics: the ball in the net after a goal (true: handled)
	void BallPlayStep(float Dt);                             // the top of Step: the net, cross and kick-timing watches
	void SyncNote(const FPFPlayer& Pl, EPFKick Type, FVector2D Aim, int32 Receiver);     // Kick: the gap between the drawn contact and the ball leaving
	float ContactAt(const FPFPlayer& Pl) const;              // game seconds into his clip at which its contact frame is drawn (-1 none)
	bool PadStrikeDefer(FPFPlayer& H);                       // the pad's kick leaves on its contact frame, not on the press
	void PadKickDone(const FPFPlayer& Pl);                   // FireKick: the deferred kick's pad state cleared
	bool PlanStrike(FPFPlayer& H, const FPFPadInput& Pad, FVector2D RawDir, FVector2D AimDir);   // HumanControl: first-time strikes timed to the ball
	void StrikeStep(float Dt);                               // after MovePlayers: planned strikes meet the ball; headers planned
	void StrikeNow(FPFPlayer& Pl);                           // a strike that must go now: drawn from its contact frame
	bool StrikeArrival(const FPFPlayer& Pl, float& OutT, float& OutZ, FVector2D& OutAt, bool bHead, float* OutReachT = nullptr) const;
	bool StrikeInReach(const FPFPlayer& Pl, bool bHead) const;
	void StrikeFire(FPFPlayer& Pl);
	void StrikeCancel(FPFPlayer& Pl);
	void PlanHeaders(float Dt);
	// v0.19.3 on the ball (PFOnBall.cpp)
	static bool BallOn(); static int64 BallDiag[24]; int32 KickN = 0; bool bSaveBig = false; float TopSlowT = 0.f, TopSlowCool = 0.f;
	float SaveRoom(const FPFPlayer& K, float T) const;
	bool AimShot(FPFPlayer& Pl, const FVector2D& From, const FVector2D& Target, float Power, FVector& V, float& OutCurl, FVector2D& OutOff);
	bool AimHeader(FPFPlayer& Pl, const FVector2D& From, const FVector2D& Target, int32 Receiver, FVector& V);
	FLinearColor SideColour(int32 Team) const;   // v0.19.3: the radar's dots: the shirt he wears, told apart from the other side's
	void RivalJumps(const FPFPlayer& Pl, FVector2D At); bool TripFoul(FPFPlayer& Off, FPFPlayer& Vic); bool bSoftFoul = false;
	FVector PunchWay24(const FPFPlayer& K); bool KeeperFling24(FPFPlayer& K, float Off, float Z, float TimeTo);   // PFKeeper24.cpp
	static bool Fix26(); void DropPresses26(); void AfterStep26(int32 KicksBefore); void SentOffLast26(int32 Team, const FVector2D* Slots, int32 Who[11]) const; int32 ShotBy26 = -1;   // v0.26 match26 (PFMatch26.cpp)
	int32 StepTouch = -1, StepKind = 0; bool MatesBall24() const;   // v0.24 savetag24: who had played it as this step began
	static bool Quick24(); bool MateFirst24(const FPFPlayer& K, float TimeTo) const; int32 Rank24(const FPFPlayer& Pl) const; FVector2D Apart24(const FPFPlayer& Pl, FVector2D Wish) const; void ApartPush24(float Dt); void DiveStop24(); void Audit24();
	static bool ChestLow24(); void ChestFace24(float Dt); FVector2D ChestDir = FVector2D::ZeroVector;
	float ChestAge = 9.f;   // v0.24 chestlow24: seconds since it came off the pad's man's chest
	FName ChestPose24(const FPFPlayer& Pl, const FPFSpriteSet& S) const;
	struct FMeet24 { FVector2D At = FVector2D::ZeroVector; int32 Key = -1; }; FMeet24 Meet24[64];   // v0.24 steady24: where each man has settled to meet this ball
	void MeetHold24(const FPFPlayer& Pl, FVector2D& At, float& T, float React, float MaxZ);
	int32 Job24[2][6] = { { -1, -1, -1, -1, -1, -1 }, { -1, -1, -1, -1, -1, -1 } };   // v0.24 steady24: who had the job last tick: press, cover, loose ball, the two who show, the third man
	void SteerAudit(const FPFPlayer& Pl, FVector2D Wish, float Dt);
	void PoseAudit(const FPFPlayer& Pl, FName Pose, uint8 Dir, int32 N);   // test only: -pfposeaudit
	void HeadTarget(FPFPlayer& Pl); void PlanFirstTime(); bool SaveBehind(const FPFPlayer& K);
	// v0.21.1 full control (PFControl.cpp; owner: "anytime the ball is loose in the air, the game is not making decisions for us. We
	// have to click buttons to engage"): nobody on the pad's side strikes a loose ball unless a button asks for it
	bool HandsOff(const FPFPlayer& Pl) const; bool PadAsks() const; void PadHeadAim(FPFPlayer& H); void AirControl(float Dt); bool ChestDown(float Dt);
	FVector2D PadRaw = FVector2D::ZeroVector, PadAim = FVector2D(1, 0); float AirSwT = 0.f; int32 HandsOffN[4] = { 0, 0, 0, 0 };
	bool CrossBall() const;                                  // a lofted ball in flight (a cross, a corner, a lob)
	FVector2D CrossMeet(const FPFPlayer& R, float* OutT = nullptr) const;   // where he meets it at head height (else lower)
	FVector2D ReceiveAt(const FPFPlayer& R) const;           // TeamAI: where the man a ball is meant for goes to meet it
	float AntMaxZ(const FPFPlayer& H) const;                 // PadAnticipates: how high a ball he may meet (a cross: his head)
	int32 CrossReceiver(const FPFPlayer& From, FVector2D Pt) const;   // the pad's cross with nobody on the aim line: who attacks it
	float HeadWinP(const FPFPlayer& Pl, float Base) const;   // Possession: the chance he wins a header (a cross meant for him: better)
	void CrossShape(const FPFPlayer& Pl, FVector2D& Target, float& Peak) const;   // SetCross: lower, quicker, between the six-yard box and the spot
	int32 TapPassTarget(const FPFPlayer& From, FVector2D Aim, FVector2D& OutSpace) const;   // PadPassTarget: a tap (-2: the old way)
	bool BallFilm(float& Dt, FPFPadInput& Pad); void KickoffKick(FPFPlayer& T, int32 R);             // -pfballfilm=<scene>: the owner's proof films (test only; fixed steps, scripted pad)
	static int32 StuckProbe();   // v0.23 test only, -pfstuckprobe (PFStuck23.cpp)
	// ---- v0.23 the play test of v0.22.0 (PFRun23.cpp)
	float LevelOf(int32 Team) const; void LevelTeams(); float CutReact(int32 Team) const; float CutReach(const FPFPlayer& Pl) const;
	int32 OpenDefender(const FPFPlayer& K) const; bool KeeperOut(FPFPlayer& K, bool bHands); static void Report23(int32 N);
	// ---- v0.23.1 (run 3): keepers come off their line and judge crosses (PFKeeper24.cpp), shots go where the stick points (PFAim24.cpp), one man
	// per loose ball (PFLoose24.cpp); the measurements (PFTest24.cpp, -pf24test=)
	static bool Out24(); FString CrossNote; static bool Come24(); static bool Near24(); static bool GoFor24(); static bool Cross24(); static bool Aim24(); static bool Loose24(); static int32 Tests24(const FString& Which); static inline int64 D24[40] = {};
	float Through24(FVector2D At, int32 AtkTeam, float* OutHelp = nullptr) const; FVector2D AngleSpot24(int32 KTeam, FVector2D At, float Out) const;
	bool KeeperOut24(FPFPlayer& K, float Dt); void GkGoDown24(FPFPlayer& K, const FPFPlayer& O); void GkSmother24(FPFPlayer& K, float Dt); bool KeeperCross24(FPFPlayer& K, float Dt); void KeeperClaim24(float Dt);
	bool CarrierOneV24(FPFPlayer& Pl, float Dt); int64 BallEvent24() const { return int64(KickN) * 4096 + (Ball.LastTouch + 1) * 32 + (Ball.LastKind & 31) + (int64(LooseN) << 40); }
	float AimY24(const FPFPlayer& H, FVector2D RawDir, float Inset, int32& OutZone, float& OutSide) const; float BeatChance24(const FPFPlayer& Sh, const FPFPlayer& K, FVector2D From, FVector2D Dir, float Spd, float Z, float Sq, float Q, float Extra, float* OutOff = nullptr, float* OutRoom = nullptr) const;
	void LooseControl24(); bool LooseReach24(const FPFPlayer& H, FVector2D& OutAt, float& OutT) const; bool ChestSet24(const FPFPlayer& Pl) const; bool ChestPlan24(const FPFPlayer& H, FVector2D& OutAt, float& OutT) const; bool ChestOwn24(const FPFPlayer& Pl) const; bool bChestOn = false, bPress24 = false; FVector2D ChestAt = FVector2D::ZeroVector; float ChestT = 99.f;
	int32 LooseN = 0, LooseSwN = 0, LooseKick = -1; int64 LooseEv = -1; FVector2D AftRef = FVector2D::ZeroVector;
	int32 GkPlan = -1, SpBy = -1; bool bSpLive = false; static inline int64 D23[16] = {};   // his choice for this ball (-1 none yet), the set piece still on its way, sim counters
	// ---- v0.25 (PFRun25.cpp): the shape at every kick-off, keepers on rebounds and further out, the computer's keeper with the ball
	static bool Kickoff25(); static bool Reb25(); static float Reb25K(); bool PalmWide25(const FPFPlayer& K); float KeeperSpread25(const FPFPlayer& K, float Away) const; static bool Angle25(); static bool Dist25();
	FVector2D KickoffSpot25(const FPFPlayer& Pl) const; void PlaceKickoff25(int32 KickTeam); bool ComputersTeam(int32 Team) const;
	struct FGk25 { float T = 0.f, LookT = 0.f, Side = 0.f, Gain = 0.f, Still = 0.f; FVector2D To = FVector2D::ZeroVector, Aim = FVector2D::ZeroVector, From = FVector2D::ZeroVector; int32 Man = -1, Kind = 0, Turns = 0; bool bRoll = false, bThere = false, bKick = false; };
	FGk25 Gk25; bool GkPlay25(FPFPlayer& K, float Dt); void GkSide25(const FPFPlayer& K, bool bHands); float GkShort25(const FPFPlayer& K, int32& Man, int32& Kind, bool bDef = false) const; int32 GkLong25(const FPFPlayer& K, FVector2D From, float Side, FVector2D& Aim);
	FVector GkFlight25(const FVector& From, FVector2D To, float Zt, float T) const; float KeeperOutFor25(float Db) const; float KeeperHome25(float Db) const;
	int32 KickoffLook25(FString* Bad) const; void GkReset25(); void SaveOff25(); bool SpillAway25(const FPFPlayer& K, FVector& Out); FVector2D KeepOff25(const FPFPlayer& Pl, FVector2D Wish) const; void Audit25(float Dt); static void Report25(int32 N); static int32 Tests25(const FString& Which); static inline int64 D25[112] = {};
	struct FOut25 { float T = 0.f, Far = 0.f, DbMin = 99.f, After = 0.f, Still = 0.f; int32 Sc = 0, Own = -1; bool bRush = false; FVector B0 = FVector::ZeroVector; float K0 = 0.f; } Out25A[2];   // sims only
	struct FAud25 { int32 Reb = -1, RebSc = 0, RebSh = 0, DistBy = -1, DistKind = 0, Sh[2] = { 0, 0 }; float RebT = 0.f, DistT = 0.f, DistSide = 0.f; bool bRebShot = false, bDist1 = false; int32 DistGoal = 0; int32 DKind = 0, DBy = -1; FVector DPos = FVector::ZeroVector, DVel = FVector::ZeroVector; FVector2D DAim = FVector2D::ZeroVector; FVector SvPos = FVector::ZeroVector, SvVel = FVector::ZeroVector; FName SvClip; } Aud25;
	static int32 HandsOffTests(); static int32 BallPlayTests(const FString& Which);        // the match-ball measurements (tap, sync, cross, setpiece, net); returns failures
	bool bStrikeDefer = false; int32 StrikeDeferBy = -1, StrikeDeferN = -1; float BP_PlanActT = -1.f;
	int32 BP_Owner = -2; float BP_OwnT = 0.f, BP_Clock = 0.f, BP_PlanCool = 0.f, BP_XPeak = 0.f; bool bBP_GoalSeen = false;
	int32 BP_XState = 0, BP_XFrom = -1, BP_XTeam = -1, BP_XScore = 0, BP_XHeader = -1, BP_XBucket = 0; float BP_XT = 0.f, BP_XHeadT = 0.f; bool bBP_HeadAtGoal = false;
private:
	int32 NearestToBall(int32 Team, bool bOutfieldOnly) const;
	// v0.10 attacking play: the side's shape on the ball (by role, round the ball and their back line), the runs off it
	enum EAtkKind : uint8 { AK_GK, AK_CB, AK_FB, AK_DM, AK_CM, AK_WM, AK_ST, AK_WF, AK_WB, AK_AM };   // v0.19: wing-backs (3-5-2, 3-4-3) and the man in the hole
	enum EAtkRun : uint8 { AR_None, AR_Behind, AR_Short, AR_Channel, AR_Overlap, AR_Third, AR_PassGo };
	EAtkKind AtkKindOf(const FPFPlayer& Pl) const;
	FVector2D AttackSpot(const FPFPlayer& Pl, float& OutUrgency) const;
	void PlanRuns(int32 Team, float Dt);
	int32 AtkRunCount(int32 Team) const;
	void StartAtkRun(FPFPlayer& Pl, uint8 Kind, FVector2D To, float T);
	int32 BestRunner(const FPFPlayer& From) const;
	bool OurPassInFlight(int32 Team) const;
	float AtkFreeT[2] = { 0.f, 0.f }, AtkPlanT[2] = { 0.f, 0.f };
	FVector2D FormationSpot(const FPFPlayer& Pl) const;
	// v0.10.3 (play test E09): a slow shuffle of a couple of metres round a man's place (each his own phase), sim seconds DriftT
	float DriftT = 0.f;
	FVector2D ShapeDrift(const FPFPlayer& Pl) const
	{
		if (bOldAtmos) return FVector2D::ZeroVector;
		const float T = DriftT, I = float(Pl.Index);
		return FVector2D(FMath::Sin(T * 0.45f + I * 1.7f) * 2.0f + FMath::Sin(T * 0.19f + I * 0.6f) * 1.3f, FMath::Cos(T * 0.37f + I * 2.3f) * 1.8f);
	}
	void Goal(int32 ScoringTeam);
	void Foul(FPFPlayer& Offender, FPFPlayer& Victim, bool bIndirect = false);
	bool InOwnBox(int32 Team, FVector2D Pos) const;          // inside that team's own penalty area
	bool CanHandle(const FPFPlayer& K) const;                 // a keeper may use his hands on the ball right now
	bool KeeperHolding() const { return bKeeperHands && Ball.Owner >= 0; }
	float SecondLastX(int32 DefTeam, int32 AttackD) const;    // offside line (along the attack), second-last defender
	void MarkOffside(const FPFPlayer& Kicker);
	void Offside(FPFPlayer& Pl);
	void IndirectFreeKick(int32 Team, FVector2D Spot, const TCHAR* Msg);
	void EnforceRestartDistances();
	void GiveKeeperHands(FPFPlayer& K);
	bool GKHoldFilm(float Dt);   // v0.17 test hook -pfholdfilm (PFGkHold.cpp): films the keeper's catch, hold and walk with the ball
	bool GkCatchFilm(float Dt);  // v0.18 test hook -pfcatchfilm (PFGkCatchFilm.cpp): diving catches, the ball in his gloves
	bool FreeMoveFilm(float Dt); bool RunFilm22(float Dt); bool TackleFilm(float Dt); bool Film24(float Dt); // v0.18 test hook -pfmovefilm (PFGkCatchFilm.cpp): the stick swept round, free movement
	// v0.17 anim-moves (PFGkMotion.cpp): the overhead kick's lead (s from going up to meeting the ball), the reel's hook that
	// lets the overhead kick happen every time it may, and the keeper motion probe (foot slide, teleports, into the net)
	static constexpr float BikeLead = 0.32f;
	static constexpr float BikeLie = 0.2f;   // v0.17 fix2: s he lies on his back after it before he gets up
	bool bForceBike = false;
public:
	const FPFFrame* GkDrawnFrame(const FPFPlayer& Pl, bool& bMir, FName& Pose, uint8* OutSlot = nullptr) const;   // the frame Draw draws for him, and its mirror (and the view slot it is drawn from)
	void GkProbeSample(const FPFPlayer& K, double T, struct FGkProbe& Pr) const;
	int32 GkMotionTest();   // -pfanimtest: slides, snaps and the net through the real game; failed checks
	void GkSettle(FPFPlayer& K, float Dt = 1.f / 60.f);   // PresentTick: a hand-over starts where the last take left him; an in-place take's planted foot holds
	float GkGetUpLen(const FPFPlayer& K, float Def) const;   // v0.18 -pfgkgetball (PFGkCatch.cpp): a held dive's get-up, as long as its take needs
	FName GkGetupFor(const FPFSpriteSet& S, const FPFFrame& Lie, int32* From = nullptr, const TArray<FName>* Pool = nullptr, bool bSide = false, float* Drop = nullptr) const;   // the get-up take that starts the way this dive lies (From: at its best frame)
	float GkRiseTime(const FPFPlayer& Pl) const;   // a standing tip or parry drawn ending on the grass: the get-up it needs after it (s)
	FVector2D GkDrawPos(const FPFPlayer& K) const;   // where a keeper is drawn: his position and the pin (sprite and shadow)
	FVector2D GkShadowPos(const FPFPlayer& K) const;   // his shadow: under his body as an in-place take steps it (a punt's stride)
	// v0.17 fix2 (PFGkMotion.cpp): a keeper's walk and run play at the pace his drawn stride covers the ground (cycles a second;
	// below zero the take plays backward: he backs off facing the ball); the ball held in a frame with no glove anchor (a
	// get-up): against his body; the overhead kick's get-up (a slide tackle's own rise, from the frame that lies the way he
	// lands) and its hand-overs
	float GkCadence(const FPFPlayer& Pl, float Old) const;
	bool GkHeldBody(const FPFSpriteSet& S, EPFDir Dir, FName Pose, FVector2D& Out) const;
	float BikeRise(const FPFPlayer& Pl, FName* Getup = nullptr, int32* From = nullptr) const;
	void BikeSettle(FPFPlayer& Pl, float Dt = 1.f / 60.f);
	// v0.17 fix2b: how far (m) the drawn frame's feet at At are past his goal line (each planted foot and the grass under his
	// body; in the air his feet point; below zero: short of it); the ball's hold point in the frame drawn (texels from his feet
	// point); PresentTick: his drawing let go from the line, and the ball over from one take's hold point to the next's, over a few frames
	float GkOverLine(const FPFPlayer& K, const FVector2D& At) const;
	FVector2D GkHoldAt(const FPFSpriteSet& S, FName Pose, EPFDir Dir, bool bMir, const FPFPlayer* K = nullptr) const;   // (v0.18: K's glove, GkHand)
	void GkDrawSettle(FPFPlayer& K, float Dt = 1.f / 60.f);
	// v0.18 match-keepers (PFGkCatch.cpp): the ball in his drawn gloves. PresentTick after GkDrawSettle: the tick he catches it,
	// the ball goes on from where it was drawn into his gloves; -pfanimtest: every frame of his catches to the release checked
	void GkCatchBlend(FPFPlayer& K);
	void GkGlovePre(FPFPlayer& K);   // PresentTick before GkDrawSettle: which drawn glove holds the ball this tick (GkHand)
	const FVector2D* GkGloveFor(const FPFSpriteSet& S, EPFDir Dir, FName Pose, const FPFPlayer* K) const;   // the glove point drawn (null: none, or -pfnogkgloves)
	int32 GkCatchTest();
	void ShootTests();   // v0.18 match-keepers: -pfroundtest=shooting, the shooting measurement (PFShootTest.cpp)
	FVector2D GkFreeScr[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector }, GkFreeStep[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
	bool bGkFreeLast[2] = { false, false }, bGkCatchIn[2] = { false, false };
	float GkCatchFrom[2] = { -1.f, -1.f };   // tests: texels the ball went into his gloves from at his last catch
	FVector2D GkPrevScr[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector }, GkCarryScr[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };   // the ball carried over into a get-up
	FName GkPrevPose[2]; bool bGkPrev[2] = { false, false }, bGkCarry[2] = { false, false };
private:
	void SwitchHuman(int32 NewIdx);
	EPFDir ScreenDir(FVector2D WorldDir) const;
	FName PoseFor(const FPFPlayer& Pl) const;
	// v0.10 presentation (PFPresent.cpp)
	int32 WantSlot(const FPFPlayer& Pl, const FPFSpriteSet& S) const;   // v0.10.1: the facing slot Draw will start from (its view hysteresis)
	FName PresentPose(const FPFPlayer& Pl, const FPFSpriteSet& S, bool& bHandled) const;   // timelines, follow-throughs, rests, transitions
	void GoalStart(int32 ScoringTeam, bool bOwnGoal);   // from Goal(): the celebration cast and the sequence clock
	void GoalScene(float Dt, const FPFPadInput& Pad);  // EPFPhase::Goal, every step
	void OnActEnd(FPFPlayer& Pl);
	FName ChooseKickAnim(const FPFPlayer& Pl) const;   // v0.10.2: the approved kick take for this clip, or "-"
	void BlockReact(const FPFPlayer& Shooter, FVector2D Aim);   // v0.10.2: defenders in the shot's path throw a block
	int32 TurnCount = 0;                                // v0.10.2: turn-backs drawn (sim log)                       // an action's clip ran out: rest holds, follow-through
	void OnDiveTouch(FPFPlayer& K, bool bHeld);         // a diving keeper got to the ball (held or parried): his time down
	bool DrawReplaySwap(bool bIn);                      // Draw: swap the replay frame in (and back out)
	UMaterialInstanceDynamic* MidFor(UMaterialInterface* M, int32 Set, const FPFKit* Kit);
	UMaterialInstanceDynamic* LookMidFor(const FPFPlayer& Pl);   // v0.17 looks (-pflooks): his own skin and hair (null: drawn as drawn)
	int32 HeadFor(const FPFPlayer& Pl);                          // v0.17 heads (-pfheads): his head type (PFHeads), -1 none
	UMaterialInstanceDynamic* HeadMidFor(const FPFPlayer& Pl);   // v0.17 heads + looks: his head drawn with his skin and hair ramps
	UMaterialInstanceDynamic* NumMidFor(const FPFPlayer& Pl);   // v0.22.1 number23: his number on his kit
	UMaterialInstanceDynamic* OrigMidFor(const FPFPlayer& Pl);   // v0.17 heads_keepers + looks: his set's drawn-head overlay with his ramps (H12)
	TMap<uint32, int32> HeadTypes;                               // v0.17 heads: team * 256 + index -> head type
	void SetBanner(const FString& S, float T = 1.6f)
	{
		if (S == TEXT("SAVE!") && MatesBall24()) return;   // v0.24
		// v0.10.3 (fable_iss_advice_v3 P1.4): no dark SAVE! box over the players; small letters by the keeper instead
		if (S == TEXT("SAVE!") && !bOldAtmos)
		{
			SaveTagT = 0.8f; SaveTagBy = -1; float Bd = 1e9f;
			for (const FPFPlayer& K : P) if (K.bKeeper && !K.bSentOff) { const float D = FVector2D::DistSquared(K.Pos, FVector2D(Ball.Pos.X, Ball.Pos.Y)); if (D < Bd) { Bd = D; SaveTagBy = K.Index; } }
			if (!(CrowdMood != 0 && CrowdT > 1.f && Phase == EPFPhase::Goal)) { CrowdMood = -1; CrowdTeam = LastShotTeam >= 0 ? LastShotTeam : 0; CrowdT = 2.f; }
			return;
		}
		// v0.10.3 (P1.6, ISS): fouls and cards hold 2 s, throw-ins, corners and goal kicks 1 s
		if (!bOldAtmos)
		{
			if (S == TEXT("FOUL!") || S.Contains(TEXT("CARD"))) T = FMath::Max(T, 2.f);
			else if (S == TEXT("THROW IN") || S == TEXT("CORNER KICK") || S == TEXT("GOAL KICK")) T = 1.f;
		}
		if (S != Banner || BannerT <= 0.f) BannerAge = 0.f;
		Banner = S; BannerT = T;
		// v0.9 crowd: a save or the woodwork makes the shooting side's fans clutch their heads (not over a goal cheer)
		if ((S == TEXT("SAVE!") || S == TEXT("POST!") || S == TEXT("CROSSBAR!")) && !(CrowdMood != 0 && CrowdT > 1.f && Phase == EPFPhase::Goal))
		{ CrowdMood = -1; CrowdTeam = LastShotTeam >= 0 ? LastShotTeam : 0; CrowdT = 2.f; }
	}
	void Log(int32 Team, const FString& S);
};

// v0.10 -pfsetpiecetest: the pad's set pieces (PFSetPiece.cpp), PFSETPIECE lines in the log
void PFSetPieceTests();
void PFBallTests();
void PFRoundTests();   // v0.16: -pfroundtest[=loose|anticip|onevone|dribble|goal|keeper]: loose balls, first-time strikes, 1v1s by rating, dribbles by rating, the goal hold
void PFAnimTests();   // v0.14.1: -pfanimtest, the owner's approved takes in every nation's sets (PFBallTest.cpp)   // v0.14: -pfballtest, the ball physics and the pass error spread (PFBallTest.cpp)
