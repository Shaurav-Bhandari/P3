#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_EquipmentCommit.generated.h"

/**
 * Put this notify in every equipment transition montage at the frame where the item changes hands (the hand reaches the grip,
 * the weapon is on the back...). It sends Event.Equipment.Commit to the character; the switching ability then commits the
 * equipment state. Until this fires nothing changes visually. If you already have a "send gameplay event" notify you can use it
 * with that tag instead.
 */
UCLASS(meta = (DisplayName = "Equipment Commit"))
class ANTATA_API UAnimNotify_EquipmentCommit : public UAnimNotify
{
	GENERATED_BODY()
public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
};
