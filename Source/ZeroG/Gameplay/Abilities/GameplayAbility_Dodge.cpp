// Fill out your copyright notice in the Description page of Project Settings.


#include "GameplayAbility_Dodge.h"

#include "AbilitySystemComponent.h"
#include "InputAction.h"
#include "TimerManager.h"

#include "Components/SkeletalMeshComponent.h"

#include "EntitySystem/MovieSceneEntitySystemRunner.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

#include "Kismet/GameplayStatics.h"

#include "MotionMatchingInCpp/CommonGameplay/GameplayHelpers/BlueprintFunctionLibrary_GameplayTools.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/CharacterBase.h"
#include "MotionMatchingInCpp/CommonGameplay/Player/PlayerCharacter.h"


#include "ZeroG/Gameplay/Actors/ShadowActor.h"
#include "ZeroG/Player/ZeroGCharacter.h"
#include "ZeroG/Gameplay/Components/ComboComponent.h"
#include "ZeroG/Gameplay/Data/ComboGameplayTags.h"

bool UGameplayAbility_Dodge::CanActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                                const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags,
                                                const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		UE_LOG(LogTemp, Verbose, TEXT("UGameplayAbility_Dodge::CanActivateAbility - blocked by Super"));
		return false;
	}
	
	//一般情况下任何时候都可以闪避，除非此时正在空中。
	if (!ActorInfo || !ActorInfo->AvatarActor.IsValid() || !ActorInfo->AbilitySystemComponent.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_Dodge::CanActivateAbility - ActorInfo/ASC invalid"));
		return false;
	}

	// 从参数 ActorInfo 中获取数据
	AActor* Avatar = ActorInfo->AvatarActor.Get();
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();

	const ACharacter* Character = Cast<ACharacter>(Avatar);
	if (!Character)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_Dodge::CanActivateAbility - Avatar is not ACharacter (Avatar=%s)"),
			Avatar ? *Avatar->GetName() : TEXT("<null>"));
		return false;
	}

	UCharacterMovementComponent* CharacterMovement = Character->GetCharacterMovement();
	if (!CharacterMovement)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_Dodge::CanActivateAbility - CharacterMovement is null (Character=%s)"),
			*Character->GetName());
		return false;
	}
	if (CharacterMovement->IsFalling())
	{
		UE_LOG(LogTemp, Verbose, TEXT("UGameplayAbility_Dodge::CanActivateAbility - blocked while falling (Character=%s)"),
			*Character->GetName());
		return false;
	}

	const bool bIsDodgeCommon  = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_DodgeCommon);
	const bool bIsDodgePerfect = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_DodgePerfect);
	const bool bIsInDodgeWindow = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_DodgeWindow);
	const bool bIsDamageCheck   = ASC->HasMatchingGameplayTag(FComboGameplayTag::TAG_DamageCheck);

	// 1) 自动完美闪避：被击中检测窗口内，允许“完美闪避能力”被触发（即使不在闪避窗口）
	if (DodgeType == EDodgeType::Perfect && bIsDamageCheck)
	{
		return true;
	}

	// 2) 手动连闪限制：只要当前处于任意闪避状态，不在闪避窗口就一律不能再闪
	if ((bIsDodgeCommon || bIsDodgePerfect) && !bIsInDodgeWindow)
	{
		UE_LOG(LogTemp, Verbose,
			TEXT("UGameplayAbility_Dodge::CanActivateAbility - blocked: dodging but not in dodge window | Character=%s | DodgeType=%d | bIsDodgeCommon=%d bIsDodgePerfect=%d bIsInDodgeWindow=%d bIsDamageCheck=%d | ASC=%p"),
			*Character->GetName(),
			static_cast<int32>(DodgeType),
			bIsDodgeCommon ? 1 : 0,
			bIsDodgePerfect ? 1 : 0,
			bIsInDodgeWindow ? 1 : 0,
			bIsDamageCheck ? 1 : 0,
			ASC);
		return false;
	}

	return true;
	
}

void UGameplayAbility_Dodge::SelectMontageToPlay_Implementation()
{
	Super::SelectMontageToPlay_Implementation();
	
	AActor* AvatarActor = GetAvatarActorFromActorInfo();
	if (!AvatarActor)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_Dodge::SelectMontageToPlay - AvatarActor is null"));
		return;
	}

	ComboComponent = AvatarActor->FindComponentByClass<UComboComponent>();
	if (!ComboComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_Dodge::SelectMontageToPlay - ComboComponent missing (Avatar=%s)"), *AvatarActor->GetName());
		return;
	}
	
	//我们选择动画的逻辑是和轻功击类似的
	//不过再读取段数之前，现在又是在激活能力之前么，轻攻击蒙太奇动画还没有被终端，所以说我们在看看，现在是否在进行轻攻击
	UAbilitySystemComponent* ASC = CurrentActorInfo->AbilitySystemComponent.Get();
	if (!ASC)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_Dodge::SelectMontageToPlay - ASC is null (Avatar=%s)"), *AvatarActor->GetName());
		return;
	}
	
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(AvatarActor);
	if (!PlayerCharacter)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_Dodge::SelectMontageToPlay - Avatar is not PlayerCharacter (Avatar=%s)"), *AvatarActor->GetName());
		return;
	}
	UInputAction* MoveInputAction = PlayerCharacter->MoveAction;
	if (!MoveInputAction)
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_Dodge::SelectMontageToPlay - MoveAction is null (Character=%s)"), *PlayerCharacter->GetName());
		return;
	}

	const FVector2D MoveInputValue = UBlueprintFunctionLibrary_GameplayTools::GetInputActionValue_Vector2D(MoveInputAction);
	float AngleDeg;
	
	if (MoveInputValue.IsNearlyZero()&&MoveInputValue.IsZero())
	{
		AngleDeg = 0.0f;
	}
	else
	{
		// Atan2参数顺序（X, Y）使得Y=1,X=0对应0度，X轴为±90度
		float AngleRad = FMath::Atan2(MoveInputValue.X, MoveInputValue.Y);
		AngleDeg = FMath::RadiansToDegrees(AngleRad);

		// 归一化角度到[-180, 180]
		if (AngleDeg > 180.f)
			AngleDeg -= 360.f;
		else if (AngleDeg < -180.f)
			AngleDeg += 360.f;
	}
	
	//根据角度以及闪避类型来选择动画
	EDodgeDirection DodgeDirection;
	if (AngleDeg >= -22.5f && AngleDeg < 22.5f)
	{
		DodgeDirection = EDodgeDirection::FF;
	}
	else if (AngleDeg >= 22.5f && AngleDeg < 67.5f)
	{
		DodgeDirection = EDodgeDirection::FR;
	}
	else if (AngleDeg >= 67.5f && AngleDeg < 112.5f)
	{
		DodgeDirection = EDodgeDirection::RR;
	}
	else if (AngleDeg >= 112.5f && AngleDeg < 157.5f)
	{
		DodgeDirection = EDodgeDirection::BR;
	}
	else if (AngleDeg >= -67.5f && AngleDeg < -22.5f)
	{
		DodgeDirection = EDodgeDirection::FL;
	}
	else if (AngleDeg >= -112.5f && AngleDeg < -67.5f)
	{
		DodgeDirection = EDodgeDirection::LL;
	}
	else if (AngleDeg >= -157.5f && AngleDeg < -112.5f)
	{
		DodgeDirection = EDodgeDirection::BL;
	}
	else
	{
		DodgeDirection = EDodgeDirection::BB;
	}


	if (UAnimMontage* DodgeMontage = ComboComponent->DodgeMontageInfo.GetRandomMontageByDodgeTypeAndDirection(DodgeType, DodgeDirection))
	{
		//蓝图内配置其他参数
		MontagePlayData.MontageToPlay = DodgeMontage;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UGameplayAbility_Dodge::SelectMontageToPlay - no montage found (Type=%d Dir=%d Angle=%.1f Input=(%.2f,%.2f))"),
			static_cast<int32>(DodgeType), static_cast<int32>(DodgeDirection), AngleDeg, MoveInputValue.X, MoveInputValue.Y);
	}
}


void UGameplayAbility_Dodge::OnMontageStarted_Implementation()
{
	Super::OnMontageStarted_Implementation();

	SpawnAvatarShadowForPerfectDodge();

	PlayPerfectDodgeSound();
}

void UGameplayAbility_Dodge::OnMontageComplete_Implementation()
{
	Super::OnMontageComplete_Implementation();
	
	//当闪避动画播放完成后，我们需要重置我们的连击状态，如果是在后面的窗口呢就不会重置，是直接连携的
	if (ComboComponent)
	{
		ComboComponent->ResetComboState();
	}
}

void UGameplayAbility_Dodge::OnMontageCancelled_Implementation()
{
	Super::OnMontageCancelled_Implementation();
}

void UGameplayAbility_Dodge::OnMontageInterrupted_Implementation()
{
	Super::OnMontageInterrupted_Implementation();
}

void UGameplayAbility_Dodge::SpawnAvatarShadowForPerfectDodge()
{
	if (DodgeType == EDodgeType::Perfect && ShadowActor)
	{
		AActor* AvatarActor = GetAvatarActorFromActorInfo();
		if (!AvatarActor) return;

		// 极其重要：将整个生成逻辑延迟到下一帧。
		// 理由：GA 触发瞬间，蒙太奇刚开始，骨骼和位置可能都在剧烈变动中。
		// 在下一帧，动画已经评估完成，位置也已经稳定，此时抓取的“瞬间”才是最准确的。
		TWeakObjectPtr<UWorld> WeakWorld = GetWorld();
		TWeakObjectPtr<AActor> WeakAvatar = AvatarActor;
		TSubclassOf<AShadowActor> ShadowClass = ShadowActor;

		GetWorld()->GetTimerManager().SetTimerForNextTick([WeakWorld, WeakAvatar, ShadowClass]()
		{
			if (!WeakWorld.IsValid() || !WeakAvatar.IsValid()) return;

			AZeroGCharacter* ZeroGChar = Cast<AZeroGCharacter>(WeakAvatar.Get());
			if (!ZeroGChar) return;

			// 使用当前帧（延迟后）的最精确位置
			FVector SpawnLocation = ZeroGChar->GetActorLocation();
			FRotator SpawnRotation = ZeroGChar->GetActorRotation();

			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			SpawnParams.Owner = ZeroGChar;

			AShadowActor* Shadow = WeakWorld->SpawnActor<AShadowActor>(ShadowClass, SpawnLocation, SpawnRotation, SpawnParams);
			
			if (Shadow)
			{
				Shadow->InitShadow(ZeroGChar->GetRetargetedMesh(), Shadow->ShadowExistTime);
			}
		});
	}
}

void UGameplayAbility_Dodge::PlayPerfectDodgeSound()
{
	if (PerfectDodgeSound&&DodgeType == EDodgeType::Perfect)
	{
		GetWorld()->GetTimerManager().SetTimerForNextTick([this]()
		{
			UGameplayStatics::PlaySoundAtLocation(this, PerfectDodgeSound,
												  GetAvatarActorFromActorInfo()->GetActorLocation());
		});
	}
}
