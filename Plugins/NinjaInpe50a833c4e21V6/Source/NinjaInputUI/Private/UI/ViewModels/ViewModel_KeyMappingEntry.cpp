// Ninja Bear Studio Inc., all rights reserved.
#include "UI/ViewModels/ViewModel_KeyMappingEntry.h"

#include "CommonInputBaseTypes.h"
#include "CommonInputTypeEnum.h"
#include "NinjaInputFunctionLibrary.h"
#include "Components/NinjaInputManagerComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Input/Settings/NinjaInputPlayerMappableKeySettings.h"
#include "Input/Settings/NinjaInputUserSettings.h"
#include "Runtime/Launch/Resources/Version.h"

void UViewModel_KeyMappingEntry::ShutdownViewModel_Implementation()
{
	PlayerController = nullptr;
}

void UViewModel_KeyMappingEntry::SetPlayerController(APlayerController* OwningPlayer)
{
	PlayerController = OwningPlayer;
}

void UViewModel_KeyMappingEntry::SetMapping(const FPlayerKeyMapping& Mapping, const UNinjaInputPlayerMappableKeySettings* Settings)
{
	if (Mapping.IsValid())
	{
		MappingSlot = Mapping.GetSlot();
		SetMappingName(Mapping.GetMappingName());
		SetDisplayName(Mapping.GetDisplayName());
		SetDisplayCategory(Mapping.GetDisplayCategory());
		SetCurrentKey(Mapping.GetCurrentKey());
		SetDefaultKey(Mapping.GetDefaultKey());
		SetIsCustomized(Mapping.IsCustomized());

		if (IsValid(Settings))
		{
			const FText& NewTooltip = Settings->GetTooltipText(); 
			SetTooltip(NewTooltip);
		}

		UpdateIconBrushFromCurrentKey();
	}
}

void UViewModel_KeyMappingEntry::UpdateIconBrushFromCurrentKey()
{
	if (CurrentKey.IsValid())
	{
		ECommonInputType Dummy;
		FName OutDefaultGamepadName;
		FCommonInputBase::GetCurrentPlatformDefaults(Dummy, OutDefaultGamepadName);

		ECommonInputType KeyInputType = ECommonInputType::MouseAndKeyboard;
		if (CurrentKey.IsGamepadKey())
		{
			KeyInputType = ECommonInputType::Gamepad;
		}
		else if (CurrentKey.IsTouch())
		{
			KeyInputType = ECommonInputType::Touch;
		}

		FSlateBrush InputBrush;
		if (UCommonInputPlatformSettings::Get()->TryGetInputBrush(InputBrush, TArray<FKey> { CurrentKey }, KeyInputType, OutDefaultGamepadName))
		{
			return SetIconBrush(InputBrush);
		}
	}
}

void UViewModel_KeyMappingEntry::SetMappingName(const FName& NewValue)
{
	UE_MVVM_SET_PROPERTY_VALUE(MappingName, NewValue);
}

void UViewModel_KeyMappingEntry::SetDisplayName(const FText& NewValue)
{
	UE_MVVM_SET_PROPERTY_VALUE(DisplayName, NewValue);	
}

void UViewModel_KeyMappingEntry::SetDisplayCategory(const FText& NewValue)
{
	UE_MVVM_SET_PROPERTY_VALUE(DisplayCategory, NewValue);	
}

void UViewModel_KeyMappingEntry::SetTooltip(const FText& NewValue)
{
	UE_MVVM_SET_PROPERTY_VALUE(Tooltip, NewValue);
}

void UViewModel_KeyMappingEntry::SetCurrentKey(const FKey& NewValue)
{
	UE_MVVM_SET_PROPERTY_VALUE(CurrentKey, NewValue);
}

void UViewModel_KeyMappingEntry::SetDefaultKey(const FKey& NewValue)
{
	UE_MVVM_SET_PROPERTY_VALUE(DefaultKey, NewValue);	
}

void UViewModel_KeyMappingEntry::SetIconBrush(const FSlateBrush& NewValue)
{
	UE_MVVM_SET_PROPERTY_VALUE(IconBrush, NewValue);
}

void UViewModel_KeyMappingEntry::SetIsCustomized(const bool bNewValue)
{
	UE_MVVM_SET_PROPERTY_VALUE(bIsCustomized, bNewValue);
}

void UViewModel_KeyMappingEntry::RebindKey(const FMapPlayerKeyArgs& NewKeyArgs)
{
	UNinjaInputManagerComponent* InputManager = UNinjaInputFunctionLibrary::GetInputManagerComponent(PlayerController);
	if (IsValid(InputManager))
	{
		FGameplayTagContainer FailureReason;
		if (InputManager->RemapKey(NewKeyArgs, FailureReason))
		{
			RefreshMapping(NewKeyArgs);
		}
	}
}

void UViewModel_KeyMappingEntry::RebindKeyToFirstSlot(const FKey& Key)
{
	FMapPlayerKeyArgs Args;
	Args.MappingName = MappingName;
	Args.NewKey = Key;
	Args.Slot = EPlayerMappableKeySlot::First;
	RebindKey(Args);
}

void UViewModel_KeyMappingEntry::ResetKeyBinding()
{
	FMapPlayerKeyArgs Args;
	Args.MappingName = MappingName;
	Args.NewKey = DefaultKey;
	Args.Slot = MappingSlot;
	RebindKey(Args);
}

void UViewModel_KeyMappingEntry::RefreshMapping(const FMapPlayerKeyArgs& KeyArgs)
{
	if (KeyArgs.MappingName != MappingName || KeyArgs.Slot != MappingSlot)
	{
		return;
	}

	const UNinjaInputManagerComponent* InputManager = UNinjaInputFunctionLibrary::GetInputManagerComponent(PlayerController);
	UNinjaInputUserSettings* Settings = IsValid(InputManager) ? InputManager->GetInputUserSettings() : nullptr;
	if (!IsValid(Settings))
	{
		return;
	}

#if (ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6))
	const UEnhancedPlayerMappableKeyProfile* Profile = Settings->GetActiveKeyProfile();
#else
	const UEnhancedPlayerMappableKeyProfile* Profile = Settings->GetCurrentKeyProfile();
#endif

	const FPlayerKeyMapping* Mapping = IsValid(Profile) ? Profile->FindKeyMapping(KeyArgs) : nullptr;
	if (Mapping && Mapping->IsValid())
	{
		SetMapping(*Mapping, nullptr);
	}
}
