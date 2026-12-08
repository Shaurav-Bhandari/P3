#include "NS_TemporalResoources.h"

#include "TemporalResources.h"
#include "Globals/CoreResourceTags.h"
#include "Globals/GlobalAttributeSet.h"


namespace
{
	/** Applies an Instant effect to the ASC itself with one positive SetByCaller amount. */
	bool ApplyAmount(UAbilitySystemComponent* ASC, TSubclassOf<UGameplayEffect> EffectClass, const FGameplayTag& DataTag, float Amount)
	{
		// !(Amount > 0) also rejects NaN.
		if (!ASC || !EffectClass || !(Amount > 0.f)) return false;
 
		const FGameplayEffectSpecHandle SpecHandle = ASC->MakeOutgoingSpec(EffectClass, 1.f, ASC->MakeEffectContext());
		if (!SpecHandle.IsValid()) return false;
 
		SpecHandle.Data->SetSetByCallerMagnitude(DataTag, Amount);
		return ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get()).WasSuccessfullyApplied();
	}
}
 
namespace TemporalResources
{
	bool RefundMargin(UAbilitySystemComponent* ASC, float Amount)
	{
		return ApplyAmount(ASC, UGe_MarginRefund::StaticClass(), CoreResourceTags::Data_Margin.GetTag(), Amount);
	}
 
	void ResetCoherence(UAbilitySystemComponent* ASC)
	{
		if (!ASC) return;
 
		const float Max = ASC->GetNumericAttribute(UGlobalAttributeSet::GetMaxCoherenceAttribute());
		ASC->SetNumericAttributeBase(UGlobalAttributeSet::GetCoherenceAttribute(), Max);
	}
 
	bool IsCoherenceLow(const UAbilitySystemComponent* ASC)
	{
		return ASC && ASC->GetNumericAttribute(UGlobalAttributeSet::GetCoherenceAttribute()) < LowCoherenceThreshold;
	}
 
	bool IsCoherenceExhausted(const UAbilitySystemComponent* ASC)
	{
		return ASC && ASC->GetNumericAttribute(UGlobalAttributeSet::GetCoherenceAttribute()) <= UE_KINDA_SMALL_NUMBER;
	}
}
 
