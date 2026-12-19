// Fill out your copyright notice in the Description page of Project Settings.


#include "Abilities/Time/EchoCharacter.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Abilities/Combat/CombatMeter/CoreCombatStateTags.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Combat/CombatMeter/Ge_CombatEffects.h"
#include "Abilities/Combat/CombatMeter/NS_CombatTargeting.h"
#include "Abilities/Time/CoreVerbCueTags.h"
#include "Abilities/Time/NS_VerbCues.h"
#include "Globals/GlobalAttributeSet.h"

AEchoCharacter::AEchoCharacter()
{
	// Steering and the strike routine run in Tick. The echo lives a few seconds, so this is cheap.
	PrimaryActorTick.bCanEverTick = true;

	// The echo uses the same damage effect as the player's attacks.
	DamageEffectClass = UGe_Damage::StaticClass();

	// Nothing possesses the echo: it moves itself, and it turns towards where it moves.
	bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bRunPhysicsWithNoController = true;
		Movement->bOrientRotationToMovement = true;
	}

	// Pass through pawns so it neither blocks the player nor gets stuck in a crowd. Sweeps still hit it, so enemies can hurt it.
	if (UCapsuleComponent* Capsule = GetCapsuleComponent())
	{
		Capsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Setup and lifecycle
// ---------------------------------------------------------------------------------------------------------------

void AEchoCharacter::InitEcho(AActor* InPlayer, const TArray<FRecordedStrike>& InStrikes)
{
	OwnerPlayer = InPlayer;
	Strikes = InStrikes;
}

void AEchoCharacter::BeginPlay()
{
	Super::BeginPlay();

	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC) return;

	// Nothing possesses the echo, so the ability actor info is set here (it is what lets time effects reach this actor).
	if (!ASC->GetAvatarActor())
	{
		ASC->InitAbilityActorInfo(this, this);
	}
	InitializeAbilities();

	// Marks it as the player's echo: never an enemy, never a target.
	ASC->AddLooseGameplayTag(CoreCombatStateTags::State_Echo.GetTag());

	// Presentation: a persistent cue on the echo for as long as it exists (removed when it is dismissed or ends).
	VerbCues::Add(ASC, CoreVerbCueTags::Echo.GetTag(), this);
	bCueApplied = true;

	// Its own, small health pool and its time resistance.
	ASC->SetNumericAttributeBase(UGlobalAttributeSet::GetMaxHealthAttribute(), EchoHealth);
	ASC->SetNumericAttributeBase(UGlobalAttributeSet::GetHealthAttribute(), EchoHealth);
	ASC->SetNumericAttributeBase(UGlobalAttributeSet::GetTimeSenseAttribute(), EchoTimeSense);

	HealthHandle = ASC->GetGameplayAttributeValueChangeDelegate(UGlobalAttributeSet::GetHealthAttribute())
		.AddUObject(this, &AEchoCharacter::OnHealthChanged);

	bActive = !Strikes.IsEmpty() && OwnerPlayer.IsValid();
}

void AEchoCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bActive = false;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		if (HealthHandle.IsValid())
		{
			ASC->GetGameplayAttributeValueChangeDelegate(UGlobalAttributeSet::GetHealthAttribute()).Remove(HealthHandle);
		}
	}
	HealthHandle.Reset();
	OnEchoDestroyed.Clear();
	if (bCueApplied)
	{
		VerbCues::Remove(GetAbilitySystemComponent(), CoreVerbCueTags::Echo.GetTag());
		bCueApplied = false;
	}

	Super::EndPlay(EndPlayReason);
}

void AEchoCharacter::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	if (!bActive || Data.NewValue > 0.f) return;

	// Destroyed before its time ran out. Tell the owner once; the owner decides what that means.
	bActive = false;
	OnEchoDestroyed.Broadcast(this);
	Dismiss();
}

void AEchoCharacter::Dismiss()
{
	bActive = false;
	bHitPending = false;
	if (bCueApplied)
	{
		VerbCues::Remove(GetAbilitySystemComponent(), CoreVerbCueTags::Echo.GetTag());
		bCueApplied = false;
	}
	SetActorTickEnabled(false);
	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);
	SetLifeSpan(0.05f);
}

// ---------------------------------------------------------------------------------------------------------------
// The routine: find a target, close in, strike
// ---------------------------------------------------------------------------------------------------------------

void AEchoCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AActor* Player = OwnerPlayer.Get();
	if (!bActive || !Player || !GetWorld()) return;

	// Who to fight.
	RetargetTimeLeft -= DeltaSeconds;
	if (RetargetTimeLeft <= 0.f || !IsValidFoe(Target.Get()))
	{
		Target = FindTarget();
		RetargetTimeLeft = RetargetInterval;
	}

	// Where to be: close to the target, or beside the player when there is none.
	const AActor* Foe = Target.Get();
	const AActor* Goal = Foe ? Foe : Player;
	const float WantedDistance = Foe ? StrikeRange * 0.8f : FollowDistance;
	const float Distance = FVector::Dist2D(GetActorLocation(), Goal->GetActorLocation());

	FVector ToGoal = Goal->GetActorLocation() - GetActorLocation();
	ToGoal.Z = 0.f;
	if (Distance > WantedDistance)
	{
		AddMovementInput(ToGoal.GetSafeNormal(), 1.f);
	}
	else if (Foe && !ToGoal.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.f, ToGoal.Rotation().Yaw, 0.f));
	}

	// A strike that started a moment ago lands now.
	if (bHitPending)
	{
		HitTimeLeft -= DeltaSeconds;
		if (HitTimeLeft <= 0.f)
		{
			bHitPending = false;
			ResolveHit();
		}
	}

	// The next strike, once the interval has passed and the target is within reach.
	StrikeTimeLeft -= DeltaSeconds;
	if (StrikeTimeLeft <= 0.f && Foe && Distance <= StrikeRange)
	{
		StartStrike();
		StrikeTimeLeft = StrikeInterval;
	}
}

bool AEchoCharacter::IsValidFoe(const AActor* Actor) const
{
	return Actor && Actor != OwnerPlayer.Get() && CombatTargeting::IsValidEnemyTarget(this, Actor);
}

AActor* AEchoCharacter::FindTarget() const
{
	const UWorld* World = GetWorld();
	if (!World) return nullptr;

	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EchoFindTarget), false, this);
	World->OverlapMultiByChannel(Overlaps, GetActorLocation(), FQuat::Identity, TraceChannel, FCollisionShape::MakeSphere(AcquireRange), Params);

	AActor* Best = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		if (!IsValidFoe(Candidate)) continue;

		const float Distance = FVector::DistSquared2D(GetActorLocation(), Candidate->GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Candidate;
		}
	}
	return Best;
}

// ---------------------------------------------------------------------------------------------------------------
// A strike: play the recorded node's montage, then hit after a short delay
// ---------------------------------------------------------------------------------------------------------------

void AEchoCharacter::StartStrike()
{
	if (Strikes.IsEmpty()) return;

	// The player's recent strikes, in order, over and over.
	const FRecordedStrike& Strike = Strikes[NextStrike % Strikes.Num()];
	++NextStrike;

	const UAttackSetData* AttackSet = Strike.AttackSet.Get();
	if (!AttackSet || !AttackSet->Nodes.IsValidIndex(Strike.NodeIndex)) return;
	const FAttackNode& Node = AttackSet->Nodes[Strike.NodeIndex];

	// Same animation the player used (the echo's mesh must share the player's skeleton).
	if (Node.AnimMontage)
	{
		if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
		{
			Anim->Montage_Play(Node.AnimMontage, Node.PlayRate);
			if (!Node.StartSection.IsNone())
			{
				Anim->Montage_JumpToSection(Node.StartSection, Node.AnimMontage);
			}
		}
	}

	// The hit uses that node's own reach and shape, but the echo's fixed damage.
	PendingTrace = Node.Trace;
	HitTimeLeft = HitDelay;
	bHitPending = true;
}

void AEchoCharacter::ResolveHit()
{
	UWorld* World = GetWorld();
	UAbilitySystemComponent* SourceASC = GetAbilitySystemComponent();
	if (!World || !SourceASC || !DamageEffectClass) return;

	const FVector Origin = GetActorLocation() + GetActorRotation().RotateVector(PendingTrace.Offset);
	const FVector End = Origin + GetActorForwardVector() * PendingTrace.Distance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(EchoStrike), false, this);
	if (AActor* Player = OwnerPlayer.Get())
	{
		Params.AddIgnoredActor(Player);
	}

	TArray<FHitResult> Hits;
	World->SweepMultiByChannel(Hits, Origin, End, FQuat::Identity, TraceChannel, FCollisionShape::MakeSphere(PendingTrace.Radius), Params);

	TSet<const AActor*> Seen;  // one hit per actor per strike
	for (const FHitResult& Hit : Hits)
	{
		const AActor* Victim = Hit.GetActor();
		if (!Victim || Seen.Contains(Victim) || !IsValidFoe(Victim)) continue;
		Seen.Add(Victim);

		UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Victim);
		if (!TargetASC) continue;

		const FGameplayEffectSpecHandle SpecHandle = SourceASC->MakeOutgoingSpec(DamageEffectClass, 1.f, SourceASC->MakeEffectContext());
		if (!SpecHandle.IsValid()) continue;

		SpecHandle.Data->SetSetByCallerMagnitude(TAG_Data_Damage.GetTag(), DamagePerStrike);
		SpecHandle.Data->GetContext().AddHitResult(Hit);
		SourceASC->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
	}
}
