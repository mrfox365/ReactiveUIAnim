// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/Border.h"
#include "UIAnimSubsystem.h"

class UUIAnimThemeDataAsset;
#include "UIAnimBorderWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUIAnimBorderFinishedSignature, EUIAnimDirection, FinishedTargetDirection);

/**
 * Visual configuration for UUIAnimBorderWidget.
 * Animated properties (FUIAnimLinearColor) are automatically discovered and baked by FUIAnimEngine,
 * while static style properties (OutlineThickness, CornerRadii, bUseBrushTransparency) are ignored during baking.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FUIAnimBorderVisualConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animated Colors")
	FUIAnimLinearColor BorderColor{ FLinearColor(0.05f, 0.15f, 0.45f, 1.0f), FLinearColor(0.1f, 0.65f, 0.35f, 1.0f) };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animated Colors")
	FUIAnimLinearColor OutlineColor{ FLinearColor(0.2f, 0.4f, 0.8f, 1.0f), FLinearColor(0.4f, 1.0f, 0.6f, 1.0f) };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Style", meta = (ClampMin = "0.0"))
	float OutlineThickness = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Style")
	FVector4 CornerRadii = FVector4(6.0f, 6.0f, 6.0f, 6.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Static Style")
	bool bUseBrushTransparency = true;
};

/**
 * Standalone procedural animated Border widget derived directly from UBorder.
 * All playback, HotSwap, and state machine logic is delegated to FUIAnimEngine & UUIAnimBlueprintLibrary.
 * Design-time timeline preview is provided natively by ReactiveUIAnimEditor.
 */
UCLASS(Blueprintable, BlueprintType, meta = (DisplayName = "Anim Border"))
class REACTIVEUIANIM_API UUIAnimBorderWidget : public UBorder, public IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	UUIAnimBorderWidget(const FObjectInitializer& ObjectInitializer);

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
	UFUNCTION(BlueprintCallable, Category = "UI Anim|Config")
	void SetVisualConfig(
		const FUIAnimBorderVisualConfig& NewVisualConfig,
		EUIAnimHotSwapTimePolicy HotSwapPolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime
	);

	UPROPERTY(BlueprintAssignable, Category = "UI Anim|Events")
	FOnUIAnimBorderFinishedSignature OnAnimFinished;

	/** Controls whether this widget inherits defaults from Project Default Theme, a Theme Preset, or local properties. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (ExposeOnSpawn = "true"))
	EUIAnimStyleSource StyleSource = EUIAnimStyleSource::ProjectTheme;

	/** Specific Theme DataAsset used when StyleSource == ThemePreset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (EditCondition = "StyleSource == EUIAnimStyleSource::ThemePreset", EditConditionHides, ExposeOnSpawn = "true"))
	TObjectPtr<UUIAnimThemeDataAsset> ThemePreset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FUIAnimBorderVisualConfig VisualConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FUIAnimBaseConfig AnimBaseConfig;

protected:
	bool ApplyThemeIfActive(bool bPreserveLiveState);
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void SyncStaticBrushSettings();
	void HandleSlateMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent);
	void HandleSlateMouseLeave(const FPointerEvent& InMouseEvent);

	FUIAnimEngine AnimEngine;
};
