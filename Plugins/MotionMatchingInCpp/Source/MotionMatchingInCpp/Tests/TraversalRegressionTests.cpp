// Copyright ZhaoZining. All Rights Reserved.

/** 在临时物理场景中验证真实 Traversal 检测、Chooser 输出及障碍动作禁用规则。 */

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Chooser.h"
#include "ChooserPropertyAccess.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "MotionMatchingInCpp/CommonGameplay/Traversal/TraversalComponent.h"
#include "ObjectChooser_Asset.h"
#include "OutputStructColumn.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTraversalChosenActionTagTest, "ZeroG.Regression.Traversal.BannedTagsUseChosenAction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTraversalChosenActionTagTest::RunTest(const FString& Parameters)
{
	USkeletalMesh* SkeletalMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/MotionMatchingInCpp/Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin.SKM_UEFN_Mannequin"));
	UStaticMesh* CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("测试角色骨骼网格可加载"), SkeletalMesh) || !TestNotNull(TEXT("测试障碍网格可加载"), CubeMesh))
	{
		return false;
	}

	UWorld::InitializationValues InitializationValues;
	InitializationValues.AllowAudioPlayback(false).CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false);
	InitializationValues.CreatePhysicsScene(true).EnableTraceCollision(true).RequiresHitProxies(false).ShouldSimulatePhysics(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &InitializationValues);
	if (!TestNotNull(TEXT("临时物理世界创建成功"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACharacter* Character = World->SpawnActor<ACharacter>(ACharacter::StaticClass(), FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator, SpawnParameters);
	if (!TestNotNull(TEXT("测试角色创建成功"), Character))
	{
		return false;
	}
	Character->GetCapsuleComponent()->SetCapsuleSize(42.0f, 96.0f);
	Character->GetMesh()->SetSkeletalMeshAsset(SkeletalMesh);
	Character->GetMesh()->SetAnimInstanceClass(UAnimInstance::StaticClass());
	Character->GetMesh()->InitializeAnimScriptInstance();
	if (!TestNotNull(TEXT("测试动画实例初始化成功"), Character->GetMesh()->GetAnimInstance()))
	{
		return false;
	}

	const auto SpawnBox = [World, CubeMesh, &SpawnParameters](const FVector& Location, const FVector& Scale)
	{
		AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), Location, FRotator::ZeroRotator, SpawnParameters);
		if (!Actor)
		{
			return static_cast<UStaticMeshComponent*>(nullptr);
		}
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Actor);
		Actor->SetRootComponent(Mesh);
		Actor->AddInstanceComponent(Mesh);
		Mesh->SetStaticMesh(CubeMesh);
		Mesh->SetWorldLocation(Location);
		Mesh->SetWorldScale3D(Scale);
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->SetCollisionResponseToAllChannels(ECR_Block);
		Mesh->RegisterComponent();
		return Mesh;
	};
	UStaticMeshComponent* Obstacle = SpawnBox(FVector(150.0, 0.0, 50.0), FVector(1.0, 2.0, 1.0));
	UStaticMeshComponent* Floor = SpawnBox(FVector(0.0, 0.0, -50.0), FVector(40.0, 40.0, 1.0));
	if (!TestNotNull(TEXT("测试障碍创建成功"), Obstacle) || !TestNotNull(TEXT("测试地面创建成功"), Floor))
	{
		return false;
	}

	UTraversalComponent* Traversal = NewObject<UTraversalComponent>(Character);
	Character->AddInstanceComponent(Traversal);
	Traversal->RegisterComponent();
	Traversal->CharacterProperties.Mesh = Character->GetMesh();
	Traversal->CharacterProperties.Capsule = Character->GetCapsuleComponent();
	Traversal->bTraceComplex = false;

	auto* Movement = Character->GetCharacterMovement();
	Movement->SetMovementMode(MOVE_Walking);
	Movement->Velocity = FVector(-500, 500, 0);
	TestEqual(TEXT("Reverse and sideways motion do not extend reach"), Traversal->BuildTraversalCheckInputs().TraceForwardDistance, 75.);
	Movement->Velocity = FVector(250, 0, 0);
	TestEqual(TEXT("Half speed"), Traversal->BuildTraversalCheckInputs().TraceForwardDistance, 212.5);
	Movement->Velocity = FVector(700, 0, 0);
	TestEqual(TEXT("Clamped sprint"), Traversal->BuildTraversalCheckInputs().TraceForwardDistance, 350.);
	Movement->SetMovementMode(MOVE_Falling);
	const FTraversalCheckInputs Air = Traversal->BuildTraversalCheckInputs();
	TestEqual(TEXT("Air sweep height offset"), Air.TraceEndOffset.Z, 50.);
	TestEqual(TEXT("Air sweep half height"), Air.TraceHalfHeight, 86.);
	TestEqual(TEXT("Air sweep distance"), Air.TraceForwardDistance, 75.);
	Movement->Velocity = FVector::ZeroVector;

	UChooserTable* Chooser = NewObject<UChooserTable>(Traversal);
	Chooser->OutputObjectType = UAnimMontage::StaticClass();
	FContextObjectTypeStruct InputContext;
	InputContext.Struct = FTraversalChooserInputs::StaticStruct();
	FContextObjectTypeStruct OutputContext;
	OutputContext.Struct = FTraversalChooserOutputs::StaticStruct();
	OutputContext.Direction = EContextObjectDirection::Write;
	Chooser->ContextData.Add(FInstancedStruct::Make(InputContext));
	Chooser->ContextData.Add(FInstancedStruct::Make(OutputContext));

	UAnimMontage* Montage = NewObject<UAnimMontage>(Chooser);
	FAssetChooser Result;
	Result.Asset = Montage;
	Chooser->ResultsStructs.Add(FInstancedStruct::Make(Result));
	FOutputStructColumn OutputColumn;
	FStructContextProperty OutputBinding;
	OutputBinding.Binding.ContextIndex = 1;
	OutputBinding.Binding.IsBoundToRoot = true;
	OutputBinding.Binding.StructType = FTraversalChooserOutputs::StaticStruct();
	OutputColumn.InputValue = FInstancedStruct::Make(OutputBinding);
	OutputColumn.RowValues.Add(FInstancedStruct::Make<FTraversalChooserOutputs>());
	Chooser->ColumnsStructs.Add(FInstancedStruct::Make(OutputColumn));
	Traversal->TraversalMontagesChooser = Chooser;

	FTraversalCheckInputs Inputs;
	Inputs.TraceForwardDirection = FVector::ForwardVector;
	Inputs.TraceForwardDistance = 250.0;
	Inputs.TraceOriginOffset = FVector(0.0, 0.0, -30.0);
	Inputs.TraceRadius = 20.0;
	Inputs.TraceHalfHeight = 30.0;

	FTraversalCheckResult Candidate;
	const ETraversalActionType Actions[] = { ETraversalActionType::Vault, ETraversalActionType::Mantle, ETraversalActionType::Hurdle };
	const FName ActionTags[] = { TEXT("Vault"), TEXT("Mantle"), TEXT("Hurdle") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Actions); ++Index)
	{
		FOutputStructColumn& Column = Chooser->ColumnsStructs[0].GetMutable<FOutputStructColumn>();
		Column.RowValues[0].GetMutable<FTraversalChooserOutputs>().ActionType = Actions[Index];
		Chooser->Compile(true);
		Obstacle->GetOwner()->Tags.Reset();
		Obstacle->ComponentTags.Reset();

		TestTrue(TEXT("Obstacle and chooser pass"), Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::Ready);
		TestEqual(TEXT("动作来自 Chooser 输出"), Candidate.ActionType, Actions[Index]);
		TestEqual(TEXT("选择的蒙太奇来自测试 Chooser"), Candidate.ChosenMontage.Get(), Montage);
		TestNull(TEXT("Selection does not publish"), Traversal->GetTraversalResult().ChosenMontage.Get());

		for (const bool bUseComponentTag : { false, true })
		{
			Obstacle->GetOwner()->Tags.Reset();
			Obstacle->ComponentTags.Reset();
			TArray<FName>& Tags = bUseComponentTag ? Obstacle->ComponentTags : Obstacle->GetOwner()->Tags;
			Tags.Add(ActionTags[Index]);
			const bool bCheckFailed = Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::Banned;
			TestTrue(FString::Printf(TEXT("%s 的%s禁用标签阻止动作"), *ActionTags[Index].ToString(), bUseComponentTag ? TEXT("组件") : TEXT("Actor")), bCheckFailed);
			TestEqual(TEXT("禁用动作不会发布选择结果"), Traversal->GetTraversalResult().ActionType, ETraversalActionType::None);
			TestFalse(TEXT("禁用动作不会开始跑酷"), Traversal->bIsDoingTraversalAction);
		}

		Obstacle->GetOwner()->Tags.Reset();
		Obstacle->ComponentTags = { ActionTags[(Index + 1) % UE_ARRAY_COUNT(Actions)] };
		TestTrue(TEXT("其他动作不误拦截"), Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::Ready);
	}

	Obstacle->GetOwner()->Tags = { TEXT("Banned") };
	Obstacle->ComponentTags.Reset();
	TestTrue(TEXT("Banned"), Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::Banned);
	Obstacle->GetOwner()->Tags.Reset();
	// Force a ledge-width failure using the same obstacle, then restore the valid fixture.
	Traversal->MinLedgeWidth = 500;
	AddExpectedMessagePlain(TEXT("Width check failed"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 0);
	TestTrue(TEXT("Insufficient width"), Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::InvalidLedge);
	Traversal->MinLedgeWidth = 30;
	auto* Ceiling = SpawnBox(FVector(25, 0, 225), FVector(.8, 2, .1));
	if (!TestNotNull(TEXT("Ceiling fixture"), Ceiling)) return false;
	TestTrue(TEXT("Headroom blocked"), Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::NoClearance);
	Ceiling->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TestTrue(TEXT("Clearance restored"), Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::Ready);
	// A beam beyond the standing area blocks passage over the back edge, but
	// the top is still deep enough to mantle. The wall hit is only 1 cm from
	// the front ledge and must never be used to measure this clearance.
	auto* Beam = SpawnBox(FVector(210, 0, 200), FVector(.2, 2, 1.8));
	if (!TestNotNull(TEXT("Rear obstruction"), Beam)) return false;
	TestTrue(TEXT("Clear front landing remains selectable"), Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::Ready);
	TestFalse(TEXT("No passage beyond beam"), Candidate.bHasBackLedge);
	TestTrue(TEXT("Depth is measured to the obstruction"), FMath::IsNearlyEqual(Candidate.ObstacleDepth, 99., 2.));
	Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TestTrue(TEXT("Missing ASC cannot start"), Traversal->TryStartTraversal(Inputs) == ETraversalAttempt::PlaybackFailed);
	TestNull(TEXT("Failed playback was not published"), Traversal->TraversalResult.ChosenMontage.Get());
	Traversal->TraversalMontagesChooser = nullptr;
	TestTrue(TEXT("Missing chooser"), Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::NoMontage);
	Inputs.TraceForwardDirection *= -1;
	TestTrue(TEXT("No obstacle"), Traversal->EvaluateTraversal(Inputs, Candidate) == ETraversalAttempt::NoObstacle);
	return true;
}

#endif
