// Copyright Epic Games, Inc. All Rights Reserved.

#include "UIAnimSubsystem.h"
#include "UIAnimSettings.h"
#include "Async/ParallelFor.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Components/PanelWidget.h"
#include "Blueprint/UserWidget.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> CVarUIAnimParallelThreshold(
	TEXT("UIAnim.ParallelThreshold"),
	64,
	TEXT("Minimum number of simultaneous UI animations required to dispatch math evaluation to Worker Threads via ParallelFor."),
	ECVF_Default
);

namespace UIAnimPreviewInternal
{
	/**
	 * Lightweight core ticker used exclusively for UMG Designer preview playback when no Game World is active.
	 */
	class FDesignerPreviewTicker
	{
	public:
		static FDesignerPreviewTicker& Get()
		{
			static FDesignerPreviewTicker Instance;
			return Instance;
		}

		void Register(UObject* OwnerObj, IUIAnimPlayableInterface* Instance)
		{
			if (!IsValid(OwnerObj) || !Instance)
			{
				return;
			}

			const bool bAlreadyPresent = PreviewInstances.ContainsByPredicate([Instance](const UUIAnimSubsystem::FActiveAnimEntry& E)
			{
				return E.Interface == Instance;
			});
			if (!bAlreadyPresent)
			{
				PreviewInstances.Add({ OwnerObj, Instance });
			}
			if (!TickerHandle.IsValid())
			{
				TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
					FTickerDelegate::CreateRaw(this, &FDesignerPreviewTicker::TickPreview),
					0.0f
				);
			}
		}

		void Unregister(IUIAnimPlayableInterface* Instance)
		{
			PreviewInstances.RemoveAllSwap([Instance](const UUIAnimSubsystem::FActiveAnimEntry& E)
			{
				return !E.OwnerWeak.IsValid() || E.Interface == Instance;
			}, EAllowShrinking::No);
			if (PreviewInstances.Num() == 0 && TickerHandle.IsValid())
			{
				FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
				TickerHandle.Reset();
			}
		}

	private:
		bool TickPreview(float DeltaTime)
		{
			const float ClampedDelta = FMath::Clamp(DeltaTime, 0.0f, 0.1f);

			for (int32 i = PreviewInstances.Num() - 1; i >= 0; --i)
			{
				const UUIAnimSubsystem::FActiveAnimEntry Entry = PreviewInstances[i];
				if (!Entry.OwnerWeak.IsValid() || !Entry.Interface || !Entry.Interface->IsAnimObjectValid())
				{
					PreviewInstances.RemoveAtSwap(i, 1, EAllowShrinking::No);
					continue;
				}

				Entry.Interface->EvaluateAnimMath_WorkerThread(ClampedDelta);
				if (!Entry.OwnerWeak.IsValid() || !Entry.Interface->ApplyAnimVisuals_GameThread())
				{
					PreviewInstances.RemoveAtSwap(i, 1, EAllowShrinking::No);
				}
			}

			if (PreviewInstances.Num() == 0)
			{
				TickerHandle.Reset();
				return false;
			}
			return true;
		}

		TArray<UUIAnimSubsystem::FActiveAnimEntry> PreviewInstances;
		FTSTicker::FDelegateHandle TickerHandle;
	};
}

// =========================================================================================
// FUIAnimEngine Implementation
// =========================================================================================

void FUIAnimEngine::InitializeForOwner(IUIAnimPlayableInterface& Owner)
{
	DiscoverParams(Owner.GetAnimOwnerObject());
	MasterCurveLUT.BakeFromCurve(Owner.GetAnimBaseConfig().AnimCurve);
}

void FUIAnimEngine::DiscoverParams(UObject* OwnerObject)
{
	DiscoveredParams.Reset();
	if (OwnerObject)
	{
		DiscoverParamsRecursive(OwnerObject->GetClass(), OwnerObject);
		bParamsDiscovered = true;
	}
}

void FUIAnimEngine::DiscoverParamsRecursive(const UStruct* StructDef, void* StructMemoryPtr)
{
	if (!StructDef || !StructMemoryPtr)
	{
		return;
	}

	const UScriptStruct* BaseParamStruct = FUIAnimParamBase::StaticStruct();

	for (TFieldIterator<FProperty> PropIt(StructDef, EFieldIterationFlags::IncludeSuper); PropIt; ++PropIt)
	{
		const FStructProperty* StructProp = CastField<FStructProperty>(*PropIt);
		if (!StructProp || !StructProp->Struct)
		{
			continue;
		}

		for (int32 ArrayIdx = 0; ArrayIdx < StructProp->ArrayDim; ++ArrayIdx)
		{
			void* FieldPtr = StructProp->ContainerPtrToValuePtr<void>(StructMemoryPtr, ArrayIdx);

			if (StructProp->Struct->IsChildOf(BaseParamStruct))
			{
				DiscoveredParams.AddUnique(static_cast<FUIAnimParamBase*>(FieldPtr));
			}
			else if (StructProp->Struct != FUIAnimCurveLUT::StaticStruct() &&
			         StructProp->Struct != FUIAnimBaseConfig::StaticStruct())
			{
				DiscoverParamsRecursive(StructProp->Struct, FieldPtr);
			}
		}
	}
}

void FUIAnimEngine::BakeAllDiscoveredParams(bool bTargetIsAnimated, bool bCaptureCurrentAsStart)
{
	for (FUIAnimParamBase* Param : DiscoveredParams)
	{
		Param->BakeForwardTransition(bTargetIsAnimated, bCaptureCurrentAsStart);
	}
}

void FUIAnimEngine::SnapParamsToState(bool bToAnimatedState)
{
	TargetDirection = bToAnimatedState ? EUIAnimDirection::Forward : EUIAnimDirection::Reverse;
	LogicalTimelinePos = bToAnimatedState ? 1.0f : 0.0f;
	CurrentSegmentAlpha = bToAnimatedState ? 1.0f : 0.0f;

	for (FUIAnimParamBase* Param : DiscoveredParams)
	{
		Param->SnapToState(bToAnimatedState);
	}
}

void FUIAnimEngine::BakeForwardSegment(
	IUIAnimPlayableInterface& Owner,
	float StartLogicalPos,
	float EndLogicalPos,
	bool bTargetIsAnimated,
	bool bCaptureCurrentAsStart,
	float ExplicitDuration)
{
	const FUIAnimBaseConfig& BaseConfig = Owner.GetAnimBaseConfig();

	SegmentStartLogicalPos = FMath::Clamp(StartLogicalPos, 0.0f, 1.0f);
	SegmentEndLogicalPos = FMath::Clamp(EndLogicalPos, 0.0f, 1.0f);
	LogicalTimelinePos = SegmentStartLogicalPos;

	if (ExplicitDuration > 0.0f)
	{
		ActiveSegmentDuration = ExplicitDuration;
	}
	else
	{
		const float LogicalSpan = FMath::Max(FMath::Abs(SegmentEndLogicalPos - SegmentStartLogicalPos), 0.001f);
		ActiveSegmentDuration = FMath::Max(BaseConfig.AnimDuration * LogicalSpan, 0.001f);
	}

	SegmentElapsedTime = 0.0f;
	CurrentSegmentAlpha = 0.0f;
	bSegmentReachedEnd = false;

	ActiveSegmentLUT.BakeSegmentFromMaster(MasterCurveLUT, SegmentStartLogicalPos, SegmentEndLogicalPos);
	Owner.OnBakeAnimParams(bTargetIsAnimated, bCaptureCurrentAsStart);
}

void FUIAnimEngine::Play(
	IUIAnimPlayableInterface& Owner,
	EUIAnimDirection RequestedDirection,
	bool bInLooping,
	bool bInPingPong)
{
	if (bIsAnimForced)
	{
		return;
	}

	if (!bParamsDiscovered)
	{
		InitializeForOwner(Owner);
	}

	bIsLooping = bInLooping;
	bIsPingPong = bInPingPong;

	const bool bWantAnimated = (RequestedDirection == EUIAnimDirection::Forward);
	const float DesiredEndLogicalPos = bWantAnimated ? 1.0f : 0.0f;

	if (bIsAnimPlaying && TargetDirection == RequestedDirection)
	{
		return;
	}

	TargetDirection = RequestedDirection;

	float StartPos = LogicalTimelinePos;
	bool bCaptureCurrent = true;

	if (FMath::IsNearlyEqual(StartPos, DesiredEndLogicalPos, KINDA_SMALL_NUMBER))
	{
		if (bIsLooping || bIsPingPong)
		{
			StartPos = bWantAnimated ? 0.0f : 1.0f;
			bCaptureCurrent = false;
		}
		else
		{
			SnapToState(Owner, RequestedDirection);
			return;
		}
	}

	BakeForwardSegment(Owner, StartPos, DesiredEndLogicalPos, bWantAnimated, bCaptureCurrent);
	SetActive(Owner, true);
}

void FUIAnimEngine::Pause(IUIAnimPlayableInterface& Owner)
{
	SetActive(Owner, false);
}

void FUIAnimEngine::Reverse(IUIAnimPlayableInterface& Owner)
{
	const EUIAnimDirection NewDirection = (TargetDirection == EUIAnimDirection::Forward)
		? EUIAnimDirection::Reverse
		: EUIAnimDirection::Forward;

	Play(Owner, NewDirection, bIsLooping, bIsPingPong);
}

void FUIAnimEngine::HotSwap(
	IUIAnimPlayableInterface& Owner,
	EUIAnimHotSwapTimePolicy TimePolicy,
	float CustomDuration)
{
	if (!bIsAnimPlaying)
	{
		return;
	}

	if (!bParamsDiscovered)
	{
		InitializeForOwner(Owner);
	}

	const FUIAnimBaseConfig& BaseConfig = Owner.GetAnimBaseConfig();
	MasterCurveLUT.BakeFromCurve(BaseConfig.AnimCurve);
	const bool bTargetIsAnimated = (TargetDirection == EUIAnimDirection::Forward);
	const float DesiredEndPos = bTargetIsAnimated ? 1.0f : 0.0f;

	float NewSegmentDuration = BaseConfig.AnimDuration;

	switch (TimePolicy)
	{
	case EUIAnimHotSwapTimePolicy::KeepRemainingTime:
		NewSegmentDuration = FMath::Max(ActiveSegmentDuration - SegmentElapsedTime, 0.001f);
		break;

	case EUIAnimHotSwapTimePolicy::ProportionalToTimeline:
		{
			const float RemainingSpan = FMath::Abs(DesiredEndPos - LogicalTimelinePos);
			NewSegmentDuration = (RemainingSpan > KINDA_SMALL_NUMBER)
				? (BaseConfig.AnimDuration * RemainingSpan)
				: BaseConfig.AnimDuration;
		}
		break;

	case EUIAnimHotSwapTimePolicy::FullDuration:
		NewSegmentDuration = BaseConfig.AnimDuration;
		break;

	case EUIAnimHotSwapTimePolicy::CustomDuration:
		NewSegmentDuration = FMath::Max(CustomDuration, 0.001f);
		break;
	}

	const float EffectiveStartPos = FMath::IsNearlyEqual(LogicalTimelinePos, DesiredEndPos, KINDA_SMALL_NUMBER)
		? (bTargetIsAnimated ? 0.0f : 1.0f)
		: LogicalTimelinePos;

	BakeForwardSegment(Owner, EffectiveStartPos, DesiredEndPos, bTargetIsAnimated, /*bCaptureCurrentAsStart=*/ true, NewSegmentDuration);
}

void FUIAnimEngine::Force(IUIAnimPlayableInterface& Owner, bool bInIsForced, EUIAnimDirection RequestedDirection)
{
	bIsAnimForced = false;
	Play(Owner, RequestedDirection, false, false);
	bIsAnimForced = bInIsForced;
}

void FUIAnimEngine::ResetAndPlayForward(IUIAnimPlayableInterface& Owner)
{
	if (!bParamsDiscovered)
	{
		InitializeForOwner(Owner);
	}

	bIsAnimForced = false;
	SnapParamsToState(false);
	BakeForwardSegment(Owner, 0.0f, 1.0f, /*bTargetIsAnimated=*/ true, /*bCaptureCurrentAsStart=*/ false);
	SetActive(Owner, true);
}

void FUIAnimEngine::SnapToState(IUIAnimPlayableInterface& Owner, EUIAnimDirection StateDirection)
{
	SetActive(Owner, false);

	if (!bParamsDiscovered)
	{
		InitializeForOwner(Owner);
	}

	const bool bAnimatedState = (StateDirection == EUIAnimDirection::Forward);
	SnapParamsToState(bAnimatedState);
	Owner.ApplyCoreAnim(CurrentSegmentAlpha);
	Owner.InvalidateAnimPaint();
}

void FUIAnimEngine::UpdateBaseConfig(
	IUIAnimPlayableInterface& Owner,
	const FUIAnimBaseConfig& NewBaseConfig,
	bool bHotSwapIfPlaying,
	EUIAnimHotSwapTimePolicy Policy)
{
	Owner.GetAnimBaseConfig() = NewBaseConfig;
	MasterCurveLUT.BakeFromCurve(NewBaseConfig.AnimCurve);

	if (bIsAnimPlaying && bHotSwapIfPlaying)
	{
		HotSwap(Owner, Policy);
	}
}

void FUIAnimEngine::RefreshOrHotSwap(IUIAnimPlayableInterface& Owner, EUIAnimHotSwapTimePolicy Policy)
{
	if (bIsAnimPlaying)
	{
		HotSwap(Owner, Policy);
	}
	else
	{
		const bool bRestAtAnimated = (LogicalTimelinePos >= 0.5f);
		SnapParamsToState(bRestAtAnimated);
		Owner.ApplyCoreAnim(CurrentSegmentAlpha);
		Owner.InvalidateAnimPaint();
	}
}

void FUIAnimEngine::SetActive(IUIAnimPlayableInterface& Owner, bool bNewActiveState)
{
	if (bIsAnimPlaying == bNewActiveState)
	{
		return;
	}

	bIsAnimPlaying = bNewActiveState;

	if (bIsAnimPlaying)
	{
		UUIAnimSubsystem::RegisterAnimInstance(Owner.GetAnimOwnerObject(), &Owner);
	}
	else
	{
		UUIAnimSubsystem::UnregisterAnimInstance(Owner.GetAnimOwnerObject(), &Owner);
	}
}

void FUIAnimEngine::ScrubToLogicalPosition(IUIAnimPlayableInterface& Owner, float InLogicalPos)
{
	if (!bParamsDiscovered)
	{
		InitializeForOwner(Owner);
	}

	SetActive(Owner, false);

	LogicalTimelinePos = FMath::Clamp(InLogicalPos, 0.0f, 1.0f);
	CurrentSegmentAlpha = MasterCurveLUT.Sample(LogicalTimelinePos);

	for (FUIAnimParamBase* Param : DiscoveredParams)
	{
		Param->BakeForwardTransition(/*bTargetIsAnimated=*/ true, /*bCaptureCurrentAsStart=*/ false);
		Param->EvaluateForward(CurrentSegmentAlpha);
	}

	Owner.ApplyCoreAnim(CurrentSegmentAlpha);
	Owner.InvalidateAnimPaint();
}

void FUIAnimEngine::EvaluateMath_WorkerThread(float DeltaTime)
{
	if (!bIsAnimPlaying)
	{
		return;
	}

	SegmentElapsedTime += DeltaTime;

	float NormalizedProgress = 1.0f;
	if (SegmentElapsedTime >= ActiveSegmentDuration)
	{
		SegmentElapsedTime = ActiveSegmentDuration;
		NormalizedProgress = 1.0f;
		bSegmentReachedEnd = true;
	}
	else if (ActiveSegmentDuration > KINDA_SMALL_NUMBER)
	{
		NormalizedProgress = SegmentElapsedTime / ActiveSegmentDuration;
	}

	LogicalTimelinePos = FMath::Lerp(SegmentStartLogicalPos, SegmentEndLogicalPos, NormalizedProgress);
	CurrentSegmentAlpha = ActiveSegmentLUT.Sample(NormalizedProgress);

	for (FUIAnimParamBase* Param : DiscoveredParams)
	{
		Param->EvaluateForward(CurrentSegmentAlpha);
	}
}

bool FUIAnimEngine::ApplyAndAdvanceState_GameThread(IUIAnimPlayableInterface& Owner)
{
	if (!bIsAnimPlaying)
	{
		return false;
	}

	Owner.ApplyCoreAnim(CurrentSegmentAlpha);
	Owner.InvalidateAnimPaint();

	if (!bSegmentReachedEnd)
	{
		return true;
	}

	if (bIsPingPong)
	{
		TargetDirection = (TargetDirection == EUIAnimDirection::Forward)
			? EUIAnimDirection::Reverse
			: EUIAnimDirection::Forward;

		const bool bNextIsAnimated = (TargetDirection == EUIAnimDirection::Forward);
		const float NextStart = bNextIsAnimated ? 0.0f : 1.0f;
		const float NextEnd = bNextIsAnimated ? 1.0f : 0.0f;

		if (!bIsLooping)
		{
			bIsPingPong = false;
		}

		BakeForwardSegment(Owner, NextStart, NextEnd, bNextIsAnimated, /*bCaptureCurrentAsStart=*/ true);
		return true;
	}

	if (bIsLooping)
	{
		const bool bTargetIsAnimated = (TargetDirection == EUIAnimDirection::Forward);
		const float LoopStart = bTargetIsAnimated ? 0.0f : 1.0f;
		const float LoopEnd = bTargetIsAnimated ? 1.0f : 0.0f;

		for (FUIAnimParamBase* Param : DiscoveredParams)
		{
			Param->SnapToState(!bTargetIsAnimated);
		}

		BakeForwardSegment(Owner, LoopStart, LoopEnd, bTargetIsAnimated, /*bCaptureCurrentAsStart=*/ false);
		return true;
	}

	bIsAnimPlaying = false;
	bSegmentReachedEnd = false;
	Owner.BroadcastAnimFinished(TargetDirection);
	// Return bIsAnimPlaying so chained animations started inside OnAnimFinished stay registered
	return bIsAnimPlaying;
}


static void PropagateHoverOcclusionToAncestors(UObject* ChildObject, bool bOccluded)
{
	UWidget* CurrentWidget = Cast<UWidget>(ChildObject);
	TSet<UObject*> Visited;
	Visited.Add(ChildObject);

	while (CurrentWidget)
	{
		UWidget* NextParent = CurrentWidget->GetParent();
		if (!NextParent)
		{
			// Also traverse out of a UUserWidget into its owning UUserWidget if nested
			if (UObject* OuterTree = CurrentWidget->GetOuter())
			{
				NextParent = Cast<UUserWidget>(OuterTree->GetOuter());
			}
		}

		CurrentWidget = NextParent;
		if (!CurrentWidget || Visited.Contains(CurrentWidget))
		{
			break;
		}
		Visited.Add(CurrentWidget);

		if (IUIAnimPlayableInterface* ParentAnim = Cast<IUIAnimPlayableInterface>(CurrentWidget))
		{
			if (ParentAnim->GetAnimBaseConfig().bIsHoverAnim)
			{
				ParentAnim->GetAnimEngine().NotifyChildHoverOcclusion(*ParentAnim, bOccluded);
			}
		}
	}
}

void FUIAnimEngine::HandleHoverEnter(IUIAnimPlayableInterface& Owner)
{
	const FUIAnimBaseConfig& BaseConfig = Owner.GetAnimBaseConfig();
	if (!BaseConfig.bIsHoverAnim)
	{
		return;
	}

	bIsPhysicallyHovered = true;

	if (BaseConfig.bBlockParentHover)
	{
		PropagateHoverOcclusionToAncestors(Owner.GetAnimOwnerObject(), true);
	}

	if (HoverOcclusionCount == 0)
	{
		Play(Owner, EUIAnimDirection::Forward, BaseConfig.bHoverLooping, BaseConfig.bHoverPingPong);
	}
}

void FUIAnimEngine::HandleHoverLeave(IUIAnimPlayableInterface& Owner)
{
	const FUIAnimBaseConfig& BaseConfig = Owner.GetAnimBaseConfig();
	const bool bWasHovered = bIsPhysicallyHovered;
	bIsPhysicallyHovered = false;

	if (bWasHovered && BaseConfig.bIsHoverAnim && BaseConfig.bBlockParentHover)
	{
		PropagateHoverOcclusionToAncestors(Owner.GetAnimOwnerObject(), false);
	}

	if (BaseConfig.bIsHoverAnim)
	{
		Play(Owner, EUIAnimDirection::Reverse, false, false);
	}
}

void FUIAnimEngine::NotifyChildHoverOcclusion(IUIAnimPlayableInterface& Owner, bool bOccluded)
{
	const FUIAnimBaseConfig& BaseConfig = Owner.GetAnimBaseConfig();
	if (!BaseConfig.bIsHoverAnim)
	{
		return;
	}

	if (bOccluded)
	{
		++HoverOcclusionCount;
		if (HoverOcclusionCount == 1 && bIsPhysicallyHovered)
		{
			Play(Owner, EUIAnimDirection::Reverse, false, false);
		}
	}
	else
	{
		HoverOcclusionCount = FMath::Max(0, HoverOcclusionCount - 1);
		if (HoverOcclusionCount == 0 && bIsPhysicallyHovered)
		{
			Play(Owner, EUIAnimDirection::Forward, BaseConfig.bHoverLooping, BaseConfig.bHoverPingPong);
		}
	}
}


void FUIAnimEngine::ReleaseHoverOcclusion(IUIAnimPlayableInterface& Owner)
{
	if (bIsPhysicallyHovered)
	{
		bIsPhysicallyHovered = false;
		const FUIAnimBaseConfig& BaseConfig = Owner.GetAnimBaseConfig();
		if (BaseConfig.bIsHoverAnim && BaseConfig.bBlockParentHover)
		{
			PropagateHoverOcclusionToAncestors(Owner.GetAnimOwnerObject(), false);
		}
	}
}

void FUIAnimEngine::CleanupOnDestroy(IUIAnimPlayableInterface& Owner)
{
	ReleaseHoverOcclusion(Owner);
	HoverOcclusionCount = 0;
	SetActive(Owner, false);
}

#if WITH_EDITOR
void FUIAnimEngine::ApplyEditorPropertyChange(IUIAnimPlayableInterface& Instance, const FPropertyChangedEvent& PropertyChangedEvent)
{
	const UReactiveUIAnimSettings* Settings = GetDefault<UReactiveUIAnimSettings>();
	const bool bLiveHotSwap = Settings ? Settings->bEnableLiveEditorHotSwap : true;
	const EUIAnimHotSwapTimePolicy Policy = Settings ? Settings->EditorHotSwapTimePolicy : EUIAnimHotSwapTimePolicy::KeepRemainingTime;

	const FName PropName = PropertyChangedEvent.GetPropertyName();
	const bool bDurationChanged = (PropName == GET_MEMBER_NAME_CHECKED(FUIAnimBaseConfig, AnimDuration));
	const bool bHoverToggleChanged =
		(PropName == GET_MEMBER_NAME_CHECKED(FUIAnimBaseConfig, bHoverLooping)) ||
		(PropName == GET_MEMBER_NAME_CHECKED(FUIAnimBaseConfig, bHoverPingPong));
	const EUIAnimHotSwapTimePolicy EffectivePolicy = bDurationChanged ? EUIAnimHotSwapTimePolicy::ProportionalToTimeline : Policy;

	FUIAnimEngine& Engine = Instance.GetAnimEngine();
	const FUIAnimBaseConfig& BaseCfg = Instance.GetAnimBaseConfig();

	if (Engine.bIsAnimPlaying)
	{
		if (bHoverToggleChanged)
		{
			Engine.bIsLooping = BaseCfg.bHoverLooping;
			Engine.bIsPingPong = BaseCfg.bHoverPingPong;
		}
		if (bLiveHotSwap)
		{
			Engine.HotSwap(Instance, EffectivePolicy);
		}
	}
	else
	{
		Engine.ScrubToLogicalPosition(Instance, Engine.LogicalTimelinePos);
	}
}
#endif


// =========================================================================================
// FUIAnimSimulationController Implementation
// =========================================================================================

void FUIAnimSimulationController::Start(IUIAnimPlayableInterface& Owner)
{
	bIsPaused = false;
	if (!bIsRunning)
	{
		bIsRunning = true;
		UUIAnimSubsystem::RegisterAnimInstance(Owner.GetAnimOwnerObject(), &Owner);
	}
}

void FUIAnimSimulationController::Pause(IUIAnimPlayableInterface& Owner)
{
	bIsPaused = true;
	if (bIsRunning)
	{
		bIsRunning = false;
		UUIAnimSubsystem::UnregisterAnimInstance(Owner.GetAnimOwnerObject(), &Owner);
	}
}

void FUIAnimSimulationController::Resume(IUIAnimPlayableInterface& Owner)
{
	Start(Owner);
}

void FUIAnimSimulationController::Stop(IUIAnimPlayableInterface& Owner)
{
	bIsPaused = false;
	if (bIsRunning)
	{
		bIsRunning = false;
		UUIAnimSubsystem::UnregisterAnimInstance(Owner.GetAnimOwnerObject(), &Owner);
	}
}

void FUIAnimSimulationController::CleanupOnDestroy(IUIAnimPlayableInterface& Owner)
{
	Stop(Owner);
}

float FUIAnimSimulationController::ConsumeScaledDelta(float RawDeltaTime)
{
	if (!bIsRunning || bIsPaused)
	{
		return 0.0f;
	}

	const float SafeDelta = FMath::Clamp(RawDeltaTime, 0.0f, FMath::Max(0.005f, MaxSubStepDelta));
	const float ScaledDelta = SafeDelta * FMath::Max(0.0f, SimulationSpeed);
	AccumulatedTime += ScaledDelta;
	return ScaledDelta;
}

// =========================================================================================
// UUIAnimSubsystem Implementation
// =========================================================================================

void UUIAnimSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ActiveAnimations.Reserve(64);
}

void UUIAnimSubsystem::Deinitialize()
{
	ActiveAnimations.Empty();
	Super::Deinitialize();
}

TStatId UUIAnimSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUIAnimSubsystem, STATGROUP_Tickables);
}

void UUIAnimSubsystem::RegisterAnimInstance(UObject* WorldContextObject, IUIAnimPlayableInterface* AnimInstance)
{
	if (!AnimInstance || !IsValid(WorldContextObject))
	{
		return;
	}

	if (UWorld* World = WorldContextObject->GetWorld())
	{
		if (World->IsGameWorld())
		{
			if (UUIAnimSubsystem* Subsystem = World->GetSubsystem<UUIAnimSubsystem>())
			{
				const bool bAlreadyPresent = Subsystem->ActiveAnimations.ContainsByPredicate([AnimInstance](const FActiveAnimEntry& E)
				{
					return E.Interface == AnimInstance;
				});
				if (!bAlreadyPresent)
				{
					Subsystem->ActiveAnimations.Add({ WorldContextObject, AnimInstance });
				}
				return;
			}
		}
	}

	UIAnimPreviewInternal::FDesignerPreviewTicker::Get().Register(WorldContextObject, AnimInstance);
}

void UUIAnimSubsystem::UnregisterAnimInstance(UObject* WorldContextObject, IUIAnimPlayableInterface* AnimInstance)
{
	if (!AnimInstance)
	{
		return;
	}

	UIAnimPreviewInternal::FDesignerPreviewTicker::Get().Unregister(AnimInstance);

	if (WorldContextObject)
	{
		if (UWorld* World = WorldContextObject->GetWorld())
		{
			if (UUIAnimSubsystem* Subsystem = World->GetSubsystem<UUIAnimSubsystem>())
			{
				Subsystem->ActiveAnimations.RemoveAllSwap([AnimInstance](const FActiveAnimEntry& E)
				{
					return !E.OwnerWeak.IsValid() || E.Interface == AnimInstance;
				}, EAllowShrinking::No);
			}
		}
	}
}

void UUIAnimSubsystem::Tick(float DeltaTime)
{
	for (int32 i = ActiveAnimations.Num() - 1; i >= 0; --i)
	{
		const FActiveAnimEntry& Entry = ActiveAnimations[i];
		if (!Entry.OwnerWeak.IsValid() || !Entry.Interface || !Entry.Interface->IsAnimObjectValid())
		{
			ActiveAnimations.RemoveAtSwap(i, 1, EAllowShrinking::No);
		}
	}

	const int32 NumActive = ActiveAnimations.Num();
	if (NumActive == 0)
	{
		return;
	}

	const UReactiveUIAnimSettings* Settings = GetDefault<UReactiveUIAnimSettings>();
	const int32 SettingsThreshold = Settings ? Settings->ParallelEvaluationThreshold : CVarUIAnimParallelThreshold.GetValueOnGameThread();
	const int32 ParallelThreshold = FMath::Max(1, SettingsThreshold);
	const bool bForceSingleThread = (NumActive < ParallelThreshold);

	// Phase 1: Mathematical curve lookup and parameter interpolation (safe: all entries verified valid above)
	ParallelFor(
		NumActive,
		[this, DeltaTime](int32 Index)
		{
			if (IUIAnimPlayableInterface* Anim = ActiveAnimations[Index].Interface)
			{
				Anim->EvaluateAnimMath_WorkerThread(DeltaTime);
			}
		},
		bForceSingleThread ? EParallelForFlags::ForceSingleThread : EParallelForFlags::None
	);

	// Phase 2: Synchronous application to Slate/UMG on the Game Thread
	for (int32 i = ActiveAnimations.Num() - 1; i >= 0; --i)
	{
		const FActiveAnimEntry Entry = ActiveAnimations[i];
		if (!Entry.OwnerWeak.IsValid() || !Entry.Interface || !Entry.Interface->IsAnimObjectValid())
		{
			ActiveAnimations.RemoveAtSwap(i, 1, EAllowShrinking::No);
			continue;
		}

		if (!Entry.Interface->ApplyAnimVisuals_GameThread())
		{
			// Re-check index validity in case OnAnimFinished mutated ActiveAnimations
			ActiveAnimations.RemoveAllSwap([Target = Entry.Interface](const FActiveAnimEntry& E)
			{
				return !E.OwnerWeak.IsValid() || E.Interface == Target;
			}, EAllowShrinking::No);
		}
	}
}
