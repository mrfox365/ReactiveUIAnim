// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/Interface.h"
#include "UIAnimTypes.h"
#include "UIAnimSubsystem.generated.h"

class UUIAnimThemeDataAsset;

UINTERFACE(MinimalAPI, BlueprintType, meta = (CannotImplementInterfaceInBlueprint))
class UUIAnimPlayableInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Unified interface implemented by any procedural animated widget (UUIAnimWidgetBase, UUIAnimBorderWidget, etc.).
 * Enables UUIAnimSubsystem batching, FUIAnimEngine state management, UUIAnimBlueprintLibrary nodes,
 * Theme DataAsset synchronization, and ReactiveUIAnimEditor Timeline tooling.
 */
class REACTIVEUIANIM_API IUIAnimPlayableInterface
{
	GENERATED_BODY()

public:
	/** Returns the widget's embedded animation engine instance. */
	virtual FUIAnimEngine& GetAnimEngine() = 0;
	virtual const FUIAnimEngine& GetAnimEngine() const = 0;

	/** Returns the widget's timing, curve, and hover configuration. */
	virtual FUIAnimBaseConfig& GetAnimBaseConfig() = 0;
	virtual const FUIAnimBaseConfig& GetAnimBaseConfig() const = 0;

	/** Returns the underlying UObject for reflection discovery and world context lookup. */
	virtual UObject* GetAnimOwnerObject() = 0;

	/** Returns whether this widget runs as a [0..1] Timeline or a Continuous Simulation. */
	virtual EUIAnimMode GetAnimMode() const { return EUIAnimMode::Timeline; }

	/** Returns the continuous simulation controller if GetAnimMode() == ContinuousSimulation. */
	virtual FUIAnimSimulationController* GetSimulationController() { return nullptr; }
	virtual const FUIAnimSimulationController* GetSimulationController() const { return nullptr; }

	/** Resets/reseeds a continuous simulation (NewSeed == 0 picks a fresh random seed). */
	virtual void ResetSimulation(int32 NewSeed = 0) {}

	/** Returns whether the underlying UObject is valid and alive. */
	virtual bool IsAnimObjectValid() const = 0;

	/** Applies current interpolated values to Slate/UMG components on the Game Thread. */
	virtual void ApplyCoreAnim(float CurrentAlpha) = 0;

	/**
	 * Virtual hook for baking all discovered parameters at segment start or during HotSwap.
	 * Works automatically out of the box via FUIAnimEngine; override only for custom parameter logic.
	 */
	virtual void OnBakeAnimParams(bool bTargetIsAnimated, bool bCaptureCurrentAsStart)
	{
		GetAnimEngine().BakeAllDiscoveredParams(bTargetIsAnimated, bCaptureCurrentAsStart);
	}

	/** Optional hook to invalidate Slate paint after visuals are updated. */
	virtual void InvalidateAnimPaint() {}

	/** Optional hook to broadcast a BlueprintAssignable OnAnimFinished delegate on the widget. */
	virtual void BroadcastAnimFinished(EUIAnimDirection FinishedDirection) {}

	/** Optional hook called when a UUIAnimThemeDataAsset or Project Settings Default Theme changes. */
	virtual void RefreshFromTheme() {}

	/** Optional hook called by the Details Panel "Copy Theme -> Custom" button to detach and customize locally. */
	virtual void CopyActiveThemeToLocal() {}

	/** Returns the currently active Theme DataAsset resolved for this widget (or nullptr if none / CustomLocal). */
	virtual UUIAnimThemeDataAsset* GetResolvedThemeAsset() const { return nullptr; }

	/** Phase 1: Pure mathematical interpolation safe for worker threads. */
	virtual void EvaluateAnimMath_WorkerThread(float DeltaTime)
	{
		GetAnimEngine().EvaluateMath_WorkerThread(DeltaTime);
	}

	/** Phase 2: Visual application and state advancement on the Game Thread. Returns true if still playing. */
	virtual bool ApplyAnimVisuals_GameThread()
	{
		return GetAnimEngine().ApplyAndAdvanceState_GameThread(*this);
	}
};

/**
 * Central world subsystem managing active procedural UI animations.
 * Uses GC-safe TWeakObjectPtr entries to prevent dangling pointer dereferences across level loads or BP recompiles.
 * Dispatches mathematical evaluation across worker threads via ParallelFor when the active batch size
 * reaches ParallelEvaluationThreshold, followed by immediate synchronous Slate application on the Game Thread.
 * Also provides an editor ticker for live animation previews inside the UMG Widget Designer.
 */
UCLASS()
class REACTIVEUIANIM_API UUIAnimSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	struct FActiveAnimEntry
	{
		TWeakObjectPtr<UObject> OwnerWeak;
		IUIAnimPlayableInterface* Interface = nullptr;

		bool operator==(const IUIAnimPlayableInterface* Other) const { return Interface == Other; }
	};

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	//~ Begin FTickableGameObject Interface
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return ActiveAnimations.Num() > 0; }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual bool IsTickableInEditor() const override { return true; }
	//~ End FTickableGameObject Interface

	/** Registers an animated instance with the runtime subsystem or editor designer preview ticker. */
	static void RegisterAnimInstance(UObject* WorldContextObject, IUIAnimPlayableInterface* AnimInstance);

	/** Unregisters an animated instance from both runtime and editor preview queues. */
	static void UnregisterAnimInstance(UObject* WorldContextObject, IUIAnimPlayableInterface* AnimInstance);

	/** Returns the number of currently active animations in this world. */
	UFUNCTION(BlueprintPure, Category = "Reactive UI|Subsystem")
	int32 GetActiveAnimCount() const { return ActiveAnimations.Num(); }

private:
	/** Flat array of GC-safe active animation entries for cache-coherent iteration. */
	TArray<FActiveAnimEntry> ActiveAnimations;
};
