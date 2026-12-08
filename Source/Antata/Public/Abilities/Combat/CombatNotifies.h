// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "CombatNotifies.generated.h"

/**
 * 
 */
UCLASS(meta = (DisplayName = "Attack Hit"))
class ANTATA_API UAnimNotify_AttackHit : public UAnimNotify
{
	GENERATED_BODY()
public:
	
	// Increase damage per node in a pulse
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack") float DamageScale = 1.f;
	
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override { return TEXT("Attack Hit"); }
};

/** While open: a buffered/pressed attack input chains to the next node, and State.Attack.Cancelable lets other attack GAs take over. */
UCLASS(meta=( DisplayName = "Combo window"))
class ANTATA_API UAnimNotifyState_ComboWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override { return TEXT("Combo Window"); }

};
