// Copyright 2026 kirzo

#pragma once

#include "InputCoreTypes.h"
#include "KzUITypes.h"
#include "Widgets/SLeafWidget.h"

class FKzInputDisplayProcessor;
struct FKzInputDisplayPainter;
class UKzUIInputSubsystem;

/** A player's pad or keyboard drawn live, with their latest presses on a tape below it. Shown by kzui.InputDisplay. */
class SKzInputDisplay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SKzInputDisplay) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UKzUIInputSubsystem* InSubsystem);
	virtual ~SKzInputDisplay() override;

	/** Reads the keys the player's mapping contexts bind: the keyboard view draws those. */
	void RefreshBoundKeys();

	/** Lets go of every key and stick, for presses whose release will never arrive. */
	void ClearInput();

	void HandleKey(uint32 UserIndex, const FKey& Key, bool bDown);
	void HandleAxis(uint32 UserIndex, const FKey& Key, float Value);
	void HandleWheel(uint32 UserIndex, float Delta);

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FEntry
	{
		TArray<FKey> Keys;
		double Time = 0.0;
		/** Frames at 30 fps since the entry before it, INDEX_NONE for the first. */
		int32 GapFrames = INDEX_NONE;
		/** Left stick octant, counterclockwise from the right; INDEX_NONE for key presses. */
		int32 StickDir = INDEX_NONE;
		int32 Id = 0;
	};

	bool IsOwnUser(uint32 UserIndex) const;
	void Log(const FKey& Key, int32 Dir = INDEX_NONE);
	bool IsHeld(const FEntry& Entry) const;

	void PaintPad(const FKzInputDisplayPainter& P, EKzUIInputDevice Device) const;
	/** Only the keys the game binds, plus any other being pressed, with the mouse if the game supports it. */
	void PaintKeyboard(const FKzInputDisplayPainter& P) const;
	void PaintTape(FKzInputDisplayPainter& P, EKzUIInputDevice Device) const;

	TWeakObjectPtr<UKzUIInputSubsystem> Subsystem;
	TSharedPtr<FKzInputDisplayProcessor> Processor;

	TSet<FKey> Held;
	TMap<FKey, float> Axes;
	TSet<FKey> BoundKeys;
	TArray<FEntry> History;
	int32 NextId = 0;
	int32 StickDir = INDEX_NONE;
	int32 ActiveStickId = INDEX_NONE;
	double WheelTime = -1.0;
};