#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "WeaponCompInterface.generated.h"

class UWeaponComponent;

UINTERFACE(BlueprintType)
class ZEROG_API UWeaponCompInterface : public UInterface
{
	GENERATED_BODY()
};

class ZEROG_API IWeaponCompInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UWeaponComponent* GetWeaponComponent();

	static UWeaponComponent* GetWeaponComponent(UObject* Owner)
	{
		return IsValid(Owner) && Owner->Implements<UWeaponCompInterface>() ? Execute_GetWeaponComponent(Owner) : nullptr;
	}
};
