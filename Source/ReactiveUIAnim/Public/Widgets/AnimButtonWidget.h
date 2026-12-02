// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ContentWidget.h"
#include "Animations/UIAnimBorderWidget.h"
#include "Animations/AnimMaterialEffectWidget.h"

class UUIAnimThemeDataAsset;
#include "Animations/AnimContentWidget.h"
#include "Styling/SlateTypes.h"
#include "AnimButtonWidget.generated.h"

class SBorder;
class SButton;
class SImage;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAnimButtonEventSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAnimButtonAnimFinishedSignature, EUIAnimDirection, FinishedTargetDirection);

/**
 * Unified visual configuration for UAnimButtonWidget combining:
 * 1. Animated RoundedBox background & outline border
 * 2. Optional animated dynamic UI material effect (with auto widget size)
 * 3. Animated content color/opacity tint mask
 * 4. Animated Disabled state colors
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FAnimButtonVisualConfig
{
	GENERATED_BODY()

	/** Animated background fill, outline color, thickness, and corner radii. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Background")
	FUIAnimBorderVisualConfig Background;

	/** Animated color/opacity tint applied to any child widget placed inside the button. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Content")
	FAnimContentVisualConfig Content;

	/** Optional UI shader effect layered between background and content (auto-sized). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Material Effect")
	FAnimMaterialEffectConfig Effect;

	/** Background fill color when the button is in the Disabled state. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Disabled State")
	FLinearColor DisabledBackgroundColor = FLinearColor(0.12f, 0.14f, 0.18f, 0.65f);

	/** Outline color when the button is in the Disabled state. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Disabled State")
	FLinearColor DisabledOutlineColor = FLinearColor(0.22f, 0.25f, 0.30f, 0.65f);

	/** Content tint color when the button is in the Disabled state. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Disabled State")
	FLinearColor DisabledContentColor = FLinearColor(0.55f, 0.58f, 0.62f, 0.65f);

	/** Padding around the child content inside the button. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Layout")
	FMargin ContentPadding = FMargin(16.0f, 8.0f);

	/** Optional hover scale multiplier (1.0 = no scale change). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Button|Motion")
	FUIAnimFloat HoverScale{ 1.0f, 1.0f };
};

/**
 * Premade, plug-and-play Master Button derived directly from UContentWidget.
 * Supports animated Background Border, Material Effect (auto-sized), Content Tint, HoverScale,
 * and smooth animated transitions into/out of the Disabled state.
 */
UCLASS(Blueprintable, BlueprintType, meta = (DisplayName = "Anim Button"))
class REACTIVEUIANIM_API UAnimButtonWidget : public UContentWidget, public IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	UAnimButtonWidget(const FObjectInitializer& ObjectInitializer);

	//~ Begin UWidget / UPanelWidget / UObject Interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void BeginDestroy() override;
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	//~ End UWidget / UPanelWidget / UObject Interface

	//~ Begin IUIAnimPlayableInterface
	virtual FUIAnimEngine& GetAnimEngine() override { return AnimEngine; }
	virtual const FUIAnimEngine& GetAnimEngine() const override { return AnimEngine; }
	virtual FUIAnimBaseConfig& GetAnimBaseConfig() override { return AnimBaseConfig; }
	virtual const FUIAnimBaseConfig& GetAnimBaseConfig() const override { return AnimBaseConfig; }
	virtual UObject* GetAnimOwnerObject() override { return this; }
	virtual bool IsAnimObjectValid() const override { return IsValid(this); }
	virtual void ApplyCoreAnim(float CurrentAlpha) override;
	virtual void InvalidateAnimPaint() override;
	virtual void RefreshFromTheme() override;
	virtual void CopyActiveThemeToLocal() override;
	virtual UUIAnimThemeDataAsset* GetResolvedThemeAsset() const override;
	virtual void BroadcastAnimFinished(EUIAnimDirection FinishedDirection) override { OnAnimFinished.Broadcast(FinishedDirection); }
	//~ End IUIAnimPlayableInterface

	/** Updates button visual config at runtime with seamless HotSwap if playing. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Button")
	void SetButtonConfig(
		const FAnimButtonVisualConfig& NewButtonConfig,
		EUIAnimHotSwapTimePolicy HotSwapPolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime
	);

	/** Smoothly transitions the button into or out of the Disabled visual & interaction state. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Button")
	void SetButtonDisabled(bool bNewDisabled, bool bInstant = false);

	UFUNCTION(BlueprintPure, Category = "Reactive UI|Button")
	bool IsButtonDisabled() const { return bButtonDisabled; }

	/** Forces button animation state and blocks hover overrides while bInIsForced is true. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Button")
	void ForceButtonAnim(bool bInIsForced, EUIAnimDirection RequestedDirection = EUIAnimDirection::Forward)
	{
		AnimEngine.Force(*this, bInIsForced, RequestedDirection);
	}

	/** Returns the isolated Material Instance Dynamic used by the optional Effect layer. */
	UFUNCTION(BlueprintPure, Category = "Reactive UI|Button")
	UMaterialInstanceDynamic* GetEffectMID() const { return CachedEffectMID; }

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Button Events")
	FOnAnimButtonEventSignature OnClicked;

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Button Events")
	FOnAnimButtonEventSignature OnPressed;

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Button Events")
	FOnAnimButtonEventSignature OnReleased;

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Button Events")
	FOnAnimButtonEventSignature OnHovered;

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Button Events")
	FOnAnimButtonEventSignature OnUnhovered;

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Button Events")
	FOnAnimButtonAnimFinishedSignature OnAnimFinished;

	/** Controls whether this button inherits visual & animation defaults from Project Default Theme, a Theme Preset, or local properties. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (ExposeOnSpawn = "true"))
	EUIAnimStyleSource StyleSource = EUIAnimStyleSource::ProjectTheme;

	/** Specific Theme DataAsset used when StyleSource == ThemePreset (e.g., DA_Theme_Danger). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (EditCondition = "StyleSource == EUIAnimStyleSource::ThemePreset", EditConditionHides, ExposeOnSpawn = "true"))
	TObjectPtr<UUIAnimThemeDataAsset> ThemePreset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FAnimButtonVisualConfig ButtonConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FUIAnimBaseConfig AnimBaseConfig;

	/** Starts the button in the Disabled state. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	bool bButtonDisabled = false;

protected:
	bool ApplyThemeIfActive(bool bPreserveLiveState);
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void SyncStaticBrushesAndEffect();

	FReply HandleSlateClicked();
	void HandleSlatePressed();
	void HandleSlateReleased();
	void HandleSlateHovered();
	void HandleSlateUnhovered();

	/** Internal animated blend factor (0.0 = Enabled, 1.0 = Disabled) driven automatically by FUIAnimEngine. */
	UPROPERTY(Transient)
	FUIAnimFloat DisabledBlend{ 0.0f, 1.0f };

	TSharedPtr<SButton> MyButton;
	TSharedPtr<SBorder> BackgroundBorder;
	TSharedPtr<SImage> EffectImage;
	TSharedPtr<SBorder> ContentTintBorder;

	FButtonStyle TransparentButtonStyle;
	FSlateBrush BackgroundBrush;
	FSlateBrush EffectBrush;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CachedEffectMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LastEffectMaterial = nullptr;

	FUIAnimEngine AnimEngine;
};
