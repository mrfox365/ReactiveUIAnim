// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AnimMaterialSizeLibrary.generated.h"

class UWidget;
class UMaterialInstanceDynamic;

/**
 * Blueprint & C++ helpers for automatic widget local-size synchronization into dynamic UI materials.
 * Works seamlessly in both Runtime (PIE/Packaged) and UMG Designer (Design Time).
 */
UCLASS()
class REACTIVEUIANIM_API UAnimMaterialSizeLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Configures a supported widget (UImage, UBorder, URetainerBox) to automatically push its local
	 * width/height into its dynamic UI material in both Runtime and UMG Designer.
	 */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Material Size")
	static bool SetupWidgetMaterialSize(
		UWidget* Widget,
		FName WidthParameter = TEXT("WidgetSize_X"),
		FName HeightParameter = TEXT("WidgetSize_Y"),
		float UpdateInterval = 0.05f
	);

	/**
	 * Configures any widget with an explicit Material Instance Dynamic to receive automatic size updates.
	 */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Material Size")
	static bool SetupWidgetMaterialSizeWithMID(
		UWidget* Widget,
		UMaterialInstanceDynamic* ExplicitMID,
		FName WidthParameter = TEXT("WidgetSize_X"),
		FName HeightParameter = TEXT("WidgetSize_Y"),
		float UpdateInterval = 0.05f
	);

	/** Stops automatic material size updates for the specified widget. */
	UFUNCTION(BlueprintCallable, Category = "Reactive UI|Material Size")
	static void StopWidgetMaterialSize(UWidget* Widget);
};
