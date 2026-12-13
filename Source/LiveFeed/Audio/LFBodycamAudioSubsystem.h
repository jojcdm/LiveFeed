// LIVE FEED - everything the officer's own chest mic hears all the time: the shots and the space they ring in, the gun being
// handled, boots, cloth and belt, breath, and the place itself (fans, tubes, rain, the television, the road).
//
// It only listens: ULFWeaponDynamicsComponent::OnShot, ULFBodycamRigComponent::OnFootstep, and the character's public state
// once a tick. World sounds (impacts, brass) stay in ULFSoundSubsystem, which also plays the clips for this one.
// Clips: Scripts/synth_audio.py + Scripts/import_synth_audio.py. The mic itself: LFMicChain.h.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "LFBodycamAudioSubsystem.generated.h"

class ALFBodycamCharacter;
class ULFBodycamMicPreset;
class ULFSoundSubsystem;
class UAudioComponent;
class ULightComponent;
class USoundSubmix;
struct FLFShotInfo;

/** The space the mic is in: which tail a shot gets and which beds play. */
enum class ELFMicSpace : uint8 { Range, Room, Walkway, Lot, Count };
enum class ELFStepSurface : uint8 { Concrete, Mat, Carpet, Wet, Stairs };

UCLASS()
class LIVEFEED_API ULFBodycamAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override { return Type == EWorldType::Game || Type == EWorldType::PIE; }
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(ULFBodycamAudioSubsystem, STATGROUP_Tickables); }

	/** Pure pieces, for the tests. WallHits: how many of eight level rays meet something within RoomRayCm. */
	static ELFMicSpace SpaceFor(bool bRangeMap, bool bRoof, int32 WallHits);
	static ELFStepSurface SurfaceFor(const FString& MaterialName, bool bRubber, bool bOpenSky);
	static const TCHAR* SpaceName(ELFMicSpace Space);
	static const TCHAR* SurfaceName(ELFStepSurface Surface);
	/** Level of a footfall before the mic's gain. */
	static float StepVolume(float Intensity, bool bCrouched, bool bSprinting);

	static constexpr float RoomRayCm = 900.f;

	ELFMicSpace GetSpace() const { return Space; }

private:
	void Bind(ALFBodycamCharacter* Officer);
	/** Puts the recording chain on the mic submix, again if needed: an override sent before the mixer has registered the
	 *  submix is lost without a word (the range did that, the motel didn't). */
	void TickMic(float Dt);
	void OnShot(const FLFShotInfo& Shot);
	void OnFootstep(float FootSide, float Intensity);
	ELFMicSpace FindSpace(const ALFBodycamCharacter& Officer) const;
	void TickBeds(const ALFBodycamCharacter& Officer, float Dt);
	void TickHandling(const ALFBodycamCharacter& Officer, float Dt);
	void TickBreath(const ALFBodycamCharacter& Officer, float Dt);
	void Play(const TCHAR* Set, float Volume, float PitchSpread = 0.05f, float Delay = 0.f) const;

	struct FBed
	{
		const TCHAR* Name;
		float Level[int32(ELFMicSpace::Count)];
		TWeakObjectPtr<UAudioComponent> Voice;
		float Now = -1.f;
	};
	TArray<FBed> Beds;

	/** Failing tubes on the map, with their full brightness: the ballast buzzes with the flicker. */
	TArray<TPair<TWeakObjectPtr<ULightComponent>, float>> Tubes;
	TWeakObjectPtr<ULightComponent> Television;

	UPROPERTY(Transient)
	TObjectPtr<ULFBodycamMicPreset> Mic;
	UPROPERTY(Transient)
	TObjectPtr<USoundSubmix> MicSubmix;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> Voices;

	TWeakObjectPtr<ALFBodycamCharacter> Bound;
	ELFMicSpace Space = ELFMicSpace::Lot;
	float Weight[int32(ELFMicSpace::Count)] = {};
	bool bRangeMap = false;
	float SpaceTimer = 0.f;
	float SquelchTimer = 18.f;
	float MicTimer = 0.f;
	int32 MicTries = 0;
	int32 MicBlocks = -1;
	float BedLogTimer = 2.f;
	float BreathTimer = 0.f;
	bool bBreathIn = true;
	bool bHasChestPhase = false;
	bool bLastRising = false;
	// Last tick's state, to hear it change.
	bool bHaveState = false;
	uint8 LastGun = 0;
	bool bLastSlideLocked = false;
	bool bLastLight = false;
	bool bLastAimed = false;
	float LastReload = 0.f;
	float LastMagFall = 0.f;
	FRotator LastView = FRotator::ZeroRotator;
	float TurnRustle = 0.f;
};
