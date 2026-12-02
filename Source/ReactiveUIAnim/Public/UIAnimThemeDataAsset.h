// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UIAnimTypes.h"
#include "Animations/UIAnimBorderWidget.h"
#include "Animations/AnimContentWidget.h"
#include "Animations/AnimMaterialEffectWidget.h"
#include "Animations/AnimTransformWidget.h"
#include "Animations/AnimTransitionBoxWidget.h"
#include "Widgets/AnimButtonWidget.h"
#include "Widgets/AnimDropdownWidget.h"
#include "Widgets/AnimModalBase.h"
#include "Widgets/AnimStarNetworkWidget.h"
#include "UIAnimThemeDataAsset.generated.h"

/**
 * Reusable visual & animation Theme DataAsset for the Reactive UI Animation plugin.
 *
 * Workflow:
 * 1. Create a DataAsset of class UUIAnimThemeDataAsset inside your game project's Content folder (e.g. DA_GameUITheme).
 * 2. Assign it in Edit -> Project Settings -> Plugins -> Reactive UI Animation -> Default Theme.
 * 3. Every Reactive UI widget with StyleSource == ProjectTheme automatically inherits these defaults
 *    and updates LIVE in UMG Designer whenever you tweak any color, font, arrow icon, or duration here.
 * 4. You can also create variant Theme Presets (e.g. DA_Theme_Danger, DA_Theme_Secondary) and assign them
 *    per-widget via StyleSource == ThemePreset.
 */
UCLASS(BlueprintType)
class REACTIVEUIANIM_API UUIAnimThemeDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UUIAnimThemeDataAsset();

	// =========================================================================================
	// Widget Theme Defaults
	// =========================================================================================

	/** Default visual style for UAnimButtonWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Button")
	FAnimButtonVisualConfig ButtonVisualConfig;

	/** Default timing, curve, and hover behavior for UAnimButtonWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Button")
	FUIAnimBaseConfig ButtonAnimConfig;

	/**
	 * Default visual & text style for UAnimDropdownWidget.
	 * Note: per-instance HeaderText, bStartOpen, bDesignTimeOpen, and ExplicitExpandedHeight are always preserved per widget.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Dropdown")
	FAnimDropdownConfig DropdownVisualConfig;

	/** Default timing and curve behavior for UAnimDropdownWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Dropdown")
	FUIAnimBaseConfig DropdownAnimConfig;

	/** Default visual style for UUIAnimBorderWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Border")
	FUIAnimBorderVisualConfig BorderVisualConfig;

	/** Default timing, curve, and hover behavior for UUIAnimBorderWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Border")
	FUIAnimBaseConfig BorderAnimConfig;

	/** Default visual style for UAnimContentWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Content")
	FAnimContentVisualConfig ContentVisualConfig;

	/** Default timing, curve, and hover behavior for UAnimContentWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Content")
	FUIAnimBaseConfig ContentAnimConfig;

	/** Default visual style for UAnimTransformWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Transform")
	FAnimTransformVisualConfig TransformVisualConfig;

	/** Default timing, curve, and hover behavior for UAnimTransformWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Transform")
	FUIAnimBaseConfig TransformAnimConfig;

	/** Default material effect configuration for UAnimMaterialEffectWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Material Effect")
	FAnimMaterialEffectConfig MaterialEffectConfig;

	/** Default timing, curve, and hover behavior for UAnimMaterialEffectWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Material Effect")
	FUIAnimBaseConfig MaterialEffectAnimConfig;

	/** Default clipping, edge fade, and slide motion configuration for UAnimTransitionBoxWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Transition Box")
	FAnimTransitionBoxConfig TransitionBoxConfig;

	/** Default timing and curve behavior for UAnimTransitionBoxWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Transition Box")
	FUIAnimBaseConfig TransitionBoxAnimConfig;

	/**
	 * Default backdrop blur & dimming style for UAnimModalBase.
	 * Note: per-instance behavior flags (bAnimateOnConstruct, bCloseOnEscape, etc.) are preserved per modal.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Modal")
	FAnimModalConfig ModalVisualConfig;

	/** Default timing and curve behavior for UAnimModalBase. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Modal")
	FUIAnimBaseConfig ModalAnimConfig;

	/** Default continuous star-map / constellation background configuration for UAnimStarNetworkWidget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Theme|Star Network")
	FAnimStarNetworkConfig StarNetworkConfig;

	// =========================================================================================
	// Resolution & Live Refresh Helpers
	// =========================================================================================

	/**
	 * Resolves the active Theme DataAsset for a widget given its StyleSource and optional ThemePreset.
	 * Returns nullptr if StyleSource == CustomLocal or if no Project Default Theme is configured.
	 */
	static UUIAnimThemeDataAsset* ResolveTheme(EUIAnimStyleSource StyleSource, UUIAnimThemeDataAsset* ThemePreset);

	/** Notifies all live Reactive UI widgets to re-apply their resolved Theme (used on Theme or Settings edits). */
	static void BroadcastThemeRefreshToAllWidgets();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
