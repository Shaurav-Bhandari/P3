#include "Abilities/Equipment/AnimNotify_EquipmentCommit.h"
#include "Abilities/Equipment/EquipmentTags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemGlobals.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

void UAnimNotify_EquipmentCommit::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	const UWorld* World = MeshComp ? MeshComp->GetWorld() : nullptr;
	// Ignore editor previews and actors without an ability system.
	if (!Owner || !World || !World->IsGameWorld() || !UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner)) { return; }

	FGameplayEventData Payload;
	Payload.EventTag = TAG_Event_Equipment_Commit;
	Payload.Instigator = Owner;
	Payload.Target = Owner;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Owner, TAG_Event_Equipment_Commit, Payload);
}
