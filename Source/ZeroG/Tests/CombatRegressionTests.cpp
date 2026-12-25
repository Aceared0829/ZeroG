// Copyright ZhaoZining. All Rights Reserved.

/** 通过真实 Character、ASC 和 GE 调用验证武器攻击贡献及武学重置边界。 */

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "ZeroG/Boss/Giant.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "ZeroG/Gameplay/AnimNotify/AnimNotifyState_WeaponDoTrace.h"
#include "GameplayEffect.h"
#include "UObject/Script.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_PlayerState.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/DataAsset_AttributeSet_PlayerState.h"
#include "ZeroG/Gameplay/GameplayEffects/Components/GameplayEffectComponent_ResetKongFuState.h"
#include "ZeroG/Gameplay/Interface/ComboCompInterface.h"
#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Player/ZeroGCharacter.h"
#include "ZeroG/Player/ZeroGPlayerState.h"

namespace
{
	struct FScopedCombatTestWorld
	{
		FScopedCombatTestWorld()
		{
			UWorld::InitializationValues Values;
			Values.AllowAudioPlayback(false).RequiresHitProxies(false).CreatePhysicsScene(false).CreateNavigation(false);
			Values.CreateAISystem(false).ShouldSimulatePhysics(false).CreateFXSystem(false);
			World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
		}

		~FScopedCombatTestWorld()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
		}

		template<typename T>
		T* Spawn() const
		{
			FActorSpawnParameters Parameters;
			Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Parameters.bDeferConstruction = true;
			return World ? World->SpawnActor<T>(FVector::ZeroVector, FRotator::ZeroRotator, Parameters) : nullptr;
		}

		UWorld* World = nullptr;
	};

	void AddAttackModifier(UGameplayEffect* Effect, EGameplayModOp::Type Operation, float Magnitude)
	{
		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UAttributeSet_PlayerState::GetAttackAttribute();
		Modifier.ModifierOp = Operation;
		Modifier.ModifierMagnitude = FScalableFloat(Magnitude);
	}

	UAbilitySystemComponent* RegisterAbilitySystem(AZeroGPlayerState* PlayerState)
	{
		UAbilitySystemComponent* ASC = PlayerState->GetAbilitySystemComponent();
		// 延迟生成的 PlayerState 尚未注册组件；OnRegister 才会设置活动 GE 容器的 Owner。
		ASC->RegisterComponent();
		ASC->AddSpawnedAttribute(PlayerState->AttributeSet_PlayerState);
		return ASC;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FZeroGWeaponTraceWindowTest, "ZeroG.Regression.WeaponTraceWindowIsolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FZeroGWeaponTraceWindowTest::RunTest(const FString& Parameters)
{
	FScopedCombatTestWorld TestWorld;
	AZeroGCharacter* First = TestWorld.Spawn<AZeroGCharacter>();
	AZeroGCharacter* Second = TestWorld.Spawn<AZeroGCharacter>();
	if (!TestNotNull(TEXT("第一个角色"), First) || !TestNotNull(TEXT("第二个角色"), Second))
	{
		return false;
	}
	for (AZeroGCharacter* Character : { First, Second })
	{
		AWeapon* Weapon = TestWorld.Spawn<AWeapon>();
		if (!TestNotNull(TEXT("测试武器"), Weapon)) return false;
		Weapon->bIsWeaponSwingEffectActive = false;
		Character->WeaponComp->CurrentWeapon = Weapon;
	}

	// 两个角色交错执行同一个通知。第一个结束时不能误关第二个角色的检测窗口。
	// 临时测试世界未调用 BeginPlay，显式允许通知通过 ProcessEvent 调用角色接口。
	FEditorScriptExecutionGuard ScriptExecutionGuard;
	auto* Notify = NewObject<UAnimNotifyState_WeaponDoTrace>();
	const FAnimNotifyEventReference Event;
	Notify->NotifyBegin(First->GetMesh(), nullptr, 1.f, Event);
	Notify->NotifyBegin(Second->GetMesh(), nullptr, 1.f, Event);
	First->WeaponComp->ActorsBeHit.Add(Second);
	Second->WeaponComp->ActorsBeHit.Add(First);
	Notify->NotifyEnd(First->GetMesh(), nullptr, Event);
	TestFalse(TEXT("第一个窗口结束后停用 Tick"), First->WeaponComp->IsComponentTickEnabled());
	TestTrue(TEXT("第一个窗口清空命中记录"), First->WeaponComp->ActorsBeHit.IsEmpty());
	TestTrue(TEXT("第二个窗口仍在检测"), Second->WeaponComp->IsComponentTickEnabled());
	TestTrue(TEXT("第二个角色保留自己的去重记录"), Second->WeaponComp->ActorsBeHit.Contains(First));
	Notify->NotifyEnd(Second->GetMesh(), nullptr, Event);
	TestFalse(TEXT("第二个窗口结束后停用 Tick"), Second->WeaponComp->IsComponentTickEnabled());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FZeroGWeaponAttackContributionTest, "ZeroG.Regression.WeaponAttackContribution", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FZeroGWeaponAttackContributionTest::RunTest(const FString& Parameters)
{
	FScopedCombatTestWorld TestWorld;
	AZeroGCharacter* Character = TestWorld.Spawn<AZeroGCharacter>();
	AZeroGPlayerState* PlayerState = TestWorld.Spawn<AZeroGPlayerState>();
	AZeroGPlayerState* OtherPlayerState = TestWorld.Spawn<AZeroGPlayerState>();
	AWeapon* WeaponA = TestWorld.Spawn<AWeapon>();
	AWeapon* WeaponB = TestWorld.Spawn<AWeapon>();
	if (!TestNotNull(TEXT("玩家角色"), Character) || !TestNotNull(TEXT("PlayerState"), PlayerState) || !TestNotNull(TEXT("替换 PlayerState"), OtherPlayerState))
	{
		return false;
	}
	if (!TestNotNull(TEXT("武器 A"), WeaponA) || !TestNotNull(TEXT("武器 B"), WeaponB))
	{
		return false;
	}

	WeaponA->SetDamage(5.0f);
	WeaponB->SetDamage(8.0f);
	Character->SetPlayerState(PlayerState);
	UAbilitySystemComponent* ASC = RegisterAbilitySystem(PlayerState);
	TestTrue(TEXT("武器测试 ASC 已注册"), ASC->IsRegistered());
	Character->DefaultAttributeSetDataAsset = NewObject<UDataAsset_AttributeSet_PlayerState>(Character);
	Character->DefaultAttributeSetDataAsset->MaxHealth = 100.0f;
	Character->DefaultAttributeSetDataAsset->Attack = 10.0f;
	Character->DefaultAttributeSetDataAsset->Defense = 5.0f;
	Character->DefaultAttributeSetDataAsset->DamageReductionPercent = 0.0f;
	Character->InitAbilityActorInformation();
	const FGameplayAttribute AttackAttribute = UAttributeSet_PlayerState::GetAttackAttribute();

	Character->WeaponComp->CurrentWeapon = WeaponA;
	Character->OnUpdateWeapon();
	TestEqual(TEXT("装备 A 的基础攻击"), ASC->GetNumericAttributeBase(AttackAttribute), 15.0f);
	Character->OnUpdateWeapon();
	TestEqual(TEXT("重复装备通知不累计"), ASC->GetNumericAttributeBase(AttackAttribute), 15.0f);
	Character->WeaponComp->CurrentWeapon = WeaponB;
	Character->OnUpdateWeapon();
	TestEqual(TEXT("A 切换 B 替换贡献"), ASC->GetNumericAttributeBase(AttackAttribute), 18.0f);
	Character->WeaponComp->CurrentWeapon = WeaponA;
	Character->OnUpdateWeapon();
	TestEqual(TEXT("B 切换 A 不残留 B 加成"), ASC->GetNumericAttributeBase(AttackAttribute), 15.0f);
	Character->WeaponComp->CurrentWeapon = nullptr;
	Character->OnUpdateWeapon();
	TestEqual(TEXT("收纳撤销武器贡献"), ASC->GetNumericAttributeBase(AttackAttribute), 10.0f);

	Character->WeaponComp->CurrentWeapon = WeaponA;
	Character->OnUpdateWeapon();
	UGameplayEffect* Buff = NewObject<UGameplayEffect>();
	Buff->DurationPolicy = EGameplayEffectDurationType::Infinite;
	AddAttackModifier(Buff, EGameplayModOp::Additive, 7.0f);
	AddAttackModifier(Buff, EGameplayModOp::MultiplyAdditive, 2.0f);
	const FActiveGameplayEffectHandle BuffHandle = ASC->ApplyGameplayEffectToSelf(Buff, 1.0f, ASC->MakeEffectContext());
	TestTrue(TEXT("持续攻击 GE 已应用"), BuffHandle.IsValid());
	TestEqual(TEXT("持续加法和乘法 GE 生效"), ASC->GetNumericAttribute(AttackAttribute), 44.0f);
	ASC->SetNumericAttributeBase(AttackAttribute, ASC->GetNumericAttributeBase(AttackAttribute) + 3.0f);
	Character->WeaponComp->CurrentWeapon = WeaponB;
	Character->OnUpdateWeapon();
	TestEqual(TEXT("易武保留基础成长"), ASC->GetNumericAttributeBase(AttackAttribute), 21.0f);
	TestEqual(TEXT("易武保留持续 GE 且不重复烘焙"), ASC->GetNumericAttribute(AttackAttribute), 56.0f);
	Character->InitAbilityActorInformation();
	Character->OnUpdateWeapon();
	TestEqual(TEXT("重复初始化及通知保留基础成长"), ASC->GetNumericAttributeBase(AttackAttribute), 21.0f);
	TestEqual(TEXT("重复初始化保持持续 GE"), ASC->GetNumericAttribute(AttackAttribute), 56.0f);
	Character->WeaponComp->CurrentWeapon = nullptr;
	Character->OnUpdateWeapon();
	Character->OnUpdateWeapon();
	TestEqual(TEXT("重复收纳保留成长和持续 GE"), ASC->GetNumericAttribute(AttackAttribute), 40.0f);
	ASC->RemoveActiveGameplayEffect(BuffHandle);
	TestEqual(TEXT("移除 GE 后基础成长仍在"), ASC->GetNumericAttribute(AttackAttribute), 13.0f);

	Character->WeaponComp->CurrentWeapon = WeaponA;
	Character->OnUpdateWeapon();
	UAbilitySystemComponent* OtherASC = RegisterAbilitySystem(OtherPlayerState);
	OtherASC->InitAbilityActorInfo(OtherPlayerState, Character);
	OtherASC->SetNumericAttributeBase(AttackAttribute, 30.0f);
	Character->SetPlayerState(OtherPlayerState);
	Character->OnUpdateWeapon();
	TestEqual(TEXT("更换 PlayerState 撤销旧 ASC 的贡献"), ASC->GetNumericAttributeBase(AttackAttribute), 13.0f);
	TestEqual(TEXT("更换 PlayerState 向新 ASC 添加一次贡献"), OtherASC->GetNumericAttributeBase(AttackAttribute), 35.0f);
	Character->OnUpdateWeapon();
	TestEqual(TEXT("新 ASC 重复通知不累计"), OtherASC->GetNumericAttributeBase(AttackAttribute), 35.0f);
	Character->SetPlayerState(nullptr);
	Character->InitAbilityActorInformation();
	Character->OnUpdateWeapon();
	TestEqual(TEXT("PlayerState 丢失撤销原贡献"), OtherASC->GetNumericAttributeBase(AttackAttribute), 30.0f);
	Character->SetPlayerState(OtherPlayerState);
	Character->OnUpdateWeapon();
	Character->EndPlay(EEndPlayReason::Destroyed);
	TestEqual(TEXT("角色结束时撤销武器贡献"), OtherASC->GetNumericAttributeBase(AttackAttribute), 30.0f);

	for (const bool bReplacementHasDefaults : { true, false })
	{
		AZeroGCharacter* PreviousCharacter = TestWorld.Spawn<AZeroGCharacter>();
		AZeroGCharacter* ReplacementCharacter = TestWorld.Spawn<AZeroGCharacter>();
		AZeroGPlayerState* SharedPlayerState = TestWorld.Spawn<AZeroGPlayerState>();
		if (!TestNotNull(TEXT("旧 Avatar"), PreviousCharacter) || !TestNotNull(TEXT("新 Avatar"), ReplacementCharacter) || !TestNotNull(TEXT("复用 PlayerState"), SharedPlayerState))
		{
			return false;
		}
		UAbilitySystemComponent* SharedASC = RegisterAbilitySystem(SharedPlayerState);
		PreviousCharacter->SetPlayerState(SharedPlayerState);
		PreviousCharacter->DefaultAttributeSetDataAsset = Character->DefaultAttributeSetDataAsset;
		PreviousCharacter->WeaponComp->CurrentWeapon = WeaponA;
		PreviousCharacter->InitAbilityActorInformation();
		SharedASC->SetNumericAttributeBase(AttackAttribute, SharedASC->GetNumericAttributeBase(AttackAttribute) + 3.0f);
		TestEqual(TEXT("旧 Avatar 具有基础成长与武器贡献"), SharedASC->GetNumericAttributeBase(AttackAttribute), 18.0f);

		ReplacementCharacter->SetPlayerState(SharedPlayerState);
		ReplacementCharacter->DefaultAttributeSetDataAsset = bReplacementHasDefaults ? Character->DefaultAttributeSetDataAsset.Get() : nullptr;
		ReplacementCharacter->WeaponComp->CurrentWeapon = WeaponB;
		ReplacementCharacter->InitAbilityActorInformation();
		const float ReplacementAttack = bReplacementHasDefaults ? 18.0f : 21.0f;
		TestEqual(TEXT("同一 ASC 只保留新 Avatar 的武器贡献"), SharedASC->GetNumericAttributeBase(AttackAttribute), ReplacementAttack);
		PreviousCharacter->OnUpdateWeapon();
		TestEqual(TEXT("旧 Avatar 延迟武器通知不重新加账"), SharedASC->GetNumericAttributeBase(AttackAttribute), ReplacementAttack);
		PreviousCharacter->SetPlayerState(nullptr);
		PreviousCharacter->OnRep_PlayerState();
		PreviousCharacter->EndPlay(EEndPlayReason::Destroyed);
		TestEqual(TEXT("旧 Avatar 延迟清理不扣减新角色攻击"), SharedASC->GetNumericAttributeBase(AttackAttribute), ReplacementAttack);

		ReplacementCharacter->UnPossessed();
		TestEqual(TEXT("解除占有撤销当前武器贡献"), SharedASC->GetNumericAttributeBase(AttackAttribute), ReplacementAttack - 8.0f);
		ReplacementCharacter->SetPlayerState(SharedPlayerState);
		ReplacementCharacter->InitAbilityActorInformation();
		TestEqual(TEXT("重新初始化同一 Avatar 恢复一次武器贡献"), SharedASC->GetNumericAttributeBase(AttackAttribute), ReplacementAttack);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FZeroGKongFuResetEffectTest, "ZeroG.Regression.KongFuResetEffect", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FZeroGKongFuResetEffectTest::RunTest(const FString& Parameters)
{
	FScopedCombatTestWorld TestWorld;
	AZeroGCharacter* Character = TestWorld.Spawn<AZeroGCharacter>();
	AZeroGPlayerState* PlayerState = TestWorld.Spawn<AZeroGPlayerState>();
	AActor* PlainActor = TestWorld.Spawn<AActor>();
	if (!TestNotNull(TEXT("玩家角色"), Character) || !TestNotNull(TEXT("PlayerState"), PlayerState) || !TestNotNull(TEXT("无攻击接口 Actor"), PlainActor))
	{
		return false;
	}

	UAbilitySystemComponent* ASC = RegisterAbilitySystem(PlayerState);
	TestTrue(TEXT("武学重置测试 ASC 已注册"), ASC->IsRegistered());
	ASC->InitAbilityActorInfo(PlayerState, Character);
	const FGameplayAttribute AttackAttribute = UAttributeSet_PlayerState::GetAttackAttribute();
	ASC->SetNumericAttributeBase(AttackAttribute, 10.0f);
	UGameplayEffect* ResetEffect = NewObject<UGameplayEffect>();
	ResetEffect->DurationPolicy = EGameplayEffectDurationType::Instant;
	ResetEffect->FindOrAddComponent<UGameplayEffectComponent_ResetKongFuState>();
	TestNotNull(TEXT("动态 GE 包含武学重置组件"), ResetEffect->FindComponent<UGameplayEffectComponent_ResetKongFuState>());
	// 每次应用增加一个可观测属性值，确认无效 Avatar 分支没有阻断 GE 的其余行为。
	AddAttackModifier(ResetEffect, EGameplayModOp::Additive, 1.0f);
	UComboComponent* Combo = Character->ComboComp;
	Combo->KongFuAttackCount = 3;
	Combo->bIsKongFuAttackContinuous = false;
	// 临时世界尚未初始化 Actor；允许 Execute 接口通过 ProcessEvent 调用原生实现。
	FEditorScriptExecutionGuard ScriptExecutionGuard;

	ASC->InitAbilityActorInfo(PlayerState, nullptr);
	ASC->ApplyGameplayEffectToSelf(ResetEffect, 1.0f, ASC->MakeEffectContext());
	TestEqual(TEXT("空 Avatar 的 GE 仍完成应用"), ASC->GetNumericAttributeBase(AttackAttribute), 11.0f);
	TestEqual(TEXT("空 Avatar 不修改其他角色连段"), Combo->KongFuAttackCount, 3);

	ASC->InitAbilityActorInfo(PlayerState, PlainActor);
	ASC->ApplyGameplayEffectToSelf(ResetEffect, 1.0f, ASC->MakeEffectContext());
	TestEqual(TEXT("不实现接口的 Avatar 可安全应用 GE"), ASC->GetNumericAttributeBase(AttackAttribute), 12.0f);
	TestEqual(TEXT("无接口分支保持玩家连段"), Combo->KongFuAttackCount, 3);

	ASC->InitAbilityActorInfo(PlayerState, Character);
	Character->ComboComp = nullptr;
	ASC->ApplyGameplayEffectToSelf(ResetEffect, 1.0f, ASC->MakeEffectContext());
	TestEqual(TEXT("接口返回空组件时 GE 仍完成应用"), ASC->GetNumericAttributeBase(AttackAttribute), 13.0f);
	TestEqual(TEXT("空组件分支保持原组件状态"), Combo->KongFuAttackCount, 3);

	Character->ComboComp = Combo;
	TestEqual(TEXT("有效路径的 ASC Avatar 为测试玩家"), ASC->GetAvatarActor(), static_cast<AActor*>(Character));
	TestEqual(TEXT("反射接口返回真实玩家连段组件"), IComboCompInterface::GetComboComponent(Character), Combo);
	AGiant* Giant = GetMutableDefault<AGiant>();
	TestTrue(TEXT("巨人支持武器接口"), Giant->Implements<UWeaponCompInterface>());
	TestFalse(TEXT("巨人不声明连段能力"), Giant->Implements<UComboCompInterface>());
	TestNull(TEXT("缺少连段接口时安全返回空"), IComboCompInterface::GetComboComponent(Giant));
	TestNull(TEXT("空对象无法获取连段组件"), IComboCompInterface::GetComboComponent(nullptr));
	ASC->ApplyGameplayEffectToSelf(ResetEffect, 1.0f, ASC->MakeEffectContext());
	TestEqual(TEXT("有效玩家 GE 完成应用"), ASC->GetNumericAttributeBase(AttackAttribute), 14.0f);
	TestEqual(TEXT("有效玩家武学连段归零"), Combo->KongFuAttackCount, 0);
	TestTrue(TEXT("有效玩家恢复连续武学攻击"), Combo->bIsKongFuAttackContinuous);
	return true;
}

#endif
