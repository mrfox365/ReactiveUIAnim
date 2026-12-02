// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/PanelWidget.h"
#include "Layout/Margin.h"
#include "UIAnimSubsystem.h"

class UUIAnimThemeDataAsset;
#include "AnimTransitionBoxWidget.generated.h"

class SOverlay;
class SRetainerWidget;
class UMaterialInterface;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAnimTransitionIndexChangedSignature, int32, ActiveIndex);

/**
 * Primary slide axis for UAnimTransitionBoxWidget when switching between child indices.
 */
UENUM(BlueprintType)
enum class EAnimTransitionAxis : uint8
{
	/** Higher index enters from Right (old exits Left); lower index enters from Left (old exits Right). */
	Horizontal UMETA(DisplayName = "Horizontal (Left <-> Right)"),

	/** Higher index enters from Bottom (old exits Top); lower index enters from Top (old exits Bottom). */
	Vertical   UMETA(DisplayName = "Vertical (Top <-> Bottom)"),

	/** Custom normalized 2D vector axis. */
	Custom     UMETA(DisplayName = "Custom Vector2D")
};

/**
 * Configuration for UAnimTransitionBoxWidget (multi-child animated switcher with clipping & soft 4-side edge fade).
 */
USTRUCT(BlueprintType)
struct REACTIVEUIANIM_API FAnimTransitionBoxConfig
{
	GENERATED_BODY()

	/** Strictly clips all sliding child widgets to this container's bounding box. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Clipping & Fade")
	bool bClipToBounds = true;

	/**
	 * When true (recommended), enables RetainerBox offscreen rendering ONLY while a transition is playing at runtime
	 * (zero GPU render-target overhead & crisp text at rest, matching the original WBP_Anim_TransitionBox behavior).
	 * Always stays visible in UMG Designer so you can preview EdgeFadeMargin live.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Clipping & Fade")
	bool bRetainOnlyWhileAnimating = true;

	/**
	 * Inner gradient transparency fade distances in pixels from each edge (Left, Top, Right, Bottom).
	 * Any edge > 0 automatically uses the built-in /ReactiveUIAnim/Materials/M_UI_EdgeFade retainer material
	 * (unless overridden via FadeEffectMaterial). Set all 4 sides to 0 to disable retainer edge fading.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Clipping & Fade")
	FMargin EdgeFadeMargin = FMargin(12.0f, 0.0f, 12.0f, 0.0f);

	/** Optional custom UI RetainerBox effect material override (leave None to auto-use built-in M_UI_EdgeFade). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Clipping & Fade")
	TObjectPtr<UMaterialInterface> FadeEffectMaterial = nullptr;

	/** Texture parameter name in FadeEffectMaterial (default: "Texture"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Clipping & Fade")
	FName TextureParameterName = TEXT("Texture");

	/** Vector parameter name in FadeEffectMaterial receiving EdgeFadeMargin (R:Left, G:Top, B:Right, A:Bottom). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Clipping & Fade")
	FName FadeOffsetsParameterName = TEXT("FadeOffsets");

	/** Slide axis when transitioning between child indices. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Motion")
	EAnimTransitionAxis SlideAxis = EAnimTransitionAxis::Horizontal;

	/** Custom normalized forward direction vector when SlideAxis == Custom. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Motion", meta = (EditCondition = "SlideAxis == EAnimTransitionAxis::Custom", EditConditionHides))
	FVector2D CustomForwardAxis = FVector2D(1.0, 0.0);

	/** Normalized travel distance relative to container size (0.5 = half width/height, 1.0 = full width/height). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Motion", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float NormalizedSlideOffset = 0.6f;

	/** Scale applied to exiting/entering widgets vs settled active widget. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Motion", meta = (ClampMin = "0.01"))
	float MinScale = 0.92f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transition|Motion", meta = (ClampMin = "0.01"))
	float MaxScale = 1.0f;
};

/**
 * Multi-child animated container (like UWidgetSwitcher) with boundary clipping and 4-side pixel gradient edge fade.
 * Accepts an arbitrary number of child widgets directly in UMG Designer.
 *
 * Supports concurrent mid-flight index switching without snapping:
 * e.g. switching 2 -> 4 slides 2 out Left and 4 in from Right; interrupting mid-flight to 3
 * keeps 2 exiting Left, smoothly redirects 4 out to the Right from its current position, and brings 3 in from the Left.
 */
UCLASS(Blueprintable, BlueprintType, meta = (DisplayName = "Anim Transition Box"))
class REACTIVEUIANIM_API UAnimTransitionBoxWidget : public UPanelWidget, public IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	UAnimTransitionBoxWidget(const FObjectInitializer& ObjectInitializer);

	//~ Begin UWidget / UPanelWidget / UObject Interface
	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void BeginDestroy() override;
	virtual UClass* GetSlotClass() const override;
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
	virtual void EvaluateAnimMath_WorkerThread(float DeltaTime) override;
	virtual bool ApplyAnimVisuals_GameThread() override;
	//~ End IUIAnimPlayableInterface

	/**
	 * Switches to NewIndex with directional slide/scale/fade animation.
	 * Safely supports rapid mid-flight interruptions across any number of concurrent children.
	 */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Transition Box")
	void SetActiveWidgetIndex(int32 NewIndex, bool bInstant = false);

	/** Switches to the specified child widget if it belongs to this container. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Transition Box")
	void SetActiveWidget(UWidget* Widget, bool bInstant = false);

	/** Updates the 4-side pixel edge gradient fade distances at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Transition Box")
	void SetEdgeFadeMargin(const FMargin& NewMargin);

	UFUNCTION(BlueprintPure, Category = "Reactive UI|Transition Box")
	int32 GetActiveWidgetIndex() const { return ActiveWidgetIndex; }

	UFUNCTION(BlueprintPure, Category = "Reactive UI|Transition Box")
	UWidget* GetActiveWidget() const;

	UPROPERTY(BlueprintAssignable, Category = "Reactive UI|Events")
	FOnAnimTransitionIndexChangedSignature OnActiveIndexChanged;

	/** Controls whether this widget inherits defaults from Project Default Theme, a Theme Preset, or local properties. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (ExposeOnSpawn = "true"))
	EUIAnimStyleSource StyleSource = EUIAnimStyleSource::ProjectTheme;

	/** Specific Theme DataAsset used when StyleSource == ThemePreset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config|Theme", meta = (EditCondition = "StyleSource == EUIAnimStyleSource::ThemePreset", EditConditionHides, ExposeOnSpawn = "true"))
	TObjectPtr<UUIAnimThemeDataAsset> ThemePreset = nullptr;

	/** Active child index displayed at startup and in UMG Designer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ClampMin = "0", ExposeOnSpawn = "true"))
	int32 ActiveWidgetIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FAnimTransitionBoxConfig TransitionConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config", meta = (ExposeOnSpawn = "true"))
	FUIAnimBaseConfig AnimBaseConfig;

protected:
	bool ApplyThemeIfActive(bool bPreserveLiveState);
	/** Independent per-child Always-Forward track allowing N simultaneous entering/exiting children. */
	struct FChildTransitionTrack
	{
		TWeakObjectPtr<UWidget> Child;
		FVector2D StartTranslation = FVector2D::ZeroVector;
		FVector2D TargetTranslation = FVector2D::ZeroVector;
		FVector2D CurrentTranslation = FVector2D::ZeroVector;

		float StartScale = 1.0f;
		float TargetScale = 1.0f;
		float CurrentScale = 1.0f;

		float StartOpacity = 1.0f;
		float TargetOpacity = 1.0f;
		float CurrentOpacity = 1.0f;

		float ElapsedTime = 0.0f;
		float Duration = 0.3f;
		bool bIsEntering = true;
		bool bFinished = false;
	};

	virtual TSharedRef<SWidget> RebuildWidget() override;
	void SetupFadeMaterial(bool bForceRetainActive = false);
	FVector2D GetSlideOffsetForSign(float DirectionSign);
	void StartChildTrack(UWidget* Child, bool bEntering, float ExitOrEnterSign);
	void SnapChildrenToActiveIndex();

	TSharedPtr<SOverlay> ChildrenOverlay;
	TSharedPtr<SRetainerWidget> RetainerHost;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CachedFadeMID = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LastFadeMaterial = nullptr;

	TArray<FChildTransitionTrack> ActiveTracks;
	FUIAnimEngine AnimEngine;
};
