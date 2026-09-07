// Copyright ZhaoZining. All Rights Reserved.

/** @file HitDetectionComponent.h
 *  @brief 声明拳脚命中检测及世界空间插槽采样；所有采样和碰撞查询在 Game Thread 执行。
 */

#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Components/ActorComponent.h"

#include "Kismet/KismetSystemLibrary.h"

#include "ZeroG/Gameplay/Data/TraceData.h"

#include "HitDetectionComponent.generated.h"

class USkeletalMeshComponent;

/*
 * Boss/玩家的攻击命中检测组件，负责根据配置的插槽标签和检测形状参数进行命中检测，并提供调试功能。
 * 主要应用于空手攻击的命中检测，可以根据不同的攻击类型（拳脚）使用不同的插槽标签和检测形状参数。
 * 设计时考虑了扩展性，可以轻松添加新的攻击类型和对应的插槽标签配置。
 */

UENUM(BlueprintType, meta=(DisplayName="命中检测类型"))
enum class EDetectionType : uint8
{
	LeftArm UMETA(DisplayName = "左臂"),
	RightArm UMETA(DisplayName = "右臂"),
	LeftLeg UMETA(DisplayName = "左腿"),
	RightLeg UMETA(DisplayName = "右腿")
};

USTRUCT(BlueprintType, meta=(DisplayName="命中检测相关信息"))
struct FDetectionInfo
{
	GENERATED_BODY()
	
	/** 决定盒体、胶囊朝向的骨骼或插槽名称；旋转包含模型和角色的世界变换。 */
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="对应骨骼名称",Category="AttackHitDetection|Trace")
	FName BoneName;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="对应插槽标签",Category="AttackHitDetection|Trace")
	TArray<FName> SocketTags;
	
	/** 最近一次采样的世界空间位置，包含动画姿态及插槽相对骨骼的偏移。 */
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="对应插槽位置",Category="AttackHitDetection|Trace")
	TMap<FName,FVector> SocketLocations;
	
	/** 上一次检测的世界空间位置；新攻击窗口开始时应重置为当前采样。 */
	UPROPERTY(VisibleAnywhere,BlueprintReadWrite,DisplayName="上次检测时的插槽位置",Category="AttackHitDetection|Trace")
	TMap<FName,FVector> LastSocketLocations;
	
	UPROPERTY(VisibleAnywhere,BlueprintReadOnly,DisplayName="被该肢体命中的Actors",Category="AttackHitDetection|Trace")
	TSet<AActor*> ActorsBeHit;

	static void InitializeSocketLocationBase(TMap<FName,FVector>& SocketLocationMap,const TArray<FName>& SocketTags)
	{
		SocketLocationMap.Reset();
		SocketLocationMap.Reserve(SocketTags.Num());
		for (const auto& SocketTag : SocketTags)
		{
			SocketLocationMap.Emplace(SocketTag, FVector::ZeroVector);
		}
	}

	void InitializeSocketLocations()
	{
		InitializeSocketLocationBase(SocketLocations, SocketTags);
		InitializeSocketLocationBase(LastSocketLocations, SocketTags);
	}
};

// 封装检测形状参数，编辑器显示为中文
USTRUCT(BlueprintType, meta=(DisplayName="检测形状参数"))
struct FDetectionShapeSettings
{
	GENERATED_BODY()

	// 盒体半尺寸
	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName = "盒体半尺寸", Category = "AttackHitDetection|Trace|Settings")
	FVector BoxHalfSize = FVector::ZeroVector;

	// 球体半径
	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName = "球体半径", Category = "AttackHitDetection|Trace|Settings")
	float SphereRadius = 0.0f;

	// 胶囊半径
	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName = "胶囊半径", Category = "AttackHitDetection|Trace|Settings")
	float CapsuleRadius = 0.0f;

	// 胶囊半高度
	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName = "胶囊半高度", Category = "AttackHitDetection|Trace|Settings")
	float CapsuleHalfHeight = 0.0f;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class ZEROG_API UHitDetectionComponent : public UActorComponent
{
	GENERATED_BODY()
private:
	TWeakObjectPtr<USkeletalMeshComponent> MeshRef;

#if WITH_DEV_AUTOMATION_TESTS
	friend class FHitDetectionWorldSpaceRegressionTest;
#endif

public:
	UHitDetectionComponent();

	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="命中检测相关信息配置",Category="AttackHitDetection|Trace|Settings",meta=(AllowPrivateAccess=true))
	TMap<EDetectionType,FDetectionInfo> HitDetectionInfoMap;
	
	// 使用封装后的检测形状参数（编辑器显示中文）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName = "检测形状参数", Category = "AttackHitDetection|Trace|Settings", meta=(AllowPrivateAccess=true))
	FDetectionShapeSettings DetectionShapeSettings;
	
	//射线检测类型
	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName="射线检测类型", Category = "AttackHitDetection|Trace|Settings")
	ETraceShapeType TraceType = ETraceShapeType::LineTrace;
	
	//检测通道类型
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="检测通道",Category="AttackHitDetection|Trace|Settings")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;
	
	FCollisionQueryParams TraceQueryParams;
	FCollisionResponseParams TraceResponseParams;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,DisplayName="检测数量模式",Category="AttackHitDetection|Trace|Settings")
	ETraceNums TraceNums = ETraceNums::Single;

	/////////////////////////////////////////////////////////////////////////////////////
	
	//Debug信息
	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName="启用射线调试", Category = "AttackHitDetection|Trace|Debug")
	bool bShowWeaponTraceDebug = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName="调试绘制类型", Category = "AttackHitDetection|Trace|Debug")
	TEnumAsByte<EDrawDebugTrace::Type> DrawDebugTrace;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName="未命中颜色", Category = "AttackHitDetection|Trace|Debug")
	FLinearColor TraceColor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName="命中颜色", Category = "AttackHitDetection|Trace|Debug")
	FLinearColor TraceHitColor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, DisplayName="调试绘制时长", Category = "AttackHitDetection|Trace|Debug")
	float DrawTime;
public:
	virtual void BeginPlay() override;
	
	/**
	 * 读取模型当前已更新姿态的世界空间插槽位置，检测插槽链及帧间移动路径。
	 * @param DetectionType 要检测的肢体。未配置该肢体或模型无效时不执行检测。
	 * @note 必须在 Game Thread、模型姿态更新后调用；首次采样不会从世界原点补偿。
	 */
	UFUNCTION(BlueprintCallable,DisplayName="根据检测类型执行攻击射线检测",Category="AttackHitDetection|Trace")
	void DoAttackTraceByDetectionType(const EDetectionType& DetectionType);
private:
	void DoTraceByDetectionType(const FVector& Start, const FVector& End, const EDetectionType& DetectionType);
	void DoTraceBase(const FVector& Start, const FVector& End, FDetectionInfo& DetectionInfo);
	
	void DoSingleLineTrace(const FVector& Start, const FVector& End, FDetectionInfo& DetectionInfo);
	void DoMultiLineTrace(const FVector& Start, const FVector& End, FDetectionInfo& DetectionInfo);
	void DoSingleBoxTrace(const FVector& Start, const FVector& End, const FVector& HalfSize, FDetectionInfo& DetectionInfo);
	void DoMultiBoxTrace(const FVector& Start, const FVector& End, const FVector& HalfSize, FDetectionInfo& DetectionInfo);
	void DoSingleSphereTrace(const FVector& Start, const FVector& End, const float& Radius, FDetectionInfo& DetectionInfo);
	void DoMultiSphereTrace(const FVector& Start, const FVector& End, const float& Radius, FDetectionInfo& DetectionInfo);
	void DoSingleCapsuleTrace(const FVector& Start, const FVector& End, const float& Radius, const float& HalfHeight, FDetectionInfo& DetectionInfo);
	void DoMultiCapsuleTrace(const FVector& Start, const FVector& End, const float& Radius, const float& HalfHeight, FDetectionInfo& DetectionInfo);
public:
	/** 在 Game Thread 采样指定肢体的当前世界空间插槽位置，不覆盖已有上一帧样本。@param DetectionType 要采样的肢体。 */
	void UpdateSocketLocationsByDetectionType(const EDetectionType& DetectionType);
	/** 在 Game Thread 用当前世界空间位置重置上一帧样本，供攻击窗口开始或结束时调用。@param DetectionType 要重置的肢体。 */
	void UpdateSocketLocationLastFrameByDetectionType(const EDetectionType& DetectionType);
	
	/** 清空所有插槽样本，并在模型有效时将当前、上一帧位置同时初始化为当前世界空间位置。必须在 Game Thread 调用。 */
	void InitAllSocketLocations();
	/** 在 Game Thread 同时刷新所有肢体的当前、上一帧世界空间位置，不保留帧间移动历史。 */
	void UpdateAllSocketLocations();

public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
	
	UFUNCTION(BlueprintCallable,DisplayName="清空某部位被命中的Actor列表",Category="AttackHitDetection|Trace")
	void ClearActorsBeHit(EDetectionType& DetectionType)
	{
		FDetectionInfo& DetectionInfo = HitDetectionInfoMap[DetectionType];
		DetectionInfo.ActorsBeHit.Reset();
	}
	
	UFUNCTION(BlueprintCallable,DisplayName="清空被命中的Actor列表",Category="AttackHitDetection|Trace")
	void ClearAllActorsBeHit()
	{
		for (auto& [DetectionType,DetectionInfo] : HitDetectionInfoMap)
		{
			DetectionInfo.ActorsBeHit.Reset();
		}
	}
	
	UFUNCTION(BlueprintCallable, Category = "WeaponTrace")
	void HandleTraceHit(const FHitResult& HitResult);
	
	UPROPERTY(BlueprintAssignable)
	FOnTraceHitDelegate OnTraceHit;
	
	UFUNCTION(BlueprintNativeEvent,DisplayName="初始化模型引用后执行事件",Category="AttackHitDetection|Initialization")
	void OnPostMeshRefInitialization();
	virtual void OnPostMeshRefInitialization_Implementation();
	
	UFUNCTION()
	void InitializeMeshRef();
};
