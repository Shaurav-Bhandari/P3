// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/Ga_Marginalia.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Abilities/Time/CoreVerbTags.h"
#include "Abilities/Time/CoreVerbCueTags.h"
#include "Abilities/Time/NS_VerbCues.h"
#include "Abilities/Time/EchoCharacter.h"
#include "Abilities/Time/StrikeLogComponent.h"
// NOTE: use the folder you gave the Phase 1 resource files (they were delivered as Abilities/Temporal/).
#include "Abilities/Temporal/NS_TemporalResources.h"

namespace
{
	/** The echo's own lifespan is a backstop a little longer than the ability, so it can never outlive an ability that failed to end. */
	constexpr float EchoBackstopSeconds = 1.f;
}

UGa_Marginalia::UGa_Marginalia()
{
	// Single player game only, same as Ga_Stamina and the time abilities.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalOnly;

	// Held for as long as the ability (and so the echo) exists.
	ActivationOwnedTags.AddTag(CoreVerbTags::State_Marginalia.GetTag());
}

// ---------------------------------------------------------------------------------------------------------------
// Can it start? (Cost and cooldown are checked by the parent through the effects on the asset.)
// ---------------------------------------------------------------------------------------------------------------

bool UGa_Marginalia::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	const UStrikeLogComponent* StrikeLog = Avatar ? Avatar->FindComponentByClass<UStrikeLogComponent>() : nullptr;

	// There has to be something to repeat, and something to spawn.
	return EchoClass && StrikeLog && StrikeLog->HasRecentStrike(RecentStrikeWindow);
}

// ---------------------------------------------------------------------------------------------------------------
// Activation, with the optional low-Coherence wait
// ---------------------------------------------------------------------------------------------------------------

void UGa_Marginalia::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const float Delay = TemporalResources::GetCastDelay(ASC, MaxLowCoherenceDelay);
	if (Delay <= UE_KINDA_SMALL_NUMBER)
	{
		StartEcho();
		return;
	}

	// Low Coherence: wait first. Nothing is spent and no echo exists until the wait is over.
	ASC->AddLooseGameplayTag(CoreVerbTags::State_Casting.GetTag());
	bCastTagApplied = true;
	VerbCues::Add(ASC, CoreVerbCueTags::Casting.GetTag(), GetAvatarActorFromActorInfo());

	CastDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, Delay);
	if (!CastDelayTask)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	CastDelayTask->OnFinish.AddDynamic(this, &UGa_Marginalia::OnCastDelayFinished);
	CastDelayTask->ReadyForActivation();
}

void UGa_Marginalia::OnCastDelayFinished()
{
	RemoveCastTag();
	StartEcho();
}

// ---------------------------------------------------------------------------------------------------------------
// The echo
// ---------------------------------------------------------------------------------------------------------------

void UGa_Marginalia::StartEcho()
{
	UWorld* World = GetWorld();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	const UStrikeLogComponent* StrikeLog = Avatar ? Avatar->FindComponentByClass<UStrikeLogComponent>() : nullptr;

	auto Fail = [this]()
	{
		// Tell the player it did not happen (presentation only).
		VerbCues::Execute(GetAbilitySystemComponentFromActorInfo(), CoreVerbCueTags::Denied.GetTag(), GetAvatarActorFromActorInfo());
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
	};

	if (!World || !Avatar || !StrikeLog || !EchoClass) { Fail(); return; }

	// What the echo repeats: the caster's latest strikes, oldest first. Rechecked here because time may have passed.
	TArray<FRecordedStrike> Strikes;
	StrikeLog->GetRecentStrikes(RecentStrikeWindow, ReplayCount, Strikes);
	if (Strikes.IsEmpty()) { Fail(); return; }

	// Beside the caster, facing the same way.
	const FTransform SpawnTransform(Avatar->GetActorRotation(), Avatar->GetActorLocation() + Avatar->GetActorRightVector() * SpawnSideOffset);

	AEchoCharacter* NewEcho = World->SpawnActorDeferred<AEchoCharacter>(
		EchoClass, SpawnTransform, Avatar, Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!NewEcho) { Fail(); return; }

	NewEcho->InitEcho(Avatar, Strikes);
	NewEcho->FinishSpawning(SpawnTransform);
	NewEcho->SetLifeSpan(Duration + EchoBackstopSeconds);
	Echo = NewEcho;

	// Commit only now that the echo exists, so a failed spawn can never cost anything.
	// If the commit fails here, EndAbility removes the echo again.
	if (!CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo)) { Fail(); return; }

	// If the echo is destroyed first, the ability learns about it here.
	EchoDestroyedHandle = NewEcho->OnEchoDestroyed.AddUObject(this, &UGa_Marginalia::HandleEchoDestroyed);

	// The echo's time is up after Duration, on the world clock.
	DurationTask = UAbilityTask_WaitDelay::WaitDelay(this, Duration);
	if (!DurationTask) { Fail(); return; }
	DurationTask->OnFinish.AddDynamic(this, &UGa_Marginalia::OnDurationElapsed);
	DurationTask->ReadyForActivation();

	// Presentation, then the event. The event's Target is the echo, so enemy AI can find it.
	VerbCues::Execute(GetAbilitySystemComponentFromActorInfo(), CoreVerbCueTags::Marginalia_Spawn.GetTag(), NewEcho->GetActorLocation(), 0.f, Avatar);
	SendVerbEvent(CoreVerbTags::Event_AbilityActivated.GetTag(), 1.f, NewEcho);
}

void UGa_Marginalia::OnDurationElapsed()
{
	if (bResolved) return;
	bResolved = true;

	// Alive at the end of its time = success: the Margin comes back, once.
	if (IsValid(Echo.Get()))
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			TemporalResources::RefundMargin(ASC, MarginRefund);
			VerbCues::Execute(ASC, CoreVerbCueTags::Marginalia_Expire.GetTag(), Echo->GetActorLocation(), MarginRefund, GetAvatarActorFromActorInfo());
		}
		SendVerbEvent(CoreVerbTags::Event_EchoExpired.GetTag(), MarginRefund);
	}
	else
	{
		// Gone without the ability being told (removed by something else): treated as destroyed, nothing refunded.
		SendVerbEvent(CoreVerbTags::Event_EchoDestroyed.GetTag(), 0.f);
	}

	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_Marginalia::HandleEchoDestroyed(AEchoCharacter* DestroyedEcho)
{
	if (bResolved) return;
	bResolved = true;

	// Destroyed before its time ran out: no refund.
	if (DestroyedEcho)
	{
		VerbCues::Execute(GetAbilitySystemComponentFromActorInfo(), CoreVerbCueTags::Marginalia_Destroyed.GetTag(), DestroyedEcho->GetActorLocation(), 0.f, GetAvatarActorFromActorInfo());
	}
	SendVerbEvent(CoreVerbTags::Event_EchoDestroyed.GetTag(), 0.f, DestroyedEcho);
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UGa_Marginalia::SendVerbEvent(const FGameplayTag& EventTag, float Magnitude, const AActor* Target) const
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (!ASC) return;

	FGameplayEventData Data;
	Data.EventTag = EventTag;
	Data.Instigator = GetAvatarActorFromActorInfo();
	Data.Target = Target;
	Data.InstigatorTags.AddTag(CoreVerbTags::Ability_Marginalia.GetTag());
	Data.EventMagnitude = Magnitude;
	ASC->HandleGameplayEvent(EventTag, &Data);
}

// ---------------------------------------------------------------------------------------------------------------
// Cleanup
// ---------------------------------------------------------------------------------------------------------------

void UGa_Marginalia::RemoveCastTag()
{
	if (!bCastTagApplied) return;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(CoreVerbTags::State_Casting.GetTag());
		VerbCues::Remove(ASC, CoreVerbCueTags::Casting.GetTag());
	}
	bCastTagApplied = false;
}

void UGa_Marginalia::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// However the ability ends (expired, destroyed, failed, cancelled, death) the echo and the tag never outlive it.
	// An ability that ends before it was resolved (cancelled) refunds nothing.
	RemoveCastTag();
	CastDelayTask = nullptr;
	DurationTask = nullptr;

	if (AEchoCharacter* LiveEcho = Echo.Get())
	{
		if (EchoDestroyedHandle.IsValid())
		{
			LiveEcho->OnEchoDestroyed.Remove(EchoDestroyedHandle);
		}
		LiveEcho->Dismiss();
	}
	EchoDestroyedHandle.Reset();
	Echo.Reset();
	bResolved = false;  // ready for the next cast of this (per-actor) ability instance

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
