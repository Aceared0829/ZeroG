#include "ZeroG/Gameplay/Helpers/AttackStutter.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Animation/AnimInstance.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAttackStutterPlaybackTest, "ZeroG.Regression.AttackStutter.PlaybackIdentity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAttackStutterPlaybackTest::RunTest(const FString& Parameters)
{
	const UAnimInstance* Anim = GetDefault<UAnimInstance>();
	TestTrue(TEXT("Same playback"), FAttackStutter::Matches(Anim, 7, Anim, 7));
	TestFalse(TEXT("Same montage replay"), FAttackStutter::Matches(Anim, 7, Anim, 8));
	TestFalse(TEXT("Expired animation"), FAttackStutter::Matches(nullptr, 7, nullptr, 7));
	TestFalse(TEXT("Invalid playback"), FAttackStutter::Matches(Anim, INDEX_NONE, Anim, INDEX_NONE));
	return true;
}
#endif
