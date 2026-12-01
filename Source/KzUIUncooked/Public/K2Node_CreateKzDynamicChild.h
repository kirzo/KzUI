// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "K2Node_ConstructObjectFromClass.h"
#include "K2Node_CreateKzDynamicChild.generated.h"

/**
 * Create Dynamic Child with the Expose on Spawn variables of the class as pins. They are set between
 * creating the child and adding it, so its Construct already sees them. bSlotted adds it inside one
 * of the owner's panels (AddSlottedDynamicChild) instead of on screen (AddDynamicChild).
 */
UCLASS()
class KZUIUNCOOKED_API UK2Node_CreateKzDynamicChild : public UK2Node_ConstructObjectFromClass
{
	GENERATED_BODY()

public:
	//~ Begin UEdGraphNode Interface
	virtual void AllocateDefaultPins() override;
	virtual FText GetTooltipText() const override;
	//~ End UEdGraphNode Interface

	//~ Begin UK2Node Interface
	virtual void GetMenuActions(FBlueprintActionDatabaseRegistrar& ActionRegistrar) const override;
	virtual FText GetMenuCategory() const override;
	virtual void ExpandNode(FKismetCompilerContext& CompilerContext, UEdGraph* SourceGraph) override;
	//~ End UK2Node Interface

	//~ Begin UK2Node_ConstructObjectFromClass Interface
	virtual bool IsSpawnVarPin(UEdGraphPin* Pin) const override;
	virtual bool UseWorldContext() const override { return false; }
	//~ End UK2Node_ConstructObjectFromClass Interface

	UPROPERTY()
	bool bSlotted = false;

protected:
	virtual FText GetBaseNodeTitle() const override;
	virtual FText GetDefaultNodeTitle() const override;
	virtual FText GetNodeTitleFormat() const override;
	virtual UClass* GetClassPinBaseClass() const override;
};