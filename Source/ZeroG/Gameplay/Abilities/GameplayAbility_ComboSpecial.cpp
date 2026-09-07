// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_ComboSpecial.h"

#include "AbilitySystemComponent.h"
#include "MotionWarpingComponent.h"

#include "MotionMatchingInCpp/CommonGameplay/GameplayHelpers/BlueprintFunctionLibrary_GameplayTools.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/CharacterBase.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/PlayerCharacter.h"


#include "ZeroG/Gameplay/Weapon.h"
#include "ZeroG/Gameplay/AttributeSets/AttributeSet_AttackProperty.h"
#include "ZeroG/Gameplay/Components/AttackBoxComponent.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Components/WeaponComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"
#include "ZeroG/Gameplay/Data/ComboMontage.h"
#include "ZeroG/Gameplay/Data/GameplayMontage.h"
#include "ZeroG/Gameplay/Data/LogZeroGCombo.h"
#include "ZeroG/Gameplay/Interface/AttackSystemInterface.h"

bool UGameplayAbility_ComboSpecial::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                                       const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
                                                       const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	//首先调用父类的CanActivateAbility方法进行基础检查，如果不行则直接返回false
	// 首先调用父类检查
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	//父类检查通过之后，检查是否可以进行轻攻击攻击
	//如果此时没有进行任何攻击那么一定可以进行轻攻击
	//如果当前正在进行轻攻击连击，那么检查当前是否挂载了轻攻击窗口的标签，如果挂载了也可以进行攻击
	if (!ActorInfo || !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		// 此时 ActorInfo 可能不完整，直接返回 false，避免空指针崩溃
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::CanActivateAbility ActorInfo is invalid"));
		return false;
	}

	// 从参数 ActorInfo 中获取数据
	AActor* Avatar = ActorInfo->AvatarActor.Get();
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();

	// 此时 ASC 一定有效，因为我们在上面检查过了
	
	// 检测当前是否在进行轻攻击/切手击
	const bool bIsDodging = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_DodgeTags);
	const bool bIsLightAttacking = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_LightAttackTag);
	const bool bIsSpecialAttacking = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SpecialAttackTag);
	const bool bIsSkillAttacking = ASC->HasAnyMatchingGameplayTags(FComboGameplayTag::TAGS_SkillAttackTags);
	const bool bInSpecialWindow = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_SpecialAttackWindow);

	//如果当前没有进行轻攻击/切手击/闪避的话，则不能进行切手击连击
	if (!bIsLightAttacking&&!bIsSpecialAttacking&&!bIsSkillAttacking&&!bIsDodging)
	{
		return false;
	}
	
	// 当前正在进行轻攻击/切手击/闪避，检查是否可以进行切手击连击（在窗口期内）
	if (!bInSpecialWindow)
	{
		return false;
	}
	
	return true;
}

//开始选择我们的切手击动画
void UGameplayAbility_ComboSpecial::SelectMontageToPlay_Implementation()
{
	Super::SelectMontageToPlay_Implementation();
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::SelectMontageToPlay_Implementation AvatarActor is null"));
		return;
	}

	//获取连击组件,如果没有连击组件则直接返回
	ComboComponent = AvatarActor->FindComponentByClass<UComboComponent>();
	if (!ComboComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::SelectMontageToPlay_Implementation ComboComponent is null"));
		return;
	}
	
	//我们选择动画的逻辑是和轻功击类似的
	//不过再读取段数之前，现在又是在激活能力之前么，轻攻击蒙太奇动画还没有被终端，所以说我们在看看，现在是否在进行轻攻击
	UAbilitySystemComponent* ASC = CurrentActorInfo->AbilitySystemComponent.Get();
	if (!ASC)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboSpecial::SelectMontageToPlay_Implementation ASC is null"));
		return;
	}
	bool bIsLightAttacking = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_LightAttackTag);
	//如果进行了轻攻击，那么我们让我们的切手击段数归零,或者说，我们的切手击不能连续
	if (bIsLightAttacking||!ComboComponent->bIsSpecialAttackContinuous)
	{
		ComboComponent->SpecialAttackCount = 0;
		ComboComponent->bIsSpecialAttackContinuous = true;
	}
	
	//然后再读取切手击的连击次数
	int32 CurrentSpecialCount = ComboComponent->SpecialAttackCount;
	
	if (CurrentSpecialCount<0||CurrentSpecialCount>=ComboComponent->SpecialAttackMontagesCurrentToPlay.Num())
	{
		//如果当前切手击攻击段数不合法，重置为0
		ComboComponent->SpecialAttackCount = 0;
		CurrentSpecialCount = 0;
	}
	
	//切手击当前是否可以连续,如果不可以连续，那么重置为0
	if (!ComboComponent->bIsSpecialAttackContinuous)
	{
		ComboComponent->SpecialAttackCount = 0;
		CurrentSpecialCount = 0;
		ComboComponent->bIsSpecialAttackContinuous = true;
	}
	
	//攻击段数0，攻击了一下 Count 为1   连击第二次 ，读取Count 为一， 播放第二段动画，索引为1
	//攻击段数1，攻击了一下 Count 为2   连击第三次 ，读取Count 为二， 播放第三段动画，索引为2
	//比方说第五段时最后一次，此时读取攻击段数是4，播放第五段动画，索引为4
	if (ComboComponent->SpecialAttackMontagesCurrentToPlay.IsValidIndex(CurrentSpecialCount))
	{
		GameplayMontage = ComboComponent->SpecialAttackMontagesCurrentToPlay[CurrentSpecialCount];
		UE_LOG(LogZeroGCombo, Log, TEXT("[ComboSpecial::Select] idx=%d/%d montage=%s"),
			CurrentSpecialCount, ComboComponent->SpecialAttackMontagesCurrentToPlay.Num(),
			GameplayMontage ? *GameplayMontage->GetName() : TEXT("NULL"));
	}	
	
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(AvatarActor);
	if (!PlayerCharacter)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_ComboLight::SelectMontageToPlay_Implementation AvatarActor is not a PlayerCharacter"));
		return;
	}
	if (PlayerCharacter->CharacterInputState.bWantsToStrafe)
	{
		//如果玩家是在扫射状态
		FRotator TrueRotation = FRotator(0.0f,PlayerCharacter->GetControlRotation().Yaw,0.0f);
		PlayerCharacter->SetActorRotation(TrueRotation);
	}
	else
	{
		//如果玩家不是在扫射状态
		
		//获取Move轴输入的值
		FVector2D MoveInput = UBlueprintFunctionLibrary_GameplayTools::GetInputActionValue_Vector2D(PlayerCharacter->MoveAction);
		if (MoveInput.IsNearlyZero())
		{
			//如果没有移动输入，则面向控制旋转的方向
			FRotator TrueRotation = FRotator(0.0f,PlayerCharacter->GetControlRotation().Yaw,0.0f);
			PlayerCharacter->SetActorRotation(TrueRotation);
		}
		else
		{
			//如果有移动输入，则面向移动输入的方向
			float InputAngle = FMath::Atan2(MoveInput.Y, MoveInput.X) * 180.0f / PI;
			FRotator TrueRotation = FRotator(0.0f,PlayerCharacter->GetControlRotation().Yaw + InputAngle,0.0f);
			PlayerCharacter->SetActorRotation(TrueRotation);
		}
	}
}

void UGameplayAbility_ComboSpecial::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();
	
	ComboComponent->SpecialAttackCount++;
	//蒙太奇动画开始之后，检测当前的段数，是不是到了最后一段了
	//如果是的话，切手击次数清0，并且轻攻击无法再次连续
	if (ComboComponent->SpecialAttackCount == ComboComponent->SpecialAttackMontagesCurrentToPlay.Num())
	{
		ComboComponent->bIsSpecialAttackContinuous = false;
		ComboComponent->bIsLightAttackContinuous = false;
	}
	
	if (GameplayMontage && GetAvatarActorFromActorInfo()->GetClass()->ImplementsInterface(UAttackSystemInterface::StaticClass()))
	{
		IAttackSystemInterface::Execute_StoreMontagePlayRate(GetAvatarActorFromActorInfo(), GameplayMontage->MontagePlayData.Rate);
	}
	
	if (const UComboMontage* ComboM = Cast<UComboMontage>(GameplayMontage))
	{
		UAttributeSet_AttackProperty* AttackPropertyRef = const_cast<UAttributeSet_AttackProperty*>(
			GetAbilitySystemComponentFromActorInfo()->GetSet<UAttributeSet_AttackProperty>());
		if (AttackPropertyRef)
		{
			AttackPropertyRef->SetAttackBaseValue(ComboM->AttackMontageDamageNum);
		}
	}
}

void UGameplayAbility_ComboSpecial::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
	ComboComponent->ResetComboState();
}

void UGameplayAbility_ComboSpecial::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
	ComboComponent->ResetComboState();
}

void UGameplayAbility_ComboSpecial::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
}

