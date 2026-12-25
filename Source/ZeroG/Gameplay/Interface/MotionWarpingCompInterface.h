#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "MotionWarpingCompInterface.generated.h"

class UMotionWarpingComponent;

UINTERFACE(BlueprintType)
class ZEROG_API UMotionWarpingCompInterface : public UInterface
{
	GENERATED_BODY()
};

class ZEROG_API IMotionWarpingCompInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UMotionWarpingComponent* GetMotionWarpingComponent();

	static UMotionWarpingComponent* GetMotionWarpingComponent(UObject* Owner)
	{
		return IsValid(Owner) && Owner->Implements<UMotionWarpingCompInterface>() ? Execute_GetMotionWarpingComponent(Owner) : nullptr;
	}
};
