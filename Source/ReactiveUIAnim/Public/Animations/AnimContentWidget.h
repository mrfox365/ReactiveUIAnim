// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/Overlay.h"
#include "UIAnimSubsystem.h"

class UUIAnimThemeDataAsset;
#include "AnimContentWidget.generated.h"

class SBorder;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAnimContentFinishedSignature, EUIAnimDirection, FinishedTargetDirection);

/**
 * Visual configuration for UAnimContentWidget.
 * Animates a color/opacity tint mask across any number of child widgets placed inside the overlay.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FAnimContentVisualConfig
{
	GENERATED_BODY()

	/** Animated color & opacity tint applied to all child widgets inside this overlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animated Colors")
	FUIAnimLinearColor ContentColor{ FLinearColor::White, FLinearColor(0.75f, 1.0f, 0.85f, 1.0f) };
};

/**
 * Transparent multi-child Overlay container that procedurally animates the color and opacity tint
 * of all nested child widgets like a mask.
 */
UCLASS(Blueprintable, BlueprintType, meta = (DisplayName = "Anim Content"))
class REACTIVEUIANIM_API UAnimContentWidget : public UOverlay, public IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	UAnimContentWidget(const FObjectInitializer& ObjectInitializer);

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

	/** Updates visual config at runtime (HotSwaps seamlessly if playing; otherwise updates resting state). */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Config")
	void SetVisualConfig(
		const FAnimContentVisualConfig& NewVisualConfig,
		EUIAnimHotSwapTimePolicy HotSwapPolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime
	);

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Events")
	FOnAnimContentFinishedSignature OnAnimFinished;

	/** Controls whether this widget inherits defaults from Project Default Theme, a Theme Preset, or local properties. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (ExposeOnSpawn = "true"))
	EUIAnimStyleSource StyleSource = EUIAnimStyleSource::ProjectTheme;

	/** Specific Theme DataAsset used when StyleSource == ThemePreset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (EditCondition = "StyleSource == EUIAnimStyleSource::ThemePreset", EditConditionHides, ExposeOnSpawn = "true"))
	TObjectPtr<UUIAnimThemeDataAsset> ThemePreset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FAnimContentVisualConfig VisualConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FUIAnimBaseConfig AnimBaseConfig;

protected:
	bool ApplyThemeIfActive(bool bPreserveLiveState);
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void HandleSlateMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent);
	void HandleSlateMouseLeave(const FPointerEvent& InMouseEvent);

	TSharedPtr<SBorder> TintWrapperBorder;
	FUIAnimEngine AnimEngine;
};
