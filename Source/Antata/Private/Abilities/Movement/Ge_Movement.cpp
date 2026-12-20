#include "Abilities/Movement/Ge_Movement.h"

#include "Abilities/Movement/MovementTags.h"
#include "Globals/GlobalAttributeSet.h"

UGe_MoveSpeedMultiplier::UGe_MoveSpeedMultiplier()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataTag = MovementTags::Data_MoveSpeedMultiplier;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UGlobalAttributeSet::GetMoveSpeedAttribute();
	Modifier.ModifierOp = EGameplayModOp::MultiplyCompound;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	Modifiers.Add(Modifier);
}
