// Copyright Epic Games, Inc. All Rights Reserved.

#include "ZeroG.h"
#include "Modules/ModuleManager.h"

#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"

class FZeroGGameModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FDefaultGameModuleImpl::StartupModule();
		FComboGameplayTag::Initialize();
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FZeroGGameModule, ZeroG, "ZeroG");
