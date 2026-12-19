// Ninja Bear Studio Inc., all rights reserved.
#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "Factory_NinjaInputHandler.generated.h"

class UNinjaInputHandler;

UCLASS()
class NINJAINPUTEDITOR_API UFactory_NinjaInputHandler : public UFactory
{
    
    GENERATED_BODY()

public:
	
	UPROPERTY()
	TEnumAsByte<EBlueprintType> BlueprintType;

	UPROPERTY()
	TSubclassOf<UNinjaInputHandler> ParentClass;	

    UFactory_NinjaInputHandler(const FObjectInitializer& ObjectInitializer);

	virtual bool ConfigureProperties() override;
	virtual UObject* FactoryCreateNew(UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn, FName CallingContext) override;
	virtual UObject* FactoryCreateNew(UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;

};
