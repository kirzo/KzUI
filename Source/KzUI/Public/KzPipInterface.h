// Copyright 2026 kirzo

#pragma once

#include "UObject/Interface.h"
#include "KzPipInterface.generated.h"

UINTERFACE(Blueprintable)
class KZUI_API UKzPipInterface : public UInterface
{
	GENERATED_BODY()
};

/** Implemented by the widget a Kz Pip Box shows each unit of its value with: a heart, a charge, a point. */
class KZUI_API IKzPipInterface
{
	GENERATED_BODY()

public:
	/**
	 * How full the pip is, from 0 to 1, and Old Fill, what it showed before: from 1 to less, it lost its unit. Locked is the box's.
	 * Called when any of them changes, and once when the pip shows, with Old Fill equal to Fill.
	 */
	UFUNCTION(Category = "Kz Pip", BlueprintImplementableEvent)
	void OnPipChanged(float Fill, float OldFill, bool bLocked);
};