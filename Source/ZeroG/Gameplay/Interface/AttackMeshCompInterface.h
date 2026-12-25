#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AttackMeshCompInterface.generated.h"

class USkeletalMeshComponent;

UINTERFACE(BlueprintType)
class ZEROG_API UAttackMeshCompInterface : public UInterface
{
	GENERATED_BODY()
};

class ZEROG_API IAttackMeshCompInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	USkeletalMeshComponent* GetAttackMeshComponent();

	static USkeletalMeshComponent* GetAttackMeshComponent(UObject* Owner)
	{
		return IsValid(Owner) && Owner->Implements<UAttackMeshCompInterface>() ? Execute_GetAttackMeshComponent(Owner) : nullptr;
	}
};
