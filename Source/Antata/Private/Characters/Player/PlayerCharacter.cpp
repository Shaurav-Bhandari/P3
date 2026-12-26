// Fill out your copyright notice in the Description page of Project Settings.


#include "Characters/Player/PlayerCharacter.h"
#include "AbilitySystemComponent.h"
#include "EnhancedInputComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Globals/AntataGameplayAbilityBase.h"
#include "Abilities/Movement/MovementTags.h"
#include "Locomotion/AntataLocomotionComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlayerState, Log, All);

APlayerCharacter::APlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	
	//Some camera settings.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	
	//Actual camera setup using spring arms
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.f;
	CameraBoom->bUsePawnControlRotation = true;
	
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
}

void APlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* EnhancedInputComponent  = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInputComponent) return;
	
	//Locomotion
	if (MoveAction) EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Move);
	if (LookAction) EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &APlayerCharacter::DoLook);

	if (JumpAction)
	{
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &APlayerCharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &APlayerCharacter::StopJumping);
	}

	// These actions are routed through GAS so movement state tags and ability interactions have one owner.
	const bool bSprintBoundAsAbility = GameplayAbilityInputBindings.ContainsByPredicate(
		[this](const FPlayerGameplayAbilityInputBinding& Binding) { return Binding.Action == SprintAction; });
	const bool bCrouchBoundAsAbility = GameplayAbilityInputBindings.ContainsByPredicate(
		[this](const FPlayerGameplayAbilityInputBinding& Binding) { return Binding.Action == CrouchAction; });
	if (SprintAction && !bSprintBoundAsAbility)
	{
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Started, this, &APlayerCharacter::AbilityTagPressed, MovementTags::Ability_Movement_Sprint.GetTag());
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &APlayerCharacter::AbilityTagReleased, MovementTags::Ability_Movement_Sprint.GetTag());
	}
	if (CrouchAction && !bCrouchBoundAsAbility)
	{
		EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Started, this, &APlayerCharacter::AbilityTagPressed, MovementTags::Ability_Movement_Crouch.GetTag());
		EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Completed, this, &APlayerCharacter::AbilityTagReleased, MovementTags::Ability_Movement_Crouch.GetTag());
	}
	if (StrafeAction) EnhancedInputComponent->BindAction(StrafeAction, ETriggerEvent::Started, this, &APlayerCharacter::Strafe);
	
	// Gameplay Ability Inputs
	for (const FPlayerGameplayAbilityInputBinding& Binding : GameplayAbilityInputBindings)
	{
		if (!Binding.Action || !Binding.InputTag.IsValid()) continue;	
		
		EnhancedInputComponent->BindAction(Binding.Action, ETriggerEvent::Started, this,&APlayerCharacter::AbilityTagPressed, Binding.InputTag);
		EnhancedInputComponent->BindAction(Binding.Action, ETriggerEvent::Completed, this, &APlayerCharacter::AbilityTagReleased, Binding.InputTag);
	}
}

void APlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller) return;
	
	const FRotator YawRot(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
 
	AddMovementInput(Forward, Axis.Y);
	AddMovementInput(Right, Axis.X);
}

void APlayerCharacter::DoLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	//UE_LOG(LogTemp, Warning, TEXT("Look: X=%f Y=%f"),
	//Axis.X, Axis.Y);
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void APlayerCharacter::SetStrafing(bool bNewStrafing)
{
	bIsStrafing = bNewStrafing;
	if (UAntataLocomotionComponent* Movement = FindComponentByClass<UAntataLocomotionComponent>())
	{
		Movement->SetStrafing(bNewStrafing);
	}
}

bool APlayerCharacter::IsStrafing() const
{
	if (const UAntataLocomotionComponent* Movement = FindComponentByClass<UAntataLocomotionComponent>())
	{
		return Movement->IsStrafing();
	}
	return bIsStrafing;
}



void APlayerCharacter::AbilityTagPressed(FGameplayTag InputTag)
{
	if (!AbilitySystemComponent || !InputTag.IsValid()) return;
 
	// An input with no rule behaves exactly as before: activate, or pass the press to a running ability.
	if (!HasInputRule(InputTag))
	{
		ActivateByInput(InputTag);
		return;
	}
 
	RefreshActiveInput();
 
	// Same input as the running action: a chain press (the next combo hit, a hold). Straight to the ability.
	if (ActiveRule != INDEX_NONE && InputRules[ActiveRule].InputTag.MatchesTagExact(InputTag) && InputRules[ActiveRule].bForwardRepeatPress)
	{
		ForwardPressToActive(InputTag);
		return;
	}
 
	FGameplayTagContainer Owned;
	AbilitySystemComponent->GetOwnedGameplayTags(Owned);
	const int32 RuleIndex = FindInputRule(InputTag, Owned);
	if (RuleIndex == INDEX_NONE) return; // a rule exists but none applies right now
 
	if (!TryRunRule(RuleIndex))
	{
		EnqueueInput(RuleIndex);
	}
}

void APlayerCharacter::AbilityTagReleased(FGameplayTag InputTag)
{
	if (!AbilitySystemComponent || !InputTag.IsValid()) return;
	const bool bHoldInput = IsHoldInput(InputTag);
 
	for (FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UAntataGameplayAbilityBase* Ability = Cast<UAntataGameplayAbilityBase>(Spec.Ability);
		if (!Ability || !Ability->InputTag.MatchesTagExact(InputTag)) continue;
 
		AbilitySystemComponent->AbilitySpecInputReleased(Spec);
	}
	if (bHoldInput)
	{
		InputBuffer.RemoveAll([this, &InputTag](const FBufferedInput& Buffered)
		{
			return InputRules.IsValidIndex(Buffered.RuleIndex) && InputRules[Buffered.RuleIndex].InputTag.MatchesTagExact(InputTag);
		});
	}
}

void APlayerCharacter::Strafe()
{
	SetStrafing(!IsStrafing());
}

bool APlayerCharacter::IsHoldInput(const FGameplayTag& InputTag) const
{
	if (!AbilitySystemComponent) return false;
	for (const FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UAntataGameplayAbilityBase* Ability = Cast<UAntataGameplayAbilityBase>(Spec.Ability);
		if (Ability && Ability->InputTag.MatchesTagExact(InputTag) && Ability->IsHoldInput()) return true;
	}
	return false;
}

bool APlayerCharacter::IsToggleInput(const FGameplayTag& InputTag) const
{
	if (!AbilitySystemComponent) return false;
	for (const FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UAntataGameplayAbilityBase* Ability = Cast<UAntataGameplayAbilityBase>(Spec.Ability);
		if (Ability && Ability->InputTag.MatchesTagExact(InputTag) && Ability->IsToggleInput()) return true;
	}
	return false;
}

EPlayerLocomotionState APlayerCharacter::EvaluateState() const
{
	if (GetCharacterMovement()->IsFalling())
	{
		return GetVelocity().Z > 0.f ? EPlayerLocomotionState::Jump : EPlayerLocomotionState::Fall;
	}
	if (bIsCrouched) return EPlayerLocomotionState::Crouch;
	if (GetVelocity().SizeSquared2D() > FMath::Square(3.f)) return EPlayerLocomotionState::Move;
	return EPlayerLocomotionState::Idle;
}

void APlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
 
	if (!InputBuffer.IsEmpty())
	{
		ProcessInputBuffer();
	}
 
	const EPlayerLocomotionState NewState = EvaluateState();
	if (NewState == CurrentState && IsStrafing() == bLastLoggedStrafing) return;
 
	CurrentState = NewState;
	bLastLoggedStrafing = IsStrafing();
 
	UE_LOG(LogPlayerState, Log, TEXT("State: %s%s"),
		*StaticEnum<EPlayerLocomotionState>()->GetNameStringByValue(static_cast<int64>(CurrentState)),
		IsStrafing() ? TEXT(" | Strafing") : TEXT(""));
}

//Input priority
 
bool APlayerCharacter::HasInputRule(const FGameplayTag& InputTag) const
{
	return InputRules.ContainsByPredicate([&InputTag](const FPlayerInputRule& Rule) { return Rule.InputTag.MatchesTagExact(InputTag); });
}
 
int32 APlayerCharacter::FindInputRule(const FGameplayTag& InputTag, const FGameplayTagContainer& OwnedTags) const
{
	for (int32 i = 0; i < InputRules.Num(); ++i)
	{
		if (InputRules[i].InputTag.MatchesTagExact(InputTag) && InputRules[i].ActivateWhen.RequirementsMet(OwnedTags))
		{
			return i;
		}
	}
	return INDEX_NONE;
}
 
/**
 * The original press behavior, kept as one function: every ability whose InputTag matches is activated, and one that is
 * already running gets the press as an input event (bForwardToActive). Returns true if any ability started.
 */
bool APlayerCharacter::ActivateByInput(const FGameplayTag& InputTag, FGameplayAbilitySpecHandle* OutStarted, bool bForwardToActive)
{
	bool bStarted = false;
 
	for (FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UAntataGameplayAbilityBase* Ability = Cast<UAntataGameplayAbilityBase>(Spec.Ability);
		if (!Ability || !Ability->InputTag.MatchesTagExact(InputTag)) continue;
 
		if (Spec.IsActive())
		{
			if (bForwardToActive) { AbilitySystemComponent->AbilitySpecInputPressed(Spec); }
			continue;
		}
 
		Spec.InputPressed = true;
		if (AbilitySystemComponent->TryActivateAbility(Spec.Handle))
		{
			bStarted = true;
			if (OutStarted && !OutStarted->IsValid()) { *OutStarted = Spec.Handle; }
		}
	}
	return bStarted;
}
 
void APlayerCharacter::ForwardPressToActive(const FGameplayTag& InputTag)
{
	for (FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UAntataGameplayAbilityBase* Ability = Cast<UAntataGameplayAbilityBase>(Spec.Ability);
		if (Ability && Ability->InputTag.MatchesTagExact(InputTag) && Spec.IsActive())
		{
			AbilitySystemComponent->AbilitySpecInputPressed(Spec);
		}
	}
}
 
/** True = the press is consumed (started, or stale and dropped). False = it could not run now, so the caller may buffer it. */
bool APlayerCharacter::TryRunRule(int32 RuleIndex)
{
	if (!InputRules.IsValidIndex(RuleIndex)) return true;
	const FPlayerInputRule& Rule = InputRules[RuleIndex];
 
	FGameplayTagContainer Owned;
	AbilitySystemComponent->GetOwnedGameplayTags(Owned);
	if (!Rule.ActivateWhen.RequirementsMet(Owned)) return false;
 
	// Buffs run alongside everything: not tracked, never blocked.
	if (!Rule.bExclusive)
	{
		return ActivateByInput(Rule.InputTag);
	}
 
	if (ActiveRule != INDEX_NONE)
	{
		const FPlayerInputRule& Running = InputRules[ActiveRule];
		if (Rule.Priority <= Running.Priority) return false;
		if (!Running.bInterruptible || !Running.InterruptibleWhen.RequirementsMet(Owned)) return false;
	}
 
	// Start first. If it fails (cost, cooldown, blocked tags) the running action is left untouched.
	const FGameplayAbilitySpecHandle PrevHandle = ActiveHandle;
	FGameplayAbilitySpecHandle Started;
	if (!ActivateByInput(Rule.InputTag, &Started, /*bForwardToActive*/ false)) return false;
 
	ActiveRule = RuleIndex;
	ActiveHandle = Started;
 
	// The new action is in; cancel the one it took over from (it may already be gone via CancelAbilitiesWithTag).
	if (Rule.bCancelsRunning && PrevHandle.IsValid() && PrevHandle != Started)
	{
		AbilitySystemComponent->CancelAbilityHandle(PrevHandle);
	}
	return true;
}
 
void APlayerCharacter::RefreshActiveInput()
{
	if (ActiveRule == INDEX_NONE) return;
 
	// Polled instead of listening for the end event: the running action is only needed when a press arrives or the buffer is processed.
	const FGameplayAbilitySpec* Spec = AbilitySystemComponent ? AbilitySystemComponent->FindAbilitySpecFromHandle(ActiveHandle) : nullptr;
	if (!Spec || !Spec->IsActive() || !InputRules.IsValidIndex(ActiveRule))
	{
		ActiveRule = INDEX_NONE;
		ActiveHandle = FGameplayAbilitySpecHandle();
	}
}
 
void APlayerCharacter::EnqueueInput(int32 RuleIndex)
{
	if (!InputRules.IsValidIndex(RuleIndex) || InputRules[RuleIndex].BufferTime <= 0.f) return; // never buffered: dropped
 
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
 
	for (int32 Index = 0; Index < InputBuffer.Num(); ++Index)
	{
		if (InputBuffer[Index].RuleIndex == RuleIndex)
		{
			if (IsToggleInput(InputRules[RuleIndex].InputTag))
			{
				InputBuffer.RemoveAt(Index);
				return;
			}
			InputBuffer[Index].Time = Now; // the same press again just refreshes the window
			return;
		}
	}
 
	if (InputBuffer.Num() >= MaxBufferedInputs)
	{
		InputBuffer.RemoveAt(0);
	}
 
	FBufferedInput Pending;
	Pending.RuleIndex = RuleIndex;
	Pending.Time = Now;
	InputBuffer.Add(Pending);
	NextInputRetryTime = 0.0;
}
 
void APlayerCharacter::ProcessInputBuffer()
{
	if (!AbilitySystemComponent || !GetWorld())
	{
		InputBuffer.Reset();
		return;
	}
 
	RefreshActiveInput();
 
	// World time on purpose: a buffered press expires in real time, whatever the player's TimeScale is.
	const double Now = GetWorld()->GetTimeSeconds();
 
	InputBuffer.RemoveAll([this, Now](const FBufferedInput& Pending)
	{
		return !InputRules.IsValidIndex(Pending.RuleIndex) || (Now - Pending.Time) > InputRules[Pending.RuleIndex].BufferTime;
	});
 
	if (InputBuffer.IsEmpty() || Now < NextInputRetryTime) return;
 
	// Highest priority first, then the oldest. A blocked best candidate holds the queue until it runs or expires.
	int32 Best = 0;
	for (int32 i = 1; i < InputBuffer.Num(); ++i)
	{
		const int32 BestPriority = InputRules[InputBuffer[Best].RuleIndex].Priority;
		const int32 Priority = InputRules[InputBuffer[i].RuleIndex].Priority;
		if (Priority > BestPriority || (Priority == BestPriority && InputBuffer[i].Time < InputBuffer[Best].Time))
		{
			Best = i;
		}
	}
 
	if (TryRunRule(InputBuffer[Best].RuleIndex))
	{
		InputBuffer.RemoveAt(Best);
	}
	else
	{
		NextInputRetryTime = Now + InputRetryInterval;
	}
}
 
void APlayerCharacter::ClearInputBuffer()
{
	InputBuffer.Reset();
}

// BeginPlay / EndPlay existed only for the Rewind FP section, which was removed (not implemented yet).
// They stay as plain pass-throughs while PlayerCharacter.h still declares them. Delete both here and in the header if nothing else needs them.

