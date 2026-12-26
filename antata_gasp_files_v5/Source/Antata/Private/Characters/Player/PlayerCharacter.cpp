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
	for (const FActiveAction& Action : ActiveActions)
	{
		const FPlayerInputRule& Running = InputRules[Action.RuleIndex];
		if (Running.InputTag.MatchesTagExact(InputTag) && Running.bForwardRepeatPress)
		{
			DiscardBuffered(InputTag);
			ForwardPressToActive(InputTag);
			return;
		}
	}
 
	FGameplayTagContainer Owned;
	AbilitySystemComponent->GetOwnedGameplayTags(Owned);
	const int32 RuleIndex = FindInputRule(InputTag, Owned);
	if (RuleIndex == INDEX_NONE) return; // a rule exists but none applies right now
 
	if (TryRunRule(RuleIndex))
	{
		DiscardBuffered(InputTag); // an older copy would replay, flipping a toggle back
	}
	else
	{
		EnqueueInput(RuleIndex);
	}
}

void APlayerCharacter::AbilityTagReleased(FGameplayTag InputTag)
{
	if (!AbilitySystemComponent || !InputTag.IsValid()) return;
 
	// Ability code runs inside this loop and may grant or remove abilities.
	FScopedAbilityListLock ListLock(*AbilitySystemComponent);
	bool bHoldInput = false;
	for (FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UAntataGameplayAbilityBase* Ability = Cast<UAntataGameplayAbilityBase>(Spec.Ability);
		if (!Ability || !Ability->InputTag.MatchesTagExact(InputTag)) continue;
		bHoldInput |= Ability->IsHoldInput();

		AbilitySystemComponent->AbilitySpecInputReleased(Spec);
	}

	// Presses still waiting: a released hold is void, a released tap (attack, dodge) stays buffered.
	if (bHoldInput)
	{
		DiscardBuffered(InputTag);
		return;
	}
	for (FBufferedInput& Pending : InputBuffer)
	{
		if (IsBufferedFor(Pending, InputTag)) Pending.bReleased = true;
	}
}

bool APlayerCharacter::IsStrafing() const
{
	return Locomotion && Locomotion->IsStrafing();
}

void APlayerCharacter::Strafe()
{
	if (Locomotion) Locomotion->SetStrafing(!IsStrafing());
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
bool APlayerCharacter::ActivateByInput(const FGameplayTag& InputTag, FGameplayAbilitySpecHandle* OutStarted, bool bForwardToActive, bool bFirstOnly)
{
	// Ability code runs inside this loop and may grant or remove abilities.
	FScopedAbilityListLock ListLock(*AbilitySystemComponent);
	bool bHandled = false; // activated, or delivered to the running ability

	// TryActivateAbility also returns true when the ability cancels itself inside ActivateAbility.
	FGameplayAbilitySpecHandle Trying;
	bool bFailedInside = false;
	const FDelegateHandle Watch = AbilitySystemComponent->OnAbilityEnded.AddLambda(
		[&Trying, &bFailedInside](const FAbilityEndedData& Data)
		{
			if (Data.AbilitySpecHandle == Trying && Data.bWasCancelled) bFailedInside = true;
		});

	for (FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UAntataGameplayAbilityBase* Ability = Cast<UAntataGameplayAbilityBase>(Spec.Ability);
		if (!Ability || !Ability->InputTag.MatchesTagExact(InputTag)) continue;
 
		if (Spec.IsActive())
		{
			if (bForwardToActive)
			{
				AbilitySystemComponent->AbilitySpecInputPressed(Spec);
				bHandled = true; // otherwise it is buffered and a toggle (walk, crouch) flips on every retry
			}
			continue;
		}
 
		Spec.InputPressed = true;
		Trying = Spec.Handle;
		bFailedInside = false;
		if (AbilitySystemComponent->TryActivateAbility(Spec.Handle) && !bFailedInside)
		{
			bHandled = true;
			if (OutStarted && !OutStarted->IsValid()) { *OutStarted = Spec.Handle; }
			if (bFirstOnly) break; // exclusive: only the tracked ability may start
		}
	}
	AbilitySystemComponent->OnAbilityEnded.Remove(Watch);
	return bHandled;
}
 
bool APlayerCharacter::IsBufferedFor(const FBufferedInput& Pending, const FGameplayTag& InputTag) const
{
	return InputRules.IsValidIndex(Pending.RuleIndex) && InputRules[Pending.RuleIndex].InputTag.MatchesTagExact(InputTag);
}

void APlayerCharacter::DiscardBuffered(const FGameplayTag& InputTag)
{
	InputBuffer.RemoveAll([this, &InputTag](const FBufferedInput& Pending) { return IsBufferedFor(Pending, InputTag); });
}

bool APlayerCharacter::IsToggleInput(const FGameplayTag& InputTag) const
{
	for (const FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UAntataGameplayAbilityBase* Ability = Cast<UAntataGameplayAbilityBase>(Spec.Ability);
		if (Ability && Ability->InputTag.MatchesTagExact(InputTag) && Ability->IsToggleInput()) return true;
	}
	return false;
}

void APlayerCharacter::ForwardPressToActive(const FGameplayTag& InputTag)
{
	// Ability code runs inside this loop and may grant or remove abilities.
	FScopedAbilityListLock ListLock(*AbilitySystemComponent);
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
 
	RefreshActiveInput();
	// The newcomer must outrank, and be allowed to take over from, every running exclusive action.
	for (const FActiveAction& Action : ActiveActions)
	{
		const FPlayerInputRule& Running = InputRules[Action.RuleIndex];
		if (Rule.Priority <= Running.Priority) return false;
		if (!Running.bInterruptible || !Running.InterruptibleWhen.RequirementsMet(Owned)) return false;

		// One that cannot be cancelled keeps the slot until it ends, whatever the priority.
		const FGameplayAbilitySpec* Spec = AbilitySystemComponent->FindAbilitySpecFromHandle(Action.Handle);
		const UGameplayAbility* Instance = Spec ? Spec->GetPrimaryInstance() : nullptr;
		if (Instance && !Instance->CanBeCanceled()) return false;
	}

	// Start first. If it fails (cost, cooldown, blocked tags) the running action is left untouched.
	FGameplayAbilitySpecHandle Started;
	if (!ActivateByInput(Rule.InputTag, &Started, /*bForwardToActive*/ false, /*bFirstOnly*/ true)) return false;

	// The new action is in; cancel the ones it took over from.
	if (Rule.bCancelsRunning)
	{
		const TArray<FActiveAction> Previous = ActiveActions; // copy: cancelling runs ability code
		for (const FActiveAction& Action : Previous)
		{
			if (Action.Handle != Started) AbilitySystemComponent->CancelAbilityHandle(Action.Handle);
		}
	}

	// Whatever is still running (bCancelsRunning off) stays tracked underneath.
	ActiveActions.Add({ RuleIndex, Started });
	RefreshActiveInput(); // drops finished ones, including an instant new ability
	return true;
}
 
void APlayerCharacter::RefreshActiveInput()
{
	// Polled instead of listening for the end event: only needed when a press arrives or the buffer is processed.
	ActiveActions.RemoveAll([this](const FActiveAction& Action)
	{
		const FGameplayAbilitySpec* Spec = AbilitySystemComponent ? AbilitySystemComponent->FindAbilitySpecFromHandle(Action.Handle) : nullptr;
		return !Spec || !Spec->IsActive() || !InputRules.IsValidIndex(Action.RuleIndex);
	});
}
 
void APlayerCharacter::EnqueueInput(int32 RuleIndex)
{
	if (!InputRules.IsValidIndex(RuleIndex) || InputRules[RuleIndex].BufferTime <= 0.f) return; // never buffered: dropped
 
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
 
	for (FBufferedInput& Existing : InputBuffer)
	{
		if (Existing.RuleIndex == RuleIndex)
		{
			if (IsToggleInput(InputRules[RuleIndex].InputTag))
			{
				InputBuffer.RemoveAll([RuleIndex](const FBufferedInput& Pending) { return Pending.RuleIndex == RuleIndex; });
				return; // on then off before either could happen
			}
			Existing.Time = Now; // the same press again just refreshes the window
			Existing.bReleased = false;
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
 
	const FBufferedInput Candidate = InputBuffer[Best]; // copy: activation may edit the buffer
	if (TryRunRule(Candidate.RuleIndex))
	{
		InputBuffer.RemoveAll([&Candidate](const FBufferedInput& Pending) { return Pending.RuleIndex == Candidate.RuleIndex; });
		// The key is already up: tell the ability, so nothing waits for a release that happened earlier.
		if (Candidate.bReleased && InputRules.IsValidIndex(Candidate.RuleIndex))
		{
			AbilityTagReleased(InputRules[Candidate.RuleIndex].InputTag);
		}
	}
	else
	{
		NextInputRetryTime = Now + InputRetryInterval;
	}
}
 
void APlayerCharacter::UnPossessed()
{
	// The input component goes with the controller, so no release will ever arrive.
	ClearInputBuffer();
	if (AbilitySystemComponent)
	{
		TArray<FGameplayTag> Held;
		for (const FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
		{
			const UAntataGameplayAbilityBase* Ability = Cast<UAntataGameplayAbilityBase>(Spec.Ability);
			if (Ability && Spec.InputPressed) Held.AddUnique(Ability->InputTag);
		}
		for (const FGameplayTag& Tag : Held) AbilityTagReleased(Tag);

		// Movement toggles belong to whoever set them.
		FGameplayTagContainer Toggles;
		Toggles.AddTag(MovementTags::Ability_Movement_Sprint);
		Toggles.AddTag(MovementTags::Ability_Movement_Walk);
		AbilitySystemComponent->CancelAbilities(&Toggles);
	}
	if (Locomotion) Locomotion->SetStrafing(false);
	Super::UnPossessed();
}

void APlayerCharacter::ClearInputBuffer()
{
	InputBuffer.Reset();
}

// BeginPlay / EndPlay existed only for the Rewind FP section, which was removed (not implemented yet).
// They stay as plain pass-throughs while PlayerCharacter.h still declares them. Delete both here and in the header if nothing else needs them.

