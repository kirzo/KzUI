// Copyright 2026 kirzo

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "KzUITypes.h"
#include "KzUIInputSettings.generated.h"

class UKzPromptWidget;
class UKzUISoundTheme;
class UKzUIIconTheme;
class UKzUIVolumeApplier;
class USoundMix;

/** One volume the player can set (Music, Effects...), saved per machine and applied to its Target. */
USTRUCT(BlueprintType)
struct KZUI_API FKzUIVolumeChannel
{
	GENERATED_BODY()

	/** Sound Class (through VolumeSoundMix) or Sound Submix the volume goes to. Without one, the project's VolumeApplier applies it (Control Buses, Wwise, FMOD). */
	UPROPERTY(Category = Audio, EditAnywhere, meta = (AllowedClasses = "/Script/Engine.SoundClass,/Script/Engine.SoundSubmix"))
	TSoftObjectPtr<UObject> Target;

	UPROPERTY(Category = Audio, EditAnywhere, meta = (ClampMin = 0, ClampMax = 1))
	float DefaultVolume = 1.0f;
};

/** A screen layer: where it draws and how its widgets fade when it is hidden or shown again. */
USTRUCT(BlueprintType)
struct KZUI_API FKzUILayer
{
	GENERATED_BODY()

	/** Higher draws on top. */
	UPROPERTY(Category = Layers, EditAnywhere)
	int32 ZOrder = 0;

	/** Seconds its widgets take to fade in when it shows again; 0 shows them at once. */
	UPROPERTY(Category = Layers, EditAnywhere, meta = (ClampMin = 0, Units = "Seconds"))
	float FadeInTime = 0.0f;

	/** Seconds its widgets take to fade out when it is hidden; 0 hides them at once. */
	UPROPERTY(Category = Layers, EditAnywhere, meta = (ClampMin = 0, Units = "Seconds"))
	float FadeOutTime = 0.0f;
};

/** A UI level the player can pick in the settings. */
USTRUCT(BlueprintType)
struct KZUI_API FKzUILevel
{
	GENERATED_BODY()

	UPROPERTY(Category = "UI Levels", EditAnywhere, BlueprintReadOnly, meta = (Categories = "UI.Level"))
	FGameplayTag Tag;

	/** Its name in the settings. */
	UPROPERTY(Category = "UI Levels", EditAnywhere, BlueprintReadOnly)
	FText DisplayName;
};

/**
 * Project-wide key mapping for semantic UI inputs. Available under
 * Project Settings -> Plugins -> KzUI.
 */
UCLASS(Config = KzUI, DefaultConfig, meta = (DisplayName = "KzUI"))
class KZUI_API UKzUIInputSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UKzUIInputSettings();

	//~ UDeveloperSettings
	virtual FName GetCategoryName() const override { return TEXT("Plugins"); }

	static const UKzUIInputSettings* Get() { return GetDefault<UKzUIInputSettings>(); }

	/** Keys of Input for a player on the given pad family, resolved once per family. */
	const FKzUIInputDefinition* FindInputDefinition(EKzUIInputType Input, EKzUIInputDevice GamepadDevice) const;

	virtual void PostInitProperties() override;
	virtual void PostReloadConfig(FProperty* PropertyThatWasLoaded) override;
#if WITH_EDITOR
	/** Also reports the IsDataValid issues to the Asset Check log, since nothing validates project settings on save. */
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;

	/** Warns about inputs without keys and keys mapped to two inputs on the same device, per pad family, and about volume channels that cannot be heard. */
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	UPROPERTY(Category = Input, EditAnywhere, Config, meta = (ReadOnlyKeys, ForceInlineRow))
	TMap<EKzUIInputType, FKzUIInputData> InputMap;

	/** Whether the game can be played with the mouse. Off: the mouse never changes the input device, menus and the splash ignore it, and KzUI keeps the cursor hidden. */
	UPROPERTY(Category = Input, EditAnywhere, Config)
	bool bSupportsMouse = true;

	UPROPERTY(Category = Input, EditAnywhere, Config, meta = (EditCondition = "bSupportsMouse"))
	EKzUICursorPolicy CursorPolicy = EKzUICursorPolicy::Manual;

	/** Maps hardware device identifier names (as reported by the input stack: WinDualShock, GameInput overrides, etc.) to icon device families. Unmatched keyboard/mouse devices resolve to Keyboard, anything else to the platform's own pad (Xbox on desktop). */
	UPROPERTY(Category = Input, EditAnywhere, Config)
	TMap<FName, EKzUIInputDevice> DeviceMappings;

	/** Default sound theme. Do not rename the referenced asset without re-picking it here: config paths are not fixed up by redirectors. */
	UPROPERTY(Category = Sound, EditAnywhere, Config)
	TSoftObjectPtr<UKzUISoundTheme> SoundTheme;

	/** Default icon theme. Same rename caveat as SoundTheme. */
	UPROPERTY(Category = Icons, EditAnywhere, Config)
	TSoftObjectPtr<UKzUIIconTheme> IconTheme;

	/** For games whose prompts are drawn for a pad: a player on the keyboard sees the icons of their last pad, or of the platform's own before they use one. Only the icons change; the keyboard keeps working. */
	UPROPERTY(Category = Icons, EditAnywhere, Config)
	bool bGamepadIconsOnKeyboard = false;

	/** Prompt widget spawned by UKzUserWidget::ShowPrompt. Same rename caveat as SoundTheme. */
	UPROPERTY(Category = Prompt, EditAnywhere, Config)
	TSoftClassPtr<UKzPromptWidget> PromptClass;

	/** Screen layers that AKzHUD puts widgets on, as gameplay tags, with their ZOrder and fades. Starts with UI.Layer.HUD (0) and UI.Layer.Menu (100). A tag without an entry takes its closest parent's. */
	UPROPERTY(Category = Layers, EditAnywhere, Config, meta = (Categories = "UI.Layer", ForceInlineRow))
	TMap<FGameplayTag, FKzUILayer> Layers;

	/** The entry of the layer or of its closest parent in Layers; ZOrder 0 and no fades if none has one. */
	const FKzUILayer& GetLayer(FGameplayTag Layer) const;

	/** Volumes the player can set, by the name settings rows and UKzSettingsLibrary::SetVolume use. Applied when each game instance starts, after its first world loads. */
	UPROPERTY(Category = Audio, EditAnywhere, Config, meta = (ForceInlineRow))
	TMap<FName, FKzUIVolumeChannel> VolumeChannels;

	/** Sound Mix that carries the volumes of the channels targeting a Sound Class, pushed when the game instance starts. */
	UPROPERTY(Category = Audio, EditAnywhere, Config)
	TSoftObjectPtr<USoundMix> VolumeSoundMix;

	/** Applies the channels without a Target, for audio a Sound Class or Submix cannot reach. */
	UPROPERTY(Category = Audio, EditAnywhere, Config)
	TSoftClassPtr<UKzUIVolumeApplier> VolumeApplier;

	/**
	 * How much UI the player can ask for in the settings, from the least to the most: each level shows what the ones before it do, and a
	 * Kz UI Level Box shows its content from its Level on. Empty, every box shows.
	 */
	UPROPERTY(Category = "UI Levels", EditAnywhere, Config)
	TArray<FKzUILevel> UILevels;

	/** The level of a player who has not picked one. Outside UILevels, the last one. */
	UPROPERTY(Category = "UI Levels", EditAnywhere, Config, meta = (Categories = "UI.Level"))
	FGameplayTag DefaultUILevel;

	/** Where the level is in UILevels; INDEX_NONE outside it. */
	int32 FindUILevel(FGameplayTag Level) const;

	/** Where the input display (kzui.InputDisplay) sits on the player's screen. */
	UPROPERTY(Category = "Input Display", EditAnywhere, Config, meta = (DisplayName = "Anchor"))
	EKzUIScreenAnchor InputDisplayAnchor = EKzUIScreenAnchor::BottomRight;

	/** Height of the whole input display, pad and history, as a share of the player's screen height. */
	UPROPERTY(Category = "Input Display", EditAnywhere, Config, meta = (DisplayName = "Size", ClampMin = 10, ClampMax = 100, Units = "Percent"))
	float InputDisplaySize = 45.0f;

	/** Distance from the screen edges the anchor touches, in Slate units. */
	UPROPERTY(Category = "Input Display", EditAnywhere, Config, meta = (DisplayName = "Offset"))
	FVector2D InputDisplayOffset = FVector2D(32.0, 32.0);

	UPROPERTY(Category = "Input Display", EditAnywhere, Config, meta = (DisplayName = "Opacity", ClampMin = 0, ClampMax = 100, Units = "Percent"))
	float InputDisplayOpacity = 80.0f;

	/** Names the device being drawn above it. */
	UPROPERTY(Category = "Input Display", EditAnywhere, Config, meta = (DisplayName = "Device Name"))
	bool bInputDisplayDeviceName = false;

private:
	void AddMissingInputs();

	/** InputMap resolved per pad family, built on first use and dropped when the settings change. */
	mutable TMap<EKzUIInputDevice, TMap<EKzUIInputType, FKzUIInputDefinition>> ResolvedInputs;
};