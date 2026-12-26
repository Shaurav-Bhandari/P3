#include "Locomotion/AntataLocomotionComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Abilities/Combat/CoreCombatTags.h"
#include "Abilities/Movement/MovementTags.h"
#include "Abilities/Posture/PostureTags.h"
#include "Abilities/Stamina/CoreStaminaTags.h"
#include "Globals/GlobalAttributeSet.h"
#include "Locomotion/LocomotionTags.h"

UAntataLocomotionComponent::UAntataLocomotionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	AnimSet = LocomotionTags::Anim_Set_Default;
}

void UAntataLocomotionComponent::BeginPlay()
{
	Super::BeginPlay();

	Character = Cast<ACharacter>(GetOwner());
	Movement = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Movement)
	{
		SetComponentTickEnabled(false);
		return;
	}
	ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Character);

	// Values must be set before the CMC simulates this frame.
	Movement->AddTickPrerequisiteComponent(this);

	Movement->JumpZVelocity = JumpZVelocity;
	Movement->AirControl = AirControl;
	Movement->RotationRate = FRotator(0.f, RotationRateYaw, 0.f);
	// AI must accelerate like the player so starts and stops animate.
	Movement->GetNavMovementProperties()->bUseAccelerationForPaths = true;
}

void UAntataLocomotionComponent::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(Dt, TickType, Fn);
	if (!Movement) return;
	UpdateMovement();
	UpdateAnimTags();
}

bool UAntataLocomotionComponent::HasOwnerTag(const FGameplayTag& Tag) const
{
	return ASC && ASC->HasMatchingGameplayTag(Tag);
}

bool UAntataLocomotionComponent::HasStandingRoom() const
{
	if (!Character || !Character->bIsCrouched) return true;

	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float Standing = Character->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()
		* Capsule->GetShapeScale();
	const FVector Center = Character->GetActorLocation() + FVector(0.f, 0.f, Standing - Capsule->GetScaledCapsuleHalfHeight() + 2.f);
	return !Character->GetWorld()->OverlapBlockingTestByChannel(Center, FQuat::Identity, Capsule->GetCollisionObjectType(),
		FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius() - 1.f, Standing - 1.f),
		FCollisionQueryParams(SCENE_QUERY_STAT(StandingRoom), false, Character),
		FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
}

bool UAntataLocomotionComponent::IsStrafing() const
{
	// AI strafes whenever it is focusing something (circling a target).
	const AAIController* AI = Character ? Cast<AAIController>(Character->GetController()) : nullptr;
	return bWantsStrafe || (AI && AI->GetFocusActor());
}

void UAntataLocomotionComponent::UpdateMovement()
{
	// Priority: forced walk, then sprint, then the walk toggle.
	const bool bForcedWalk = HasOwnerTag(CoreStaminaTags::State_Exhausted.GetTag()) || HasOwnerTag(TAG_State_PostureBroken);
	if (bForcedWalk) Gait = EAntataGait::Walk;
	else if (HasOwnerTag(MovementTags::State_Movement_Sprinting) && !Character->bIsCrouched) Gait = EAntataGait::Sprint;
	else if (HasOwnerTag(MovementTags::State_Movement_Walking)) Gait = EAntataGait::Walk;
	else Gait = GaitOwner.IsValid() ? GaitOverride : DefaultGait;

	const bool bStrafe = IsStrafing();
	Character->bUseControllerRotationYaw = false;
	Movement->bOrientRotationToMovement = !bStrafe;
	// Attack tracking owns AI yaw during a swing.
	const bool bAIAttacking = Cast<AAIController>(Character->GetController()) && HasOwnerTag(TAG_State_Attacking);
	Movement->bUseControllerDesiredRotation = bStrafe && !bAIAttacking;

	FVector Speeds = RunSpeeds;
	if (Character->bIsCrouched) Speeds = CrouchSpeeds;
	else if (Gait == EAntataGait::Walk) Speeds = WalkSpeeds;
	else if (Gait == EAntataGait::Sprint) Speeds = SprintSpeeds;

	const FVector Velocity = Character->GetVelocity();
	// Only strafing has a side/back speed. While turning to face movement, velocity briefly points
	// sideways or backwards and must not slow the character.
	const double Angle = bStrafe
		? FMath::Abs(Character->GetActorRotation().UnrotateVector(Velocity).Rotation().Yaw) : 0.0;
	const double Base = Angle <= 90.0
		? FMath::Lerp(Speeds.X, Speeds.Y, Angle / 90.0)
		: FMath::Lerp(Speeds.Y, Speeds.Z, (Angle - 90.0) / 90.0);

	float Scale = 1.f;
	if (ASC && ASC->HasAttributeSetForAttribute(UGlobalAttributeSet::GetMoveSpeedAttribute()))
	{
		Scale = ASC->GetNumericAttribute(UGlobalAttributeSet::GetMoveSpeedAttribute()) / UGlobalAttributeSet::DefaultMoveSpeed;
	}
	Movement->MaxWalkSpeed = Movement->MaxWalkSpeedCrouched = static_cast<float>(Base) * Scale;

	const bool bSprint = Gait == EAntataGait::Sprint;
	const float Speed2D = Velocity.Size2D();
	Movement->MaxAcceleration = bSprint
		? FMath::GetMappedRangeValueClamped(FVector2f(300.f, 700.f), FVector2f(MaxAcceleration, SprintAcceleration), Speed2D)
		: MaxAcceleration;
	Movement->GroundFriction = bSprint
		? FMath::GetMappedRangeValueClamped(FVector2f(0.f, 500.f), FVector2f(GroundFriction, SprintFriction), Speed2D)
		: GroundFriction;
	Movement->BrakingDecelerationWalking = Movement->GetCurrentAcceleration().IsNearlyZero()
		? BrakingNoInput : BrakingWithInput;
}

void UAntataLocomotionComponent::UpdateAnimTags()
{
	using namespace LocomotionTags;
	FGameplayTagContainer New;

	New.AddTag(Gait == EAntataGait::Walk ? Anim_Gait_Walk : Gait == EAntataGait::Sprint ? Anim_Gait_Sprint : Anim_Gait_Run);
	New.AddTag(Character->bIsCrouched ? Anim_Stance_Crouch : Anim_Stance_Stand);

	if (Movement->IsFalling()) New.AddTag(Anim_Movement_InAir);
	else New.AddTag(Character->GetVelocity().SizeSquared2D() > FMath::Square(3.0) ? Anim_Movement_Moving : Anim_Movement_Idle);

	New.AddTag(IsStrafing() ? Anim_Rotation_Strafe : Anim_Rotation_Orient);

	if (HasOwnerTag(TAG_State_PostureBroken)) New.AddTag(Anim_Condition_Staggered);
	else if (HasOwnerTag(CoreStaminaTags::State_Exhausted.GetTag())) New.AddTag(Anim_Condition_Exhausted);
	else New.AddTag(Anim_Condition_Normal);

	if (ActionTag.IsValid()) New.AddTag(ActionTag);
	if (AnimSet.IsValid()) New.AddTag(AnimSet);

	if (New != AnimTags)
	{
		AnimTags = New;
		OnAnimTagsChanged.Broadcast(AnimTags);
	}
}
