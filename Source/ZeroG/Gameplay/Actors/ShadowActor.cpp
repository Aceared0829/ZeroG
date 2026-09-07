// Fill out your copyright notice in the Description page of Project Settings.


#include "ShadowActor.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/SkeletalMesh.h"


// Sets default values
AShadowActor::AShadowActor()
{
	// 关键修复：必须开启 Tick，LifeSpan 才能在后台递减并触发销毁。
	// 虽然我们不需要在 Tick 里写逻辑，但 AActor::Tick 内部负责处理生命周期。
	PrimaryActorTick.bCanEverTick = true;
	
	// 关键修复：默认给一个生命周期。
	InitialLifeSpan = 2.0f;

	// 创建一个普通的 SceneComponent 作为根
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PoseableMeshComponent = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("PoseableMeshComponent"));
	PoseableMeshComponent->SetupAttachment(RootComponent);

	// 关闭残影的碰撞
	PoseableMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PoseableMeshComponent->SetCollisionResponseToAllChannels(ECR_Ignore);

	// 默认关闭 Tick 优化性能
	if (PoseableMeshComponent)
	{
		PoseableMeshComponent->SetComponentTickEnabled(false);
	}
}

void AShadowActor::InitShadow(USkeletalMeshComponent* SourceMesh, float Duration)
{
	if (!SourceMesh || !PoseableMeshComponent) return;

	// 设置生命周期
	SetLifeSpan(Duration > 0.0f ? Duration : 2.0f);

	// 1. 同步外观 (Mesh 和 材质) - 立即执行，因为资源加载是同步的
	if (PoseableMeshComponent->GetSkinnedAsset() != SourceMesh->GetSkinnedAsset())
	{
		PoseableMeshComponent->SetSkinnedAssetAndUpdate(SourceMesh->GetSkinnedAsset());
	}

	int32 NumMaterials = SourceMesh->GetNumMaterials();
	for (int32 i = 0; i < NumMaterials; ++i)
	{
		PoseableMeshComponent->SetMaterial(i, SourceMesh->GetMaterial(i));
	}

	// 2. 准备延迟姿态同步
	// 我们记录下当前的 Transform 和 SourceMesh，在下一帧（Tick）执行真正的拷贝
	PendingSourceMesh = SourceMesh;
	CaptureTransform = SourceMesh->GetComponentTransform();
	bPoseSynced = false;

	// 确保 Tick 开启以便执行同步
	SetActorTickEnabled(true);
}

void AShadowActor::SyncPoseNow()
{
	if (!PendingSourceMesh.IsValid() || !PoseableMeshComponent)
	{
		bPoseSynced = true;
		return;
	}

	USkeletalMeshComponent* SourceMesh = PendingSourceMesh.Get();

	// 设置记录好的世界变换
	PoseableMeshComponent->SetWorldTransform(CaptureTransform);

	// 强制刷新源 Mesh 的骨骼，确保重定向等计算已完成
	SourceMesh->RefreshBoneTransforms();
	SourceMesh->UpdateComponentToWorld();

	// 执行姿态拷贝
	PoseableMeshComponent->CopyPoseFromSkeletalComponent(SourceMesh);

	// 完成同步，关闭 Tick 优化性能
	bPoseSynced = true;
	SetActorTickEnabled(false);
}


// Called when the game starts or when spawned
void AShadowActor::BeginPlay()
{
	Super::BeginPlay();

}

// Called every frame
void AShadowActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!bPoseSynced)
	{
		SyncPoseNow();
	}
}

