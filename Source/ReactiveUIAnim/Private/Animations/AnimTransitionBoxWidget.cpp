// Copyright Epic Games, Inc. All Rights Reserved.

#include "Animations/AnimTransitionBoxWidget.h"
#include "MaterialSize/AnimMaterialSizeLibrary.h"
#include "UIAnimSettings.h"
#include "UIAnimThemeDataAsset.h"
#include "Components/OverlaySlot.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Slate/SRetainerWidget.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "UMG"

namespace
{
	static const TCHAR* DefaultEdgeFadeMaterialPath = TEXT("/ReactiveUIAnim/Materials/M_UI_EdgeFade.M_UI_EdgeFade");
}

UAnimTransitionBoxWidget::UAnimTransitionBoxWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetClipping(EWidgetClipping::ClipToBounds);
	AnimBaseConfig.bIsHoverAnim = false;
	AnimBaseConfig.AnimDuration = 0.3f;
}

UClass* UAnimTransitionBoxWidget::GetSlotClass() const
{
	return UOverlaySlot::StaticClass();
}

TSharedRef<SWidget> UAnimTransitionBoxWidget::RebuildWidget()
{
	const EWidgetClipping ClipMode = TransitionConfig.bClipToBounds
		? EWidgetClipping::ClipToBounds
		: EWidgetClipping::Inherit;

	ChildrenOverlay = SNew(SOverlay)
		.Clipping(ClipMode);

	for (UPanelSlot* PanelSlot : Slots)
	{
		if (UOverlaySlot* TypedSlot = Cast<UOverlaySlot>(PanelSlot))
		{
			TypedSlot->Parent = this;
			TypedSlot->BuildSlot(ChildrenOverlay.ToSharedRef());
		}
	}

	RetainerHost = SNew(SRetainerWidget)
		.Clipping(ClipMode)
		.RenderOnPhase(true)
		.Phase(0)
		.PhaseCount(1)
		.RenderOnInvalidation(false)
		[
			ChildrenOverlay.ToSharedRef()
		];

	return RetainerHost.ToSharedRef();
}

void UAnimTransitionBoxWidget::OnSlotAdded(UPanelSlot* InSlot)
{
	if (ChildrenOverlay.IsValid())
	{
		if (UOverlaySlot* TypedSlot = Cast<UOverlaySlot>(InSlot))
		{
			TypedSlot->BuildSlot(ChildrenOverlay.ToSharedRef());
		}
	}
	SnapChildrenToActiveIndex();
}

void UAnimTransitionBoxWidget::OnSlotRemoved(UPanelSlot* InSlot)
{
	if (ChildrenOverlay.IsValid() && InSlot && InSlot->Content)
	{
		TSharedPtr<SWidget> Widget = InSlot->Content->GetCachedWidget();
		if (Widget.IsValid())
		{
			ChildrenOverlay->RemoveSlot(Widget.ToSharedRef());
		}
	}
}

void UAnimTransitionBoxWidget::SetupFadeMaterial(bool bForceRetainActive)
{
	if (!RetainerHost.IsValid())
	{
		return;
	}

	const EWidgetClipping ClipMode = TransitionConfig.bClipToBounds
		? EWidgetClipping::ClipToBounds
		: EWidgetClipping::Inherit;
	RetainerHost->SetClipping(ClipMode);
	if (ChildrenOverlay.IsValid())
	{
		ChildrenOverlay->SetClipping(ClipMode);
	}

	const FMargin& M = TransitionConfig.EdgeFadeMargin;
	const bool bHasEdgeFade =
		M.Left > KINDA_SMALL_NUMBER ||
		M.Top > KINDA_SMALL_NUMBER ||
		M.Right > KINDA_SMALL_NUMBER ||
		M.Bottom > KINDA_SMALL_NUMBER;

	UMaterialInterface* ResolvedMaterial = TransitionConfig.FadeEffectMaterial;
	if (!IsValid(ResolvedMaterial) && bHasEdgeFade)
	{
		ResolvedMaterial = LoadObject<UMaterialInterface>(nullptr, DefaultEdgeFadeMaterialPath);
	}

	const bool bWantsFadeMaterial = IsValid(ResolvedMaterial) && (IsValid(TransitionConfig.FadeEffectMaterial) || bHasEdgeFade);
	const bool bShouldRetainNow = bWantsFadeMaterial && (
		!TransitionConfig.bRetainOnlyWhileAnimating ||
		bForceRetainActive ||
		!ActiveTracks.IsEmpty() ||
		AnimEngine.bIsAnimPlaying ||
		IsDesignTime()
	);

	if (bWantsFadeMaterial)
	{
		if (LastFadeMaterial != ResolvedMaterial || !IsValid(CachedFadeMID))
		{
			CachedFadeMID = UMaterialInstanceDynamic::Create(ResolvedMaterial, this);
			LastFadeMaterial = ResolvedMaterial;
		}

		RetainerHost->SetEffectMaterial(CachedFadeMID);
		RetainerHost->SetTextureParameter(TransitionConfig.TextureParameterName);
		RetainerHost->SetRetainedRendering(bShouldRetainNow);

		if (IsValid(CachedFadeMID))
		{
			if (!TransitionConfig.FadeOffsetsParameterName.IsNone())
			{
				CachedFadeMID->SetVectorParameterValue(
					TransitionConfig.FadeOffsetsParameterName,
					FLinearColor(M.Left, M.Top, M.Right, M.Bottom)
				);
			}

			UAnimMaterialSizeLibrary::SetupWidgetMaterialSizeWithMID(this, CachedFadeMID);
		}

		if (bShouldRetainNow)
		{
			RetainerHost->RequestRender();
		}
	}
	else
	{
		CachedFadeMID = nullptr;
		LastFadeMaterial = nullptr;
		RetainerHost->SetEffectMaterial(nullptr);
		RetainerHost->SetRetainedRendering(false);
		UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
	}
}

void UAnimTransitionBoxWidget::SetEdgeFadeMargin(const FMargin& NewMargin)
{
	TransitionConfig.EdgeFadeMargin = NewMargin;
	SetupFadeMaterial();
}

void UAnimTransitionBoxWidget::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	ApplyThemeIfActive(false);
	SetupFadeMaterial();
	AnimEngine.InitializeForOwner(*this);

	if (Slots.Num() > 0)
	{
		ActiveWidgetIndex = FMath::Clamp(ActiveWidgetIndex, 0, Slots.Num() - 1);
	}
	else
	{
		ActiveWidgetIndex = 0;
	}

	if (ActiveTracks.IsEmpty() && !AnimEngine.bIsAnimPlaying)
	{
		SnapChildrenToActiveIndex();
	}
}

void UAnimTransitionBoxWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	AnimEngine.CleanupOnDestroy(*this);
	ActiveTracks.Empty();
	UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
	ChildrenOverlay.Reset();
	RetainerHost.Reset();
	Super::ReleaseSlateResources(bReleaseChildren);
}

void UAnimTransitionBoxWidget::BeginDestroy()
{
	AnimEngine.CleanupOnDestroy(*this);
	ActiveTracks.Empty();
	UAnimMaterialSizeLibrary::StopWidgetMaterialSize(this);
	Super::BeginDestroy();
}

FVector2D UAnimTransitionBoxWidget::GetSlideOffsetForSign(float DirectionSign)
{
	FVector2D LocalSize = GetCachedGeometry().GetLocalSize();
	if (LocalSize.X <= KINDA_SMALL_NUMBER || LocalSize.Y <= KINDA_SMALL_NUMBER)
	{
		ForceLayoutPrepass();
		LocalSize = GetDesiredSize();
	}
	if (LocalSize.X <= KINDA_SMALL_NUMBER) { LocalSize.X = 300.0; }
	if (LocalSize.Y <= KINDA_SMALL_NUMBER) { LocalSize.Y = 200.0; }

	FVector2D Axis = FVector2D(1.0, 0.0);
	switch (TransitionConfig.SlideAxis)
	{
	case EAnimTransitionAxis::Horizontal:
		Axis = FVector2D(1.0, 0.0);
		break;
	case EAnimTransitionAxis::Vertical:
		Axis = FVector2D(0.0, 1.0);
		break;
	case EAnimTransitionAxis::Custom:
		Axis = TransitionConfig.CustomForwardAxis.GetSafeNormal();
		if (Axis.IsNearlyZero()) { Axis = FVector2D(1.0, 0.0); }
		break;
	}

	const double DistX = Axis.X * LocalSize.X * TransitionConfig.NormalizedSlideOffset * DirectionSign;
	const double DistY = Axis.Y * LocalSize.Y * TransitionConfig.NormalizedSlideOffset * DirectionSign;
	return FVector2D(DistX, DistY);
}

void UAnimTransitionBoxWidget::SnapChildrenToActiveIndex()
{
	const int32 NumChildren = Slots.Num();
	for (int32 i = 0; i < NumChildren; ++i)
	{
		UWidget* Child = Slots[i] ? Slots[i]->Content : nullptr;
		if (!IsValid(Child))
		{
			continue;
		}

		if (i == ActiveWidgetIndex)
		{
			Child->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			Child->SetRenderTranslation(FVector2D::ZeroVector);
			Child->SetRenderScale(FVector2D(TransitionConfig.MaxScale, TransitionConfig.MaxScale));
			Child->SetRenderOpacity(1.0f);
		}
		else
		{
			Child->SetVisibility(ESlateVisibility::Collapsed);
			Child->SetRenderTranslation(FVector2D::ZeroVector);
			Child->SetRenderScale(FVector2D(TransitionConfig.MinScale, TransitionConfig.MinScale));
			Child->SetRenderOpacity(0.0f);
		}
	}
	InvalidateAnimPaint();
}

void UAnimTransitionBoxWidget::StartChildTrack(UWidget* Child, bool bEntering, float ExitOrEnterSign)
{
	if (!IsValid(Child))
	{
		return;
	}

	const float Duration = FMath::Max(0.001f, AnimBaseConfig.AnimDuration);
	const FVector2D EdgeOffset = GetSlideOffsetForSign(ExitOrEnterSign);

	// Check if this child already has an active in-flight track (mid-flight interruption!)
	FChildTransitionTrack* ExistingTrack = ActiveTracks.FindByPredicate([Child](const FChildTransitionTrack& T)
	{
		return T.Child.Get() == Child;
	});

	if (ExistingTrack)
	{
		ExistingTrack->StartTranslation = ExistingTrack->CurrentTranslation;
		ExistingTrack->StartScale = ExistingTrack->CurrentScale;
		ExistingTrack->StartOpacity = ExistingTrack->CurrentOpacity;
		ExistingTrack->TargetTranslation = bEntering ? FVector2D::ZeroVector : EdgeOffset;
		ExistingTrack->TargetScale = bEntering ? TransitionConfig.MaxScale : TransitionConfig.MinScale;
		ExistingTrack->TargetOpacity = bEntering ? 1.0f : 0.0f;
		ExistingTrack->ElapsedTime = 0.0f;
		ExistingTrack->Duration = Duration;
		ExistingTrack->bIsEntering = bEntering;
		ExistingTrack->bFinished = false;

		Child->SetVisibility(bEntering ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::HitTestInvisible);
		return;
	}

	FChildTransitionTrack NewTrack;
	NewTrack.Child = Child;
	NewTrack.bIsEntering = bEntering;
	NewTrack.ElapsedTime = 0.0f;
	NewTrack.Duration = Duration;
	NewTrack.bFinished = false;

	if (bEntering)
	{
		NewTrack.StartTranslation = EdgeOffset;
		NewTrack.TargetTranslation = FVector2D::ZeroVector;
		NewTrack.StartScale = TransitionConfig.MinScale;
		NewTrack.TargetScale = TransitionConfig.MaxScale;
		NewTrack.StartOpacity = 0.0f;
		NewTrack.TargetOpacity = 1.0f;

		Child->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Child->SetRenderTranslation(NewTrack.StartTranslation);
		Child->SetRenderScale(FVector2D(NewTrack.StartScale, NewTrack.StartScale));
		Child->SetRenderOpacity(NewTrack.StartOpacity);
	}
	else
	{
		NewTrack.StartTranslation = Child->GetRenderTransform().Translation;
		NewTrack.TargetTranslation = EdgeOffset;
		NewTrack.StartScale = Child->GetRenderTransform().Scale.X;
		NewTrack.TargetScale = TransitionConfig.MinScale;
		NewTrack.StartOpacity = Child->GetRenderOpacity();
		NewTrack.TargetOpacity = 0.0f;

		Child->SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	NewTrack.CurrentTranslation = NewTrack.StartTranslation;
	NewTrack.CurrentScale = NewTrack.StartScale;
	NewTrack.CurrentOpacity = NewTrack.StartOpacity;

	ActiveTracks.Add(NewTrack);
}

void UAnimTransitionBoxWidget::SetActiveWidgetIndex(int32 NewIndex, bool bInstant)
{
	const int32 NumChildren = Slots.Num();
	if (NumChildren == 0)
	{
		ActiveWidgetIndex = 0;
		return;
	}

	const int32 ClampedNew = FMath::Clamp(NewIndex, 0, NumChildren - 1);
	if (ClampedNew == ActiveWidgetIndex && ActiveTracks.IsEmpty())
	{
		return;
	}

	const int32 OldIndex = ActiveWidgetIndex;
	ActiveWidgetIndex = ClampedNew;

	if (bInstant || AnimBaseConfig.AnimDuration <= KINDA_SMALL_NUMBER)
	{
		ActiveTracks.Empty();
		AnimEngine.CleanupOnDestroy(*this);
		SnapChildrenToActiveIndex();
		OnActiveIndexChanged.Broadcast(ActiveWidgetIndex);
		return;
	}

	// Direction: moving to a higher index (e.g. 2 -> 4) => Forward (+1):
	//   - Old child exits Left (-1)
	//   - New child enters from Right (+1)
	// Moving to a lower index (e.g. 4 -> 3) => Backward (-1):
	//   - Old child exits Right (+1)
	//   - New child enters from Left (-1)
	const float DirectionSign = (ClampedNew >= OldIndex) ? 1.0f : -1.0f;

	UWidget* OldChild = (OldIndex >= 0 && OldIndex < NumChildren && Slots[OldIndex]) ? Slots[OldIndex]->Content : nullptr;
	UWidget* NewChild = (ClampedNew >= 0 && ClampedNew < NumChildren && Slots[ClampedNew]) ? Slots[ClampedNew]->Content : nullptr;

	// Any currently entering child that is NOT the new target becomes an exiting child in the opposite direction
	for (FChildTransitionTrack& Track : ActiveTracks)
	{
		if (Track.bIsEntering && Track.Child.Get() != NewChild && Track.Child.IsValid())
		{
			StartChildTrack(Track.Child.Get(), false, -DirectionSign);
		}
	}

	if (OldChild && OldChild != NewChild)
	{
		StartChildTrack(OldChild, false, -DirectionSign);
	}

	if (NewChild)
	{
		StartChildTrack(NewChild, true, DirectionSign);
	}

	SetupFadeMaterial(true);
	AnimEngine.InitializeForOwner(*this);
	AnimEngine.LogicalTimelinePos = 0.0f;
	AnimEngine.Play(*this, EUIAnimDirection::Forward, false, false);
	InvalidateAnimPaint();
	OnActiveIndexChanged.Broadcast(ActiveWidgetIndex);
}

void UAnimTransitionBoxWidget::SetActiveWidget(UWidget* Widget, bool bInstant)
{
	if (!IsValid(Widget))
	{
		return;
	}

	const int32 FoundIdx = GetChildIndex(Widget);
	if (FoundIdx != INDEX_NONE)
	{
		SetActiveWidgetIndex(FoundIdx, bInstant);
	}
}

UWidget* UAnimTransitionBoxWidget::GetActiveWidget() const
{
	if (ActiveWidgetIndex >= 0 && ActiveWidgetIndex < Slots.Num() && Slots[ActiveWidgetIndex])
	{
		return Slots[ActiveWidgetIndex]->Content;
	}
	return nullptr;
}

void UAnimTransitionBoxWidget::EvaluateAnimMath_WorkerThread(float DeltaTime)
{
	// Advance engine clock for Designer Timeline scrubbing compatibility
	AnimEngine.EvaluateMath_WorkerThread(DeltaTime);

	bool bAnyTrackStillRunning = false;

	for (FChildTransitionTrack& Track : ActiveTracks)
	{
		if (Track.bFinished)
		{
			continue;
		}

		Track.ElapsedTime += DeltaTime;
		const float RawAlpha = FMath::Clamp(Track.ElapsedTime / FMath::Max(0.001f, Track.Duration), 0.0f, 1.0f);
		const float CurvedAlpha = AnimEngine.MasterCurveLUT.Sample(RawAlpha);

		Track.CurrentTranslation = FMath::Lerp(Track.StartTranslation, Track.TargetTranslation, CurvedAlpha);
		Track.CurrentScale = FMath::Lerp(Track.StartScale, Track.TargetScale, CurvedAlpha);
		Track.CurrentOpacity = FMath::Lerp(Track.StartOpacity, Track.TargetOpacity, CurvedAlpha);

		if (RawAlpha >= 1.0f - KINDA_SMALL_NUMBER)
		{
			Track.CurrentTranslation = Track.TargetTranslation;
			Track.CurrentScale = Track.TargetScale;
			Track.CurrentOpacity = Track.TargetOpacity;
			Track.bFinished = true;
		}
		else
		{
			bAnyTrackStillRunning = true;
		}
	}

	// Keep subsystem ticking while any concurrent child track is still in flight
	if (bAnyTrackStillRunning)
	{
		AnimEngine.bIsAnimPlaying = true;
	}
}

bool UAnimTransitionBoxWidget::ApplyAnimVisuals_GameThread()
{
	if (!ActiveTracks.IsEmpty())
	{
		for (int32 i = ActiveTracks.Num() - 1; i >= 0; --i)
		{
			FChildTransitionTrack& Track = ActiveTracks[i];
			UWidget* Child = Track.Child.Get();

			if (!IsValid(Child))
			{
				ActiveTracks.RemoveAtSwap(i);
				continue;
			}

			Child->SetRenderTranslation(Track.CurrentTranslation);
			Child->SetRenderScale(FVector2D(Track.CurrentScale, Track.CurrentScale));
			Child->SetRenderOpacity(Track.CurrentOpacity);

			if (Track.bFinished)
			{
				if (!Track.bIsEntering)
				{
					Child->SetVisibility(ESlateVisibility::Collapsed);
				}
				ActiveTracks.RemoveAtSwap(i);
			}
		}

		InvalidateAnimPaint();

		if (ActiveTracks.IsEmpty())
		{
			AnimEngine.bIsAnimPlaying = false;
			SetupFadeMaterial(false);
			return false; // Finished: unregister from UUIAnimSubsystem
		}

		return true; // Keep ticking while child tracks are in flight
	}

	// Fallback for Editor Timeline scrubber preview (scrubs active child entrance)
	return AnimEngine.ApplyAndAdvanceState_GameThread(*this);
}

void UAnimTransitionBoxWidget::ApplyCoreAnim(float CurrentAlpha)
{
	// Used when scrubbing in the Reactive UI Animator timeline tab
	if (!ActiveTracks.IsEmpty())
	{
		return;
	}

	UWidget* ActiveChild = GetActiveWidget();
	if (!IsValid(ActiveChild))
	{
		return;
	}

	const FVector2D StartOff = GetSlideOffsetForSign(1.0f);
	const FVector2D Pos = FMath::Lerp(StartOff, FVector2D::ZeroVector, CurrentAlpha);
	const float Scale = FMath::Lerp(TransitionConfig.MinScale, TransitionConfig.MaxScale, CurrentAlpha);

	ActiveChild->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ActiveChild->SetRenderTranslation(Pos);
	ActiveChild->SetRenderScale(FVector2D(Scale, Scale));
	ActiveChild->SetRenderOpacity(CurrentAlpha);
	InvalidateAnimPaint();
}

void UAnimTransitionBoxWidget::InvalidateAnimPaint()
{
	if (RetainerHost.IsValid())
	{
		RetainerHost->RequestRender();
		RetainerHost->Invalidate(EInvalidateWidgetReason::Paint);
	}
}

UUIAnimThemeDataAsset* UAnimTransitionBoxWidget::GetResolvedThemeAsset() const
{
	return UUIAnimThemeDataAsset::ResolveTheme(StyleSource, ThemePreset);
}

bool UAnimTransitionBoxWidget::ApplyThemeIfActive(bool bPreserveLiveState)
{
	UUIAnimThemeDataAsset* Theme = GetResolvedThemeAsset();
	if (!IsValid(Theme))
	{
		return false;
	}

	TransitionConfig = Theme->TransitionBoxConfig;
	AnimBaseConfig = Theme->TransitionBoxAnimConfig;
	SetClipping(TransitionConfig.bClipToBounds ? EWidgetClipping::ClipToBounds : EWidgetClipping::Inherit);
	return true;
}

void UAnimTransitionBoxWidget::RefreshFromTheme()
{
	if (ApplyThemeIfActive(true))
	{
		SetupFadeMaterial();
		AnimEngine.InitializeForOwner(*this);
		if (ActiveTracks.IsEmpty() && !AnimEngine.bIsAnimPlaying)
		{
			SnapChildrenToActiveIndex();
		}
	}
}

void UAnimTransitionBoxWidget::CopyActiveThemeToLocal()
{
	if (ApplyThemeIfActive(false))
	{
		Modify();
		SynchronizeProperties();
	}
}

#if WITH_EDITOR
const FText UAnimTransitionBoxWidget::GetPaletteCategory()
{
	return LOCTEXT("ReactiveUIPaletteCategory", "Reactive UI");
}

void UAnimTransitionBoxWidget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	for (TObjectIterator<UAnimTransitionBoxWidget> It; It; ++It)
	{
		UAnimTransitionBoxWidget* Instance = *It;
		if (!IsValid(Instance) || Instance->GetClass() != GetClass() || !Instance->IsDesignTime())
		{
			continue;
		}
		if (Instance != this && Instance->GetFName() != GetFName())
		{
			continue;
		}

		Instance->StyleSource = StyleSource;
		Instance->ThemePreset = ThemePreset;
		Instance->TransitionConfig = TransitionConfig;
		Instance->AnimBaseConfig = AnimBaseConfig;
		Instance->ActiveWidgetIndex = ActiveWidgetIndex;
		Instance->SetClipping(TransitionConfig.bClipToBounds ? EWidgetClipping::ClipToBounds : EWidgetClipping::Inherit);
		Instance->SynchronizeProperties();
	}
}
#endif

#undef LOCTEXT_NAMESPACE
