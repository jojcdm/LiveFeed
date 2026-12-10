// LIVE FEED - scripted playtest (2026-12-09, Jack: "play both the range and the motel, find realism flaws").
// lf.Playtest 1 plays Lvl_Range, 2 plays Lvl_Motel_Slice, the way a player would (walk in, shoot strings hip and in
// sight view, reload to empty, wall tuck, light on/off, fast turns, sprint, crouch, look down; in the motel: the lot in
// the rain, the stairs, the walkway, room 205 and its bathroom, shooting walls and glass). A screenshot every
// lf.PlaytestFrameSeconds (logged "CAPTURE shot N = name" so Scripts/tools can rename them) and a perf line per
// second. Off (0) by default; nothing runs in normal play.
#include "Bodycam/LFBodycamCharacter.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "RHI.h"

static TAutoConsoleVariable<int32> CVarLFPlaytest(TEXT("lf.Playtest"), 0,
	TEXT("Scripted playtest with screenshots: 1 = Lvl_Range, 2 = Lvl_Motel_Slice, 0 = off."));
static TAutoConsoleVariable<float> CVarLFPlaytestFrame(TEXT("lf.PlaytestFrameSeconds"), 0.25f,
	TEXT("Seconds between playtest screenshots."));

namespace LFPlaytest
{
	enum class EAct : uint8 { Wait, Teleport, Move, Turn, Fire, Aim, Sight, Reload, Light, RoomLights, Crouch, Look, Quit };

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
	};

	FStep At(const TCHAR* N, const FVector& L, const FRotator& R) { FStep S{ N, EAct::Teleport, 0.6f }; S.Loc = L; S.Rot = R; return S; }
	FStep Walk(const TCHAR* N, float Sec, FVector2D M = FVector2D(0.f, 1.f), bool bSprint = false) { FStep S{ N, EAct::Move, Sec }; S.Move = M; S.bFlag = bSprint; return S; }
	FStep Turn(const TCHAR* N, float Sec, const FRotator& By) { FStep S{ N, EAct::Turn, Sec }; S.Rot = By; return S; }
	FStep Fire(const TCHAR* N, int32 Shots, float Rate = 4.f) { FStep S{ N, EAct::Fire, Shots / Rate + 1.2f }; S.Count = Shots; return S; }
	FStep Flag(const TCHAR* N, EAct A, bool bOn, float Sec = 1.f) { FStep S{ N, A, Sec }; S.bFlag = bOn; return S; }
	FStep Look(const TCHAR* N, float Sec, float Pitch) { FStep S{ N, EAct::Look, Sec }; S.Rot = FRotator(Pitch, 0.f, 0.f); return S; }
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
			At(TEXT("downrange"), FVector(150.f, 200.f, 100.f), FRotator::ZeroRotator),   // past the shelf (x 0 is inside it)
			Walk(TEXT("sprint"), 3.f, FVector2D(0.f, 1.f), true),
			Walk(TEXT("stop"), 1.0f, FVector2D::ZeroVector),
			Flag(TEXT("crouch"), EAct::Crouch, true, 1.5f),
			Walk(TEXT("crouch_walk"), 1.5f),
			Flag(TEXT("stand"), EAct::Crouch, false, 1.0f),
			Look(TEXT("look_down"), 1.5f, -70.f),
			Look(TEXT("look_level"), 0.8f, 0.f),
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
	const TArray<FStep>& Steps = Mode == 2 ? Motel() : Range();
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
	case EAct::Quit:
		if (PlaytestStepTime >= S.Seconds)
		{
			if (bPlaytestSightSaved) { bSightView = bPlaytestSightWas; }
			GLog->Flush();
			PC->ConsoleCommand(TEXT("quit"));
		}
		break;
	default:
		break;
	}

	// A frame every lf.PlaytestFrameSeconds once the level has settled.
	if (PlaytestStep > 0 && PlaytestTime - PlaytestLastShot >= CVarLFPlaytestFrame.GetValueOnGameThread())
	{
		PlaytestLastShot = PlaytestTime;
		const FString Name = FString::Printf(TEXT("pt%d_%04d_%s"), Mode, PlaytestShot, S.Name);
		UE_LOG(LogTemp, Display, TEXT("CAPTURE shot %d = %s (t=%.2f loc=%s rot=%s)"), PlaytestShot, *Name, PlaytestTime,
			*GetActorLocation().ToCompactString(), *PC->GetControlRotation().ToCompactString());
		++PlaytestShot;
		PC->ConsoleCommand(TEXT("HighResShot 1280x720"));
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
