// Ninja Bear Studio Inc., all rights reserved.
#include "Factories/Factory_NinjaInputHandler.h"

#include "ClassViewerFilter.h"
#include "ClassViewerModule.h"
#include "NinjaInputHandler.h"
#include "NinjaInputHandlerBlueprint.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Widgets/Layout/SUniformGridPanel.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(Factory_NinjaInputHandler)
#define LOCTEXT_NAMESPACE "UInputHandlerBlueprintFactory"

// ------------------------------------------------------------------------------
// Dialog to configure creation properties
// ------------------------------------------------------------------------------
BEGIN_SLATE_FUNCTION_BUILD_OPTIMIZATION

class SInputHandlerBlueprintCreateDialog : public SCompoundWidget
{
public:
	
	SLATE_BEGIN_ARGS(SInputHandlerBlueprintCreateDialog){ }
	SLATE_END_ARGS()
	
	void Construct(const FArguments& InArgs)
	{
		bOkClicked = false;
		ParentClass = UNinjaInputHandler::StaticClass();
		
		ChildSlot
		[
			SNew(SBorder)
			.Visibility(EVisibility::Visible)
			.BorderImage(FAppStyle::GetBrush("Menu.Background"))
			[
				SNew(SBox)
				.Visibility(EVisibility::Visible)
				.WidthOverride(500.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.FillHeight(1)
					[
						SNew(SBorder)
						.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
						.Content()
						[
							SAssignNew(ParentClassContainer, SVerticalBox)
						]
					]

					// Ok/Cancel buttons
					+ SVerticalBox::Slot()
					.AutoHeight()
					.HAlign(HAlign_Right)
					.VAlign(VAlign_Bottom)
					.Padding(8)
					[
						SNew(SUniformGridPanel)
						.SlotPadding(FAppStyle::GetMargin("StandardDialog.SlotPadding"))
						.MinDesiredSlotWidth(FAppStyle::GetFloat("StandardDialog.MinDesiredSlotWidth"))
						.MinDesiredSlotHeight(FAppStyle::GetFloat("StandardDialog.MinDesiredSlotHeight"))
						+ SUniformGridPanel::Slot(0, 0)
						[
							SNew(SButton)
							.HAlign(HAlign_Center)
							.ContentPadding(FAppStyle::GetMargin("StandardDialog.ContentPadding"))
							.OnClicked(this, &SInputHandlerBlueprintCreateDialog::OkClicked)
							.Text(LOCTEXT("CreateInputHandlerBlueprintOK", "OK"))
						]
						+ SUniformGridPanel::Slot(1, 0)
						[
							SNew(SButton)
							.HAlign(HAlign_Center)
							.ContentPadding(FAppStyle::GetMargin("StandardDialog.ContentPadding"))
							.OnClicked(this, &SInputHandlerBlueprintCreateDialog::CancelClicked)
							.Text(LOCTEXT("CreateInputHandlerBlueprintCancel", "Cancel"))
						]
					]
				]
			]
		];	
		
		MakeParentClassPicker();
	}
	
	/** Sets properties for the supplied GameplayAbilitiesBlueprintFactory */
	bool ConfigureProperties(const TWeakObjectPtr<UFactory_NinjaInputHandler> InBlueprintFactory)
	{
		InputHandlerBlueprintFactory = InBlueprintFactory;
		const TSharedRef<SWindow> Window = SNew(SWindow)
			.Title(LOCTEXT("CreateInputHandlerBlueprintOptions", "Create Input Handler Blueprint"))
			.ClientSize(FVector2D(400, 700))
			.SupportsMinimize(false).SupportsMaximize(false)
			[
				AsShared()
			];

		PickerWindow = Window;
		GEditor->EditorAddModalWindow(Window);
		InputHandlerBlueprintFactory.Reset();
		
		return bOkClicked;
	}	
	
private:
	
	class FInputHandlerBlueprintParentFilter : public IClassViewerFilter
	{
	public:

		TSet<const UClass*> AllowedChildrenOfClasses;
		FInputHandlerBlueprintParentFilter() {}

		virtual bool IsClassAllowed(const FClassViewerInitializationOptions& InInitOptions, const UClass* InClass, const TSharedRef<FClassViewerFilterFuncs> InFilter) override
		{
			// If it appears on the allowed child-of classes list (or there is nothing on that list)
			return InFilter->IfInChildOfClassesSet(AllowedChildrenOfClasses, InClass) != EFilterReturn::Failed;
		}

		virtual bool IsUnloadedClassAllowed(const FClassViewerInitializationOptions& InInitOptions, const TSharedRef<const IUnloadedBlueprintData> InUnloadedClassData, const TSharedRef<FClassViewerFilterFuncs> InFilter) override
		{
			// If it appears on the allowed child-of classes list (or there is nothing on that list)
			return InFilter->IfInChildOfClassesSet(AllowedChildrenOfClasses, InUnloadedClassData) != EFilterReturn::Failed;
		}
	};	
	
	/** Creates the combo menu for the parent class */
	void MakeParentClassPicker()
	{
		FClassViewerModule& ClassViewerModule = FModuleManager::LoadModuleChecked<FClassViewerModule>("ClassViewer");

		FClassViewerInitializationOptions Options;
		Options.Mode = EClassViewerMode::ClassPicker;
		Options.bIsBlueprintBaseOnly = true;

		const TSharedPtr<FInputHandlerBlueprintParentFilter> Filter = MakeShareable(new FInputHandlerBlueprintParentFilter);
		Filter->AllowedChildrenOfClasses.Add(UNinjaInputHandler::StaticClass());
		Options.ClassFilters.Add(Filter.ToSharedRef());

		ParentClassContainer->ClearChildren();
		ParentClassContainer->AddSlot()
		.AutoHeight()
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ParentClass", "Parent Class:"))
			.ShadowOffset(FVector2D(1.0f, 1.0f))
		];

		ParentClassContainer->AddSlot()
		[
			ClassViewerModule.CreateClassViewer(Options, FOnClassPicked::CreateSP(this, &SInputHandlerBlueprintCreateDialog::OnClassPicked))
		];
	}
	
	/** Handler for when a parent class is selected */
	void OnClassPicked(UClass* ChosenClass)
	{
		ParentClass = ChosenClass;
	}	
	
	/** Handler for when ok is clicked */
	FReply OkClicked()
	{
		if (InputHandlerBlueprintFactory.IsValid())
		{
			InputHandlerBlueprintFactory->BlueprintType = BPTYPE_Normal;
			InputHandlerBlueprintFactory->ParentClass = ParentClass.Get();
		}

		CloseDialog(true);
		return FReply::Handled();
	}	
	
	void CloseDialog(const bool bWasPicked = false)
	{
		bOkClicked = bWasPicked;
		if (PickerWindow.IsValid())
		{
			PickerWindow.Pin()->RequestDestroyWindow();
		}
	}	
	
	/** Handler for when cancel is clicked */
	FReply CancelClicked()
	{
		CloseDialog();
		return FReply::Handled();
	}	
	
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
	{
		if (InKeyEvent.GetKey() == EKeys::Escape)
		{
			CloseDialog();
			return FReply::Handled();
		}
		return SWidget::OnKeyDown(MyGeometry, InKeyEvent);
	}	
	
	bool bOkClicked = false;
	TWeakObjectPtr<UFactory_NinjaInputHandler> InputHandlerBlueprintFactory;
	TWeakPtr<SWindow> PickerWindow;
	TSharedPtr<SVerticalBox> ParentClassContainer;
	TWeakObjectPtr<UClass> ParentClass;
	
};

END_SLATE_FUNCTION_BUILD_OPTIMIZATION

// ------------------------------------------------------------------------------
// Factory Implementation
// ------------------------------------------------------------------------------

UFactory_NinjaInputHandler::UFactory_NinjaInputHandler(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bCreateNew = true;
    bEditAfterNew = true;
	SupportedClass = UNinjaInputHandlerBlueprint::StaticClass(); 
	ParentClass = UNinjaInputHandler::StaticClass();
}

bool UFactory_NinjaInputHandler::ConfigureProperties()
{
	const TSharedRef<SInputHandlerBlueprintCreateDialog> Dialog = SNew(SInputHandlerBlueprintCreateDialog);
	return Dialog->ConfigureProperties(this);
}

UObject* UFactory_NinjaInputHandler::FactoryCreateNew(UClass* Class, UObject* InParent, const FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn, const FName CallingContext)
{
	check(Class->IsChildOf(UNinjaInputHandlerBlueprint::StaticClass()));
	if (BlueprintType == BPTYPE_Interface)
	{
		ParentClass = UInterface::StaticClass();
	}

	if (ParentClass == nullptr || !FKismetEditorUtilities::CanCreateBlueprintOfClass(ParentClass) || !ParentClass->IsChildOf(UNinjaInputHandler::StaticClass()))
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("ClassName"), ParentClass != nullptr ? FText::FromString(ParentClass->GetName()) : LOCTEXT("Null", "(null)") );
		FMessageDialog::Open( EAppMsgType::Ok, FText::Format( LOCTEXT("CannotCreateInputHandlerBlueprint", "Cannot create an Input Handler Blueprint based on the class '{ClassName}'."), Args));
		return nullptr;
	}
	
	return CastChecked<UNinjaInputHandlerBlueprint>(FKismetEditorUtilities::CreateBlueprint(ParentClass, InParent, Name, BlueprintType, UNinjaInputHandlerBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass(), CallingContext));
}

UObject* UFactory_NinjaInputHandler::FactoryCreateNew(UClass* Class, UObject* InParent, const FName Name, const EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	return FactoryCreateNew(Class, InParent, Name, Flags, Context, Warn, NAME_None);
}

#undef LOCTEXT_NAMESPACE