#include "Bodycam/LFBodycamSettings.h"

#include "Weapon/LFWeaponProfile.h"

void ULFBodycamSettings::ApplyHandgunRecoil(ULFWeaponProfile& Profile) const
{
	if (!bOverrideHandgunRecoil)
	{
		return;
	}
	// The profile's stressed and one-handed flips are multiples of the calm one: keep the one-handed flip at ~20 deg.
	const float OneHandedDeg = Profile.MuzzleRiseDeg * Profile.OneHandedRiseMultiplier;
	Profile.MuzzleRiseDeg = FlipPeakDeg;
	Profile.PeakMs = FlipPeakMs;
	Profile.ReturnDampingRatio = FlipDamping;
	Profile.ReturnMs = FlipReturnMs;
	Profile.StressedRiseMultiplier = FMath::Max(FlipStressedDeg / FlipPeakDeg, 1.f);
	Profile.StressedReturnMs = FlipStressedReturnMs;
	Profile.OneHandedRiseMultiplier = FMath::Max(OneHandedDeg / FlipPeakDeg, 1.f);
	Profile.RearwardCm = KickBackCm;
	Profile.RollBiasDeg = CantDeg;
	Profile.RollSpreadDeg = CantRandomDeg;
	Profile.YawBiasDeg = KickYawDeg;
	Profile.YawSpreadDeg = KickYawRandomDeg;
	Profile.CameraFlinchDeg = CameraFlinchDeg;
	Profile.CameraFlinchRollDeg = CameraFlinchRollDeg;
	Profile.CameraFlinchSeconds = CameraFlinchSeconds;
	Profile.RiseSpread = FlipRandomFraction;
	Profile.CameraShakeDeg = CameraShakeDeg;
}
