// LIVE FEED - scripted playtest (2026-12-09, Jack: "play both the range and the motel, find realism flaws").
// lf.Playtest 1 plays Lvl_Range, 2 plays Lvl_Motel_Slice, the way a player would (walk in, shoot strings hip and in
// sight view, reload to empty, wall tuck, light on/off, fast turns, sprint, crouch, look down; in the motel: the lot in
// the rain, the stairs, the walkway, room 205 and its bathroom, shooting walls and glass). A screenshot every
// lf.PlaytestFrameSeconds (logged "CAPTURE shot N = name" so Scripts/tools can rename them) and a perf line per
// second. Off (0) by default; nothing runs in normal play.
#include "Bodycam/LFBodycamCharacter.h"
#include "Audio/LFMixRecorder.h"
#include "Range/LFTestSuspect.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "RHI.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static TAutoConsoleVariable<int32> CVarLFPlaytest(TEXT("lf.Playtest"), 0,
	TEXT("Scripted playtest with screenshots: 1 = Lvl_Range, 2 = Lvl_Motel_Slice, 0 = off."));
static TAutoConsoleVariable<float> CVarLFPlaytestFrame(TEXT("lf.PlaytestFrameSeconds"), 0.25f,
	TEXT("Seconds between playtest screenshots."));

static TAutoConsoleVariable<int32> CVarLFPlaytestAudio(TEXT("lf.PlaytestAudio"), 0,
	TEXT("1 = record the main mix of the whole playtest to Saved/BouncedWavFiles/lf_playtest.wav (non-realtime output only: ")
	TEXT("see FLFMixRecorder), 2 = the same with a 1 kHz beep every 5 s, to check the recorder."));
static TSharedPtr<FLFMixRecorder, ESPMode::ThreadSafe> GLFPlaytestRecorder;
static TAutoConsoleVariable<int32> CVarLFPlaytestShots(TEXT("lf.PlaytestShots"), 1,
	TEXT("0 = play the route without screenshots (the real-time performance pass)."));

static TAutoConsoleVariable<FString> CVarLFPlaytestRoute(TEXT("lf.PlaytestRoute"), TEXT(""),
	TEXT("A route file (Scripts/playtest_routes/<name>.txt) to play instead of the built-in one, with lf.Playtest on. See _format.txt there."));
static TAutoConsoleVariable<FString> CVarLFPlaytestShotSize(TEXT("lf.PlaytestShotSize"), TEXT("1280x720"),
	TEXT("Size of the playtest screenshots."));

namespace LFPlaytest
{
	enum class EAct : uint8 { Wait, Teleport, Move, Turn, Fire, Aim, Sight, Reload, Light, RoomLights, Crouch, Look, Lean, AimAtSuspect, Quit, Jump, Holster, Command };

	struct FStep
	{
		const TCHAR* Name;
		EAct Act;
		float Seconds;           // how long the step lasts
		FVector Loc = FVector::ZeroVector;
		FRotator Rot = FRotator::ZeroRotator;
		FVector2D Move = FVector2D::ZeroVector;
		bool bFlag = false;      // sprint / on / held
		int32 Count = 0;         // shots
		bool bClip = false;      // route files: film every frame
		FString Text;            // Command
		FVector LookAt = FVector::ZeroVector;   // see
	};

	FStep At(const TCHAR* N, const FVector& L, const FRotator& R) { FStep S{ N, EAct::Teleport, 0.6f }; S.Loc = L; S.Rot = R; return S; }
	FStep Walk(const TCHAR* N, float Sec, FVector2D M = FVector2D(0.f, 1.f), bool bSprint = false) { FStep S{ N, EAct::Move, Sec }; S.Move = M; S.bFlag = bSprint; return S; }
	FStep Turn(const TCHAR* N, float Sec, const FRotator& By) { FStep S{ N, EAct::Turn, Sec }; S.Rot = By; return S; }
	FStep Fire(const TCHAR* N, int32 Shots, float Rate = 4.f) { FStep S{ N, EAct::Fire, Shots / Rate + 1.2f }; S.Count = Shots; return S; }
	FStep Flag(const TCHAR* N, EAct A, bool bOn, float Sec = 1.f) { FStep S{ N, A, Sec }; S.bFlag = bOn; return S; }
	FStep Look(const TCHAR* N, float Sec, float Pitch) { FStep S{ N, EAct::Look, Sec }; S.Rot = FRotator(Pitch, 0.f, 0.f); return S; }
	FStep Lean(const TCHAR* N, float Sec, float Axis) { FStep S{ N, EAct::Lean, Sec }; S.Move = FVector2D(Axis, 0.f); return S; }
	/** Turns onto the nearest living test suspect, at a height above its feet (cm). */
	FStep OnSuspect(const TCHAR* N, float Sec, float Height) { FStep S{ N, EAct::AimAtSuspect, Sec }; S.Loc.Z = Height; return S; }
	/** Steps filmed at every frame, for the motion clips. */
	bool IsClip(const TCHAR* Name)
	{
		static const TSet<FString> Clips = { TEXT("walkin"), TEXT("hip_string"), TEXT("reload_empty"), TEXT("fast_turn"), TEXT("sprint"), TEXT("stop"),
			TEXT("lean_left"), TEXT("suspect_shoot"), TEXT("suspect_down"), TEXT("walkway_walk"), TEXT("room_suspect_shoot"), TEXT("room_suspect_down"),
			TEXT("lot_idle"), TEXT("range_idle") };
		return Clips.Contains(Name);
	}
	/** One step a line: "name action numbers...". A name starting with * is filmed at every frame. Returns no steps if a line is wrong. */
	TArray<FStep> LoadRoute(const FString& RouteName)
	{
		static TArray<TUniquePtr<FString>> Names;   // the steps point at their names
		TArray<FStep> Out;
		TArray<FString> Lines;
		const FString File = FPaths::ProjectDir() / TEXT("Scripts/playtest_routes") / RouteName + TEXT(".txt");
		FFileHelper::LoadFileToStringArray(Lines, *File);
		for (int32 L = 0; L < Lines.Num(); ++L)
		{
			FString Line = Lines[L];
			int32 Hash = INDEX_NONE;
			if (Line.FindChar(TEXT('#'), Hash)) { Line.LeftInline(Hash); }
			TArray<FString> W;
			Line.ParseIntoArrayWS(W);
			if (W.Num() == 0) { continue; }
			const auto N = [&W](int32 I, float Default = 0.f) { return W.IsValidIndex(I) ? FCString::Atof(*W[I]) : Default; };
			FStep S{ TEXT(""), EAct::Wait, 1.f };
			S.bClip = W[0].RemoveFromStart(TEXT("*"));
			Names.Add(MakeUnique<FString>(W[0]));
			S.Name = **Names.Last();
			const FString Do = W.IsValidIndex(1) ? W[1].ToLower() : TEXT("");
			if (Do == TEXT("at") && W.Num() >= 7)   // x y z yaw pitch [seconds]
			{
				S.Act = EAct::Teleport; S.Loc = FVector(N(2), N(3), N(4)); S.Rot = FRotator(N(6), N(5), 0.f); S.Seconds = N(7, 0.6f);
			}
			else if (Do == TEXT("see") && W.Num() >= 8)   // x y z, looking at tx ty tz [seconds]
			{
				S.Act = EAct::Teleport; S.Loc = FVector(N(2), N(3), N(4)); S.Seconds = N(8, 1.f);
				S.LookAt = FVector(N(5), N(6), N(7));
				S.Rot = (S.LookAt - (S.Loc + FVector(0.f, 0.f, 45.f))).Rotation();   // the camera sits on the chest
			}
			else if (Do == TEXT("wait")) { S.Seconds = N(2, 1.f); }
			else if (Do == TEXT("walk") || Do == TEXT("sprint")) { S.Act = EAct::Move; S.Seconds = N(2, 1.f); S.Move = FVector2D(N(4), N(3, 1.f)); S.bFlag = Do == TEXT("sprint"); }   // seconds [forward right]
			else if (Do == TEXT("turn")) { S.Act = EAct::Turn; S.Rot = FRotator(N(3), N(2), 0.f); S.Seconds = N(4, 1.f); }   // yaw pitch seconds
			else if (Do == TEXT("look")) { S.Act = EAct::Look; S.Rot = FRotator(N(2), 0.f, 0.f); S.Seconds = N(3, 1.f); }   // pitch seconds
			else if (Do == TEXT("fire")) { S.Act = EAct::Fire; S.Count = FMath::Max(1, FMath::RoundToInt(N(2, 1.f))); S.Seconds = S.Count / FMath::Max(N(3, 4.f), 0.1f) + 1.2f; }   // shots rate
			else if (Do == TEXT("suspect")) { S.Act = EAct::AimAtSuspect; S.Loc.Z = N(2, 125.f); S.Seconds = N(3, 1.f); }   // height seconds
			else if (Do == TEXT("lean")) { S.Act = EAct::Lean; S.Move = FVector2D(N(2), 0.f); S.Seconds = N(3, 1.f); }
			else if (Do == TEXT("jump")) { S.Act = EAct::Jump; S.Seconds = N(2, 1.f); }
			else if (Do == TEXT("holster")) { S.Act = EAct::Holster; S.Seconds = N(2, 1.5f); }
			else if (Do == TEXT("reload")) { S.Act = EAct::Reload; S.Seconds = N(2, 3.f); }
			else if (Do == TEXT("end")) { S.Act = EAct::Quit; S.Seconds = 0.5f; }
			else if (Do == TEXT("cmd"))
			{
				S.Act = EAct::Command; S.Seconds = 0.4f;
				for (int32 I = 2; I < W.Num(); ++I) { S.Text += (I > 2 ? TEXT(" ") : TEXT("")) + W[I]; }
			}
			else if (Do == TEXT("aim") || Do == TEXT("sight") || Do == TEXT("light") || Do == TEXT("roomlights") || Do == TEXT("crouch"))   // 0|1 [seconds]
			{
				S.Act = Do == TEXT("aim") ? EAct::Aim : Do == TEXT("sight") ? EAct::Sight : Do == TEXT("light") ? EAct::Light : Do == TEXT("crouch") ? EAct::Crouch : EAct::RoomLights;
				S.bFlag = N(2, 1.f) > 0.5f; S.Seconds = N(3, 1.f);
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("CAPTURE route %s line %d not understood: %s"), *File, L + 1, *Lines[L]);
				return {};
			}
			Out.Add(S);
		}
		if (Out.Num() > 0 && Out.Last().Act != EAct::Quit) { Out.Add(FStep{ TEXT("end"), EAct::Quit, 0.5f }); }
		UE_LOG(LogTemp, Display, TEXT("CAPTURE route %s: %d steps"), *File, Out.Num());
		return Out;
	}
	FStep Wait(const TCHAR* N, float Sec) { return FStep{ N, EAct::Wait, Sec }; }

	const TArray<FStep>& Range()
	{
		static const TArray<FStep> Steps = {
			Wait(TEXT("spawn"), 3.f),
			At(TEXT("walkin"), FVector(-520.f, -75.f, 100.f), FRotator::ZeroRotator),
			Walk(TEXT("walkin"), 2.6f),
			At(TEXT("booth"), FVector(-120.f, -75.f, 100.f), FRotator::ZeroRotator),
			Flag(TEXT("hip_aim"), EAct::Aim, true, 1.2f),
			Fire(TEXT("hip_string"), 5),
			Flag(TEXT("sight_on"), EAct::Sight, true, 1.0f),
			Fire(TEXT("sight_string"), 5),
			Fire(TEXT("sight_to_empty"), 12, 3.f),
			Flag(TEXT("reload_empty"), EAct::Reload, true, 3.0f),
			Fire(TEXT("sight_after_reload"), 3),
			Flag(TEXT("reload_tactical"), EAct::Reload, true, 3.0f),
			Flag(TEXT("sight_off"), EAct::Sight, false, 0.6f),
			Turn(TEXT("fast_turn"), 0.6f, FRotator(0.f, 330.f, 0.f)),
			Turn(TEXT("fast_turn_back"), 0.5f, FRotator(0.f, -330.f, 0.f)),
			Flag(TEXT("aim_off"), EAct::Aim, false, 0.6f),
			At(TEXT("wall"), FVector(300.f, 300.f, 100.f), FRotator(0.f, 90.f, 0.f)),
			Flag(TEXT("wall_aim"), EAct::Aim, true, 0.3f),
			Walk(TEXT("wall_tuck"), 0.8f),   // stops short of the wall, as a player would (1.3 s pushed into it and slid along)
			Flag(TEXT("wall_aim_off"), EAct::Aim, false, 0.5f),
			// The dark test from the booth, facing the open range (against a wall the auto exposure just gains it up).
			At(TEXT("dark_booth"), FVector(-120.f, -75.f, 100.f), FRotator::ZeroRotator),
			Flag(TEXT("room_lights_off"), EAct::RoomLights, false, 2.0f),
			Flag(TEXT("light_off"), EAct::Light, false, 1.2f),
			Flag(TEXT("light_on"), EAct::Light, true, 1.2f),
			Turn(TEXT("dark_sweep"), 1.5f, FRotator(0.f, -120.f, 0.f)),
			Flag(TEXT("room_lights_on"), EAct::RoomLights, true, 1.5f),
			Lean(TEXT("lean_left"), 1.2f, -1.f),
			Lean(TEXT("lean_right"), 1.2f, 1.f),
			Lean(TEXT("lean_end"), 0.6f, 0.f),
			// 2026-12-11 (realism loop): shoot the test suspect from 4 m, watch the fall, walk up to the body.
			At(TEXT("suspect"), FVector(230.f, 75.f, 100.f), FRotator::ZeroRotator),
			OnSuspect(TEXT("suspect_face"), 0.8f, 150.f),
			Flag(TEXT("suspect_aim"), EAct::Aim, true, 1.0f),
			OnSuspect(TEXT("suspect_onchest"), 0.6f, 125.f),
			Fire(TEXT("suspect_shoot"), 6, 3.f),
			Wait(TEXT("suspect_down"), 2.5f),
			Flag(TEXT("suspect_aim_off"), EAct::Aim, false, 0.5f),
			Walk(TEXT("suspect_approach"), 1.6f),
			Look(TEXT("suspect_body"), 1.5f, -45.f),
			At(TEXT("downrange"), FVector(150.f, 200.f, 100.f), FRotator::ZeroRotator),   // past the shelf (x 0 is inside it)
			Walk(TEXT("sprint"), 3.f, FVector2D(0.f, 1.f), true),
			Walk(TEXT("stop"), 1.0f, FVector2D::ZeroVector),
			Flag(TEXT("crouch"), EAct::Crouch, true, 1.5f),
			Walk(TEXT("crouch_walk"), 1.5f),
			Flag(TEXT("stand"), EAct::Crouch, false, 1.0f),
			Look(TEXT("look_down"), 1.5f, -70.f),
			Look(TEXT("look_level"), 0.8f, 0.f),
			At(TEXT("behind_booths"), FVector(-250.f, -75.f, 100.f), FRotator(0.f, 180.f, 0.f)),
			Wait(TEXT("range_idle"), 4.0f),
			Turn(TEXT("behind_scan"), 2.0f, FRotator(0.f, 120.f, 0.f)),
			FStep{ TEXT("end"), EAct::Quit, 0.5f },
		};
		return Steps;
	}

	const TArray<FStep>& Motel()
	{
		static const TArray<FStep> Steps = {
			Wait(TEXT("spawn"), 3.f),
			At(TEXT("lot"), FVector(-250.f, -2100.f, 100.f), FRotator(0.f, 58.f, 0.f)),
			Walk(TEXT("lot_walk"), 4.f),
			Turn(TEXT("lot_scan"), 1.5f, FRotator(0.f, -60.f, 0.f)),
			Flag(TEXT("lot_aim"), EAct::Aim, true, 0.8f),
			Fire(TEXT("lot_shoot_asphalt_wall"), 3),
			Flag(TEXT("lot_aim_off"), EAct::Aim, false, 0.5f),
			// 2026-12-10: the parked cars (City Sample, nose-in at y -700): walk up behind the sedan and put rounds
			// through its rear window and boot lid (glass vs sheet metal, decals, sounds).
			At(TEXT("car_approach"), FVector(250.f, -1250.f, 100.f), FRotator(4.f, 90.f, 0.f)),   // aimed at the rear screen (the hatch below it is sheet metal)
			Walk(TEXT("car_walk"), 1.2f),
			Flag(TEXT("car_aim"), EAct::Aim, true, 0.8f),
			Fire(TEXT("car_shoot"), 3),
			Wait(TEXT("car_holes"), 1.0f),
			Flag(TEXT("car_aim_off"), EAct::Aim, false, 0.5f),
			At(TEXT("stair_base"), FVector(-560.f, -90.f, 100.f), FRotator(0.f, 0.f, 0.f)),
			Walk(TEXT("stairs_up"), 5.f),
			At(TEXT("walkway"), FVector(150.f, -95.f, 400.f), FRotator(0.f, 0.f, 0.f)),
			Walk(TEXT("walkway_walk"), 6.f),
			Turn(TEXT("walkway_corner"), 0.8f, FRotator(0.f, -90.f, 0.f)),
			// Round 4: walk up to 205's door and push it open (ALFMotelAmbience PushDoor) instead of teleporting in.
			At(TEXT("door205"), FVector(1460.f, -90.f, 400.f), FRotator(-6.f, 0.f, 0.f)),
			Wait(TEXT("door205_look"), 0.8f),
			Walk(TEXT("door205_push"), 2.6f),
			Turn(TEXT("room205"), 0.6f, FRotator(0.f, -27.f, 0.f)),
			Flag(TEXT("room_light_on"), EAct::Light, true, 1.0f),
			Walk(TEXT("room_walk"), 2.f),
			Turn(TEXT("room_scan"), 2.f, FRotator(0.f, 120.f, 0.f)),
			Flag(TEXT("room_aim"), EAct::Aim, true, 0.6f),
			Fire(TEXT("room_shoot_wall"), 3),
			OnSuspect(TEXT("room_suspect_aim"), 1.0f, 125.f),
			Fire(TEXT("room_suspect_shoot"), 5, 3.f),
			Wait(TEXT("room_suspect_down"), 2.5f),
			Turn(TEXT("to_bathroom"), 1.0f, FRotator(0.f, -100.f, 0.f)),
			Fire(TEXT("bath_shoot_glass"), 3),
			Flag(TEXT("room_aim_off"), EAct::Aim, false, 0.5f),
			Flag(TEXT("room_light_off"), EAct::Light, false, 1.2f),
			At(TEXT("stairs_top"), FVector(-20.f, -90.f, 400.f), FRotator(-40.f, 180.f, 0.f)),   // looking down the flight
			Walk(TEXT("stairs_down"), 5.f),
			Look(TEXT("look_down"), 1.2f, -70.f),
			// 2026-12-10 texture A/B: surfaces the route never framed: the bathroom floor, the dumpster, a wing wall.
			At(TEXT("tex_bath_floor"), FVector(2180.f, -250.f, 400.f), FRotator(-55.f, -60.f, 0.f)),
			Wait(TEXT("tex_bath_floor"), 0.6f),
			At(TEXT("tex_dumpster"), FVector(2250.f, -1650.f, 100.f), FRotator(-12.f, 90.f, 0.f)),
			Wait(TEXT("tex_dumpster"), 0.6f),
			At(TEXT("tex_wall"), FVector(700.f, -260.f, 100.f), FRotator(-5.f, 90.f, 0.f)),
			Wait(TEXT("tex_wall"), 0.6f),
			// 2026-12-11 (realism loop): new steps go at the end, so the older step numbers (and the before/after pairs) hold.
			At(TEXT("bath_in"), FVector(2150.f, -260.f, 400.f), FRotator(-12.f, -20.f, 0.f)),
			Flag(TEXT("bath_light"), EAct::Light, true, 1.0f),
			Turn(TEXT("bath_scan"), 1.5f, FRotator(0.f, -60.f, 0.f)),
			Flag(TEXT("bath_aim"), EAct::Aim, true, 0.6f),
			Fire(TEXT("bath_shoot_tile"), 3),
			Flag(TEXT("bath_aim_off"), EAct::Aim, false, 0.5f),
			At(TEXT("car_side"), FVector(60.f, -900.f, 100.f), FRotator(-12.f, 15.f, 0.f)),
			Flag(TEXT("car_side_aim"), EAct::Aim, true, 0.8f),
			Fire(TEXT("car_side_shoot"), 4),
			Flag(TEXT("car_side_holes"), EAct::Aim, false, 1.0f),
			At(TEXT("lot_out"), FVector(900.f, -1500.f, 100.f), FRotator(0.f, -100.f, 0.f)),   // away from the motel, at what lies beyond the lot
			Wait(TEXT("lot_idle"), 4.0f),
			Turn(TEXT("lot_out_scan"), 2.0f, FRotator(0.f, 160.f, 0.f)),
			FStep{ TEXT("end"), EAct::Quit, 0.5f },
		};
		return Steps;
	}
}

void ALFBodycamCharacter::TickPlaytest(float DeltaSeconds)
{
	using namespace LFPlaytest;
	const int32 Mode = CVarLFPlaytest.GetValueOnGameThread();
	if (Mode <= 0 || !IsLocallyControlled())
	{
		return;
	}
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	static TArray<FStep> Route;
	static FString RouteLoaded;
	const FString RouteName = CVarLFPlaytestRoute.GetValueOnGameThread();
	if (!RouteName.IsEmpty() && RouteName != RouteLoaded)
	{
		RouteLoaded = RouteName;
		Route = LoadRoute(RouteName);
		if (Route.Num() == 0) { Route.Add(FStep{ TEXT("end"), EAct::Quit, 0.5f }); }
	}
	const TArray<FStep>& Steps = !RouteName.IsEmpty() ? Route : Mode == 2 ? Motel() : Range();
	if (PlaytestTime == 0.f && CVarLFPlaytestAudio.GetValueOnGameThread() > 0)
	{
		GLFPlaytestRecorder = FLFMixRecorder::Start(GetWorld());
	}
	if (CVarLFPlaytestAudio.GetValueOnGameThread() == 2 && FMath::FloorToInt(PlaytestTime / 5.f) != FMath::FloorToInt((PlaytestTime + DeltaSeconds) / 5.f))
	{
		FLFMixRecorder::PlayBeep(GetWorld(), PlaytestTime);
	}
	PlaytestTime += DeltaSeconds;
	PlaytestStepTime += DeltaSeconds;

	// Perf: one line a second.
	++PlaytestFrames;
	PlaytestSumDt += DeltaSeconds;
	PlaytestMaxDt = FMath::Max(PlaytestMaxDt, DeltaSeconds);
	PlaytestSumGpu += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
	if (PlaytestSumDt >= 1.f)
	{
		UE_LOG(LogTemp, Display, TEXT("CAPTURE playtest perf t=%.1f step=%s fps %.1f gpu_ms %.2f worst_ms %.1f"),
			PlaytestTime, PlaytestStep < Steps.Num() ? Steps[PlaytestStep].Name : TEXT("-"), PlaytestFrames / PlaytestSumDt,
			PlaytestSumGpu / PlaytestFrames, 1000.f * PlaytestMaxDt);
		PlaytestFrames = 0; PlaytestSumDt = 0.f; PlaytestSumGpu = 0.f; PlaytestMaxDt = 0.f;
	}

	if (PlaytestStep >= Steps.Num())
	{
		return;
	}
	const FStep& S = Steps[PlaytestStep];
	const bool bStart = !bPlaytestStepStarted;
	bPlaytestStepStarted = true;
	switch (S.Act)
	{
	case EAct::Teleport:
		if (bStart)
		{
			LastMoveInput = FVector2D::ZeroVector;
			SetActorLocation(S.Loc, false, nullptr, ETeleportType::TeleportPhysics);
			PC->SetControlRotation(S.Rot);
		}
		// Down the sights the line starts at the eye, not at the chest: aimed from there every shot went 15 cm over its mark.
		if (!S.LookAt.IsZero() && SightAlpha > 0.9f)
		{
			PC->SetControlRotation((S.LookAt - GetSightEye()).Rotation());
		}
		break;
	case EAct::Move:
		LastMoveInput = S.Move;
		bWantsSprint = S.bFlag;
		break;
	case EAct::Turn:
	{
		FRotator R = PC->GetControlRotation();
		R += S.Rot * (DeltaSeconds / FMath::Max(S.Seconds, 0.01f));
		PC->SetControlRotation(R);
		break;
	}
	case EAct::Look:
	{
		FRotator R = PC->GetControlRotation();
		R.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(R.Pitch), S.Rot.Pitch, DeltaSeconds, 5.f);
		PC->SetControlRotation(R);
		break;
	}
	case EAct::Fire:
	{
		// Semi-auto: press and release once per shot at the step's rate.
		const float Period = (S.Seconds - 1.2f) / FMath::Max(S.Count, 1);
		const int32 Due = FMath::Min(S.Count, FMath::FloorToInt(PlaytestStepTime / FMath::Max(Period, 0.05f)) + 1);
		if (bFireHeld)
		{
			bFireHeld = false;
		}
		else if (PlaytestShots < Due)
		{
			bTriggerReset = true;
			bFireHeld = true;
			++PlaytestShots;
		}
		break;
	}
	case EAct::Aim:
		if (bStart) { SetAimHeld(S.bFlag); }
		break;
	case EAct::Sight:
		// Not SetSightView: that saves the player's preference to GameUserSettings.ini. Restored at the end.
		if (bStart) { if (!bPlaytestSightSaved) { bPlaytestSightSaved = true; bPlaytestSightWas = bSightView; } bSightView = S.bFlag; }
		break;
	case EAct::Reload:
		if (bStart) { TryStartReload(); }
		break;
	case EAct::Light:
		if (bStart) { ServerSetFlashlight(S.bFlag); }
		break;
	case EAct::RoomLights:
		if (bStart) { Input_RangeLights(); }
		break;
	case EAct::Crouch:
		if (bStart && bIsCrouched != S.bFlag) { Input_Crouch(); }
		break;
	case EAct::Lean:
		if (bStart) { LeanRightHeld = S.Move.X > 0.f ? 1.f : 0.f; LeanLeftHeld = S.Move.X < 0.f ? 1.f : 0.f; }
		break;
	case EAct::AimAtSuspect:
	{
		const ALFTestSuspect* Best = nullptr;
		double BestD = TNumericLimits<double>::Max();
		for (TActorIterator<ALFTestSuspect> It(GetWorld()); It; ++It)
		{
			const double D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
			if (!It->IsDead() && D < BestD) { Best = *It; BestD = D; }
		}
		if (Best)
		{
			// From the eye, as a player would put the view on the chest.
			const FVector Aim = Best->GetActorLocation() + FVector(0.f, 0.f, S.Loc.Z);
			const FRotator Want = (Aim - (GetActorLocation() + FVector(0.f, 0.f, 60.f))).Rotation();
			PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, DeltaSeconds, 9.f));
		}
		break;
	}
	case EAct::Jump:
		if (bStart) { Input_JumpStart(); } else if (PlaytestStepTime > 0.2f) { Input_JumpStop(); }
		break;
	case EAct::Holster:
		if (bStart) { Input_Holster(); }
		break;
	case EAct::Command:
		if (bStart) { PC->ConsoleCommand(S.Text); }
		break;
	case EAct::Quit:
		if (PlaytestStepTime >= S.Seconds)
		{
			if (CVarLFPlaytestAudio.GetValueOnGameThread() > 0 && !bPlaytestAudioSaved)
			{
				bPlaytestAudioSaved = true;
				if (GLFPlaytestRecorder)
				{
					GLFPlaytestRecorder->Stop(GetWorld(), FPaths::ProjectSavedDir() / TEXT("BouncedWavFiles/lf_playtest.wav"), PlaytestTime);
					GLFPlaytestRecorder.Reset();
				}
			}
			if (bPlaytestSightSaved) { bSightView = bPlaytestSightWas; }
			GLog->Flush();
			PC->ConsoleCommand(TEXT("quit"));
		}
		break;
	default:
		break;
	}

	if (bStart)
	{
		PlaytestStepShot = 0;
		UE_LOG(LogTemp, Display, TEXT("CAPTURE step %d = %s t=%.2f"), PlaytestStep, S.Name, PlaytestTime);
	}
	// A frame every lf.PlaytestFrameSeconds once the level has settled; every frame in the motion clips. Names carry the
	// step and the count inside it, so the same name is the same moment in every round.
	const float Every = (S.bClip || (RouteName.IsEmpty() && IsClip(S.Name))) ? 0.f : CVarLFPlaytestFrame.GetValueOnGameThread();
	if (CVarLFPlaytestShots.GetValueOnGameThread() > 0 && PlaytestStep > 0 && S.Act != EAct::Quit && PlaytestTime - PlaytestLastShot >= Every - 0.001f)
	{
		PlaytestLastShot = PlaytestTime;
		const FString Name = FString::Printf(TEXT("%02d_%s_%03d"), PlaytestStep, S.Name, PlaytestStepShot++);
		UE_LOG(LogTemp, Display, TEXT("CAPTURE shot %d = %s (t=%.2f loc=%s rot=%s)"), PlaytestShot, *Name, PlaytestTime,
			*GetActorLocation().ToCompactString(), *PC->GetControlRotation().ToCompactString());
		++PlaytestShot;
		// The game's own frame (realism_round.ps1 opens the window at the shot size). HighResShot draws the halted moment
		// several times more: everything that moves by itself then keeps its last motion while it stands still, and the
		// temporal anti-aliasing tears its edges into a saw-tooth that the player never sees (S3-13).
		static TAutoConsoleVariable<int32> CVarOld(TEXT("lf.PlaytestHighRes"), 0, TEXT("1 = take the pictures with HighResShot, as before 2026-12-13."));
		PC->ConsoleCommand(CVarOld.GetValueOnGameThread() > 0 ? TEXT("HighResShot ") + CVarLFPlaytestShotSize.GetValueOnGameThread() : FString(TEXT("Shot")));
	}

	if (PlaytestStepTime >= S.Seconds && S.Act != EAct::Quit)
	{
		if (S.Act == EAct::Move)
		{
			LastMoveInput = FVector2D::ZeroVector;
			bWantsSprint = false;
		}
		bFireHeld = false;
		++PlaytestStep;
		PlaytestStepTime = 0.f;
		PlaytestShots = 0;
		bPlaytestStepStarted = false;
	}
}
