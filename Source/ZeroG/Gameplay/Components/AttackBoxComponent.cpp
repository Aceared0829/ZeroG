// Fill out your copyright notice in the Description page of Project Settings.


#include "AttackBoxComponent.h"

#include "GameFramework/Pawn.h"

#include "Kismet/KismetMathLibrary.h"


// Sets default values for this component's properties
UAttackBoxComponent::UAttackBoxComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = false;

	// ...
}

// Called when the game starts
void UAttackBoxComponent::BeginPlay()
{
	Super::BeginPlay();

	OnComponentBeginOverlap.AddDynamic(this, &UAttackBoxComponent::OnCompBeginOverlap);
	OnComponentEndOverlap.AddDynamic(this, &UAttackBoxComponent::OnCompEndOverlap);
}


// Called every frame
void UAttackBoxComponent::TickComponent(float DeltaTime, ELevelTick TickType,
                                        FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

void UAttackBoxComponent::OnCompBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (IsValid(OtherActor)&&OtherActor!=GetOwner()&&OtherActor->ActorHasTag("Enemy"))
	{
		OverlappingEnemies.AddUnique(OtherActor);
	}
}

void UAttackBoxComponent::OnCompEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (IsValid(OtherActor)&&OtherActor!=GetOwner())
	{
		OverlappingEnemies.Remove(OtherActor);
	}
}

AActor* UAttackBoxComponent::GetClosestAngleActor()
{
	// 检查是否有重叠的敌人，如果没有则返回空指针
	if (OverlappingEnemies.IsEmpty())
	{
		return nullptr;
	}
	AActor* ClosestActor = nullptr; // 用于保存夹角最小的敌人Actor
	// 获取组件拥有者Actor，并检查有效性
	AActor* OwnerActor = GetOwner();
	if (!IsValid(OwnerActor))
	{
		UE_LOG(LogTemp, Warning, TEXT("UAttackBoxComponent::GetClosestAngleActor Owner is null"));
		return nullptr;
	}
	// 获取拥有者的控制器视角Yaw方向向量
	const APawn* OwnerPawn = Cast<APawn>(OwnerActor);
	FRotator ControlRotation = OwnerActor->GetActorRotation(); // 默认用Actor自身旋转
	if (OwnerPawn && OwnerPawn->GetController())
	{
		// 优先使用控制器的控制旋转
		ControlRotation = OwnerPawn->GetController()->GetControlRotation();
	}
	FVector OwnerControlYawRotation = FRotator(0.0f, ControlRotation.Yaw, 0.0f).Vector(); // 只取Yaw分量
	FVector OwnerLocation = OwnerActor->GetActorLocation(); // 拿到拥有者位置
	// 遍历所有重叠敌人，用 DotProduct 直接比较（越大 = 角度越小，省去 Acos + RadiansToDegrees）
	float BestDot = -1.0f;
	for (const auto& Enemy : OverlappingEnemies)
	{
		if (!IsValid(Enemy))
		{
			continue; // 跳过无效敌人
		}
		// 计算拥有者到敌人的方向向量并归一化
		FVector DirectionToEnemy = (Enemy->GetActorLocation() - OwnerLocation).GetSafeNormal();
		// DotProduct 越大 → 夹角越小 → 更接近视角前方
		float Dot = FVector::DotProduct(OwnerControlYawRotation, DirectionToEnemy);
		if (Dot > BestDot)
		{
			BestDot = Dot;
			ClosestActor = Enemy;
		}
	}
	// 返回夹角最小的敌人Actor
	return ClosestActor;
}
