// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UIAnimWidgetBase.h"

class UUIAnimThemeDataAsset;
#include "AnimModalBase.generated.h"

class SBackgroundBlur;
class SBorder;

class UBorder;
class UBackgroundBlur;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAnimModalEventSignature);

/**
 * Premade backdrop blur & dimming presets for modal windows.
 * Selecting Custom reveals CustomBlurStrength and CustomBackdropColor.
 */
UENUM(BlueprintType)
enum class EAnimModalBackdropIntensity : uint8
{
	VeryLight UMETA(DisplayName = "Very Light"),
	Light     UMETA(DisplayName = "Light"),
	Medium    UMETA(DisplayName = "Medium"),
	High      UMETA(DisplayName = "High"),
	VeryHigh  UMETA(DisplayName = "Very High"),
	Custom    UMETA(DisplayName = "Custom")
};

/**
 * Configuration for UAnimModalBase (base class for animated modal dialog windows).
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FAnimModalConfig
{
	GENERATED_BODY()

	/** Premade backdrop blur & opacity intensity preset. Select Custom to configure exact values. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modal|Backdrop")
	EAnimModalBackdropIntensity BackdropIntensity = EAnimModalBackdropIntensity::Light;

	/** Custom backdrop blur strength (visible when BackdropIntensity == Custom). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modal|Backdrop", meta = (ClampMin = "0.0", EditCondition = "BackdropIntensity == EAnimModalBackdropIntensity::Custom", EditConditionHides))
	float CustomBlurStrength = 6.0f;

	/** Custom backdrop tint & opacity color (visible when BackdropIntensity == Custom). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modal|Backdrop", meta = (EditCondition = "BackdropIntensity == EAnimModalBackdropIntensity::Custom", EditConditionHides))
	FLinearColor CustomBackdropColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.55f);

	/** Automatically play open animation when added to viewport. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modal|Behavior")
	bool bAnimateOnConstruct = true;

	/** Close the modal automatically when pressing Escape. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modal|Behavior")
	bool bCloseOnEscape = true;

	/** Close the modal automatically when clicking the dimmed backdrop area. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modal|Behavior")
	bool bCloseOnBackdropClick = true;

	/** Automatically remove the modal from its parent viewport once the close animation completes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modal|Behavior")
	bool bRemoveFromParentOnClose = true;
};

/**
 * Base UUserWidget for modal dialogs with procedural open/close animations (Opacity, Blur, Backdrop),
 * premade backdrop intensity presets, built-in Escape key handling, and click-outside-to-close.
 * Remains fully visible in UMG Designer and never reacts to hover events.
 */
UCLASS(Abstract, Blueprintable, BlueprintType, meta = (DisplayName = "Anim Modal Base"))
class REACTIVEUIANIM_API UAnimModalBase : public UUIAnimWidgetBase
{
	GENERATED_BODY()

public:
	UAnimModalBase(const FObjectInitializer& ObjectInitializer);

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	virtual void RefreshFromTheme() override;
	virtual void CopyActiveThemeToLocal() override;
	virtual UUIAnimThemeDataAsset* GetResolvedThemeAsset() const override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	/** Updates modal backdrop & behavior configuration at runtime with automatic HotSwap support. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Modal")
	void SetModalConfig(const FAnimModalConfig& NewConfig, EUIAnimHotSwapTimePolicy HotSwapPolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime);

	/** Plays the modal open animation (0.0 -> 1.0). */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Modal")
	void OpenModal(bool bWithAnim = true);

	/** Closes the modal (playing reverse animation first when bWithAnim is true). */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Modal")
	void CloseModal(bool bWithAnim = true);

	/** Broadcast immediately when CloseModal(true) begins playing the reverse close animation. */
	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Modal Events")
	FOnAnimModalEventSignature OnModalCloseAnimStarted;

	/** Broadcast when the modal finishes closing (right before RemoveFromParent). */
	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Modal Events")
	FOnAnimModalEventSignature OnModalClosed;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeCoreAnim(float CurrentAlpha) override;
	virtual void BroadcastAnimFinished(EUIAnimDirection FinishedDirection) override;

	/** Modals never trigger hover animations on mouse enter/leave or child hover bubbling. */
	virtual bool CheckIsPlayHover_Implementation(const FPointerEvent& MouseEvent) const override { return false; }

	UFUNCTION()
	FEventReply HandleBackdropMouseButtonDown(FGeometry MyGeometry, const FPointerEvent& MouseEvent);
	FReply HandleSlateBackdropMouseDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent);

	bool ApplyThemeIfActive(bool bPreserveLiveState);
	void ApplyBackdropPresetTargets();
	void FinalizeClose();

protected:
	/** Optional dimmed backdrop border (name it BackdropBorder in child WBP to enable click-outside-to-close & tinting). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UBorder> BackdropBorder;

	/** Optional background blur (name it BackdropBlur in child WBP to enable animated blur strength). */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UBackgroundBlur> BackdropBlur;

	/** Controls whether this modal inherits backdrop blur/dimming & timing defaults from Project Default Theme, a Theme Preset, or local properties. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme")
	EUIAnimStyleSource StyleSource = EUIAnimStyleSource::ProjectTheme;

	/** Specific Theme DataAsset used when StyleSource == ThemePreset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (EditCondition = "StyleSource == EUIAnimStyleSource::ThemePreset", EditConditionHides))
	TObjectPtr<UUIAnimThemeDataAsset> ThemePreset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config")
	FAnimModalConfig ModalConfig;

	/** Internal self-baking tracks populated from ModalConfig.BackdropIntensity. */
	UPROPERTY(Transient)
	FUIAnimFloat ModalOpacity{ 0.0f, 1.0f };

	UPROPERTY(Transient)
	FUIAnimFloat BlurStrength{ 0.0f, 4.0f };

	UPROPERTY(Transient)
	FUIAnimLinearColor BackdropColor{ FLinearColor(0.0f, 0.0f, 0.0f, 0.0f), FLinearColor(0.0f, 0.0f, 0.0f, 0.35f) };

	TSharedPtr<SBackgroundBlur> BuiltInBackdropBlur;
	TSharedPtr<SBorder> BuiltInBackdropBorder;

	bool bPendingClose = false;
};
