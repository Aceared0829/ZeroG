#include "ZeroGHitCameraShake.h"

#include "Shakes/WaveOscillatorCameraShakePattern.h"

UZeroGHitCameraShake::UZeroGHitCameraShake(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bSingleInstance = true;
	auto* Pattern = CreateDefaultSubobject<UWaveOscillatorCameraShakePattern>(TEXT("HitImpulse"));
	Pattern->Duration = 0.14f;
	Pattern->BlendInTime = 0.01f;
	Pattern->BlendOutTime = 0.12f;

	// 轻微俯仰和水平回弹，不改变视野角、滚转或镜头位置。
	Pattern->LocationAmplitudeMultiplier = 0.f;
	Pattern->RotationAmplitudeMultiplier = 1.f;
	Pattern->Pitch.Amplitude = 0.85f;
	Pattern->Pitch.Frequency = 12.f;
	Pattern->Pitch.InitialOffsetType = EInitialWaveOscillatorOffsetType::Zero;
	Pattern->Yaw.Amplitude = 0.35f;
	Pattern->Yaw.Frequency = 16.f;
	Pattern->Yaw.InitialOffsetType = EInitialWaveOscillatorOffsetType::Zero;
	Pattern->Roll.Amplitude = 0.f;
	SetRootShakePattern(Pattern);
}
