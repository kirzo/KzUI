// Copyright 2026 kirzo

#pragma once

#include "Subsystems/LocalPlayerSubsystem.h"
#include "KzUITypes.h"
#include "KzUIInputSubsystem.generated.h"

class FWeakWidgetPath;
class FWidgetPath;
struct FStreamableHandle;
class SWidget;
class UWidget;
struct FFocusEvent;
class UKzUserWidget;
class UKzUISoundTheme;
class UKzUIIconTheme;
class SKzInputDisplay;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKzUIInputDeviceChangedSignature, EKzUIInputDevice, InputDevice);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKzUIGamepadConnectionChangedSignature, bool, bConnected);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FKzUIInputMappingsChangedSignature);

/**
 * Tracks the widgets a local player has on screen and the input device they are using.
 * Widgets self-register from UKzUserWidget; device changes, read from the input events
 * themselves by the KzUI input preprocessor, are broadcast through OnInputDeviceChanged.
 */
UCLASS(DisplayName = "Kz UI Input")
class KZUI_API UKzUIInputSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UKzUserWidget>> WidgetStack;

	EKzUIInputDevice CurrentInputDevice = GetPlatformGamepadDevice();

	EKzUIInputDevice GamepadDevice = GetPlatformGamepadDevice();

	UPROPERTY(Transient)
	TObjectPtr<UKzUISoundTheme> SoundThemeOverride;

	UPROPERTY(Transient)
	TObjectPtr<UKzUIIconTheme> IconThemeOverride;

	TSet<TWeakObjectPtr<UObject>> InputSuspensionSources;

	FDelegateHandle AppActivationHandle;

	FDelegateHandle FocusChangingHandle;

	FDelegateHandle PlayerControllerHandle;

	/** This player's focus when the app went to the background: activating the window hands every user the keyboard user's focus. */
	TWeakPtr<SWidget> FocusOnDeactivate;

	/** Keeps the project prompt class loaded, so ShowPrompt does not load it synchronously mid game. */
	TSharedPtr<FStreamableHandle> PromptClassHandle;

	TSharedPtr<SKzInputDisplay> InputDisplay;

	bool bGamepadConnected = false;

public:
	UPROPERTY(Category = KzUI, BlueprintAssignable)
	FKzUIInputDeviceChangedSignature OnInputDeviceChanged;

	/** The player went from having a connected pad to having none, or back: the usual "reconnect your controller" notice. */
	UPROPERTY(Category = KzUI, BlueprintAssignable)
	FKzUIGamepadConnectionChangedSignature OnGamepadConnectionChanged;

	/** The player's Enhanced Input key mappings were rebuilt: a mapping context went on or off, or a key was remapped. */
	UPROPERTY(Category = KzUI, BlueprintAssignable)
	FKzUIInputMappingsChangedSignature OnInputMappingsChanged;

	/** Whether a pad assigned to this player by the platform is connected. */
	UFUNCTION(Category = KzUI, BlueprintPure)
	bool IsGamepadConnected() const { return bGamepadConnected; }

	static UKzUIInputSubsystem* Get(const ULocalPlayer* LocalPlayer);

	/** Subsystem of the local player Slate routes the given user index to. */
	static UKzUIInputSubsystem* FindForSlateUser(int32 UserIndex);

	/** Subsystem of the widget's owning player, or of the game's first player for widgets created before their player was known, as the engine does for widgets owned by the game instance. */
	static UKzUIInputSubsystem* GetForWidget(const UWidget* Widget);

	/** Pad family native to the running platform: the fallback for unmapped pads and the gamepad device before any pad is used. */
	static EKzUIInputDevice GetPlatformGamepadDevice();

	/** Records the family of pads whose backend registers their hardware before announcing the connection, so a player starts on their own pad's prompts, and tells every player whether they still have a pad. Bound by the module. */
	static void HandleInputDeviceConnectionChange(EInputDeviceConnectionState NewConnectionState, FPlatformUserId PlatformUserId, FInputDeviceId InputDeviceId);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Adds the widget to this player's stack and gives the focus to the top widget, which a focusable newcomer usually is. */
	void RegisterWidget(UKzUserWidget* Widget);

	/** Removes the widget from the stack; if it owned the focus slot, the top widget gets it back. */
	void UnregisterWidget(UKzUserWidget* Widget);

	/** Focuses the topmost focusable widget that wants the focus; widgets with their input off (a HUD, a toast) only get it when none does. */
	UFUNCTION(Category = KzUI, BlueprintCallable)
	void FocusTopWidget();

	UFUNCTION(Category = KzUI, BlueprintPure)
	EKzUIInputDevice GetCurrentInputDevice() const { return CurrentInputDevice; }

	/** Family of the last pad this player used; it picks the gamepad key overrides, also while on keyboard. */
	EKzUIInputDevice GetGamepadDevice() const { return GamepadDevice; }

	/** Applies an input device to this player. Normally driven by the input events themselves; call it to force a device. The kzui.ForceDevice console variable overrides whatever is passed. */
	UFUNCTION(Category = KzUI, BlueprintCallable)
	void SetCurrentInputDevice(EKzUIInputDevice NewInputDevice);

	/** Suspends every widget input of this player until all sources resume. In-flight presses are cleared. */
	UFUNCTION(Category = KzUI, BlueprintCallable)
	void SuspendInput(UObject* Source);

	UFUNCTION(Category = KzUI, BlueprintCallable)
	void ResumeInput(UObject* Source);

	UFUNCTION(Category = KzUI, BlueprintPure)
	bool IsInputSuspended() const;

	/** Whether the engine console is open. While it is, KzUI widgets stop consuming input so it reaches the console. */
	UFUNCTION(Category = KzUI, BlueprintPure)
	static bool IsConsoleActive();

	/** Replaces the sound theme for this player. Null reverts to the project-settings default. */
	UFUNCTION(Category = KzUI, BlueprintCallable)
	void SetSoundTheme(UKzUISoundTheme* Theme) { SoundThemeOverride = Theme; }

	/** Active sound theme: runtime override if set, project-settings default otherwise. */
	UFUNCTION(Category = KzUI, BlueprintPure)
	UKzUISoundTheme* GetSoundTheme() const;

	/** Replaces the icon theme for this player. Null reverts to the project-settings default. */
	UFUNCTION(Category = KzUI, BlueprintCallable)
	void SetIconTheme(UKzUIIconTheme* Theme);

	/** Active icon theme: runtime override if set, project-settings default otherwise. */
	UFUNCTION(Category = KzUI, BlueprintPure)
	UKzUIIconTheme* GetIconTheme() const;

	/** Shows or hides this player's input display as kzui.InputDisplay says. Showing it again starts its history over. */
	void RefreshInputDisplay();

private:
	/** Reads whether the player has a connected pad, broadcasting the change. */
	void RefreshGamepadConnection(bool bBroadcast);

	UFUNCTION()
	void HandleControlMappingsRebuilt();

	void ShowInputDisplay(bool bShow);

	void OnAppActivationChanged(bool bActivated);

	/** Runs the tick after the app comes back, once the window activation has moved focus and capture around. */
	void RestoreAfterActivation();

	/** Captures the mouse again in the game viewport if the game captures it permanently and hides the cursor. */
	void RecaptureMouse();

	void OnFocusChanging(const FFocusEvent& FocusEvent, const FWeakWidgetPath& OldPath, const TSharedPtr<SWidget>& OldWidget, const FWidgetPath& NewPath, const TSharedPtr<SWidget>& NewWidget);
	void RestoreStackFocus();
	/** Whether the UI may take the focus: nothing outside the game owns the input and the focus is not held outside the game viewport. */
	bool CanTakeFocus() const;

	void ApplyCursorPolicy();
	void SuspendOtherPlayers(UKzUserWidget* Widget, bool bSuspend);
	bool IsEditorSimulating() const;
};