#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "HitDetectionCompInterface.generated.h"

class UHitDetectionComponent;

UINTERFACE(BlueprintType)
class ZEROG_API UHitDetectionCompInterface : public UInterface
{
	GENERATED_BODY()
};

class ZEROG_API IHitDetectionCompInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UHitDetectionComponent* GetHitDetectionComponent() const;

	static UHitDetectionComponent* GetHitDetectionComponent(UObject* Owner)
	{
		return IsValid(Owner) && Owner->Implements<UHitDetectionCompInterface>() ? Execute_GetHitDetectionComponent(Owner) : nullptr;
	}
};
