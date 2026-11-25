// Copyright 2026 kirzo

#include "Factories/KzUIStyleFactory.h"
#include "KzTextStyle.h"
#include "KzWidgetStyle.h"

#include "AssetToolsModule.h"
#include "ClassViewerFilter.h"
#include "ClassViewerModule.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/SClassPickerDialog.h"
#include "Misc/AssetCategoryPath.h"

namespace
{
	const FAssetCategoryPath& GetStyleCategoryPath()
	{
		static const FAssetCategoryPath Path = FAssetCategoryPath(INVTEXT("KzLib"), INVTEXT("UI"));
		return Path;
	}

	/** The style base classes and everything made from them. */
	class FKzUIStyleClassFilter : public IClassViewerFilter
	{
	public:
		TSet<const UClass*> AllowedClasses = { UKzWidgetStyle::StaticClass(), UKzWidgetStyleSet::StaticClass(), UKzTextBlockStyle::StaticClass() };

		virtual bool IsClassAllowed(const FClassViewerInitializationOptions& InInitOptions, const UClass* InClass, TSharedRef<FClassViewerFilterFuncs> InFilterFuncs) override
		{
			return InFilterFuncs->IfInChildOfClassesSet(AllowedClasses, InClass) != EFilterReturn::Failed
				&& !InClass->HasAnyClassFlags(CLASS_Deprecated | CLASS_NewerVersionExists)
				&& FKismetEditorUtilities::CanCreateBlueprintOfClass(InClass);
		}

		virtual bool IsUnloadedClassAllowed(const FClassViewerInitializationOptions& InInitOptions, const TSharedRef<const IUnloadedBlueprintData> InUnloadedClassData, TSharedRef<FClassViewerFilterFuncs> InFilterFuncs) override
		{
			return InFilterFuncs->IfInChildOfClassesSet(AllowedClasses, InUnloadedClassData) != EFilterReturn::Failed;
		}
	};
}

UKzUIStyleFactory::UKzUIStyleFactory()
{
	bCreateNew = true;
	bEditAfterNew = true;
	SupportedClass = UBlueprint::StaticClass();
}

bool UKzUIStyleFactory::ConfigureProperties()
{
	// A tree, so the styles already made show under the class they cascade from
	FClassViewerInitializationOptions Options;
	Options.Mode = EClassViewerMode::ClassPicker;
	Options.bShowDefaultClasses = false;
	Options.DisplayMode = EClassViewerDisplayMode::TreeView;
	Options.bShowUnloadedBlueprints = true;
	Options.bExpandAllNodes = true;
	Options.NameTypeToDisplay = EClassViewerNameTypeToDisplay::DisplayName;
	Options.ClassFilters.Add(MakeShared<FKzUIStyleClassFilter>());

	UClass* ChosenClass = nullptr;
	if (!SClassPickerDialog::PickClass(INVTEXT("Pick Style Class"), Options, ChosenClass, UBlueprint::StaticClass()) || !ChosenClass)
	{
		return false;
	}
	ParentClass = ChosenClass;
	return true;
}

UObject* UKzUIStyleFactory::FactoryCreateNew(UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	return ParentClass ? FKismetEditorUtilities::CreateBlueprint(ParentClass, InParent, Name, BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass()) : nullptr;
}

FText UKzUIStyleFactory::GetDisplayName() const
{
	return INVTEXT("UI Style");
}

uint32 UKzUIStyleFactory::GetMenuCategories() const
{
	// Blueprints belong to the Blueprint category, so the path the KzUI asset definitions use is resolved here by hand
	const FAssetCategoryPath& Path = GetStyleCategoryPath();
	return FAssetToolsModule::GetModule().Get().RegisterAdvancedAssetCategory(Path.GetCategory(), Path.GetCategoryText());
}

const TArray<FText>& UKzUIStyleFactory::GetMenuCategorySubMenus() const
{
	static const TArray<FText> SubMenus = []()
		{
			TArray<FText> Result;
			GetStyleCategoryPath().GetSubCategoriesText(Result);
			return Result;
		}();
	return SubMenus;
}

// The entry shows the widget style's icon instead of the Blueprint's
FName UKzUIStyleFactory::GetNewAssetThumbnailOverride() const
{
	return TEXT("ClassThumbnail.KzWidgetStyle");
}

FName UKzUIStyleFactory::GetNewAssetIconOverride() const
{
	return TEXT("ClassIcon.KzWidgetStyle");
}