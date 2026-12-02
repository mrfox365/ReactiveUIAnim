// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UIAnimTypes.h"
#include "UIAnimSettings.generated.h"

class UUIAnimThemeDataAsset;

/**
 * Controls how live mouse hover previews behave directly inside the UMG Widget Designer viewport.
 */
UENUM(BlueprintType)
enum class EUIAnimDesignerHoverMode : uint8
{
	/** Hover animations do not trigger in UMG Designer (runtime/PIE only). */
	Disabled UMETA(DisplayName = "Disabled (No Hover in Designer)"),

	/** Hover triggers only on specific widgets opted-in via the Details Panel checkbox. */
	OptInWidgetsOnly UMETA(DisplayName = "Per-Widget Opt-In (Selected Widgets)"),

	/** Hover triggers live on every Reactive UI widget currently open in UMG Designer. */
	AllWidgets UMETA(DisplayName = "All Widgets in Designer")
};

/**
 * Project-wide settings for the Reactive UI Animation plugin.
 * Accessible via Edit -> Project Settings -> Plugins -> Reactive UI Animation.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Reactive UI Animation"))
class REACTIVEUIANIM_API UReactiveUIAnimSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UReactiveUIAnimSettings()
	{
		CategoryName = TEXT("Plugins");
		SectionName = TEXT("Reactive UI Animation");
	}

	/**
	 * Optional project-wide Theme DataAsset providing default colors, fonts, icons, and animation timings
	 * for all Reactive UI widgets whose StyleSource is set to ProjectDefaultTheme.
	 * Leave empty to use built-in C++ widget defaults (zero-setup plug-and-play).
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Theme")
	TSoftObjectPtr<UUIAnimThemeDataAsset> DefaultTheme;

	/** Controls whether hovering over widgets in the UMG Designer plays their hover animations live. */
	UPROPERTY(Config, EditAnywhere, Category = "Editor|Designer Hover")
	EUIAnimDesignerHoverMode DesignerHoverMode = EUIAnimDesignerHoverMode::Disabled;

	/** Automatically trigger live HotSwap when editing colors, duration, or curves while a Designer preview is playing. */
	UPROPERTY(Config, EditAnywhere, Category = "Editor|HotSwap")
	bool bEnableLiveEditorHotSwap = true;

	/** Time recalculation policy used during live HotSwap edits in the UMG Designer or Animator tab. */
	UPROPERTY(Config, EditAnywhere, Category = "Editor|HotSwap", meta = (EditCondition = "bEnableLiveEditorHotSwap"))
	EUIAnimHotSwapTimePolicy EditorHotSwapTimePolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime;

	/** When opening the Animator tab on an idle widget, initialize Loop & Ping-Pong checkboxes from its Hover config. */
	UPROPERTY(Config, EditAnywhere, Category = "Editor|Animator Tab")
	bool bSyncAnimatorTogglesFromHoverConfig = true;

	/** Automatically stop animations that were started from the Animator tab when the tab is closed. */
	UPROPERTY(Config, EditAnywhere, Category = "Editor|Animator Tab")
	bool bStopAnimationOnAnimatorClose = true;

	/** When stopping on Animator close, snap the widget back to Default (0.0). If false, pauses at current frame. */
	UPROPERTY(Config, EditAnywhere, Category = "Editor|Animator Tab", meta = (EditCondition = "bStopAnimationOnAnimatorClose"))
	bool bResetToDefaultOnAnimatorClose = true;

	/** Minimum simultaneous active animations required before dispatching math evaluation to Worker Threads via ParallelFor. */
	UPROPERTY(Config, EditAnywhere, Category = "Runtime|Performance", meta = (ClampMin = "1", UIMin = "8", UIMax = "512"))
	int32 ParallelEvaluationThreshold = 64;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
