// Copyright 2026 kirzo

#include "KzUIInputPreprocessor.h"

#include "KzUIInputSettings.h"
#include "KzUIInputSubsystem.h"

#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Widgets/SViewport.h"

namespace
{
	// Press matches the Slate analog navigation threshold; the release gap is hysteresis so a
	// value hovering around the press threshold does not chatter press/release
	constexpr float PressThreshold = 0.5f;
	constexpr float ReleaseThreshold = 0.4f;

	struct FStickDirectionKeys { FKey Positive; FKey Negative; };

	const TMap<FKey, FStickDirectionKeys>& GetAxisMap()
	{
		static const TMap<FKey, FStickDirectionKeys> AxisMap = {
			{ EKeys::Gamepad_LeftX, { EKeys::Gamepad_LeftStick_Right, EKeys::Gamepad_LeftStick_Left } },
			{ EKeys::Gamepad_LeftY, { EKeys::Gamepad_LeftStick_Up, EKeys::Gamepad_LeftStick_Down } },
			{ EKeys::Gamepad_RightX, { EKeys::Gamepad_RightStick_Right, EKeys::Gamepad_RightStick_Left } },
			{ EKeys::Gamepad_RightY, { EKeys::Gamepad_RightStick_Up, EKeys::Gamepad_RightStick_Down } } };
		return AxisMap;
	}

	bool IsStickDirectionKey(const FKey& Key)
	{
		return Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down
			|| Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftStick_Right
			|| Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down
			|| Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right;
	}

	/** Same repeat cadence the platform layer uses for key repeats, including its InputSettings ini overrides. */
	struct FButtonRepeatDelays
	{
		float Initial = 0.2f;
		float Interval = 0.1f;

		FButtonRepeatDelays()
		{
			GConfig->GetFloat(TEXT("/Script/Engine.InputSettings"), TEXT("InitialButtonRepeatDelay"), Initial, GInputIni);
			GConfig->GetFloat(TEXT("/Script/Engine.InputSettings"), TEXT("ButtonRepeatDelay"), Interval, GInputIni);
		}
	};

	const FButtonRepeatDelays& GetButtonRepeatDelays()
	{
		static const FButtonRepeatDelays Delays;
		return Delays;
	}
}

void FKzUIInputPreprocessor::Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor)
{
	// Analog events only fire on value changes, so held directions repeat from here
	const double Now = SlateApp.GetCurrentTime();
	for (auto& Pair : AxisStates)
	{
		FAxisState& State = Pair.Value;
		if (State.Key.IsValid() && Now >= State.NextRepeatTime)
		{
			State.NextRepeatTime = Now + GetButtonRepeatDelays().Interval;
			InjectKeyEvent(SlateApp, State.Key, Pair.Key.Key, State.DeviceId, true, true);
		}
	}
}

bool FKzUIInputPreprocessor::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	// Injected keys go untracked: the analog event that produced them already tracked its device
	if (!bInjecting)
	{
		TrackDevice(InKeyEvent, InKeyEvent.GetKey());
		return (!UKzUIInputSubsystem::IsConsoleActive() && IsStickDirectionKey(InKeyEvent.GetKey())) || TrackPress(SlateApp, InKeyEvent);
	}
	return false;
}

bool FKzUIInputPreprocessor::HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	PressesOutsideGame.Remove(TPair<int32, FKey>(InKeyEvent.GetUserIndex(), InKeyEvent.GetKey()));
	return !bInjecting && !UKzUIInputSubsystem::IsConsoleActive() && IsStickDirectionKey(InKeyEvent.GetKey());
}

bool FKzUIInputPreprocessor::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	if (UKzUIInputSettings::Get()->bSupportsMouse)
	{
		TrackDevice(MouseEvent, MouseEvent.GetEffectingButton());
	}
	return false;
}

bool FKzUIInputPreprocessor::HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	// Slate keeps its synthetic moves away from preprocessors, so this is a real mouse moving
	if (UKzUIInputSettings::Get()->bSupportsMouse && !MouseEvent.GetCursorDelta().IsNearlyZero())
	{
		TrackDevice(MouseEvent, EKeys::MouseX);
	}
	return false;
}

bool FKzUIInputPreprocessor::HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent)
{
	const FStickDirectionKeys* Directions = GetAxisMap().Find(InAnalogInputEvent.GetKey());
	if (!Directions)
	{
		return false;
	}

	FAxisState& State = AxisStates.FindOrAdd({ InAnalogInputEvent.GetUserIndex(), InAnalogInputEvent.GetKey() });
	const float Value = InAnalogInputEvent.GetAnalogValue();

	// While the console owns the input nothing is synthesized, and leaving the key invalid releases
	// whatever direction was held so no synthetic press is left stuck
	FKey NewKey;
	if (!UKzUIInputSubsystem::IsConsoleActive())
	{
		if (Value >= PressThreshold)
		{
			NewKey = Directions->Positive;
		}
		else if (Value <= -PressThreshold)
		{
			NewKey = Directions->Negative;
		}
		else if ((State.Key == Directions->Positive && Value >= ReleaseThreshold) || (State.Key == Directions->Negative && Value <= -ReleaseThreshold))
		{
			NewKey = State.Key;
		}
	}

	if (NewKey != State.Key)
	{
		if (State.Key.IsValid())
		{
			InjectKeyEvent(SlateApp, State.Key, InAnalogInputEvent.GetUserIndex(), State.DeviceId, false, false);
		}
		if (NewKey.IsValid())
		{
			// Tracked here and not on the injected key, which HandleKeyDownEvent lets through untracked
			TrackDevice(InAnalogInputEvent, InAnalogInputEvent.GetKey());
			State.NextRepeatTime = SlateApp.GetCurrentTime() + GetButtonRepeatDelays().Initial;
			State.DeviceId = InAnalogInputEvent.GetInputDeviceId();
			InjectKeyEvent(SlateApp, NewKey, InAnalogInputEvent.GetUserIndex(), State.DeviceId, true, false);
		}
		State.Key = NewKey;
	}

	// The axis value itself keeps flowing to widgets and the game
	return false;
}

void FKzUIInputPreprocessor::ReleaseStickKeys(FSlateApplication& SlateApp)
{
	for (auto& Pair : AxisStates)
	{
		FAxisState& State = Pair.Value;
		if (State.Key.IsValid())
		{
			const FKey Key = State.Key;
			State.Key = FKey();
			InjectKeyEvent(SlateApp, Key, Pair.Key.Key, State.DeviceId, false, false);
		}
	}
}

bool FKzUIInputPreprocessor::TryGetDeviceForSlateUser(int32 UserIndex, EKzUIInputDevice& OutDevice) const
{
	if (const EKzUIInputDevice* Device = DevicesByUser.Find(UserIndex))
	{
		OutDevice = *Device;
		return true;
	}
	return false;
}

void FKzUIInputPreprocessor::TrackDevice(const FInputEvent& InEvent, const FKey& Key)
{
	const int32 UserIndex = InEvent.GetUserIndex();
	EKzUIInputDevice Device = EKzUIInputDevice::Keyboard;
	if (Key.IsGamepadKey())
	{
		// The backend registered the hardware behind the event's device when it connected
		const TOptional<FInputDeviceDescriptor> Descriptor = FInputDeviceRegistry::FindDescriptor(InEvent.GetInputDeviceId());
		const FName DeviceName = Descriptor ? Descriptor->HardwareDeviceIdentifier : NAME_None;

		const EKzUIInputDevice* Mapped = UKzUIInputSettings::Get()->DeviceMappings.Find(DeviceName);
		Device = Mapped ? *Mapped : UKzUIInputSubsystem::GetPlatformGamepadDevice();
	}

	DevicesByUser.Add(UserIndex, Device);

	if (UKzUIInputSubsystem* Subsystem = UKzUIInputSubsystem::FindForSlateUser(UserIndex))
	{
		Subsystem->SetCurrentInputDevice(Device);
	}
}

bool FKzUIInputPreprocessor::TrackPress(const FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	const TPair<int32, FKey> Press(InKeyEvent.GetUserIndex(), InKeyEvent.GetKey());
	const TSharedPtr<SViewport> GameViewport = SlateApp.GetGameViewport();
	const bool bGameFocused = GameViewport && SlateApp.GetUserFocusedWidget(Press.Key) == GameViewport;

	if (InKeyEvent.IsRepeat())
	{
		return bGameFocused && PressesOutsideGame.Contains(Press);
	}

	if (bGameFocused)
	{
		PressesOutsideGame.Remove(Press);
	}
	else
	{
		PressesOutsideGame.Add(Press);
	}
	return false;
}

void FKzUIInputPreprocessor::InjectKeyEvent(FSlateApplication& SlateApp, const FKey& Key, int32 UserIndex, FInputDeviceId DeviceId, bool bPress, bool bRepeat)
{
	// The index-only constructor would make up a device id from the slate user index
	const FKeyEvent Event(Key, FModifierKeysState(), DeviceId, bRepeat, 0, 0, UserIndex);
	TGuardValue<bool> Guard(bInjecting, true);
	if (bPress)
	{
		SlateApp.ProcessKeyDownEvent(Event);
	}
	else
	{
		SlateApp.ProcessKeyUpEvent(Event);
	}
}