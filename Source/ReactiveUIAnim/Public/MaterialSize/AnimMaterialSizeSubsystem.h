// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AnimMaterialSizeSubsystem.generated.h"

class UWidget;

/**
 * Manages dynamic UI materials whose shader parameters depend on widget local geometry.
 * Automatically updates scalar width/height parameters (default: WidgetSize_X, WidgetSize_Y)
 * in BOTH Runtime (via UGameInstanceSubsystem) and UMG Designer (via a lightweight design-time ticker),
 * eliminating the need for OnPaint hacks or multi-tick Blueprint delays.
 *
 * Supported widgets: UImage, UBorder, URetainerBox, or any widget with an explicit MID.
 */
UCLASS()
class REACTIVEUIANIM_API UAnimMaterialSizeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Registers a widget for automatic material size synchronization (Runtime & Design-Time). */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Material Size")
	bool RegisterWidget(
		UWidget* Widget,
		FName WidthParameter = TEXT("WidgetSize_X"),
		FName HeightParameter = TEXT("WidgetSize_Y"),
		float UpdateInterval = 0.05f
	);

	/** Registers a widget with an explicit Material Instance Dynamic (for custom/composite widgets). */
	bool RegisterWidgetWithMID(
		UWidget* Widget,
		UMaterialInstanceDynamic* ExplicitMID,
		FName WidthParameter = TEXT("WidgetSize_X"),
		FName HeightParameter = TEXT("WidgetSize_Y"),
		float UpdateInterval = 0.05f
	);

	/** Unregisters a widget from automatic size updates. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Material Size")
	void UnregisterWidget(UWidget* Widget);

	/** Resolves or creates a dynamic UI material instance from UImage, UBorder, or URetainerBox. */
	static UMaterialInstanceDynamic* GetOrCreateUIMaterial(UWidget* Widget);

	/** Registers a widget in the global design-time ticker (used automatically when GameInstance is unavailable in UMG Designer). */
	static bool RegisterDesignTimeWidget(
		UWidget* Widget,
		UMaterialInstanceDynamic* ExplicitMID,
		FName WidthParameter,
		FName HeightParameter,
		float UpdateInterval
	);

	/** Unregisters a widget from the global design-time ticker. */
	static void UnregisterDesignTimeWidget(UWidget* Widget);

	/** Shared helper: reads valid local size from CachedGeometry or DesiredSize and pushes to MID. */
	static bool ApplySizeToMID(
		UWidget* Widget,
		UMaterialInstanceDynamic* MID,
		FName WidthParameter,
		FName HeightParameter,
		FVector2D& InOutLastSize
	);

private:
	struct FWidgetSizeEntry
	{
		TWeakObjectPtr<UWidget> Widget;
		TWeakObjectPtr<UMaterialInstanceDynamic> Material;
		FName WidthParameter;
		FName HeightParameter;
		FVector2D LastSize = FVector2D(-1.0, -1.0);
		float UpdateInterval = 0.05f;
		float ElapsedTime = 0.0f;
	};

	TArray<FWidgetSizeEntry> Entries;
	FTSTicker::FDelegateHandle TickerHandle;

	void StartTickerIfNeeded();
	void StopTicker();
	bool Tick(float DeltaTime);
	bool UpdateEntry(FWidgetSizeEntry& Entry);
};
