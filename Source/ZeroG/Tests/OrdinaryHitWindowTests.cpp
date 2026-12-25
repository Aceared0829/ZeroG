#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "ZeroG/Gameplay/Data/OrdinaryHitWindow.h"
#include "GameFramework/Character.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FOrdinaryHitWindowTest, "ZeroG.Regression.HitDetection.OrdinaryHitDedup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FOrdinaryHitWindowTest::RunTest(const FString&)
{
	AActor* First = GetMutableDefault<AActor>();
	AActor* Second = GetMutableDefault<ACharacter>();
	FOrdinaryHitWindow Window;
	Window.Begin(First);
	const uint32 Segment = Window.ActiveSegment();
	const auto Original = Window.Targets;
	Original->Add(First);
	Window.Begin(Second);
	Window.End(First);
	TestTrue(TEXT("Overlapping traces retain first target"), Window.Accepts(Segment) && Window.Targets->Contains(First));
	TestFalse(TEXT("Another target remains eligible"), Window.Targets->Contains(Second));
	Window.End(Second);
	TestFalse(TEXT("Closed segment rejects late report"), Window.Accepts(Segment));
	Window.Begin(First);
	TestFalse(TEXT("Previous report cannot claim next segment"), Window.Accepts(Segment));
	TestFalse(TEXT("Next segment can hit same actor"), Window.Targets->Contains(First));
	TestTrue(TEXT("In-flight projectile keeps original targets"), Original->Contains(First));
	return true;
}

#endif
