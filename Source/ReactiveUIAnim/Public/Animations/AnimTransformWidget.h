// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/Overlay.h"
#include "UIAnimSubsystem.h"

class UUIAnimThemeDataAsset;
#include "AnimTransformWidget.generated.h"

class SBorder;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAnimTransformFinishedSignature, EUIAnimDirection, FinishedTargetDirection);

/**
 * Configuration for UAnimTransformWidget.
 * Animates GPU-accelerated RenderTransform (Translation, Scale, Shear, Angle) and RenderOpacity
 * without triggering expensive Slate Layout invalidation.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FAnimTransformVisualConfig
{
	GENERATED_BODY()

	/** Animated RenderTransform (Translation, Scale, Shear, Angle). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animated Transform")
	FUIAnimWidgetTransform Transform;

	/** Animated RenderOpacity [0.0 .. 1.0]. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animated Transform")
	FUIAnimFloat Opacity{ 1.0f, 1.0f };
};

/**
 * Plug-and-play animated transform & opacity container (Overlay) for hover pops, slide-ins,
 * icon rotations, and pulsing badges without layout invalidation.
 */
UCLASS(Blueprintable, BlueprintType, meta = (DisplayName = "Anim Transform"))
class REACTIVEUIANIM_API UAnimTransformWidget : public UOverlay, public IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	UAnimTransformWidget(const FObjectInitializer& ObjectInitializer);

	//~ Begin UWidget / UObject Interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void BeginDestroy() override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	//~ End UWidget / UObject Interface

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

	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Config")
	void SetVisualConfig(
		const FAnimTransformVisualConfig& NewVisualConfig,
		EUIAnimHotSwapTimePolicy HotSwapPolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime
	);

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Events")
	FOnAnimTransformFinishedSignature OnAnimFinished;

	/** Controls whether this widget inherits defaults from Project Default Theme, a Theme Preset, or local properties. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (ExposeOnSpawn = "true"))
	EUIAnimStyleSource StyleSource = EUIAnimStyleSource::ProjectTheme;

	/** Specific Theme DataAsset used when StyleSource == ThemePreset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (EditCondition = "StyleSource == EUIAnimStyleSource::ThemePreset", EditConditionHides, ExposeOnSpawn = "true"))
	TObjectPtr<UUIAnimThemeDataAsset> ThemePreset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FAnimTransformVisualConfig VisualConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FUIAnimBaseConfig AnimBaseConfig;

protected:
	bool ApplyThemeIfActive(bool bPreserveLiveState);
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void HandleSlateMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent);
	void HandleSlateMouseLeave(const FPointerEvent& InMouseEvent);

	TSharedPtr<SBorder> HoverWrapperBorder;
	FUIAnimEngine AnimEngine;
};
