#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "ComboCompInterface.generated.h"

class UComboComponent;

UINTERFACE(BlueprintType)
class ZEROG_API UComboCompInterface : public UInterface
{
	GENERATED_BODY()
};

class ZEROG_API IComboCompInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="AttackSystem")
	UComboComponent* GetComboComponent();

	static UComboComponent* GetComboComponent(UObject* Owner)
	{
		return IsValid(Owner) && Owner->Implements<UComboCompInterface>() ? Execute_GetComboComponent(Owner) : nullptr;
	}
};
