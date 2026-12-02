// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "UIAnimSubsystem.h"
#include "UIAnimBlueprintLibrary.generated.h"

/**
 * Unified Blueprint API for controlling any widget implementing IUIAnimPlayableInterface,
 * plus pure value getters for reading Current animated values inside Blueprint graphs.
 */
UCLASS()
class REACTIVEUIANIM_API UUIAnimBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	//~ Playback Control
	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	static void PlayUIAnim(
		TScriptInterface<IUIAnimPlayableInterface> Target,
		EUIAnimDirection RequestedDirection = EUIAnimDirection::Forward,
		bool bInLooping = false,
		bool bInPingPong = false
	);

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	static void PauseUIAnim(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	static void ReverseUIAnim(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	static void HotSwapUIAnim(
		TScriptInterface<IUIAnimPlayableInterface> Target,
		EUIAnimHotSwapTimePolicy TimePolicy = EUIAnimHotSwapTimePolicy::KeepRemainingTime,
		float CustomDuration = 0.0f
	);

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	static void ForceUIAnim(
		TScriptInterface<IUIAnimPlayableInterface> Target,
		bool bInIsForced,
		EUIAnimDirection RequestedDirection = EUIAnimDirection::Forward
	);

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	static void ResetAndPlayUIAnimForward(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Control")
	static void SnapUIAnimToState(
		TScriptInterface<IUIAnimPlayableInterface> Target,
		EUIAnimDirection StateDirection
	);

	UFUNCTION(BlueprintCallable, Category = "UI Anim|Config")
	static void UpdateUIAnimBaseConfig(
		TScriptInterface<IUIAnimPlayableInterface> Target,
		const FUIAnimBaseConfig& NewBaseConfig,
		bool bHotSwapIfPlaying = true
	);

	//~ State Getters
	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	static float GetUIAnimAlpha(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	static float GetUIAnimLogicalTimelinePos(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	static bool GetUIAnimIsPlaying(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	static EUIAnimDirection GetUIAnimDirection(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	static bool GetUIAnimIsForced(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	static float GetUIAnimCurrentTime(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	static bool GetUIAnimIsLooping(TScriptInterface<IUIAnimPlayableInterface> Target);

	UFUNCTION(BlueprintPure, Category = "UI Anim|Getters")
	static bool GetUIAnimIsPingPong(TScriptInterface<IUIAnimPlayableInterface> Target);

	//~ Current Parameter Value Getters (for Blueprint subclasses of UUIAnimWidgetBase)
	UFUNCTION(BlueprintPure, Category = "UI Anim|Values", meta = (DisplayName = "Get Current Color"))
	static FLinearColor GetCurrentColor(const FUIAnimLinearColor& Param) { return Param.GetCurrent(); }

	UFUNCTION(BlueprintPure, Category = "UI Anim|Values", meta = (DisplayName = "Get Current Float"))
	static float GetCurrentFloat(const FUIAnimFloat& Param) { return Param.GetCurrent(); }

	UFUNCTION(BlueprintPure, Category = "UI Anim|Values", meta = (DisplayName = "Get Current Vector2D"))
	static FVector2D GetCurrentVector2D(const FUIAnimVector2D& Param) { return Param.GetCurrent(); }

	UFUNCTION(BlueprintPure, Category = "UI Anim|Values", meta = (DisplayName = "Get Current Vector4"))
	static FVector4 GetCurrentVector4(const FUIAnimVector4& Param) { return Param.GetCurrent(); }

	UFUNCTION(BlueprintPure, Category = "UI Anim|Values", meta = (DisplayName = "Get Current Widget Transform"))
	static FWidgetTransform GetCurrentWidgetTransform(const FUIAnimWidgetTransform& Param) { return Param.GetCurrent(); }
};
