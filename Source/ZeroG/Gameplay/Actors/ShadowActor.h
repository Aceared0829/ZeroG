// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShadowActor.generated.h"

class UAnimMontage;
class UPoseableMeshComponent;

UCLASS()
class ZEROG_API AShadowActor : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AShadowActor();

	/**
	 * 初始化残影
	 * @param SourceMesh 来源 Mesh，用于同步外观和姿态
	 * @param Duration 残影持续时间
	 */
	UFUNCTION(BlueprintCallable, Category="完美闪避残影")
	void InitShadow(USkeletalMeshComponent* SourceMesh, float Duration);

private:
	/** 内部执行姿态同步的逻辑 */
	void SyncPoseNow();

	UPROPERTY()
	TWeakObjectPtr<USkeletalMeshComponent> PendingSourceMesh;
	
	FTransform CaptureTransform;
	bool bPoseSynced = false;

public:
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="完美闪避残影所生成的模型",Category="完美闪避残影")
	TObjectPtr<UPoseableMeshComponent> PoseableMeshComponent;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="残影播放的动画蒙太奇",Category="完美闪避残影")
	TObjectPtr<UAnimMontage> ShadowMontageToPlay;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="残影存在时间",Category="完美闪避残影")
	float ShadowExistTime = 1.0f;
};
