// Ninja Bear Studio Inc., all rights reserved.
#pragma once

#include "CoreMinimal.h"
#include "Runtime/Launch/Resources/Version.h"
#include "View/MVVMViewModelContextResolver.h"
#include "NinjaInputContextResolver.generated.h"

#ifndef NBS_MVVM_DESTROY_INSTANCE_VIEWMODEL_TYPE
	#if (ENGINE_MAJOR_VERSION > 5) || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8)
		#define NBS_MVVM_DESTROY_INSTANCE_VIEWMODEL_TYPE UObject*
	#else
		#define NBS_MVVM_DESTROY_INSTANCE_VIEWMODEL_TYPE const UObject*
	#endif
#endif

/**
 * Provides view model classes for the input system.
 */
UCLASS(DisplayName = "Input Resolver")
class NINJAINPUTUI_API UNinjaInputContextResolver : public UMVVMViewModelContextResolver
{
	
	GENERATED_BODY()

public:

	// -- Begin Model Context Resolver implementation
	virtual UObject* CreateInstance(const UClass* ExpectedType, const UUserWidget* UserWidget, const UMVVMView* View) const override;
	virtual void DestroyInstance(NBS_MVVM_DESTROY_INSTANCE_VIEWMODEL_TYPE ViewModel, const UMVVMView* View) const override;
	// -- End Model Context Resolver implementation
	
#if WITH_EDITOR
	
	// -- Begin Editor implementation
	virtual bool DoesSupportViewModelClass(const UClass* Class) const override;
	// -- End Editor implementation
	
#endif
	
};
