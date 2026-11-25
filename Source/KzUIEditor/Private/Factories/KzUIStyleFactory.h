// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Factories/Factory.h"
#include "KzUIStyleFactory.generated.h"

/** KzLib > UI > UI Style: a Blueprint of a style or style set, its parent picked from a tree that also lists the styles already made, so a look can cascade from another. */
UCLASS()
class UKzUIStyleFactory : public UFactory
{
	GENERATED_BODY()

public:
	UKzUIStyleFactory();

	// UFactory interface
	virtual bool ConfigureProperties() override;
	virtual UObject* FactoryCreateNew(UClass* Class, UObject* InParent, FName Name, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn) override;
	virtual FText GetDisplayName() const override;
	virtual uint32 GetMenuCategories() const override;
	virtual const TArray<FText>& GetMenuCategorySubMenus() const override;
	virtual FName GetNewAssetThumbnailOverride() const override;
	virtual FName GetNewAssetIconOverride() const override;
	// End of UFactory interface

private:
	/** Class the new Blueprint derives from, picked in ConfigureProperties. */
	UPROPERTY()
	TObjectPtr<UClass> ParentClass;
};