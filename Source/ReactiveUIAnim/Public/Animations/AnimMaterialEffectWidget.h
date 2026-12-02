// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/Image.h"
#include "UIAnimSubsystem.h"

class UUIAnimThemeDataAsset;
#include "AnimMaterialEffectWidget.generated.h"

class SBorder;
class UMaterialInterface;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAnimEffectFinishedSignature, EUIAnimDirection, FinishedTargetDirection);

/**
 * Configuration for UAnimMaterialEffectWidget.
 * Drives a unified scalar animation parameter on an isolated Material Instance Dynamic
 * and automatically feeds widget local dimensions (WidgetSize_X, WidgetSize_Y) into the shader.
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FAnimMaterialEffectConfig
{
	GENERATED_BODY()

	/** UI-domain Material or Material Instance to animate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Effect")
	TObjectPtr<UMaterialInterface> EffectMaterial = nullptr;

	/** Scalar parameter name inside the material driven by the animation (default: "Anim"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Effect")
	FName AnimParameterName = TEXT("Anim");

	/** Animated scalar range passed into AnimParameterName (Default -> Animated). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Effect")
	FUIAnimFloat AnimValue{ 0.0f, 1.0f };

	/** Automatically push local widget width/height into the dynamic material in both Runtime and UMG Designer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Effect|Auto Size")
	bool bAutoUpdateMaterialSize = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Effect|Auto Size", meta = (EditCondition = "bAutoUpdateMaterialSize", EditConditionHides))
	FName WidthParameterName = TEXT("WidgetSize_X");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Material Effect|Auto Size", meta = (EditCondition = "bAutoUpdateMaterialSize", EditConditionHides))
	FName HeightParameterName = TEXT("WidgetSize_Y");
};

/**
 * Standalone animated UI shader effect widget derived from UImage.
 * Creates an isolated MID from EffectMaterial, keeps its shader size parameters synchronized in Runtime & Designer,
 * and drives AnimParameterName via FUIAnimEngine.
 */
UCLASS(Blueprintable, BlueprintType, meta = (DisplayName = "Anim Material Effect"))
class REACTIVEUIANIM_API UAnimMaterialEffectWidget : public UImage, public IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	UAnimMaterialEffectWidget(const FObjectInitializer& ObjectInitializer);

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

	/** Updates effect material and parameters at runtime with seamless HotSwap if playing. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Config")
	void SetEffectConfig(
		const FAnimMaterialEffectConfig& NewEffectConfig,
		EUIAnimHotSwapTimePolicy HotSwapPolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime
	);

	/** Returns the isolated Material Instance Dynamic created for this widget. */
	UFUNCTION(BlueprintPure, Category = "Reactive UI|Material Effect")
	UMaterialInstanceDynamic* GetEffectMID() const { return CachedEffectMID; }

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Events")
	FOnAnimEffectFinishedSignature OnAnimFinished;

	/** Controls whether this widget inherits defaults from Project Default Theme, a Theme Preset, or local properties. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (ExposeOnSpawn = "true"))
	EUIAnimStyleSource StyleSource = EUIAnimStyleSource::ProjectTheme;

	/** Specific Theme DataAsset used when StyleSource == ThemePreset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (EditCondition = "StyleSource == EUIAnimStyleSource::ThemePreset", EditConditionHides, ExposeOnSpawn = "true"))
	TObjectPtr<UUIAnimThemeDataAsset> ThemePreset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FAnimMaterialEffectConfig EffectConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FUIAnimBaseConfig AnimBaseConfig;

protected:
	bool ApplyThemeIfActive(bool bPreserveLiveState);
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void SetupEffectMaterial();
	void HandleSlateMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent);
	void HandleSlateMouseLeave(const FPointerEvent& InMouseEvent);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CachedEffectMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LastSourceMaterial = nullptr;

	TSharedPtr<SBorder> HoverWrapperBorder;
	FUIAnimEngine AnimEngine;
};
