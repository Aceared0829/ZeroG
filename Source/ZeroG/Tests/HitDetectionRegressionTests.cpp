// Copyright ZhaoZining. All Rights Reserved.

/** @brief 使用真实骨骼组件、带偏移的插槽和碰撞世界验证命中检测的空间与帧间采样契约。 */

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "ZeroG/Gameplay/Components/HitDetectionComponent.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "ReferenceSkeleton.h"

namespace HitDetectionRegression
{
	const FName JointName(TEXT("TraceJoint"));
	const FName StartSocketName(TEXT("TraceStartSocket"));
	const FName EndSocketName(TEXT("TraceEndSocket"));
	const FName OrientationSocketName(TEXT("TraceOrientationSocket"));

	USkeletalMeshSocket* AddSocket(USkeletalMesh* SkeletalMesh, FName SocketName, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		USkeletalMeshSocket* Socket = NewObject<USkeletalMeshSocket>(SkeletalMesh);
		Socket->SocketName = SocketName;
		Socket->BoneName = JointName;
		Socket->RelativeLocation = Location;
		Socket->RelativeRotation = Rotation;
		SkeletalMesh->AddSocket(Socket);
		return Socket;
	}

	AActor* SpawnTarget(UWorld* World, const FVector& Location)
	{
		AActor* Target = World->SpawnActor<AActor>();
		if (!Target)
		{
			return nullptr;
		}

		USphereComponent* Sphere = NewObject<USphereComponent>(Target);
		Target->SetRootComponent(Sphere);
		Sphere->SetSphereRadius(2.0f);
		Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Sphere->SetCollisionResponseToAllChannels(ECR_Ignore);
		Sphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Sphere->SetGenerateOverlapEvents(false);
		Sphere->SetWorldLocation(Location);
		Sphere->RegisterComponent();
		return Target;
	}

	void SetEvaluatedJointPose(USkeletalMeshComponent* Mesh, const FTransform& JointPose)
	{
		// 在动画求值完成的边界注入姿态，仍由引擎负责骨骼、socket 和世界变换的组合。
		Mesh->SetComponentSpaceTransformsDoubleBuffering(false);
		TArray<FTransform>& Transforms = Mesh->GetEditableComponentSpaceTransforms();
		Transforms.SetNum(2);
		Transforms[0] = FTransform::Identity;
		Transforms[1] = JointPose;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHitDetectionWorldSpaceRegressionTest, "ZeroG.Regression.HitDetection.WorldSpaceSocketsAndSweeps",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FHitDetectionWorldSpaceRegressionTest::RunTest(const FString& Parameters)
{
	using namespace HitDetectionRegression;
	if (!TestNotNull(TEXT("引擎可创建测试世界上下文"), GEngine))
	{
		return false;
	}

	UWorld::InitializationValues Initialization;
	Initialization.AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
	Initialization.ShouldSimulatePhysics(false).EnableTraceCollision(true).CreateFXSystem(false);
	UWorld* TestWorld = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Initialization);
	if (!TestNotNull(TEXT("创建检测测试世界"), TestWorld))
	{
		return false;
	}
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(TestWorld);
	ON_SCOPE_EXIT
	{
		TestWorld->DestroyWorld(false);
		GEngine->DestroyWorldContext(TestWorld);
	};

	ACharacter* Character = TestWorld->SpawnActor<ACharacter>();
	if (!TestNotNull(TEXT("创建真实 Character"), Character))
	{
		return false;
	}
	Character->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	USkeletalMeshComponent* Mesh = Character->GetMesh();
	USkeletalMesh* SkeletalMesh = NewObject<USkeletalMesh>(Mesh);
	{
		FReferenceSkeletonModifier SkeletonModifier(SkeletalMesh->GetRefSkeleton(), nullptr);
		SkeletonModifier.Add(FMeshBoneInfo(TEXT("Root"), TEXT("Root"), INDEX_NONE), FTransform::Identity);
		SkeletonModifier.Add(FMeshBoneInfo(JointName, JointName.ToString(), 0), FTransform(FVector(50.0, 0.0, 30.0)));
	}
	USkeletalMeshSocket* StartSocket = AddSocket(SkeletalMesh, StartSocketName, FVector(0.0, 20.0, 0.0));
	USkeletalMeshSocket* EndSocket = AddSocket(SkeletalMesh, EndSocketName, FVector(0.0, 40.0, 0.0));
	USkeletalMeshSocket* OrientationSocket = AddSocket(SkeletalMesh, OrientationSocketName, FVector::ZeroVector, FRotator(45.0, 45.0, 0.0));
	// 夹具直接注入求值后的姿态，不创建动画求值器或渲染数据；仅接受该临时模型的两条预期警告。
	const FString MissingSkeletonWarning = FString::Printf(TEXT("SkeletalMesh %s has no skeleton. This needs to fixed before an animation can be set"), *SkeletalMesh->GetFullName());
	const FString MissingRenderDataWarning = FString::Printf(TEXT("Skeletal Mesh asset '%s' has no render data"), *SkeletalMesh->GetName());
	AddExpectedMessagePlain(MissingSkeletonWarning, ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Exact, 1);
	AddExpectedMessagePlain(MissingRenderDataWarning, ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Exact, 1);
	Mesh->SetSkeletalMesh(SkeletalMesh);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const FTransform InitialActorTransform(FRotator(0.0, 90.0, 0.0), FVector(1000.0, 2000.0, 300.0));
	const FTransform MeshRelativeTransform(FRotator(0.0, 20.0, 0.0), FVector(10.0, 0.0, 15.0));
	const FTransform InitialJointPose(FRotator(0.0, 30.0, 0.0), FVector(50.0, 0.0, 30.0));
	Character->SetActorTransform(InitialActorTransform);
	Mesh->SetRelativeTransform(MeshRelativeTransform);
	SetEvaluatedJointPose(Mesh, InitialJointPose);
	TestEqual(TEXT("测试使用真实 socket，而非同名骨骼"), Mesh->GetBoneIndex(EndSocketName), INDEX_NONE);
	TestTrue(TEXT("偏移 socket 存在"), Mesh->DoesSocketExist(EndSocketName));

	UHitDetectionComponent* Detection = NewObject<UHitDetectionComponent>(Character);
	Detection->RegisterComponent();
	Detection->MeshRef = Mesh;
	Detection->TraceQueryParams.AddIgnoredActor(Character);
	Detection->DrawDebugTrace = EDrawDebugTrace::None;
	Detection->DrawTime = 0.0f;
	FDetectionInfo& Info = Detection->HitDetectionInfoMap.Add(EDetectionType::RightArm);
	Info.BoneName = OrientationSocketName;
	Info.SocketTags = { StartSocketName, EndSocketName };
	Detection->OnPostMeshRefInitialization_Implementation();

	const FVector InitialStart = InitialActorTransform.TransformPosition(MeshRelativeTransform.TransformPosition(InitialJointPose.TransformPosition(StartSocket->RelativeLocation)));
	const FVector InitialEnd = InitialActorTransform.TransformPosition(MeshRelativeTransform.TransformPosition(InitialJointPose.TransformPosition(EndSocket->RelativeLocation)));
	TestTrue(TEXT("初次采样包含角色、模型、姿态和 socket 偏移"), Info.SocketLocations.FindChecked(EndSocketName).Equals(InitialEnd, 0.01));
	TestTrue(TEXT("首帧历史与当前均为同一世界位置"), Info.LastSocketLocations.FindChecked(EndSocketName).Equals(InitialEnd, 0.01));

	AActor* InitialTarget = SpawnTarget(TestWorld, (InitialStart + InitialEnd) * 0.5);
	AActor* OriginSweepTarget = SpawnTarget(TestWorld, InitialEnd * 0.5);
	if (!TestNotNull(TEXT("创建首帧命中目标"), InitialTarget) || !TestNotNull(TEXT("创建原点错误轨迹目标"), OriginSweepTarget))
	{
		return false;
	}
	Detection->DoAttackTraceByDetectionType(EDetectionType::RightArm);
	TestTrue(TEXT("首帧在实际肢体位置命中"), Info.ActorsBeHit.Contains(InitialTarget));
	TestFalse(TEXT("首帧不从原点扫向角色"), Info.ActorsBeHit.Contains(OriginSweepTarget));
	InitialTarget->Destroy();
	OriginSweepTarget->Destroy();
	Info.ActorsBeHit.Reset();

	const FTransform NextActorTransform(FRotator(0.0, 135.0, 0.0), FVector(1300.0, 2000.0, 300.0));
	const FTransform NextJointPose(FRotator(0.0, -35.0, 0.0), FVector(65.0, 15.0, 80.0));
	Character->SetActorTransform(NextActorTransform);
	SetEvaluatedJointPose(Mesh, NextJointPose);
	const FVector NextEnd = NextActorTransform.TransformPosition(MeshRelativeTransform.TransformPosition(NextJointPose.TransformPosition(EndSocket->RelativeLocation)));
	AActor* BetweenFramesTarget = SpawnTarget(TestWorld, (InitialEnd + NextEnd) * 0.5);
	if (!TestNotNull(TEXT("创建帧间轨迹目标"), BetweenFramesTarget))
	{
		return false;
	}
	// 不预先刷新插槽，验证攻击入口自动采样新姿态并保留两帧之间的检测路径。
	Detection->DoAttackTraceByDetectionType(EDetectionType::RightArm);
	TestTrue(TEXT("攻击入口自动采样角色位移旋转和新姿态"), Info.SocketLocations.FindChecked(EndSocketName).Equals(NextEnd, 0.01));
	TestTrue(TEXT("移动补偿命中仅位于两帧之间的目标"), Info.ActorsBeHit.Contains(BetweenFramesTarget));
	TestTrue(TEXT("检测结束后历史推进到新帧"), Info.LastSocketLocations.FindChecked(EndSocketName).Equals(NextEnd, 0.01));
	BetweenFramesTarget->Destroy();
	Info.ActorsBeHit.Reset();

	Character->SetActorLocation(NextActorTransform.GetLocation() + FVector(500.0, 0.0, 0.0));
	const FVector WindowStart = Mesh->GetSocketLocation(EndSocketName);
	AActor* BetweenWindowsTarget = SpawnTarget(TestWorld, (NextEnd + WindowStart) * 0.5);
	if (!TestNotNull(TEXT("创建窗口间空档目标"), BetweenWindowsTarget))
	{
		return false;
	}
	Detection->UpdateSocketLocationsByDetectionType(EDetectionType::RightArm);
	Detection->UpdateSocketLocationLastFrameByDetectionType(EDetectionType::RightArm);
	Detection->DoAttackTraceByDetectionType(EDetectionType::RightArm);
	TestFalse(TEXT("新攻击窗口不补偿窗口间的空档移动"), Info.ActorsBeHit.Contains(BetweenWindowsTarget));
	BetweenWindowsTarget->Destroy();

	// 以短插槽链隔离形状朝向，放置正确旋转方向目标和错误世界轴方向目标。
	const FTransform ShapeActorTransform(FRotator(0.0, 90.0, 0.0), FVector(2000.0, 1000.0, 500.0));
	Character->SetActorTransform(ShapeActorTransform);
	Mesh->SetRelativeTransform(FTransform::Identity);
	SetEvaluatedJointPose(Mesh, FTransform::Identity);
	StartSocket->RelativeLocation = FVector::ZeroVector;
	EndSocket->RelativeLocation = FVector(0.0, 0.0, 1.0);
	const FQuat ShapeRotation = ShapeActorTransform.GetRotation() * OrientationSocket->RelativeRotation.Quaternion();
	Detection->DetectionShapeSettings.BoxHalfSize = FVector(30.0, 2.0, 2.0);
	Detection->DetectionShapeSettings.CapsuleRadius = 2.0f;
	Detection->DetectionShapeSettings.CapsuleHalfHeight = 30.0f;
	for (ETraceShapeType ShapeType : { ETraceShapeType::BoxTrace, ETraceShapeType::CapsuleTrace })
	{
		for (ETraceNums TraceMode : { ETraceNums::Single, ETraceNums::Multiply })
		{
			Detection->TraceType = ShapeType;
			Detection->TraceNums = TraceMode;
			Detection->UpdateAllSocketLocations();
			Info.ActorsBeHit.Reset();
			const FVector ShapeAxis = ShapeType == ETraceShapeType::BoxTrace ? FVector::ForwardVector : FVector::UpVector;
			AActor* RotatedTarget = SpawnTarget(TestWorld, ShapeActorTransform.GetLocation() + ShapeRotation.RotateVector(ShapeAxis * 20.0));
			AActor* UnrotatedTarget = SpawnTarget(TestWorld, ShapeActorTransform.GetLocation() + ShapeAxis * 20.0);
			if (!TestNotNull(TEXT("创建旋转检测目标"), RotatedTarget) || !TestNotNull(TEXT("创建未旋转对照目标"), UnrotatedTarget))
			{
				return false;
			}
			Detection->DoAttackTraceByDetectionType(EDetectionType::RightArm);
			const FString CaseName = FString::Printf(TEXT("形状 %d 模式 %d"), static_cast<int32>(ShapeType), static_cast<int32>(TraceMode));
			TestTrue(CaseName + TEXT("：命中世界空间旋转后的长轴目标"), Info.ActorsBeHit.Contains(RotatedTarget));
			TestFalse(CaseName + TEXT("：不命中未旋转的轴向目标"), Info.ActorsBeHit.Contains(UnrotatedTarget));
			RotatedTarget->Destroy();
			UnrotatedTarget->Destroy();
		}
	}
	return true;
}

#endif
