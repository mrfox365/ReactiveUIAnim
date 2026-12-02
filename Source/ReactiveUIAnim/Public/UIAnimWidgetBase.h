// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UIAnimSubsystem.h"
#include "UIAnimWidgetBase.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUIAnimFinishedSignature, EUIAnimDirection, FinishedTargetDirection);

/**
 * Base UUserWidget class for composite C++ and Blueprint procedural UI animations.
 * Automatically discovers and bakes all FUIAnimParamBase properties declared in child classes or nested config structs.
 * Design-time preview and timeline scrubbing are handled natively by the ReactiveUIAnimEditor module.
 */
UCLASS(Abstract, Blueprintable, BlueprintType)
class REACTIVEUIANIM_API UUIAnimWidgetBase : public UUserWidget, public IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	UUIAnimWidgetBase(const FObjectInitializer& ObjectInitializer);

	//~ Begin UUserWidget Interface
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	//~ End UUserWidget Interface

	//~ Begin IUIAnimPlayableInterface
	virtual FUIAnimEngine& GetAnimEngine() override { return AnimEngine; }
	virtual const FUIAnimEngine& GetAnimEngine() const override { return AnimEngine; }
	virtual FUIAnimBaseConfig& GetAnimBaseConfig() override { return AnimBaseConfig; }
	virtual const FUIAnimBaseConfig& GetAnimBaseConfig() const override { return AnimBaseConfig; }
	virtual UObject* GetAnimOwnerObject() override { return this; }
	virtual bool IsAnimObjectValid() const override { return IsValid(this); }
	virtual void ApplyCoreAnim(float CurrentAlpha) override { NativeCoreAnim(CurrentAlpha); }
	virtual void InvalidateAnimPaint() override;
	virtual void BroadcastAnimFinished(EUIAnimDirection FinishedDirection) override { OnAnimFinished.Broadcast(FinishedDirection); }
	//~ End IUIAnimPlayableInterface

	//~ Convenience Blueprint Wrappers
	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	void PlayAnim(EUIAnimDirection RequestedDirection = EUIAnimDirection::Forward, bool bInLooping = false, bool bInPingPong = false)
	{
		AnimEngine.Play(*this, RequestedDirection, bInLooping, bInPingPong);
	}

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	void PauseAnim() { AnimEngine.Pause(*this); }

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	void ReverseAnim() { AnimEngine.Reverse(*this); }

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	void HotSwapAnim(EUIAnimHotSwapTimePolicy TimePolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime, float CustomDuration = 0.0f)
	{
		AnimEngine.HotSwap(*this, TimePolicy, CustomDuration);
	}

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	void ForceAnim(bool bInIsForced, EUIAnimDirection RequestedDirection = EUIAnimDirection::Forward)
	{
		AnimEngine.Force(*this, bInIsForced, RequestedDirection);
	}

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	void ResetAndPlayForward() { AnimEngine.ResetAndPlayForward(*this); }

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	void SnapToState(EUIAnimDirection StateDirection) { AnimEngine.SnapToState(*this, StateDirection); }

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Config")
	void UpdateBaseConfig(const FUIAnimBaseConfig& NewBaseConfig, bool bHotSwapIfPlaying = true)
	{
		AnimEngine.UpdateBaseConfig(*this, NewBaseConfig, bHotSwapIfPlaying);
	}

	//~ State Getters
	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	FORCEINLINE float GetAlpha() const { return AnimEngine.CurrentSegmentAlpha; }

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	FORCEINLINE float GetLogicalTimelinePos() const { return AnimEngine.LogicalTimelinePos; }

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	FORCEINLINE bool GetIsAnimPlaying() const { return AnimEngine.bIsAnimPlaying; }

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	FORCEINLINE EUIAnimDirection GetAnimPlayingDirection() const { return AnimEngine.TargetDirection; }

	/** Broadcast when a non-looping animation reaches its target state. */
	UPROPERTY(BlueprintAssignable, Category = "UI Anim|Events")
	FOnUIAnimFinishedSignature OnAnimFinished;

protected:
	/** Applies current interpolated values to child widgets. Override in C++ or Blueprint subclasses. */
	virtual void NativeCoreAnim(float CurrentAlpha) { BP_CoreAnim(CurrentAlpha); }

	/** Blueprint hook for applying interpolated values in Blueprint subclasses. */
	UFUNCTION(BlueprintImplementableEvent, Category = "UI Anim|Core", meta = (DisplayName = "Core Anim"))
	void BP_CoreAnim(float CurrentAlpha);

	/** Evaluates whether mouse hover events should trigger automatic playback. */
	UFUNCTION(BlueprintNativeEvent, Category = "UI Anim|Hover")
	bool CheckIsPlayHover(const FPointerEvent& MouseEvent) const;
	virtual bool CheckIsPlayHover_Implementation(const FPointerEvent& MouseEvent) const { return AnimBaseConfig.bIsHoverAnim; }

protected:
	/** Core timing, curve, and hover configuration. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Anim Config")
	FUIAnimBaseConfig AnimBaseConfig;

	FUIAnimEngine AnimEngine;
};
