// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectTypes.h"
#include "Engine/DataAsset.h"
#include "Abilities/Combat/AttackClassification.h"
#include "AttackSetData.generated.h"

/**
 * 
 */

class UAnimMontage;
class UGameplayEffect;

USTRUCT(BlueprintType)
struct ANTATA_API FAttackTrace
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Distance = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Radius = 50.f;
	
	//local offset from avatar location
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FVector Offset = FVector::ZeroVector;
};

//test link in order against the owner's tags. first match win policy
USTRUCT(BlueprintType)
struct ANTATA_API FComboLinks
{
	GENERATED_BODY()
	
	//Empty == always match
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FGameplayTagRequirements Requirements;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 NextNode = INDEX_NONE;
};

// The Node
USTRUCT(BlueprintType)
struct ANTATA_API FAttackNode
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Label;
	
	//Animation
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UAnimMontage> AnimMontage;
	
	//Jumps to this section instead of replaying the same one if the previoous node used this one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName StartSection;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float PlayRate = 1.f;
	
	// Numbers:
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Damage = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float StaminaCost = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float PostureDamage = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) EAttackClass AttackClass = EAttackClass::Normal;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FAttackTrace Trace;
	
	//Effects
	//Override GA DamageEffect Class
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TSubclassOf<UGameplayEffect> DamageEffectOverride;
	/** Extra GEs applied to each target hit (stun, bleed, knockback...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<TSubclassOf<UGameplayEffect>> OnHitEffects;

	// Context
	// Loose tags on the owner while  this node is active
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FGameplayTagContainer GrantedTags;
	// Used when this node is picked as an entry
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FGameplayTagRequirements EntryRequirements;
	
	// Graph
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FComboLinks> Links;

};



UCLASS(BlueprintType)
class ANTATA_API UAttackSetData : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attacks") TArray<FAttackNode> Nodes;
	
	//entry Nodes:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attacks") TArray<int32> EntryNodes;
	
	int32 FindEntry(const FGameplayTagContainer& OwnerTags) const;
	int32 FindNext(int32 FromNode, const FGameplayTagContainer& OwnerTags) const;
 
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

};
