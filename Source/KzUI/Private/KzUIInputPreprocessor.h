// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "KzUITypes.h"

struct FInputEvent;

/**
 * App-wide input plumbing for KzUI, with three jobs.
 *
 * Stick keys: pads GameInput treats as generic controllers never send the digital Gamepad_*Stick_*
 * keys that native gamepads do, so UI navigation would silently lose the sticks on them. Instead of
 * detecting which backend does what, every platform-sent stick-direction key is consumed and
 * re-synthesized from the analog axes: single source, same threshold, hysteresis and repeat cadence
 * on every pad.
 *
 * Device tracking: the input device of each local player is read from the events themselves. The
 * platform user cannot be used, because several devices (and therefore several local players) can
 * share one, and input device ids are recycled between physical devices; the slate user carried by
 * the event is the identity Slate actually routed the input with.
 *
 * Held keys: a press belongs to whoever had the focus as it began. A key pressed on a screen and still
 * down once that screen gives the focus back would reach the game as key repeats, which Enhanced Input
 * takes for a press, so the game does not get them until the key is released.
 */
class FKzUIInputPreprocessor : public IInputProcessor
{
public:
	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override;
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;

	/** Device last used by the given slate user. Lets a subsystem created by an input event start on the device that caused it. */
	bool TryGetDeviceForSlateUser(int32 UserIndex, EKzUIInputDevice& OutDevice) const;

	/** Releases every held synthetic stick key, for when the axis that holds it may never come back to rest (the app lost its activation). */
	void ReleaseStickKeys(FSlateApplication& SlateApp);

private:
	struct FAxisState
	{
		FKey Key;
		double NextRepeatTime = 0.0;
		/** The pad behind the axis, carried by the synthetic keys so the game routes them to its player. */
		FInputDeviceId DeviceId;
	};

	/** Active synthetic stick-direction key per (slate user, analog axis). */
	TMap<TPair<int32, FKey>, FAxisState> AxisStates;

	/** Last device seen per slate user, kept even while that player has no subsystem yet. */
	TMap<int32, EKzUIInputDevice> DevicesByUser;

	/** Keys down per slate user whose press began while something other than the game viewport had the focus. */
	TSet<TPair<int32, FKey>> PressesOutsideGame;

	/** Reentrancy guard: lets our own injected key events pass through HandleKeyDown/UpEvent. */
	bool bInjecting = false;

	void TrackDevice(const FInputEvent& InEvent, const FKey& Key);

	/** Notes where each press begins. True for the repeats that would reach the game from one that began elsewhere. */
	bool TrackPress(const FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent);

	void InjectKeyEvent(FSlateApplication& SlateApp, const FKey& Key, int32 UserIndex, FInputDeviceId DeviceId, bool bPress, bool bRepeat);
};