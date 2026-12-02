// Copyright Epic Games, Inc. All Rights Reserved.

#include "UIAnimBlueprintLibrary.h"

void UUIAnimBlueprintLibrary::PlayUIAnim(
	TScriptInterface<IUIAnimPlayableInterface> Target,
	EUIAnimDirection RequestedDirection,
	bool bInLooping,
	bool bInPingPong)
{
	if (IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		Anim->GetAnimEngine().Play(*Anim, RequestedDirection, bInLooping, bInPingPong);
	}
}

void UUIAnimBlueprintLibrary::PauseUIAnim(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		Anim->GetAnimEngine().Pause(*Anim);
	}
}

void UUIAnimBlueprintLibrary::ReverseUIAnim(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		Anim->GetAnimEngine().Reverse(*Anim);
	}
}

void UUIAnimBlueprintLibrary::HotSwapUIAnim(
	TScriptInterface<IUIAnimPlayableInterface> Target,
	EUIAnimHotSwapTimePolicy TimePolicy,
	float CustomDuration)
{
	if (IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		Anim->GetAnimEngine().HotSwap(*Anim, TimePolicy, CustomDuration);
	}
}

void UUIAnimBlueprintLibrary::ForceUIAnim(
	TScriptInterface<IUIAnimPlayableInterface> Target,
	bool bInIsForced,
	EUIAnimDirection RequestedDirection)
{
	if (IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		Anim->GetAnimEngine().Force(*Anim, bInIsForced, RequestedDirection);
	}
}

void UUIAnimBlueprintLibrary::ResetAndPlayUIAnimForward(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		Anim->GetAnimEngine().ResetAndPlayForward(*Anim);
	}
}

void UUIAnimBlueprintLibrary::SnapUIAnimToState(
	TScriptInterface<IUIAnimPlayableInterface> Target,
	EUIAnimDirection StateDirection)
{
	if (IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		Anim->GetAnimEngine().SnapToState(*Anim, StateDirection);
	}
}

void UUIAnimBlueprintLibrary::UpdateUIAnimBaseConfig(
	TScriptInterface<IUIAnimPlayableInterface> Target,
	const FUIAnimBaseConfig& NewBaseConfig,
	bool bHotSwapIfPlaying)
{
	if (IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		Anim->GetAnimEngine().UpdateBaseConfig(*Anim, NewBaseConfig, bHotSwapIfPlaying);
	}
}

float UUIAnimBlueprintLibrary::GetUIAnimAlpha(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (const IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		return Anim->GetAnimEngine().CurrentSegmentAlpha;
	}
	return 0.0f;
}

float UUIAnimBlueprintLibrary::GetUIAnimLogicalTimelinePos(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (const IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		return Anim->GetAnimEngine().LogicalTimelinePos;
	}
	return 0.0f;
}

bool UUIAnimBlueprintLibrary::GetUIAnimIsPlaying(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (const IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		return Anim->GetAnimEngine().bIsAnimPlaying;
	}
	return false;
}

EUIAnimDirection UUIAnimBlueprintLibrary::GetUIAnimDirection(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (const IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		return Anim->GetAnimEngine().TargetDirection;
	}
	return EUIAnimDirection::Forward;
}

bool UUIAnimBlueprintLibrary::GetUIAnimIsForced(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (const IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		return Anim->GetAnimEngine().bIsAnimForced;
	}
	return false;
}

float UUIAnimBlueprintLibrary::GetUIAnimCurrentTime(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (const IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		return Anim->GetAnimEngine().SegmentElapsedTime;
	}
	return 0.0f;
}

bool UUIAnimBlueprintLibrary::GetUIAnimIsLooping(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (const IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		return Anim->GetAnimEngine().bIsLooping;
	}
	return false;
}

bool UUIAnimBlueprintLibrary::GetUIAnimIsPingPong(TScriptInterface<IUIAnimPlayableInterface> Target)
{
	if (const IUIAnimPlayableInterface* Anim = Target.GetInterface())
	{
		return Anim->GetAnimEngine().bIsPingPong;
	}
	return false;
}
