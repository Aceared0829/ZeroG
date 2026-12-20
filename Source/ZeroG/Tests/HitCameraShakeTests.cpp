#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "ZeroG/Player/ZeroGCharacter.h"
#include "ZeroG/Player/ZeroGHitCameraShake.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FZeroGHitCameraShakeTest, "ZeroG.Regression.HitCameraShake",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FZeroGHitCameraShakeTest::RunTest(const FString& Parameters)
{
	const AZeroGCharacter* Player = GetDefault<AZeroGCharacter>();
	TestEqual(TEXT("默认命中震动"), Player->HitCameraShakeClass.Get(), UZeroGHitCameraShake::StaticClass());
	UZeroGHitCameraShake* Shake = NewObject<UZeroGHitCameraShake>();
	TestTrue(TEXT("同类震动不叠加"), Shake->bSingleInstance);
	Shake->StartShake(nullptr, Player->HitCameraShakeScale, ECameraShakePlaySpace::CameraLocal);
	FMinimalViewInfo View;
	const FMinimalViewInfo BaseView = View;
	Shake->UpdateAndApplyCameraShake(1.f / 60.f, 1.f, View);
	TestFalse(TEXT("命中后镜头发生偏转"), View.Rotation.Equals(BaseView.Rotation));
	TestEqual(TEXT("不改变视野角"), View.FOV, BaseView.FOV);
	TestTrue(TEXT("不平移镜头"), View.Location.Equals(BaseView.Location));
	TestEqual(TEXT("不滚转镜头"), View.Rotation.Roll, BaseView.Rotation.Roll);
	Shake->UpdateAndApplyCameraShake(0.15f, 1.f, View);
	TestTrue(TEXT("震动在 0.17 秒内结束"), Shake->IsFinished());
	return true;
}

#endif
