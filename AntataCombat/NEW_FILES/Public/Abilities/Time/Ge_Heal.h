// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "Ge_Heal.generated.h"

/**
 * MODULE: heal effect
 *
 * Instant. Health += SetByCaller(Data.Time.Heal). The caller decides the amount; the effect adds no rules of its own.
 * Redaction uses it for its capped heal. Health is clamped to MaxHealth by the attribute set.
 */
UCLASS()
class ANTATA_API UGe_Heal : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGe_Heal();
};
