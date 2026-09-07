// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NiagaraComponent.h"

#include "Data/kongFuData.h"

#include "GameFramework/Actor.h"
#include "Weapon.generated.h"

/*
 * 这个是我们的武器基类
 * 目前只包含一个静态网格体组件，用于表示武器的外观
 * 
 * 在蓝图中，我们可以为它选择不同的静态网格体，以创建各种类型的武器
 * 
 */

class UNiagaraComponent;

UCLASS()
class ZEROG_API AWeapon : public AActor
{
	GENERATED_BODY()
private:
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Weapon|Attribute",meta=(AllowPrivateAccess=true))
	float Damage;

public:
	// Sets default values for this actor's properties
	AWeapon();
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	/** Please add a variable description */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category="默认")
	TObjectPtr<UNiagaraComponent> WeaponSwingEffect;
	
	///武器装备和卸下时的挂点名称，默认值可以在蓝图中设置
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="默认")
	FName UnEquipAttachSocketName;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="默认")
	FName EquipAttachSocketName;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="默认")
	bool bIsWeaponSwingEffectActive;
	
	UPROPERTY(EditDefaultsOnly,BlueprintReadWrite,Category="默认")
	FKongFuData KongFuData;
	
	//服务于WeaponComponent的射线检测
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Weapon|Trace")
	FVector HalfSize;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Weapon|Trace")
	float Radius;
	
	UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Weapon|Trace")
	float HalfHeight;
	
protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;
	
	virtual UStaticMeshComponent* GetWeaponMesh() const { return WeaponMesh; }
	
	UFUNCTION(BlueprintGetter,BlueprintCallable,Category="Weapon|Attribute")
	FORCEINLINE float GetDamage() const { return Damage; }
	
	UFUNCTION(BlueprintSetter,BlueprintCallable,Category="Weapon|Attribute")
	FORCEINLINE void SetDamage(const float InDamage) { Damage = InDamage; }
};
