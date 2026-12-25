#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AttackBoxCompInterface.generated.h"

class UAttackBoxComponent;

UINTERFACE(BlueprintType)
class ZEROG_API UAttackBoxCompInterface : public UInterface
{
	GENERATED_BODY()
};

class ZEROG_API IAttackBoxCompInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UAttackBoxComponent* GetAttackBoxComponent();

	static UAttackBoxComponent* GetAttackBoxComponent(UObject* Owner)
	{
		return IsValid(Owner) && Owner->Implements<UAttackBoxCompInterface>() ? Execute_GetAttackBoxComponent(Owner) : nullptr;
	}
};
