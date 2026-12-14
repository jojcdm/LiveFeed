#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Weapon/LFAimSpring.h"
#include "Weapon/LFAimLag.h"
#include "LFBodycamCharacter.generated.h"

class ULFBodycamRigComponent;
class ULFWeaponDynamicsComponent;
class ULFMuzzleFlashComponent;
class ULFGunMeshComponent;
class ULFWeaponProfile;
struct FLFShotInfo;
class ULFBodycamSettings;
class UCameraComponent;
class USkeletalMeshComponent;
class USkinnedMeshComponent;
class UPoseableMeshComponent;
class USpotLightComponent;
class UPointLightComponent;
class UStaticMeshComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UENUM(BlueprintType)
enum class ELFWeaponKind : uint8
{
	Pistol,
	Rifle
};

/** What the gun hand is doing. Aiming and compressed ready are separate flags on top of Ready. */
UENUM(BlueprintType)
enum class ELFGunState : uint8
{
	Holstered,
	Drawing,
	Ready,
	Reloading,
	Holstering
};

UCLASS()
class LIVEFEED_API ALFBodycamCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ALFBodycamCharacter(const FObjectInitializer& Initializer);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void MoveBlockedBy(const FHitResult& Impact) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Rifle held by the rifle animation (hand socket); the rig adds sway and recoil about the grip. */
	bool HasAnimatedGrip() const { return bAnimatedGrip; }
	/** Pistol: the arms are placed by IK on the pose this character computes every frame. */
	bool IsHandgun() const { return bHandgun; }
	/** Either armed body (shown in the chest cam, head hidden, crouch pose). */
	bool IsArmed() const { return bAnimatedGrip || bHandgun; }
	/** An anim graph of a Blueprint subclass drives the legs, pelvis and torso (the Game Animation Sample officer): LiveFeed
	 *  keeps the body mesh, its anim class and the gait speeds as that Blueprint sets them and layers only the arms and gun. */
	bool HasExternalLocomotion() const { return bExternalLocomotion; }
	/** Where the player is looking: control rotation where there is a controller, else the replicated view. */
	FRotator GetAimRotation() const;
	/** 0 = low/compressed ready, 1 = fully raised to aim. */
	float GetAimAlpha() const { return bHandgun ? AimAlpha : 0.f; }
	/** Sight view (B): aiming puts the view at the dominant eye, looking down the sights. 0..1 while it blends in. */
	bool IsSightView() const { return bSightView; }
	float GetSightAlpha() const { return bHandgun ? SightAlpha : 0.f; }
	/** 0..1: how far the elbows tuck down and in (chest-camera aim and the reload's workspace pose). */
	float GetElbowTuckAlpha() const { return bHandgun ? ElbowTuckAlpha : 0.f; }
	/** The gun's lag behind the view while aiming, deg (X yaw, Y pitch). */
	FVector2D GetAimLag() const { return AimLag.Lag; }
	void SetSightView(bool bOn);
	/** The aiming eye (world), where the sight-view camera sits. */
	FVector GetSightEye() const;
	/** The eye the gun was lined up with this frame (carried along if the body has moved since): where the camera goes in
	 *  sight view, so the sights stay in line whatever the head does. */
	FVector GetSightEyeForView() const;
	const UCameraComponent* GetBodycamCamera() const { return BodycamCamera; }
	ELFGunState GetGunState() const { return GunState; }
	/** Handgun IK targets for this frame (world): the HandGrip_R socket transform the gun should be at, the support
	 *  hand's target when off the gun, and how much the support hand is on the gun (1 = two-handed grip). */
	bool GetHandgunIK(FTransform& OutGrip, FVector& OutSupportHand, float& OutSupportOnGun) const;

	/** Where the support palm goes on the LF-9's frame (cm, the gun mesh's own space): its VB_ik_hand_l socket, if the
	 *  mesh has one (Scripts/add_lf9_support_socket.py; 2026-12-09, Jack's list 2). False = no socket. */
	bool GetLF9SupportSocket(FVector& OutPalmInMesh) const;
	/** World targets for the trigger finger's pad and the two thumb tips, with how far to apply them (0..1). */
	bool GetFingerTargets(FVector& OutTrigger, FVector& OutSupportThumb, FVector& OutStrongThumb, float& OutWeight, float& OutThumbWeight) const;
	/** The LF-9 is the pistol in the hands (bUseLF9 and its mesh loaded). */
	bool IsLF9() const { return bHandgun && bLF9; }
	/** LF-9 only: its own frame in the world (origin at the grip web), and how much each hand is on the grip (0..1). */
	bool GetLF9Grip(FTransform& OutFrame, float& OutStrong, float& OutSupport) const;
	/** The pistol mesh's place on the weapon mount (the gun frame): scale for the old pistol, the web offset for the LF-9. */
	FTransform GetPistolMeshRelative() const;
	/** Rear sight notch relative to the grip, gun frame, cm: from the LF-9's RearSightNotch marker, else the setting. */
	FVector GetPistolSightFromGrip() const;
	bool IsSprinting() const { return bIsSprinting; }
	float GetLeanAxis() const { return LeanAxis; }
	USceneComponent* GetWeaponMount() const { return WeaponMount; }
	const ULFBodycamSettings* GetBodycamSettings() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bodycam")
	TSoftObjectPtr<ULFBodycamSettings> SettingsAsset;

	/** Real-gun handling data for the rifle. Empty = built-in M4-type carbine with M855 (see Source/LiveFeed/Weapon/README.md). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon")
	TSoftObjectPtr<ULFWeaponProfile> WeaponProfile;

	/** Handgun data. Empty = built-in LF-9 duty pistol, 9 mm 124 gr (Docs/Handgun_Spec.md). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon")
	TSoftObjectPtr<ULFWeaponProfile> PistolProfile;

	/** The gun the officer carries. The pistol is the default; the rifle path is kept intact. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weapon")
	ELFWeaponKind StartingWeapon = ELFWeaponKind::Pistol;

	/** Set by a Blueprint subclass whose own anim graph and movement logic drive the body (BP_LFOfficer_GASP, made by
	 *  Scripts/create_gasp_officer.py). See HasExternalLocomotion. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Locomotion")
	bool bExternalLocomotion = false;

	/** Muzzle position and barrel direction right now (the bullet's real start point and heading). */
	void GetMuzzle(FVector& OutOrigin, FVector& OutDirection) const;

	/** He is standing in or stepping over a body this tick: he goes slowly (P2-08). Called every tick while it lasts. */
	void WadeThroughBody();
	/** On a flight of stairs: two steps up or down within a moment (P2-12). */
	bool IsOnStairs() const;

	/** Ejection port position and the direction cases and port smoke leave it. */
	void GetEjectionPort(FVector& OutPos, FVector& OutDirection) const;

	/** Range debug readout (F1): shots since the last reset and the time between the last two shots. */
	bool IsRangeReadoutOn() const { return bRangeReadout; }
	int32 GetShotCount() const { return ShotCount; }
	float GetLastSplit() const { return LastSplit; }
	/** The last refused reload's reason and how long ago it was (s); a negative age means none yet. */
	const FString& GetReloadNotice(float& OutAge) const;

	/** Starts a reload if one is possible (R). If not, the support hand tugs at the empty pouch and the F1 readout
	 *  says why. Returns true if the reload started. */
	bool TryStartReload();
	bool IsReloading() const { return GunState == ELFGunState::Reloading; }

	/** Reload magazines, for tests and the debug readout. */
	struct FReloadMagState
	{
		float Phase = 0.f;              // reload progress 0..1 (0 when not reloading)
		bool bGunMagVisible = true;     // the magazine in the gun (seated, or sliding out)
		bool bHandMagVisible = false;   // the new magazine, separate, in the support hand
		bool bOldMagDropped = false;    // the empty one has been let go as its own physics object
		float HandMagOutCm = 0.f;       // how far below its seat the new magazine is, along the magwell (0 = seated)
		FVector HandMagTopWorld = FVector::ZeroVector;
		FVector HandOnMagWorld = FVector::ZeroVector;   // where the support hand's wrist is told to be to hold it
		FVector HandMagTopInBody = FVector::ZeroVector; // body frame (X forward from the shoulders, Z up), cm
		TWeakObjectPtr<AActor> DroppedMag;
	};
	const FReloadMagState& GetReloadMagState() const { return MagState; }
	USkeletalMeshComponent* GetHandMagazine() const { return HandMagazine; }
	ULFWeaponDynamicsComponent* GetWeaponDynamics() const { return WeaponDynamics; }
	/** 0..1: how far the gun is pulled back and tipped up by something in front of the muzzle (wall, door, person). */
	float GetObstructionAlpha() const { return ObstructionAlpha; }

	/** How far the gun is tucked into compressed ready by a wall ahead of the camera (0-1). */
	float GetWallTuckAlpha() const { return WallTuckAlpha; }
	/** How the chest moves with the hands' work (draw, holster, reload): degrees for the body camera and cm of drop. */
	const FRotator& GetHandlingTurn() const { return HandlingTurn; }
	/** A wall at the lens: how far arms and gun go back with it, and down out of its way (world, cm). */
	FVector GetWallShift() const;
	FVector GetWallPush() const;
	/** What of that is in the body's bones now (world). */
	FVector GetBodyShift() const;
	/** Leaning while looking down the sights: eye, arms and gun go over together, the head stays level (world, cm). */
	FVector GetSightLeanShift() const;
	float GetHandlingDropCm() const { return HandlingDropCm; }
	/** Where the muzzle would be this frame with nothing in the way (world). */
	FVector GetUnobstructedMuzzle() const { return UnobstructedMuzzle; }
	/** Where the posed gun's muzzle is this frame, after obstruction (world). */
	FVector GetPosedMuzzle() const { return PosedMuzzle; }
	FVector GetPosedBarrel() const { return PosedBarrel; }
	/** Tests: hold or release the aim as the aim button does. */
	void SetAimHeldForTest(bool bAim) { SetAimHeld(bAim); }
	void SetMoveForTest(const FVector2D& Move, bool bSprint) { LastMoveInput = Move; bWantsSprint = bSprint; }
	/** Tests: the move keys (X right, Y forward) and the sprint key, as the input handlers would set them. */
	void SetMoveIntentForTest(FVector2D Move, bool bSprint) { LastMoveInput = Move; bWantsSprint = bSprint; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Bodycam")
	TObjectPtr<ULFBodycamRigComponent> BodycamRig;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Bodycam")
	TObjectPtr<UCameraComponent> BodycamCamera;

	/** The MetaHuman body (MetaHumanBodyMesh) in the hidden mannequin's pose; empty when there is none. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Bodycam")
	TObjectPtr<class ULFMetaHumanPoseComponent> MetaHumanBody;
public:
	/** The visible body: the MetaHuman when it is in use, else the mannequin. */
	USkeletalMeshComponent* GetVisibleBody() const;
	bool IsMetaHumanBodyActive() const { return bMetaHumanBody; }
protected:
	bool bMetaHumanBody = false;
	/** The mannequin stays visible, masked to its gloved hands, over the MetaHuman. */
	bool bGloveHandsFromMannequin = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<USceneComponent> WeaponMount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<USkeletalMeshComponent> RifleMesh;

	/** The pistol: a poseable mesh so the slide and magazine bones can move. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<UPoseableMeshComponent> PistolMesh;

	/** What is drawn of it: a skeletal mesh copying PistolMesh's bones (clean motion vectors). Made in SetupPistol. */
	UPROPERTY(Transient)
	TObjectPtr<ULFGunMeshComponent> PistolVisual;

	/** The new magazine during a reload (LF-9): a second copy of the gun mesh showing only its magazine part, attached
	 *  to the gun and moved by the support hand from the pouch into the magwell. Made in SetupPistol. */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> HandMagazine;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<USpotLightComponent> Flashlight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<ULFWeaponDynamicsComponent> WeaponDynamics;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<ULFMuzzleFlashComponent> MuzzleFlash;

	/** Wide dim spill around the flashlight hotspot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Weapon")
	TObjectPtr<USpotLightComponent> FlashlightSpill;

	/** The weapon light's bounce off whatever it hits, back onto the hands and gun (Jack's list #104; playtest round 4:
	 *  in the dark motel room they were a pure black silhouette). Small, shadowless, scaled by the hit distance. */
	UPROPERTY(VisibleAnywhere, Category="Weapon")
	TObjectPtr<class UPointLightComponent> FlashlightBounce;

	/** Stands on the patch the beam lights, facing away from that surface (FlashlightRoomBounce). */
	UPROPERTY()
	TObjectPtr<class USpotLightComponent> FlashlightRoomBounce;

	/** Optional laser module (K): the dot where the beam lands, and its faint glow on the surface. They live on a small
	 *  local actor of their own (made in BeginPlay): a dot component on the character itself was never drawn. */
	UPROPERTY(Transient)
	TObjectPtr<AActor> LaserDotActor;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> LaserDot;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> LaserGlow;

	UPROPERTY(ReplicatedUsing=OnRep_FlashlightOn, BlueprintReadOnly, Category="Weapon")
	bool bFlashlightOn = true;

	UFUNCTION()
	void OnRep_FlashlightOn();

	UFUNCTION(Server, Reliable)
	void ServerSetFlashlight(bool bOn);

	UPROPERTY(Transient)
	TObjectPtr<ULFBodycamSettings> LoadedSettings;

	UPROPERTY(ReplicatedUsing=OnRep_IsSprinting, BlueprintReadOnly, Category="Movement")
	bool bIsSprinting = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Movement")
	float LeanAxis = 0.f;

	UFUNCTION()
	void OnRep_IsSprinting();

	UFUNCTION(Server, Reliable)
	void ServerSetSprinting(bool bNewSprinting);

	UFUNCTION(Server, Unreliable)
	void ServerSetLean(float NewLean);

	UFUNCTION(Server, Reliable)
	void ServerFire(FVector_NetQuantize Origin, FVector_NetQuantizeNormal Direction);

	/** The shot itself (flash for everyone but the shooter). Impacts follow as the bullet flies (MulticastImpactFX). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFireFX();

	/** A bullet entered, left or glanced off something: debris and a mark (ELFBallisticMaterial, ELFBulletEventKind).
	 *  Energy10J: the bullet's energy there, in 10 J steps (sizes the debris). */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastImpactFX(FVector_NetQuantize Point, FVector_NetQuantizeNormal Normal, FVector_NetQuantizeNormal Dir, uint8 Material, uint8 Kind, uint8 Energy10J);

	UPROPERTY(ReplicatedUsing=OnRep_GunState, BlueprintReadOnly, Category="Weapon")
	ELFGunState GunState = ELFGunState::Ready;

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Weapon")
	bool bAimHeld = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Weapon")
	bool bCompressedReady = false;

	UPROPERTY(Replicated, BlueprintReadOnly, Category="Weapon")
	bool bReloadTactical = false;

	UFUNCTION()
	void OnRep_GunState();

	UFUNCTION(Server, Reliable)
	void ServerSetGunState(ELFGunState NewState, bool bTactical);

	UFUNCTION(Server, Reliable)
	void ServerSetAim(bool bAim, bool bCompressed);

	UFUNCTION(Server, Reliable)
	void ServerResetRange();

private:
	bool bAnimatedGrip = false;
	bool bHandgun = false;

	USkinnedMeshComponent* GunMesh() const;
	void SetupPistol();
	void SetGunState(ELFGunState NewState);
	void TickGunState(float DeltaSeconds);
	void UpdateHandgunPose(float DeltaSeconds);
	void UpdatePistolBones();
	void SpawnBrass();
	/** A round into a parked car's side or rear window: the tempered pane crumbles out of its frame (Realism #75). */
	void ShatterTemperedPane(const FHitResult& Probe, const FVector& Dir);
	/** A spent case touching something: its first landing plays the brass-drop sound (the clip holds the bounces). */
	UFUNCTION()
	void OnBrassHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse,
		const FHitResult& Hit);
	void ServerAmmoReload(bool bTactical);
	void SetAimHeld(bool bAim);
	void SetCompressed(bool bCompressed);

	void Input_AimStart();
	void Input_AimStop();
	void Input_Reload();
	void Input_Holster();
	void Input_Compressed();
	void Input_RangeLights();
	void Input_RangeReset();
	void Input_RangeReadout();
	void Input_Laser();
	void Input_SightView();
	void UpdateLaser();
	void SpawnLaserDot();
	void EmitGunSmoke();
	void TickGunSmokeWisp(float DeltaSeconds);

	/** Scripted playtest (lf.Playtest, LFBodycamPlaytest.cpp): drives this character through a level with screenshots. */
	void TickPlaytest(float DeltaSeconds);
	int32 PlaytestStep = 0;
	int32 PlaytestShot = 0;
	int32 PlaytestShots = 0;
	int32 PlaytestStepShot = 0;
	bool bPlaytestAudioSaved = false;
	int32 PlaytestFrames = 0;
	bool bPlaytestSightSaved = false;
	bool bPlaytestSightWas = false;
	bool bPlaytestStepStarted = false;
	float PlaytestTime = 0.f;
	float PlaytestStepTime = 0.f;
	float PlaytestLastShot = -1.f;
	float PlaytestSumDt = 0.f;
	float PlaytestSumGpu = 0.f;
	float PlaytestMaxDt = 0.f;
public:
	/** Weapon light intensity scale from the near-field limit (1 = far field), and the beam's traced distance. */
	float GetFlashlightNearScale() const { return FlashlightNearScale; }
	float GetFlashlightHitDistanceCm() const { return FlashlightHitCm; }
private:
	float FlashlightHitCm = 1.0e5f;
	FVector FlashlightHitAt = FVector::ZeroVector, FlashlightHitNormal = FVector::UpVector;
	/** Rough diffuse reflectance of what the weapon light is on (by ballistic material): the bounce onto the hands. */
	float FlashlightHitAlbedo = 0.5f;
	void BuildInput();
	void UpdateMovementSpeed();
	/** Full-body locomotion: feed our walk/sprint/crouch state to the sample Blueprint's CharacterInputState, keep its own
	 *  input mapping and cameras out, and keep the body facing the aim. */
	void SyncExternalLocomotion();
	/** The gait speeds for the ground under him: full, or the pace of stairs or of wading through a body. */
	void UpdateGroundPace();
	float WadeUntil = -10.f, StairsUntil = -10.f, LastRiserAt = -10.f, LastFloorZ = 0.f, PaceCap = 0.f;
	struct FExternalWishes
	{
		FStructProperty* State = nullptr;
		FBoolProperty* Sprint = nullptr;
		FBoolProperty* Walk = nullptr;
		FBoolProperty* Strafe = nullptr;
		FBoolProperty* Crouch = nullptr;
		FBoolProperty* Aim = nullptr;
		bool bLookedUp = false;
	} ExternalWishes;
	void SetSprinting(bool bNew);
	void SetLean(float NewLean);
	void FireOnce();
	void HandleShot(const FLFShotInfo& Shot);
	void PlayShotFX(const FLFShotInfo& Shot);
	void AttachMuzzleFlash();
	void ApplyFlashlightSettings();
	/** Near-field limit of the weapon light (FlashlightNearFieldCm): scales both beams by d^2 / (d^2 + Near^2). */
	void TickFlashlightNearField();
	float FlashlightMainCd = 0.f;
	float FlashlightSpillCd = 0.f;
	float FlashlightNearScale = 1.f;
	float FlashlightHotScale = 1.f;   // the hotspot alone, lower while the beam is on somebody close
	void SetFlashlightVisible(bool bOn);

	void Input_Move(const FInputActionValue& Value);
	void Input_Look(const FInputActionValue& Value);
	void Input_JumpStart();
	void Input_JumpStop();
	void Input_SprintStart();
	void Input_SprintStop();
	void Input_Crouch();
	void Input_LeanLeft(const FInputActionValue& Value);
	void Input_LeanRight(const FInputActionValue& Value);
	void Input_FireStart();
	void Input_FireStop();
	void Input_Flashlight();

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> MappingContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CrouchAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LeanLeftAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LeanRightAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FireAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FlashlightAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AimAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ReloadAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HolsterAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CompressedAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RangeLightsAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RangeResetAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RangeReadoutAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LaserAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SightViewAction;

	// Range readout and gun-smoke wisp bookkeeping (local).
	bool bRangeReadout = false;
	bool bSightView = false;   // local, saved in GameUserSettings.ini
	float SightRaw = 0.f;
	float SightAlpha = 0.f;
	float SightSettleTime = 0.f;   // seconds since the gun arrived in sight view (the settle overshoot)
	float ElbowTuckAlpha = 0.f;
	bool bLaserOn = false;   // local only: other players don't see this player's laser yet
	int32 ShotCount = 0;
	double LastShotTime = -1.0;
	double LastBumpTime = -10.0;   // last time he ran into something hard
	double ReelUntil = -10.0;      // ... hard enough to stop him for a moment
	double JumpAt = -1.0;          // the knees have bent, the feet leave the ground then
	/** The part of a walking wish (world, flat) that a wall close in front leaves: nobody walks with his chest lens on the blocks. */
	FVector ShortOfWall(const FVector& Wish) const;
	double PendingShotUntil = -10.0;   // a trigger pull waiting for the barrel to come onto the view
	float PressOutAlpha = 0.f;     // 1 = trigger held against a wall: the muzzle comes down to where the bullet can go
	float LastSplit = 0.f;
	double LastSmokeShotTime = -100.0;
	float WispAccumulator = 0.f;
	/** Barrel heat in shots (each shot adds 1, cools with BarrelCoolSeconds), at the last shot: how long and dense the
	 *  barrel thread is. */
	float BarrelHeat = 0.f;
	bool bThreading = false;
	/** Fired cases lying around (oldest first), capped at BrassMaxOnFloor. */
	TArray<TWeakObjectPtr<AActor>> BrassOnFloor;
	/** Bouncy, slidey brass on concrete. */
	UPROPERTY(Transient)
	TObjectPtr<class UPhysicalMaterial> BrassPhysMat;
	/** Bodycam shutter for the next shot's flash: short in daylight, wide open at night (see PickFlashShutterMs). */
	float PickFlashShutterMs() const;

	FVector2D LastMoveInput = FVector2D::ZeroVector;   // raw key/stick input
	FVector2D SmoothedMove = FVector2D::ZeroVector;    // ramped input actually applied
	bool bWantsSprint = false;
	float LeanLeftHeld = 0.f;
	float LeanRightHeld = 0.f;
	bool bFireHeld = false;
	bool bTriggerReset = true;   // semi-auto: one shot per trigger press
	double ServerNextShotTime = 0.0;

	// Gun state timeline (runs on every machine from the replicated state).
	float GunStateTime = 0.f;
	bool bReloadApplied = false;
	float AimAlpha = 0.f;          // eased raise to aim
	FVector2D FreeAim = FVector2D::ZeroVector;   // the gun's lead on the view, deg (yaw, pitch); see bFreeAim
	void TickFreeAim(float DeltaSeconds);

	/** Vaulting (Space at a waist-high obstacle): a hand plant on the top, the body swung over, a heavy landing.
	 *  TryVault finds an obstacle 40-125 cm high and at most 1 m deep with room to land, and starts the vault. */
	bool TryVault();
	void TickVault(float DeltaSeconds);
	bool bVaulting = false;
	bool bVaultPlanted = false;
	float VaultTime = 0.f;
	FVector VaultStart = FVector::ZeroVector, VaultTop = FVector::ZeroVector, VaultEnd = FVector::ZeroVector;
	FVector VaultDir = FVector::ForwardVector;
	float AimRaw = 0.f;            // linear ramp behind AimAlpha
	float CompressedRaw = 0.f;
	FLFAimSpring AimSpring;        // barrel onto the point under screen centre
	bool bAimSpringValid = false;
	FLFAimLag AimLag;              // the gun trailing the view (inertia), movement sway
	float StridePhase = 0.f;       // walking figure-eight phase, rad
	float AimSightUsed = 0.f;      // sights' distance in front of the eyes this frame (arm reach limited)

	// Handgun IK output for the body mesh (world space), and the gun's visibility.
	FTransform HandgunGrip = FTransform::Identity;
	FVector SupportHandTarget = FVector::ZeroVector;
	float SupportOnGun = 1.f;
	bool bHandgunPoseValid = false;
	bool bGunVisible = true;
	bool bMagazineVisible = true;

	// Pistol mesh bones.
	FVector SlideRestLocation = FVector::ZeroVector;
	FVector SlideBackAxis = FVector(0.f, -1.f, 0.f);
	FVector TriggerRestLocation = FVector::ZeroVector;
	FVector BarrelRestLocation = FVector::ZeroVector;
	FVector MagazineRestLocation = FVector::ZeroVector;
	float MagazineDropCm = 0.f;    // the stripped magazine falling out of the well
	int32 MagazineSlot = INDEX_NONE;   // the LF-9's magazine material slot (the only part HandMagazine shows)
	FReloadMagState MagState;
	float ChestCamAheadOfEyeCm = -3.6f;   // chest lens ahead of the eyes along the look (measured each frame)
	FRotator AppliedSway = FRotator::ZeroRotator;   // the hold sway actually put on the gun this frame
	float ObstructionAlpha = 0.f;         // 0..1 smoothed: how far a wall in front has pushed the gun back and up
	float StrafeLagVel = 0.f;             // the sideways speed the gun's strafe lag trails behind (cm/s)
	FRotator HandlingTurn = FRotator::ZeroRotator;
	float HandlingDropCm = 0.f;
	FVector SightEyeUsed = FVector::ZeroVector;   // world, at PoseActorLocation
	FVector PoseActorLocation = FVector::ZeroVector;   // where the actor was when the gun was posed (its movement runs later)
	FVector LF9FrontInMesh = FVector::ZeroVector;   // FrontSightTop marker, LF-9 mesh space
	float WallTuckAlpha = 0.f;            // 0..1 smoothed: the camera-sweep wall tuck into compressed ready
	float ObstructionTarget = 0.f;
	FVector UnobstructedMuzzle = FVector::ZeroVector;
	FVector PosedMuzzle = FVector::ZeroVector;
	FVector PosedBarrel = FVector::ForwardVector;
	/** Sweeps from the shoulders to the muzzle and pulls the gun back / tips it up (FLFObstruction). */
	FTransform ApplyObstruction(const FTransform& Grip, const FTransform& BodyFrame, float DeltaSeconds);
	void UpdateReloadMagazines(float U, float D, const FTransform& BodyFrame);
	void DropOldMagazine(const FTransform& MeshWorld, const FVector& Velocity);
	USkeletalMeshComponent* MakeMagazineOnly(UObject* Outer, FName Name) const;
	FVector LF9NotchInMesh = FVector::ZeroVector;   // RearSightNotch marker, LF-9 mesh space
	bool bLF9 = false;
	float TriggerPull = 0.f;       // 0 = forward, 1 = pulled through TriggerPullMm
	double RemoteSlideStart = -100.0;   // other players' pistols: slide cycle from the multicast

	// Server-side ammunition (validation only).
	int32 ServerRoundsLoaded = 0;
	TArray<int32> ServerSpareMags;
	int32 ServerMagRounds = 0;
	bool bInfiniteMagazines = false;

	// Refused reload: the support hand's tug at the empty pouch, and the reason for the F1 readout.
	double ReloadRefusedTime = -100.0;
	FString ReloadNotice;
};
