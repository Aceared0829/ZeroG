#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AttackSystemInterface.generated.h"

UINTERFACE()
class ZEROG_API UAttackSystemInterface : public UInterface
{
	GENERATED_BODY()
};

class ZEROG_API IAttackSystemInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	void StoreMontagePlayRate(const float& InRate);
};
