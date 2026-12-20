#pragma once

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

namespace ZeroG::TagNotify
{
	// An animation asset can be shared. Resolve the current owner for each event.
	inline UAbilitySystemComponent* ResolveAbilitySystem(USkeletalMeshComponent* Mesh)
	{
		if (!IsValid(Mesh)) return nullptr;
		AActor* Owner = Mesh->GetOwner();
		const IAbilitySystemInterface* Provider = IsValid(Owner) ? Cast<IAbilitySystemInterface>(Owner) : nullptr;
		UAbilitySystemComponent* ASC = Provider ? Provider->GetAbilitySystemComponent() : nullptr;
		if (IsValid(ASC)) return ASC;

		// End notifications can run after the PlayerState has been detached on world cleanup.
		const UWorld* World = Mesh->GetWorld();
		if (World && World->IsGameWorld() && !World->bIsTearingDown)
		{
			UE_LOG(LogTemp, Error, TEXT("Gameplay tag notify on %s has no ability system"), *GetNameSafe(Owner));
		}
		return nullptr;
	}
}
